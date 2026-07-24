#include "markdownrenderer.h"
#include <QRegularExpression>
#include <QStringList>
#include <QTextStream>
#include <QVector>

// Simple Markdown-to-HTML converter
// Supports: headings, bold, italic, strikethrough, code, links, images,
//            lists (ordered/unordered), blockquotes, tables, horizontal rules

// ---------------------------------------------------------------------------
// Utility: escape HTML special chars
// ---------------------------------------------------------------------------
static QString escapeHtml(const QString &text)
{
    QString result;
    result.reserve(text.size());
    for (QChar c : text) {
        switch (c.unicode()) {
        case '<':  result += "&lt;"; break;
        case '>':  result += "&gt;"; break;
        case '&':  result += "&amp;"; break;
        case '"':  result += "&quot;"; break;
        default:   result += c; break;
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Utility: apply inline formatting to a piece of text
// ---------------------------------------------------------------------------
static QString applyInline(const QString &text)
{
    QString result = text;

    // Images: ![alt](url) — process before links since the syntax overlaps
    {
        QRegularExpression re("!\\[([^\\]]*)\\]\\(([^)\\s]+)(?:\\s+\"([^\"]*)\")?\\)");
        result = result.replace(re, "<img src=\"\\2\" alt=\"\\1\" title=\"\\3\" />");
    }

    // Links: [text](url "title")
    {
        QRegularExpression re("\\[([^\\]]+)\\]\\(([^)\\s]+)(?:\\s+\"([^\"]*)\")?\\)");
        result = result.replace(re, "<a href=\"\\2\" title=\"\\3\">\\1</a>");
    }

    // Inline code: `code` or ``code``
    {
        QRegularExpression re("`([^`]+)`");
        int pos = 0;
        QString out;
        QRegularExpressionMatch m;
        int lastEnd = 0;
        while ((m = re.match(result, pos)).hasMatch()) {
            out += result.mid(lastEnd, m.capturedStart() - lastEnd);
            QString code = m.captured(1);
            // Escape HTML inside code
            code = escapeHtml(code);
            out += "<code>" + code + "</code>";
            lastEnd = m.capturedEnd();
            pos = m.capturedEnd();
        }
        out += result.mid(lastEnd);
        result = out;
    }

    // Bold: **text** or __text__
    {
        QRegularExpression re("\\*\\*(.+?)\\*\\*|__(.+?)__");
        result = result.replace(re, "<strong>\\1\\2</strong>");
    }

    // Italic: *text* or _text_
    {
        // Avoid matching underscores inside words (common in code/snake_case)
        QRegularExpression re("\\*(.+?)\\*|(?<![\\w])_(.+?)_(?![\\w])");
        result = result.replace(re, "<em>\\1\\2</em>");
    }

    // Strikethrough: ~~text~~
    {
        QRegularExpression re("~~(.+?)~~");
        result = result.replace(re, "<del>\\1</del>");
    }

    return result;
}

// ---------------------------------------------------------------------------
// Main entry
// ---------------------------------------------------------------------------

QString MarkdownRenderer::toHtml(const QString &md)
{
    // processBlocks() already applies inline formatting via applyInline().
    // No need for separate processBoldItalic/processLinks/etc. passes.
    QString body = processBlocks(md);

    return QString(
        "<!DOCTYPE html>"
        "<html><head><style>"
        "body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; font-size: 15px; line-height: 1.6; color: #24292e; margin: 16px; }"
        "h1 { font-size: 24px; border-bottom: 1px solid #e1e4e8; padding-bottom: 8px; }"
        "h2 { font-size: 20px; border-bottom: 1px solid #e1e4e8; padding-bottom: 6px; }"
        "h3 { font-size: 18px; }"
        "h4 { font-size: 16px; }"
        "h5 { font-size: 14px; }"
        "h6 { font-size: 13px; color: #586069; }"
        "code { background: #f6f8fa; padding: 2px 5px; border-radius: 3px; font-size: 13px; font-family: 'SFMono-Regular', Consolas, 'Liberation Mono', Menlo, monospace; }"
        "pre { background: #f6f8fa; padding: 16px; border-radius: 4px; overflow-x: auto; }"
        "pre code { background: none; padding: 0; }"
        "table { border-collapse: collapse; margin: 8px 0; width: auto; }"
        "th, td { border: 1px solid #dfe2e5; padding: 6px 13px; text-align: left; }"
        "th { background: #f6f8fa; font-weight: 600; }"
        "blockquote { border-left: 4px solid #dfe2e5; margin: 8px 0; padding: 0 16px; color: #586069; }"
        "hr { border: none; border-top: 1px solid #e1e4e8; margin: 24px 0; }"
        "a { color: #0366d6; text-decoration: none; }"
        "a:hover { text-decoration: underline; }"
        "ul, ol { padding-left: 24px; }"
        "li { margin: 4px 0; }"
        "li > p { margin: 0; }"
        "img { max-width: 100%; }"
        "p { margin: 8px 0; }"
        "</style></head><body>"
        "%1"
        "</body></html>"
    ).arg(body);
}

// ---------------------------------------------------------------------------
// Block-level processing
// ---------------------------------------------------------------------------

QString MarkdownRenderer::processBlocks(const QString &text)
{
    // Split into lines, keeping empty lines as separators
    QStringList lines = text.split('\n');
    QString result;
    int i = 0;

    while (i < lines.size()) {
        QString line = lines[i];
        QString trimmed = line.trimmed();

        // Empty line — skip (acts as block separator)
        if (trimmed.isEmpty()) {
            ++i;
            continue;
        }

        // Fenced code blocks (``` or ~~~)
        if (trimmed.startsWith("```") || trimmed.startsWith("~~~")) {
            QString fence = trimmed.left(3);
            ++i;
            QString code;
            while (i < lines.size()) {
                QString cline = lines[i];
                QString ctrimmed = cline.trimmed();
                if (ctrimmed.startsWith(fence) && ctrimmed.mid(3).trimmed().isEmpty()) {
                    ++i;
                    break;
                }
                if (!code.isEmpty()) code += "\n";
                code += cline;
                ++i;
            }
            result += "<pre><code>" + ::escapeHtml(code) + "</code></pre>\n";
            continue;
        }

        // Headings (# Heading)
        if (trimmed.startsWith('#')) {
            int level = 0;
            while (level < trimmed.size() && trimmed[level] == '#') ++level;
            if (level > 6) level = 6;
            // Require a space after # signs
            if (level < trimmed.size() && trimmed[level] == ' ') {
                QString headingText = trimmed.mid(level).trimmed();
                result += QString("<h%1>%2</h%1>\n").arg(level).arg(applyInline(headingText));
                ++i;
                continue;
            }
        }

        // Horizontal rules (---, ***, ___)
        {
            QRegularExpression hrRe("^(-{3,}|\\*{3,}|_{3,})$");
            if (hrRe.match(trimmed).hasMatch()) {
                result += "<hr />\n";
                ++i;
                continue;
            }
        }

        // Blockquotes
        if (trimmed.startsWith('>')) {
            result += processBlockquote(lines, i) + "\n";
            continue;
        }

        // Tables — check if line has | and next line is a separator
        if (trimmed.contains('|') && i + 1 < lines.size()) {
            QString nextTrimmed = lines[i + 1].trimmed();
            // Support both "|---|---|---|" and "|---|---|---" (with or without leading/trailing pipes)
            QRegularExpression sepRe("^\\|?\\s*:?-+:?\\s*(?:\\|\\s*:?-+:?\\s*)+\\|?$");
            if (sepRe.match(nextTrimmed).hasMatch()) {
                result += processTable(lines, i) + "\n";
                continue;
            }
        }

        // Unordered lists
        if (trimmed.startsWith("- ") || trimmed.startsWith("* ") || trimmed.startsWith("+ ")) {
            result += processList(lines, i, false) + "\n";
            continue;
        }

        // Ordered lists
        {
            QRegularExpression orderedRe("^\\d+\\.\\s");
            if (orderedRe.match(trimmed).hasMatch()) {
                result += processList(lines, i, true) + "\n";
                continue;
            }
        }

        // Indented code block (4 spaces or tab)
        if (line.startsWith("    ") || line.startsWith("\t")) {
            QString code;
            while (i < lines.size()) {
                if (!lines[i].startsWith("    ") && !lines[i].startsWith("\t")) break;
                code += lines[i].mid(4) + "\n";
                ++i;
            }
            if (code.endsWith('\n')) code.chop(1);
            result += "<pre><code>" + ::escapeHtml(code) + "</code></pre>\n";
            continue;
        }

        // Paragraph — gather consecutive non-empty lines
        result += "<p>";
        bool firstLine = true;
        while (i < lines.size()) {
            QString pline = lines[i];
            QString ptrimmed = pline.trimmed();

            if (ptrimmed.isEmpty()) break;

            // Check for block-level start
            if (ptrimmed.startsWith('#')) {
                int level = 0;
                while (level < ptrimmed.size() && ptrimmed[level] == '#') ++level;
                if (level <= 6 && level < ptrimmed.size() && ptrimmed[level] == ' ') break;
            }
            if (ptrimmed.startsWith("```") || ptrimmed.startsWith("~~~")) break;
            if (ptrimmed.startsWith('>')) break;
            if (ptrimmed.startsWith("- ") || ptrimmed.startsWith("* ") || ptrimmed.startsWith("+ ")) break;
            {
                QRegularExpression orderedRe("^\\d+\\.\\s");
                if (orderedRe.match(ptrimmed).hasMatch()) break;
            }
            {
                QRegularExpression hrRe("^(-{3,}|\\*{3,}|_{3,})$");
                if (hrRe.match(ptrimmed).hasMatch()) break;
            }
            if (pline.startsWith("    ") || pline.startsWith("\t")) break;

            if (!firstLine) result += " ";
            result += ptrimmed;
            firstLine = false;
            ++i;
        }
        result += "</p>\n";
    }

    return result;
}

// ---------------------------------------------------------------------------
// Blockquote
// ---------------------------------------------------------------------------

QString MarkdownRenderer::processBlockquote(const QStringList &lines, int &i)
{
    QString content;
    while (i < lines.size()) {
        QString line = lines[i];
        QString trimmed = line.trimmed();
        if (!trimmed.startsWith('>')) break;

        QString text = trimmed.mid(1).trimmed();
        if (!content.isEmpty()) content += "\n";
        content += text;
        ++i;
    }

    return "<blockquote>" + processBlocks(content) + "</blockquote>";
}

// ---------------------------------------------------------------------------
// Table
// ---------------------------------------------------------------------------

QString MarkdownRenderer::processTable(const QStringList &lines, int &i)
{
    if (i >= lines.size()) return QString();

    // Header row
    QString headerLine = lines[i].trimmed();
    // Remove leading/trailing pipes
    if (headerLine.startsWith('|')) headerLine = headerLine.mid(1);
    if (headerLine.endsWith('|')) headerLine = headerLine.left(headerLine.size() - 1);
    QStringList headerCells = headerLine.split('|');
    for (int j = 0; j < headerCells.size(); ++j)
        headerCells[j] = headerCells[j].trimmed();

    // Separator row
    QString sepLine = lines[i + 1].trimmed();
    if (sepLine.startsWith('|')) sepLine = sepLine.mid(1);
    if (sepLine.endsWith('|')) sepLine = sepLine.left(sepLine.size() - 1);
    QStringList sepCells = sepLine.split('|');

    // Alignment
    QStringList alignments;
    for (int j = 0; j < sepCells.size(); ++j) {
        QString cell = sepCells[j].trimmed();
        if (cell.startsWith(':') && cell.endsWith(':'))
            alignments.append("center");
        else if (cell.endsWith(':'))
            alignments.append("right");
        else
            alignments.append("left");
    }

    i += 2; // skip header and separator

    QString html = "<table>\n<thead><tr>";
    for (int j = 0; j < headerCells.size(); ++j) {
        QString align = (j < alignments.size()) ? alignments[j] : "left";
        html += QString("<th style=\"text-align:%1;\">%2</th>").arg(align).arg(applyInline(headerCells[j]));
    }
    html += "</tr></thead>\n<tbody>\n";

    // Data rows
    while (i < lines.size()) {
        QString rowLine = lines[i].trimmed();
        if (!rowLine.contains('|')) break;

        if (rowLine.startsWith('|')) rowLine = rowLine.mid(1);
        if (rowLine.endsWith('|')) rowLine = rowLine.left(rowLine.size() - 1);
        QStringList cells = rowLine.split('|');
        for (int j = 0; j < cells.size(); ++j)
            cells[j] = cells[j].trimmed();

        html += "<tr>";
        for (int j = 0; j < cells.size(); ++j) {
            QString align = (j < alignments.size()) ? alignments[j] : "left";
            html += QString("<td style=\"text-align:%1;\">%2</td>").arg(align).arg(applyInline(cells[j]));
        }
        html += "</tr>\n";
        ++i;
    }

    html += "</tbody>\n</table>";
    return html;
}

// ---------------------------------------------------------------------------
// Lists
// ---------------------------------------------------------------------------

QString MarkdownRenderer::processList(const QStringList &lines, int &i, bool isOrdered)
{
    QString html = isOrdered ? "<ol>\n" : "<ul>\n";
    int baseIndent = -1;

    while (i < lines.size()) {
        QString line = lines[i];
        QString trimmed = line.trimmed();

        // Compute indentation level (number of leading spaces)
        int indent = 0;
        for (int j = 0; j < line.size() && line[j] == ' '; ++j) indent++;
        // Tabs count as 4 spaces
        for (int j = 0; j < line.size() && line[j] == '\t'; ++j) indent += 4;

        if (baseIndent < 0) baseIndent = indent;

        // Unordered list item
        if (!isOrdered && (trimmed.startsWith("- ") || trimmed.startsWith("* ") || trimmed.startsWith("+ "))) {
            // If indent is greater than base, this is a nested list — let the next call handle it
            if (indent > baseIndent + 1) {
                // Process as nested list
                html += "<ul>\n<li>" + applyInline(trimmed.mid(2).trimmed()) + "</li>\n";
                ++i;
                // Continue collecting items at this deeper level
                while (i < lines.size()) {
                    QString next = lines[i];
                    int nextIndent = 0;
                    for (int j = 0; j < next.size() && next[j] == ' '; ++j) nextIndent++;
                    QString nextTrimmed = next.trimmed();
                    if (!nextTrimmed.startsWith("- ") && !nextTrimmed.startsWith("* ") && !nextTrimmed.startsWith("+ ")) break;
                    if (nextIndent < indent) break;
                    html += "<li>" + applyInline(nextTrimmed.mid(2).trimmed()) + "</li>\n";
                    ++i;
                }
                html += "</ul>\n";
                continue;
            }

            if (indent < baseIndent) break;
            QString content = trimmed.mid(2).trimmed();
            html += "<li>" + applyInline(content) + "</li>\n";
            ++i;
            continue;
        }

        // Ordered list item
        if (isOrdered) {
            QRegularExpression orderedRe("^(\\d+)\\.\\s(.+)");
            QRegularExpressionMatch match = orderedRe.match(trimmed);
            if (!match.hasMatch()) break;

            int currentIndent = 0;
            for (int j = 0; j < line.size() && line[j] == ' '; ++j) currentIndent++;

            if (currentIndent < baseIndent) break;

            // Handle nested unordered list inside ordered list
            if (currentIndent > baseIndent + 1) {
                html += "<ul>\n<li>" + applyInline(match.captured(2).trimmed()) + "</li>\n";
                ++i;
                while (i < lines.size()) {
                    QString next = lines[i];
                    int nextIndent = 0;
                    for (int j = 0; j < next.size() && next[j] == ' '; ++j) nextIndent++;
                    QRegularExpressionMatch nextMatch = orderedRe.match(next.trimmed());
                    if (!nextMatch.hasMatch()) {
                        // Check for unordered nested
                        QString nextTrimmed = next.trimmed();
                        if (nextTrimmed.startsWith("- ") || nextTrimmed.startsWith("* ") || nextTrimmed.startsWith("+ ")) {
                            if (nextIndent >= indent) {
                                html += "<li>" + applyInline(nextTrimmed.mid(2).trimmed()) + "</li>\n";
                                ++i;
                                continue;
                            }
                        }
                        break;
                    }
                    if (nextIndent < indent) break;
                    html += "<li>" + applyInline(nextMatch.captured(2).trimmed()) + "</li>\n";
                    ++i;
                }
                html += "</ul>\n";
                continue;
            }

            QString content = match.captured(2).trimmed();
            html += "<li>" + applyInline(content) + "</li>\n";
            ++i;
            continue;
        }

        break;
    }

    html += isOrdered ? "</ol>" : "</ul>";
    return html;
}

// ---------------------------------------------------------------------------
// Unused base-class methods (kept for interface compatibility)
// ---------------------------------------------------------------------------

QString MarkdownRenderer::processBlockCode(const QString &text, int indent)
{
    int strip = indent + 4;
    QString code;
    for (int i = strip; i < text.size(); ++i)
        code += text[i];
    return "<pre><code>" + ::escapeHtml(code) + "</code></pre>";
}

QString MarkdownRenderer::processInlineCode(const QString &text)
{
    return applyInline(text);
}

QString MarkdownRenderer::processBoldItalic(const QString &text)
{
    return applyInline(text);
}

QString MarkdownRenderer::processLinks(const QString &text)
{
    return applyInline(text);
}

QString MarkdownRenderer::processImages(const QString &text)
{
    return applyInline(text);
}

QString MarkdownRenderer::processStrikethrough(const QString &text)
{
    return applyInline(text);
}

QString MarkdownRenderer::processInlineHtml(const QString &text)
{
    return text;
}

QString MarkdownRenderer::processHeading(const QString &line)
{
    int level = 0;
    while (level < line.size() && line[level] == '#') ++level;
    if (level > 6) level = 6;
    QString text = line.mid(level).trimmed();
    return QString("<h%1>%2</h%1>").arg(level).arg(applyInline(text));
}

QString MarkdownRenderer::processHr(const QString &)
{
    return "<hr />";
}
