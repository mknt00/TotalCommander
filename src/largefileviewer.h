#ifndef LARGEFILEVIEWER_H
#define LARGEFILEVIEWER_H

#include <QAbstractScrollArea>
#include <QString>
#include <QByteArray>
#include <QFile>
#include <QVector>
#include <QTimer>

class LargeFileViewer : public QAbstractScrollArea
{
    Q_OBJECT

public:
    enum Mode { TextMode, HexMode };

    explicit LargeFileViewer(const QString &filePath, Mode mode = TextMode, QWidget *parent = nullptr);
    ~LargeFileViewer();

    void goToLine(int line);
    int currentLine() const;
    qint64 fileSize() const;
    qint64 lineCount() const;
    QString filePath() const;
    Mode mode() const;

    // Find support
    void findText(const QString &text);
    void findNext();
    void findPrevious();

signals:
    void cursorPositionChanged(int line, int col);
    void findResult(const QString &status);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void ensureLineIndex(qint64 upToLine);
    void scrollToLine(qint64 line);
    void updateScrollBar();
    QString readLine(qint64 lineNumber);
    QString hexLine(qint64 lineNumber);
    void searchStep();   // incremental find: scans a batch of lines per tick

    QString m_filePath;
    QFile m_file;
    Mode m_mode;
    qint64 m_fileSize;
    qint64 m_totalLines;
    qint64 m_topLine;
    qint64 m_cursorLine;
    int m_cursorCol;
    int m_visibleLines;
    int m_fontHeight;
    int m_fontWidth;
    QFont m_font;

    // Line index: line number -> byte offset (for text mode, built lazily)
    // For hex mode, offset = line * 16, no index needed
    QVector<qint64> m_lineIndex;
    static constexpr qint64 INDEX_CHUNK = 10000;

    // Find state
    QString m_findText;
    qint64 m_findStartLine;
    qint64 m_findCurrentLine;
    // Incremental search: the scan runs in batches on a timer so a huge file
    // cannot freeze the GUI thread.
    QTimer *m_searchTimer = nullptr;
    qint64 m_searchScanLine = 0;
    bool m_searchForward = true;
    bool m_searchWrapped = false;

    // Layout metrics
    int m_lineNumberWidth;
    int m_hexStartX;       // hex mode: x position of hex bytes
    int m_asciiStartX;     // hex mode: x position of ASCII section
};

#endif // LARGEFILEVIEWER_H
