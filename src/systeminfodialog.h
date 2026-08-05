#ifndef SYSTEMINFODIALOG_H
#define SYSTEMINFODIALOG_H

#include <QDialog>
#include <QTabWidget>
#include <QPlainTextEdit>
#include <QLabel>
#include <QProcess>

class SystemInfoDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SystemInfoDialog(QWidget *parent = nullptr);

private:
    void setupTabs();
    QPlainTextEdit* infoTab(const QString &title, const QString &command);

    QTabWidget *m_tabWidget;
};

#endif // SYSTEMINFODIALOG_H
