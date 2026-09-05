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

class QLineEdit;
class LargeFileViewer;

class TextEditorWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit TextEditorWindow(const QString &filePath, QWidget *parent = nullptr);
    ~TextEditorWindow();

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

    static constexpr qint64 LARGE_FILE_THRESHOLD = 20 * 1024 * 1024;  // 20 MB

    QString m_filePath;
    qint64 m_fileSize;
    bool m_binary;
    bool m_largeFile;
    bool m_modified;
    bool m_isMarkdown;
    bool m_showRendered;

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

    QLineEdit *m_findBar;
    int m_fontSize;
};

#endif // TEXTEDITORWINDOW_H
