#ifndef TEXTEDITORWINDOW_H
#define TEXTEDITORWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QStackedWidget>
#include <QLabel>
#include <QAction>
#include <QString>
#include <QByteArray>
#include <QFile>
#include <QMap>

class QLineEdit;
class QMenu;
class LargeFileViewer;

class TextEditorWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit TextEditorWindow(const QString &filePath, QWidget *parent = nullptr);
    ~TextEditorWindow();

    // Guess the text encoding of raw file data (BOM, then strict UTF-8,
    // GB18030, Big5, Latin-1). If bom != nullptr it receives the BOM bytes.
    static QString detectEncoding(const QByteArray &data, QByteArray *bom = nullptr);
    // Decode data with a codec name; ok (if given) reports decode errors.
    static QString decodeWithEncoding(const QByteArray &data, const QString &encoding, bool *ok = nullptr);
    // BOM bytes written for encodings that carry one; empty otherwise.
    static QByteArray bomForEncoding(const QString &encoding);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void saveFile();
    void saveFileAs();
    void findText();
    void goToLine();
    void onEditorCursorChanged(int line, int col);
    void onFindResult(const QString &status);
    void toggleView();

private:
    void setupUI();
    void setupMenuBar();
    void setupStatusBar();
    void setupShortcuts();

    void loadFile();
    bool isBinary(const QByteArray &data);
    QString hexDump(const QByteArray &data);
    bool isMarkdownFile() const;

    // Encoding handling
    QString encodingDisplayName(const QString &encoding) const;
    void applyTextData(const QByteArray &data);
    void reloadFromDisk();
    void setEncoding(const QString &encoding);
    void updateEncodingMenu();
    void updateEncodingStatus();

    static constexpr qint64 LARGE_FILE_THRESHOLD = 20 * 1024 * 1024;  // 20 MB

    QString m_filePath;
    qint64 m_fileSize;
    bool m_binary;
    bool m_largeFile;
    bool m_modified;
    bool m_isMarkdown;
    bool m_showRendered;

    // Current text encoding: canonical codec name (e.g. "UTF-8", "GB18030",
    // "UTF-8-BOM", "UTF-16LE"). m_autoDetect == true means it was guessed
    // from the file content; m_bom is re-emitted on save.
    QString m_encoding;
    bool m_autoDetect = true;
    QByteArray m_bom;

    QStackedWidget *m_stack;
    QPlainTextEdit *m_textEdit;
    QTextEdit *m_renderedView;
    LargeFileViewer *m_largeViewer;
    QLabel *m_statusLabel;

    QAction *m_saveAction;
    QAction *m_saveAsAction;
    QAction *m_findAction;
    QAction *m_gotoAction;
    QAction *m_toggleViewAction;
    QAction *m_findNextAction = nullptr;
    QAction *m_findPrevAction = nullptr;
    QAction *m_findEscAction = nullptr;

    QMenu *m_encodingMenu = nullptr;
    QAction *m_autoDetectAction = nullptr;
    QMap<QString, QAction *> m_encodingActions;
    QLabel *m_encodingLabel = nullptr;

    QLineEdit *m_findBar;
    int m_fontSize;
};

#endif // TEXTEDITORWINDOW_H
