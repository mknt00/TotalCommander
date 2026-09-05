#ifndef FILESEARCHDIALOG_H
#define FILESEARCHDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QDir>
#include <QThread>
#include <QRegularExpression>
#include <QSet>
#include <QPointer>
#include <atomic>

class SearchWorker;

class FileSearchDialog : public QDialog
{
    Q_OBJECT

public:
    static constexpr int MAX_RESULTS = 10000;  // hard cap to protect the GUI

    explicit FileSearchDialog(const QString &startDir, QWidget *parent = nullptr);
    ~FileSearchDialog();

private slots:
    void startSearch();
    void stopSearch();
    void onResultFound(const QString &fileName, const QString &path,
                       qint64 size, const QDateTime &modified);
    void onSearchFinished();
    void openSelected();
    void openContainingFolder();

private:
    void setupUI();

    QLineEdit *m_namePattern;
    QLineEdit *m_contentPattern;
    QLineEdit *m_startDir;
    QCheckBox *m_regexCheck;
    QCheckBox *m_caseCheck;
    QCheckBox *m_subdirCheck;
    QComboBox *m_sizeCombo;
    QLineEdit *m_sizeValue;
    QComboBox *m_sizeUnit;
    QPushButton *m_searchBtn;
    QPushButton *m_stopBtn;
    QTableWidget *m_resultsTable;
    QLabel *m_statusLabel;

    QPointer<SearchWorker> m_worker;
    QPointer<QThread> m_workerThread;
    bool m_searching;
};

class SearchWorker : public QObject
{
    Q_OBJECT

public:
    void setPattern(const QString &namePattern, const QString &contentPattern,
                    bool regex, bool caseSensitive, const QString &startDir,
                    bool subdirs, int sizeFilterMode, qint64 sizeFilterValue);
    std::atomic_bool m_stop{false};

public slots:
    void doSearch();

signals:
    void resultFound(const QString &fileName, const QString &path,
                     qint64 size, const QDateTime &modified);
    void searchFinished();

private:
    void searchDir(const QString &dir);
    bool matches(const QFileInfo &fi);

    // Patterns are compiled once per search, not once per file.
    QRegularExpression m_nameRe;
    bool m_hasName = false;
    QByteArray m_contentTerm;   // UTF-8 bytes, already lowercased if needed
    bool m_hasContent = false;

    QString m_startDir;
    bool m_subdirs;
    int m_sizeFilterMode;
    qint64 m_sizeFilterValue;
    QSet<QString> m_visited;   // canonical paths, guards against symlink loops
};

#endif // FILESEARCHDIALOG_H
