#include "largefileviewer.h"
#include "fontmanager.h"

#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QApplication>
#include <QFontMetrics>

#include <algorithm>

LargeFileViewer::LargeFileViewer(const QString &filePath, Mode mode, QWidget *parent)
    : QAbstractScrollArea(parent)
    , m_filePath(filePath)
    , m_file(filePath)
    , m_mode(mode)
    , m_fileSize(0)
    , m_totalLines(0)
    , m_topLine(0)
    , m_cursorLine(0)
    , m_cursorCol(0)
    , m_visibleLines(0)
    , m_fontHeight(0)
    , m_fontWidth(0)
    , m_findStartLine(-1)
    , m_findCurrentLine(-1)
    , m_lineNumberWidth(0)
    , m_hexStartX(0)
    , m_asciiStartX(0)
{
    m_font = FontManager::monospaceFont();

    setFont(m_font);
    QFontMetrics fm(m_font);
    m_fontHeight = fm.height() + 2;
    m_fontWidth = fm.horizontalAdvance(QLatin1Char('0'));

    if (!m_file.open(QIODevice::ReadOnly)) {
        m_fileSize = 0;
        return;
    }
    m_fileSize = m_file.size();

    if (m_mode == TextMode) {
        // Text mode: build line index incrementally
        m_lineIndex.append(0);
        ensureLineIndex(INDEX_CHUNK);
    } else {
        // Hex mode: total lines = ceil(fileSize / 16)
        m_totalLines = (m_fileSize + 15) / 16;

        // Pre-compute layout metrics
        // Address: 8 hex digits + 2 spaces
        // Hex: 16 * 3 - 1 + 1 space between groups = 50 chars
        // ASCII: | + 16 chars + |
        // Total width needed
        int addrW = (8 + 2) * m_fontWidth;
        int hexW = (16 * 3 + 1) * m_fontWidth;   // 3 chars per byte (2 hex + space)

        m_hexStartX = addrW;
        m_asciiStartX = addrW + hexW;
        m_lineNumberWidth = 0;  // no line numbers in hex mode — we have addresses
    }

    setMouseTracking(true);
    setCursor(Qt::IBeamCursor);
    setFocusPolicy(Qt::StrongFocus);

    updateScrollBar();
    verticalScrollBar()->setValue(0);
}

LargeFileViewer::~LargeFileViewer()
{
    if (m_file.isOpen())
        m_file.close();
}

// ---------------------------------------------------------------------------
// Line index (text mode only)
// ---------------------------------------------------------------------------

void LargeFileViewer::ensureLineIndex(qint64 upToLine)
{
    if (m_mode == HexMode) return;

    constexpr qint64 BUF_SIZE = 65536;
    char buf[BUF_SIZE];

    while (m_lineIndex.size() <= upToLine && m_lineIndex.last() < m_fileSize) {
        qint64 startOffset = m_lineIndex.last();
        m_file.seek(startOffset);
        qint64 bytesRead = m_file.read(buf, BUF_SIZE);

        if (bytesRead <= 0)
            break;

        bool foundNewline = false;
        for (qint64 i = 0; i < bytesRead; ++i) {
            if (buf[i] == '\n') {
                m_lineIndex.append(startOffset + i + 1);
                foundNewline = true;
            }
        }

        if (!foundNewline) {
            if (bytesRead == BUF_SIZE)
                m_lineIndex.append(startOffset + BUF_SIZE);
            break;
        }
    }

    m_totalLines = m_lineIndex.size();
}

QString LargeFileViewer::readLine(qint64 lineNumber)
{
    ensureLineIndex(lineNumber + 1);
    if (lineNumber < 0 || lineNumber >= m_lineIndex.size())
        return QString();

    qint64 start = m_lineIndex[lineNumber];
    qint64 end = (lineNumber + 1 < m_lineIndex.size())
                     ? m_lineIndex[lineNumber + 1] : m_fileSize;
    if (start >= end) return QString();

    qint64 len = std::min(end - start, (qint64)(4 * 1024 * 1024));

    m_file.seek(start);
    QByteArray data = m_file.read(len);

    if (data.endsWith('\n')) data.chop(1);
    if (data.endsWith('\r')) data.chop(1);

    return QString::fromUtf8(data);
}

