#include "systeminfodialog.h"
#include "fontmanager.h"
#include <QVBoxLayout>

SystemInfoDialog::SystemInfoDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("System Information"));
    setMinimumSize(600, 400);
    resize(700, 500);
    setupTabs();
}

void SystemInfoDialog::setupTabs()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    m_tabWidget = new QTabWidget(this);
    mainLayout->addWidget(m_tabWidget);

    m_tabWidget->addTab(infoTab(tr("OS"), "uname -a && cat /etc/os-release 2>/dev/null"), tr("OS"));
    m_tabWidget->addTab(infoTab(tr("CPU"), "lscpu 2>/dev/null || cat /proc/cpuinfo"), tr("CPU"));
    m_tabWidget->addTab(infoTab(tr("Memory"), "free -h"), tr("Memory"));
    m_tabWidget->addTab(infoTab(tr("Disk"), "df -h"), tr("Disk"));
    m_tabWidget->addTab(infoTab(tr("GPU"), "lspci | grep -i vga 2>/dev/null"), tr("GPU"));
    m_tabWidget->addTab(infoTab(tr("Network"), "ip -br addr 2>/dev/null"), tr("Network"));
    m_tabWidget->addTab(infoTab(tr("Uptime"), "uptime"), tr("Uptime"));
    m_tabWidget->addTab(infoTab(tr("Load"), "cat /proc/loadavg && echo '' && top -bn1 | head -5"), tr("Load"));
}

QPlainTextEdit* SystemInfoDialog::infoTab(const QString &title, const QString &command)
{
    Q_UNUSED(title);
    QWidget *tab = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(tab);
    QPlainTextEdit *edit = new QPlainTextEdit;
    edit->setReadOnly(true);
    edit->setFont(FontManager::monospaceFont());
    layout->addWidget(edit);

    QProcess proc;
    proc.start("bash", QStringList() << "-c" << command);
    proc.waitForFinished(5000);
    edit->setPlainText(proc.readAllStandardOutput());
    return edit;
}
