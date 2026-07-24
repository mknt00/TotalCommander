#ifndef NETWORKADMINDIALOG_H
#define NETWORKADMINDIALOG_H

#include <QDialog>
#include <QTabWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QFont>
#include <QGroupBox>

class NetworkAdminDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NetworkAdminDialog(QWidget *parent = nullptr);

private:
    void setupTabs();
    QWidget* createDiagnosticsTab();

    void runCommand(QPlainTextEdit *output, const QString &command, bool useSudo = false);
    void runPing(QPlainTextEdit *output, const QString &host);
    void runTraceroute(QPlainTextEdit *output, const QString &host);
    void runDnsLookup(QPlainTextEdit *output, const QString &host);
    void runPortScan(QPlainTextEdit *output, const QString &host);
    bool promptSudoPassword();

    QTabWidget *m_tabWidget;
    QString m_sudoPassword;
    bool m_hasSudo;
};

#endif // NETWORKADMINDIALOG_H
