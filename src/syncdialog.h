#ifndef SYNCDIALOG_H
#define SYNCDIALOG_H

#include <QDialog>
#include <QTreeWidget>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QPointer>

class SyncCopyWorker;

class SyncDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SyncDialog(const QString &leftDir, const QString &rightDir, QWidget *parent = nullptr);
    ~SyncDialog();

private slots:
    void compare();
    void syncLeft();
    void syncRight();
    void syncBoth();

private:
    void setupUI();
    void addDiffItem(const QString &name, const QString &leftInfo, const QString &rightInfo,
                     const QString &action, int state);

    QList<QPair<QString,QString>> collectPairs(const QString &leftDir, const QString &rightDir,
                                               const QString &marker);
    void runSyncWorker(const QList<QPair<QString,QString>> &pairs, const QString &title);
    static bool filesDiffer(const QString &a, const QString &b);

    QLineEdit *m_leftDir;
    QLineEdit *m_rightDir;
    QTreeWidget *m_diffTree;
    QCheckBox *m_checkNewer;
    QCheckBox *m_checkContent;
    QLabel *m_statusLabel;
    class QThread *m_syncThread = nullptr;
    QPointer<SyncCopyWorker> m_worker;
};

#endif // SYNCDIALOG_H