QString LargeFileViewer::hexLine(qint64 lineNumber)
{
    if (lineNumber < 0) return QString();

    qint64 offset = lineNumber * 16;
    if (offset >= m_fileSize) return QString();

    qint64 bytesInLine = qMin((qint64)16, m_fileSize - offset);

    m_file.seek(offset);
    QByteArray data = m_file.read(bytesInLine);

    // Address
    QString result = QStringLiteral("%1  ").arg((quint64)offset, 8, 16, QLatin1Char('0'));

    // Hex bytes
    for (int i = 0; i < 16; ++i) {
        if (i < bytesInLine) {
            unsigned char c = (unsigned char)data[i];
            result += QStringLiteral("%1 ").arg(c, 2, 16, QLatin1Char('0'));
        } else {
            result += QStringLiteral("   ");
        }
        if (i == 7) result += QLatin1Char(' ');
    }

    result += QLatin1Char('|');
    for (int i = 0; i < 16; ++i) {
        if (i < bytesInLine) {
            unsigned char c = (unsigned char)data[i];
            result += (c >= 32 && c <= 126) ? QChar(c) : QChar('.');
        } else {
            result += QLatin1Char(' ');
        }
    }
    result += QLatin1Char('|');

    return result;
}

// ---------------------------------------------------------------------------
// Scroll / layout
// ---------------------------------------------------------------------------

void LargeFileViewer::updateScrollBar()
{
    qint64 maxLine = qMax((qint64)0, m_totalLines - m_visibleLines);
    if (maxLine > (qint64)INT_MAX) maxLine = INT_MAX;
    verticalScrollBar()->setRange(0, (int)maxLine);
    verticalScrollBar()->setSingleStep(1);
    verticalScrollBar()->setPageStep(m_visibleLines);
}

void LargeFileViewer::scrollToLine(qint64 line)
{
    if (line < 0) line = 0;
    m_topLine = line;
    verticalScrollBar()->setValue((int)m_topLine);
    viewport()->update();
}

void LargeFileViewer::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    int viewHeight = viewport()->height();
    m_visibleLines = qMax(1, viewHeight / m_fontHeight);

    if (m_mode == TextMode) {
        ensureLineIndex(INDEX_CHUNK);
        int digits = qMax(1, (int)QString::number(m_totalLines).length());
        m_lineNumberWidth = qMax(4, digits) * m_fontWidth + 10;
    }

    updateScrollBar();
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void LargeFileViewer::paintEvent(QPaintEvent *)
{
    QPainter painter(viewport());
    painter.fillRect(viewport()->rect(), Qt::white);
    painter.setFont(m_font);

    int viewW = viewport()->width();

    if (m_mode == TextMode) {
        ensureLineIndex(m_topLine + m_visibleLines + 1);

        // Line number background
        painter.fillRect(0, 0, m_lineNumberWidth, viewport()->height(), QColor(0xF0, 0xF0, 0xF0));

        int y = 0;
        for (int i = 0; i < m_visibleLines; ++i) {
            qint64 lineNum = m_topLine + i;
            if (lineNum >= m_totalLines) break;

            painter.setPen(QColor(0x80, 0x80, 0x80));
            painter.drawText(QRect(0, y, m_lineNumberWidth - 5, m_fontHeight),
                             Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(lineNum + 1));

            if (lineNum == m_cursorLine)
                painter.fillRect(m_lineNumberWidth, y, viewW - m_lineNumberWidth, m_fontHeight, QColor(0xE8, 0xF0, 0xFE));

            painter.setPen(Qt::black);
            QString text = readLine(lineNum);
            text.replace(QLatin1Char('\t'), QStringLiteral("    "));
            painter.drawText(m_lineNumberWidth + 4, y, viewW - m_lineNumberWidth - 4, m_fontHeight,
                             Qt::AlignLeft | Qt::AlignVCenter, text);

            if (lineNum == m_cursorLine) {
                int cx = m_lineNumberWidth + 4 + m_cursorCol * m_fontWidth;
                painter.fillRect(cx, y, 2, m_fontHeight, Qt::black);
            }

            y += m_fontHeight;
        }

        painter.setPen(QColor(0xD0, 0xD0, 0xD0));
        painter.drawLine(m_lineNumberWidth, 0, m_lineNumberWidth, viewport()->height());

    } else {
        // === Hex mode ===
        int y = 0;
        for (int i = 0; i < m_visibleLines; ++i) {
            qint64 lineNum = m_topLine + i;
            if (lineNum >= m_totalLines) break;

            // Highlight current line
            if (lineNum == m_cursorLine)
                painter.fillRect(0, y, viewW, m_fontHeight, QColor(0xE8, 0xF0, 0xFE));

            QString line = hexLine(lineNum);
            if (line.isEmpty()) break;

            // Draw using monospace font
            painter.setPen(QColor(0x00, 0x80, 0x00));  // green for address
            painter.drawText(0, y, viewW, m_fontHeight, Qt::AlignLeft | Qt::AlignVCenter,
                             line.left(10));  // "00000000  "

            painter.setPen(Qt::black);  // black for hex bytes
            painter.drawText(m_hexStartX, y, viewW - m_hexStartX, m_fontHeight,
                             Qt::AlignLeft | Qt::AlignVCenter,
                             line.mid(10, 48));  // hex bytes section

            painter.setPen(QColor(0x00, 0x80, 0x80));  // teal for ASCII
            painter.drawText(m_asciiStartX, y, viewW - m_asciiStartX, m_fontHeight,
                             Qt::AlignLeft | Qt::AlignVCenter,
                             line.mid(58));  // ASCII section

            y += m_fontHeight;
        }
    }
}

