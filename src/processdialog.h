#ifndef PROCESSDIALOG_H
#define PROCESSDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QTimer>
#include <QMenu>
#include <QThread>
#include <QPointer>
#include <atomic>

class ProcessWorker;

class ProcessDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProcessDialog(QWidget *parent = nullptr);
    ~ProcessDialog() override;

private slots:
    void refresh();
    void killSelected();
    void searchFilter();
    void showContextMenu(const QPoint &pos);
    void showProcessDetails();

private:
    void setupUI();
    void startWorker();
    void applyResults(const QList<QStringList> &rows);
    int getCurrentPid();
    bool killProcess(int pid, bool useSudo);
    QString runCommand(const QString &cmd, const QStringList &args = {});
    QString runCommandWithSudo(const QString &cmd, const QStringList &args = {});
    void saveSelection();
    void restoreSelection();

    QTableWidget *m_table;
    QLineEdit *m_searchBox;
    QPushButton *m_refreshBtn;
    QPushButton *m_killBtn;
    QLabel *m_statusLabel;
    QTimer *m_timer;
    QMenu *m_contextMenu;
    QString m_sudoPassword;
    int m_lastSelectedPid;

    // Data collection runs on a worker so the 3-second auto refresh never
    // blocks the GUI thread.
    QThread *m_workerThread = nullptr;
    QPointer<ProcessWorker> m_worker;
    std::atomic_bool m_refreshPending{false};
};

#endif // PROCESSDIALOG_H
