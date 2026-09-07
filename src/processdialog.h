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
#include <QTreeWidget>
#include <QStackedWidget>
#include <atomic>

class ProcessWorker;

/**
 * @brief Process manager: flat table or parent-child tree, live CPU% per
 *        refresh interval, listening ports + established connection counts,
 *        multi-process termination (SIGTERM → optional SIGKILL/sudo).
 *
 * Data collection runs on a persistent worker thread; the GUI only applies
 * the resulting rows (diff update, no flicker).
 */
class ProcessDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProcessDialog(QWidget *parent = nullptr);
    ~ProcessDialog() override;

    int rowCount() const;   // flat-table row count (tests / status)

protected:
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void refresh();
    void killSelected();
    void searchFilter();
    void showContextMenu(const QPoint &pos);
    void showProcessDetails();

private:
    void setupUI();
    void createWorker();
    void startWorkerTick();
    void applyResults(const QList<QStringList> &rows);
    void applyTableRows(const QList<QStringList> &rows);
    void populateTree(const QList<QStringList> &rows);
    int currentPid() const;
    QList<int> selectedPids() const;
    QString processName(int pid) const;
    static bool alive(int pid);
    void sendSignal(int pid, const QString &signalName, bool useSudo);
    QString runCommand(const QString &cmd, const QStringList &args = {});
    QString runCommandWithSudo(const QString &cmd, const QStringList &args = {});
    void saveSelection();
    void restoreSelection();
    void applyTreeFilter();

    QStackedWidget *m_stack = nullptr;
    QTableWidget *m_table = nullptr;
    QTreeWidget *m_tree = nullptr;
    QPushButton *m_treeBtn = nullptr;
    QLineEdit *m_searchBox = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_killBtn = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_timer = nullptr;
    QMenu *m_contextMenu = nullptr;
    QString m_sudoPassword;
    int m_lastSelectedPid = -1;

    QList<QStringList> m_lastRows;      // pid, ppid, user, cpu, mem, comm, ports, cmdline
    QString m_toolNotes;                // e.g. ss unavailable
    bool m_treeMode = false;

    QThread *m_workerThread = nullptr;
    QPointer<ProcessWorker> m_worker;
    std::atomic_bool m_refreshPending{false};
};

#endif // PROCESSDIALOG_H