// ---------------------------------------------------------------------------
// Mouse / Keyboard
// ---------------------------------------------------------------------------

void LargeFileViewer::mousePressEvent(QMouseEvent *event)
{
    int line = event->pos().y() / m_fontHeight;
    qint64 lineNum = m_topLine + line;

    if (lineNum >= m_totalLines) return;

    m_cursorLine = lineNum;

    if (m_mode == TextMode) {
        int x = event->pos().x() - m_lineNumberWidth - 4;
        m_cursorCol = qMax(0, x / m_fontWidth);
        QString text = readLine(m_cursorLine);
        m_cursorCol = qMin(m_cursorCol, text.length());
    } else {
        // Hex mode: column within the line
        int x = event->pos().x();
        m_cursorCol = qMax(0, x / m_fontWidth);
        m_cursorCol = qMin(m_cursorCol, 76);  // max chars in hex line
    }

    viewport()->update();
    emit cursorPositionChanged((int)(m_cursorLine + 1), m_cursorCol + 1);
}

void LargeFileViewer::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
        if (m_cursorLine > 0) {
            m_cursorLine--;
            if (m_cursorLine < m_topLine) scrollToLine(m_topLine - 1);
            if (m_mode == TextMode) {
                QString text = readLine(m_cursorLine);
                m_cursorCol = qMin(m_cursorCol, text.length());
            }
        }
        break;
    case Qt::Key_Down:
        if (m_cursorLine < m_totalLines - 1) {
            m_cursorLine++;
            if (m_cursorLine >= m_topLine + m_visibleLines) scrollToLine(m_topLine + 1);
            if (m_mode == TextMode) {
                QString text = readLine(m_cursorLine);
                m_cursorCol = qMin(m_cursorCol, text.length());
            }
        }
        break;
    case Qt::Key_Left:
        if (m_cursorCol > 0) { m_cursorCol--; }
        else if (m_cursorLine > 0) {
            m_cursorLine--;
            if (m_mode == TextMode) {
                QString text = readLine(m_cursorLine);
                m_cursorCol = text.length();
            } else {
                m_cursorCol = 76;
            }
            if (m_cursorLine < m_topLine) scrollToLine(m_topLine - 1);
        }
        break;
    case Qt::Key_Right:
        if (m_mode == TextMode) {
            QString text = readLine(m_cursorLine);
            if (m_cursorCol < text.length()) { m_cursorCol++; }
            else if (m_cursorLine < m_totalLines - 1) {
                m_cursorLine++; m_cursorCol = 0;
                if (m_cursorLine >= m_topLine + m_visibleLines) scrollToLine(m_topLine + 1);
            }
        } else {
            if (m_cursorCol < 76) { m_cursorCol++; }
            else if (m_cursorLine < m_totalLines - 1) {
                m_cursorLine++; m_cursorCol = 0;
                if (m_cursorLine >= m_topLine + m_visibleLines) scrollToLine(m_topLine + 1);
            }
        }
        break;
    case Qt::Key_PageUp: {
        int step = qMax(1, m_visibleLines - 1);
        m_cursorLine = qMax((qint64)0, m_cursorLine - step);
        scrollToLine(qMax((qint64)0, m_topLine - step));
        if (m_mode == TextMode) {
            QString text = readLine(m_cursorLine);
            m_cursorCol = qMin(m_cursorCol, text.length());
        }
        break;
    }
    case Qt::Key_PageDown: {
        int step = qMax(1, m_visibleLines - 1);
        m_cursorLine = qMin(m_cursorLine + step, m_totalLines - 1);
        scrollToLine(qMin(m_topLine + step, qMax((qint64)0, m_totalLines - m_visibleLines)));
        if (m_mode == TextMode) {
            QString text = readLine(m_cursorLine);
            m_cursorCol = qMin(m_cursorCol, text.length());
        }
        break;
    }
    case Qt::Key_Home:
        if (event->modifiers() & Qt::ControlModifier) {
            m_cursorLine = 0; scrollToLine(0);
        }
        m_cursorCol = 0;
        break;
    case Qt::Key_End:
        if (event->modifiers() & Qt::ControlModifier) {
            m_cursorLine = m_totalLines - 1;
            scrollToLine(qMax((qint64)0, m_totalLines - m_visibleLines));
        }
        if (m_mode == TextMode) {
            QString text = readLine(m_cursorLine);
            m_cursorCol = text.length();
        } else {
            m_cursorCol = 76;
        }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!m_findText.isEmpty()) findNext();
        break;
    default:
        QAbstractScrollArea::keyPressEvent(event);
        return;
    }

    viewport()->update();
    emit cursorPositionChanged((int)(m_cursorLine + 1), m_cursorCol + 1);
}

