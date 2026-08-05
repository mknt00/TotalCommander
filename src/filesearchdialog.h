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
#include <QMutex>

class SearchWorker;

class FileSearchDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FileSearchDialog(const QString &startDir, QWidget *parent = nullptr);
    ~FileSearchDialog();

private slots:
    void startSearch();
    void stopSearch();
    void onResultFound(const QString &path, qint64 size, const QDateTime &modified);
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

    SearchWorker *m_worker;
    QThread *m_workerThread;
    bool m_searching;
};

class SearchWorker : public QObject
{
    Q_OBJECT

public:
    void setPattern(const QString &namePattern, const QString &contentPattern,
                    bool regex, bool caseSensitive, const QString &startDir,
                    bool subdirs, int sizeFilterMode, qint64 sizeFilterValue);
    bool m_stop;

public slots:
    void doSearch();

signals:
    void resultFound(const QString &path, qint64 size, const QDateTime &modified);
    void searchFinished();

private:
    void searchDir(const QString &dir);
    bool matches(const QFileInfo &fi);

    QString m_namePattern;
    QString m_contentPattern;
    bool m_regex;
    bool m_caseSensitive;
    QString m_startDir;
    bool m_subdirs;
    int m_sizeFilterMode;
    qint64 m_sizeFilterValue;
    QMutex m_mutex;
};

#endif // FILESEARCHDIALOG_H
