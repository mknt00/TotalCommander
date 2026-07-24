#ifndef MARKDOWNRENDERER_H
#define MARKDOWNRENDERER_H

#include <QString>

class MarkdownRenderer
{
public:
    // Convert Markdown text to HTML string
    static QString toHtml(const QString &md);

private:
    static QString escapeHtml(const QString &text);
    static QString processInline(const QString &text);
    static QString processBlockCode(const QString &text, int indent);
    static QString processInlineCode(const QString &text);
    static QString processBoldItalic(const QString &text);
    static QString processLinks(const QString &text);
    static QString processImages(const QString &text);
    static QString processStrikethrough(const QString &text);
    static QString processInlineHtml(const QString &text);

    // Block-level processing
    static QString processBlocks(const QString &text);
    static QString processTable(const QStringList &lines, int &i);
    static QString processList(const QStringList &lines, int &i, bool isOrdered);
    static QString processHeading(const QString &line);
    static QString processHr(const QString &line);
    static QString processBlockquote(const QStringList &lines, int &i);
};

#endif // MARKDOWNRENDERER_H