// ---------------------------------------------------------------------------
// Find
// ---------------------------------------------------------------------------

void LargeFileViewer::findText(const QString &text)
{
    m_findText = text;
    m_findStartLine = m_cursorLine;
    m_findCurrentLine = -1;
    if (text.isEmpty()) { emit findResult(QString()); return; }
    findNext();
}

// The scan runs in batches from a zero-interval timer: a few thousand lines
// per tick keeps the UI painting while searching files of any size.
void LargeFileViewer::findNext()
{
    if (m_findText.isEmpty()) return;

    m_searchForward = true;
    m_searchWrapped = false;
    m_searchScanLine = (m_findCurrentLine >= 0) ? m_findCurrentLine + 1 : m_cursorLine;
    if (m_searchScanLine < 0) m_searchScanLine = 0;
    if (!m_searchTimer) {
        m_searchTimer = new QTimer(this);
        m_searchTimer->setInterval(0);
        connect(m_searchTimer, &QTimer::timeout, this, &LargeFileViewer::searchStep);
    }
    m_searchTimer->start();
}

void LargeFileViewer::findPrevious()
{
    if (m_findText.isEmpty()) return;

    m_searchForward = false;
    m_searchWrapped = false;
    m_searchScanLine = m_cursorLine - 1;
    if (!m_searchTimer) {
        m_searchTimer = new QTimer(this);
        m_searchTimer->setInterval(0);
        connect(m_searchTimer, &QTimer::timeout, this, &LargeFileViewer::searchStep);
    }
    m_searchTimer->start();
}

void LargeFileViewer::searchStep()
{
    constexpr qint64 BATCH = 2000;
    const qint64 limit = m_searchForward ? m_totalLines : -1;

    for (qint64 i = 0; i < BATCH; ++i) {
        if (m_searchScanLine == limit) {
            // Reached the end (or top) of the file in this direction
            m_searchTimer->stop();
            if (!m_searchForward) {
                emit findResult(tr("Not found: \"%1\"").arg(m_findText));
                return;
            }
            if (m_findStartLine > 0 && !m_searchWrapped) {
                // Wrap once to the top of the file
                m_searchWrapped = true;
                m_searchScanLine = 0;
                emit findResult(tr("Search wrapped to top"));
                return;  // continue on the next tick
            }
            emit findResult(tr("Not found: \"%1\"").arg(m_findText));
            return;
        }

        qint64 line = m_searchScanLine;
        if (m_mode == TextMode) ensureLineIndex(line + 1);
        QString text = (m_mode == TextMode) ? readLine(line) : hexLine(line);
        if (text.contains(m_findText, Qt::CaseInsensitive)) {
            m_searchTimer->stop();
            m_findCurrentLine = line;
            m_cursorLine = line;
            m_cursorCol = text.indexOf(m_findText, 0, Qt::CaseInsensitive);
            if (m_cursorLine < m_topLine || m_cursorLine >= m_topLine + m_visibleLines)
                scrollToLine(qMax((qint64)0, m_cursorLine - m_visibleLines / 3));
            viewport()->update();
            emit findResult(tr("Found at line %1").arg(line + 1));
            emit cursorPositionChanged((int)(m_cursorLine + 1), m_cursorCol + 1);
            return;
        }
        m_searchScanLine += m_searchForward ? 1 : -1;
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void LargeFileViewer::goToLine(int line)
{
    if (line < 1) line = 1;
    if (line > (int)m_totalLines) line = (int)m_totalLines;
    m_cursorLine = line - 1;
    m_cursorCol = 0;
    scrollToLine(qMax((qint64)0, m_cursorLine - m_visibleLines / 3));
    viewport()->update();
    emit cursorPositionChanged((int)(m_cursorLine + 1), 1);
}

int LargeFileViewer::currentLine() const { return (int)(m_cursorLine + 1); }
qint64 LargeFileViewer::fileSize() const { return m_fileSize; }
qint64 LargeFileViewer::lineCount() const { return m_totalLines; }
QString LargeFileViewer::filePath() const { return m_filePath; }
LargeFileViewer::Mode LargeFileViewer::mode() const { return m_mode; }
