#include "networkadmindialog.h"
#include "fontmanager.h"
#include <QMessageBox>
#include <QSplitter>
#include <QInputDialog>
#include <QProcess>
#include "inputdialog.h"

NetworkAdminDialog::NetworkAdminDialog(QWidget *parent)
    : QDialog(parent), m_hasSudo(false)
{
    setWindowTitle(tr("Network Tools"));
    setMinimumSize(900, 600);
    resize(1000, 700);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    m_tabWidget = new QTabWidget(this);
    mainLayout->addWidget(m_tabWidget);

    // Prompt for sudo password on open
    promptSudoPassword();

    setupTabs();
}

bool NetworkAdminDialog::promptSudoPassword()
{
    bool ok;
    QString password = InputDialog::getText(tr("Administrator Password"),
        tr("Enter your sudo password to enable full network diagnostics.\n"
           "(Leave empty to run without sudo — some features will be limited)"),
        QString(), &ok, this, QLineEdit::Password);

    if (!ok) return false;

    m_sudoPassword = password;
    if (m_sudoPassword.isEmpty()) {
        m_hasSudo = false;
        return false;
    }

    // Verify the password works by writing to sudo stdin via QProcess
    QProcess proc;
    proc.start("sudo", QStringList() << "-S" << "-v");
    if (proc.waitForStarted(3000)) {
        proc.write((m_sudoPassword + "\n").toUtf8());
        proc.closeWriteChannel();
        proc.waitForFinished(5000);
    }
    QString output = proc.readAllStandardOutput() + proc.readAllStandardError();
    m_hasSudo = !output.contains("incorrect password") && !output.contains("Sorry");
    if (!m_hasSudo) {
        QMessageBox::warning(this, tr("Password Error"),
            tr("Incorrect password. Running without sudo — some features will be limited."));
    }
    return m_hasSudo;
}

static void runSudoCommand(QPlainTextEdit *output, const QString &command, const QString &sudoPassword)
{
    output->setPlainText(QObject::tr("Running: %1\n").arg(command));
    QProcess proc;
    proc.start("sudo", QStringList() << "-S" << "bash" << "-c" << command);
    if (proc.waitForStarted(3000)) {
        proc.write((sudoPassword + "\n").toUtf8());
        proc.closeWriteChannel();
        proc.waitForFinished(15000);
    }
    QString result = proc.readAllStandardOutput();
    QString errors = proc.readAllStandardError();
    if (!result.isEmpty()) output->setPlainText(result);
    else if (!errors.isEmpty()) output->setPlainText(QObject::tr("Error:\n") + errors);
    else output->setPlainText(QObject::tr("(no output)"));
}

void NetworkAdminDialog::runCommand(QPlainTextEdit *output, const QString &command, bool useSudo)
{
    if (useSudo && m_hasSudo) {
        runSudoCommand(output, command, m_sudoPassword);
    } else if (useSudo && !m_hasSudo) {
        output->setPlainText(tr("Running: %1\n").arg(command));
        QProcess proc;
        proc.start("bash", QStringList() << "-c" << command);
        proc.waitForFinished(15000);
        QString result = proc.readAllStandardOutput();
        QString errors = proc.readAllStandardError();
        if (!result.isEmpty()) output->setPlainText(result);
        else if (!errors.isEmpty()) output->setPlainText(tr("Error:\n") + errors);
        else output->setPlainText(tr("(no output)"));
    } else {
        output->setPlainText(tr("Running: %1\n").arg(command));
        QProcess proc;
        proc.start("bash", QStringList() << "-c" << command);
        proc.waitForFinished(15000);
        QString result = proc.readAllStandardOutput();
        QString errors = proc.readAllStandardError();
        if (!result.isEmpty()) output->setPlainText(result);
        else if (!errors.isEmpty()) output->setPlainText(tr("Error:\n") + errors);
        else output->setPlainText(tr("(no output)"));
    }
}

void NetworkAdminDialog::setupTabs()
{
    // Tab 1: Network Interfaces
    QWidget *ifaceTab = new QWidget;
    QVBoxLayout *ifaceLayout = new QVBoxLayout(ifaceTab);
    QPlainTextEdit *ifaceOutput = new QPlainTextEdit;
    ifaceOutput->setReadOnly(true);
    ifaceOutput->setFont(FontManager::monospaceFont());
    ifaceLayout->addWidget(ifaceOutput);
    QPushButton *ifaceRefresh = new QPushButton(tr("Refresh"));
    QHBoxLayout *ifaceBtnLayout = new QHBoxLayout;
    ifaceBtnLayout->addWidget(ifaceRefresh);
    ifaceBtnLayout->addStretch();
    ifaceLayout->addLayout(ifaceBtnLayout);
    connect(ifaceRefresh, &QPushButton::clicked, [=]() {
        runCommand(ifaceOutput, "ip -br addr show");
        // Also show detailed info with sudo
        if (m_hasSudo) {
            QProcess proc;
            proc.start("sudo", QStringList() << "-S" << "ip" << "addr" << "show");
            if (proc.waitForStarted(3000)) {
                proc.write((m_sudoPassword + "\n").toUtf8());
                proc.closeWriteChannel();
                proc.waitForFinished(5000);
            }
            ifaceOutput->appendPlainText("\n--- Detailed ---\n" + proc.readAllStandardOutput());
        }
    });
    m_tabWidget->addTab(ifaceTab, tr("Interfaces"));

    // Tab 2: Listening Ports (needs sudo for PID info)
    QWidget *listenTab = new QWidget;
    QVBoxLayout *listenLayout = new QVBoxLayout(listenTab);
    QPlainTextEdit *listenOutput = new QPlainTextEdit;
    listenOutput->setReadOnly(true);
    listenOutput->setFont(FontManager::monospaceFont());
    listenLayout->addWidget(listenOutput);
    QPushButton *listenRefresh = new QPushButton(tr("Refresh"));
    QHBoxLayout *listenBtnLayout = new QHBoxLayout;
    listenBtnLayout->addWidget(listenRefresh);
    listenBtnLayout->addStretch();
    listenLayout->addLayout(listenBtnLayout);
    connect(listenRefresh, &QPushButton::clicked, [=]() {
        runCommand(listenOutput, "ss -tulnp", true);
    });
    m_tabWidget->addTab(listenTab, tr("Listening Ports"));

    // Tab 3: Established Connections
    QWidget *connTab = new QWidget;
    QVBoxLayout *connLayout = new QVBoxLayout(connTab);
    QPlainTextEdit *connOutput = new QPlainTextEdit;
    connOutput->setReadOnly(true);
    connOutput->setFont(FontManager::monospaceFont());
    connLayout->addWidget(connOutput);
    QPushButton *connRefresh = new QPushButton(tr("Refresh"));
    QHBoxLayout *connBtnLayout = new QHBoxLayout;
    connBtnLayout->addWidget(connRefresh);
    connBtnLayout->addStretch();
    connLayout->addLayout(connBtnLayout);
    connect(connRefresh, &QPushButton::clicked, [=]() {
        runCommand(connOutput, "ss -tunp", true);
    });
    m_tabWidget->addTab(connTab, tr("Connections"));

    // Tab 4: Firewall
    QWidget *fwTab = new QWidget;
    QVBoxLayout *fwLayout = new QVBoxLayout(fwTab);
    QPlainTextEdit *fwOutput = new QPlainTextEdit;
    fwOutput->setReadOnly(true);
    fwOutput->setFont(FontManager::monospaceFont());
    fwLayout->addWidget(fwOutput);
    QHBoxLayout *fwBtnLayout = new QHBoxLayout;
    QPushButton *ufwBtn = new QPushButton(tr("UFW Status"));
    QPushButton *iptBtn = new QPushButton(tr("iptables Rules"));
    QPushButton *nftBtn = new QPushButton(tr("nftables Rules"));
    QPushButton *fwlogBtn = new QPushButton(tr("Recent Firewall Log"));
    fwBtnLayout->addWidget(ufwBtn);
    fwBtnLayout->addWidget(iptBtn);
    fwBtnLayout->addWidget(nftBtn);
    fwBtnLayout->addWidget(fwlogBtn);
    fwBtnLayout->addStretch();
    fwLayout->addLayout(fwBtnLayout);
    connect(ufwBtn, &QPushButton::clicked, [=]() { runCommand(fwOutput, "ufw status verbose", true); });
    connect(iptBtn, &QPushButton::clicked, [=]() { runCommand(fwOutput, "iptables -L -n -v --line-numbers", true); });
    connect(nftBtn, &QPushButton::clicked, [=]() { runCommand(fwOutput, "nft list ruleset", true); });
    connect(fwlogBtn, &QPushButton::clicked, [=]() {
        runCommand(fwOutput, "journalctl -k --no-pager -n 50 2>/dev/null || tail -50 /var/log/kern.log 2>/dev/null || dmesg | tail -50", true);
    });
    m_tabWidget->addTab(fwTab, tr("Firewall"));

    // Tab 5: Routing
    QWidget *routeTab = new QWidget;
    QVBoxLayout *routeLayout = new QVBoxLayout(routeTab);
    QPlainTextEdit *routeOutput = new QPlainTextEdit;
    routeOutput->setReadOnly(true);
    routeOutput->setFont(FontManager::monospaceFont());
    routeLayout->addWidget(routeOutput);
    QPushButton *routeRefresh = new QPushButton(tr("Refresh"));
    QHBoxLayout *routeBtnLayout = new QHBoxLayout;
    routeBtnLayout->addWidget(routeRefresh);
    routeBtnLayout->addStretch();
    routeLayout->addLayout(routeBtnLayout);
    connect(routeRefresh, &QPushButton::clicked, [=]() {
        runCommand(routeOutput, "ip route show");
        if (m_hasSudo) {
            QProcess proc;
            proc.start("sudo", QStringList() << "-S" << "ip" << "-6" << "route" << "show");
            if (proc.waitForStarted(3000)) {
                proc.write((m_sudoPassword + "\n").toUtf8());
                proc.closeWriteChannel();
                proc.waitForFinished(5000);
            }
            QString v6 = proc.readAllStandardOutput().trimmed();
            if (!v6.isEmpty()) routeOutput->appendPlainText("\n--- IPv6 ---\n" + v6);
        }
    });
    m_tabWidget->addTab(routeTab, tr("Routing"));

    // Tab 6: DNS
    QWidget *dnsTab = new QWidget;
    QVBoxLayout *dnsLayout = new QVBoxLayout(dnsTab);
    QPlainTextEdit *dnsOutput = new QPlainTextEdit;
    dnsOutput->setReadOnly(true);
    dnsOutput->setFont(FontManager::monospaceFont());
    dnsLayout->addWidget(dnsOutput);
    QHBoxLayout *dnsBtnLayout = new QHBoxLayout;
    QPushButton *resolvBtn = new QPushButton(tr("Resolver Config"));
    QLabel *dnsLabel = new QLabel(tr("Host:"));
    QLineEdit *dnsInput = new QLineEdit;
    dnsInput->setPlaceholderText("example.com");
    QPushButton *dnsLookupBtn = new QPushButton(tr("DNS Lookup"));
    dnsBtnLayout->addWidget(resolvBtn);
    dnsBtnLayout->addStretch();
    dnsBtnLayout->addWidget(dnsLabel);
    dnsBtnLayout->addWidget(dnsInput);
    dnsBtnLayout->addWidget(dnsLookupBtn);
    dnsLayout->addLayout(dnsBtnLayout);
    connect(resolvBtn, &QPushButton::clicked, [=]() { runCommand(dnsOutput, "cat /etc/resolv.conf"); });
    connect(dnsLookupBtn, &QPushButton::clicked, [=]() {
        if (!dnsInput->text().trimmed().isEmpty())
            runDnsLookup(dnsOutput, dnsInput->text().trimmed());
    });
    connect(dnsInput, &QLineEdit::returnPressed, this, [=]() { dnsLookupBtn->click(); });
    m_tabWidget->addTab(dnsTab, tr("DNS"));

    // Tab 7: Diagnostics
    m_tabWidget->addTab(createDiagnosticsTab(), tr("Diagnostics"));

    // Auto-refresh the first tab
    m_tabWidget->setCurrentIndex(0);
}

QWidget* NetworkAdminDialog::createDiagnosticsTab()
{
    QWidget *tab = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(tab);

    // Host input
    QHBoxLayout *hostLayout = new QHBoxLayout;
    QLabel *hostLabel = new QLabel(tr("Host:"));
    QLineEdit *hostInput = new QLineEdit;
    hostInput->setPlaceholderText("example.com or 192.168.1.1");
    hostLayout->addWidget(hostLabel);
    hostLayout->addWidget(hostInput);
    layout->addLayout(hostLayout);

    // Buttons
    QHBoxLayout *btnLayout = new QHBoxLayout;
    QPushButton *pingBtn = new QPushButton(tr("Ping"));
    QPushButton *traceBtn = new QPushButton(tr("Traceroute"));
    QPushButton *dnsBtn = new QPushButton(tr("DNS Lookup"));
    QPushButton *portBtn = new QPushButton(tr("Port Scan"));
    QPushButton *whoisBtn = new QPushButton(tr("WHOIS"));
    btnLayout->addWidget(pingBtn);
    btnLayout->addWidget(traceBtn);
    btnLayout->addWidget(dnsBtn);
    btnLayout->addWidget(portBtn);
    btnLayout->addWidget(whoisBtn);
    btnLayout->addStretch();
    layout->addLayout(btnLayout);

    // Output
    QPlainTextEdit *output = new QPlainTextEdit;
    output->setReadOnly(true);
    output->setFont(FontManager::monospaceFont());
    layout->addWidget(output);

    connect(pingBtn, &QPushButton::clicked, [=]() {
        if (!hostInput->text().trimmed().isEmpty())
            runPing(output, hostInput->text().trimmed());
    });
    connect(traceBtn, &QPushButton::clicked, [=]() {
        if (!hostInput->text().trimmed().isEmpty())
            runTraceroute(output, hostInput->text().trimmed());
    });
    connect(dnsBtn, &QPushButton::clicked, [=]() {
        if (!hostInput->text().trimmed().isEmpty())
            runDnsLookup(output, hostInput->text().trimmed());
    });
    connect(portBtn, &QPushButton::clicked, [=]() {
        if (!hostInput->text().trimmed().isEmpty())
            runPortScan(output, hostInput->text().trimmed());
    });
    connect(whoisBtn, &QPushButton::clicked, [=]() {
        if (!hostInput->text().trimmed().isEmpty()) {
            QString host = hostInput->text().trimmed();
            runCommand(output, QString("whois %1 2>/dev/null || echo 'whois not installed'").arg(host));
        }
    });
    connect(hostInput, &QLineEdit::returnPressed, this, [=]() { pingBtn->click(); });

    return tab;
}

void NetworkAdminDialog::runPing(QPlainTextEdit *output, const QString &host)
{
    output->setPlainText(tr("Pinging %1...\n").arg(host));
    QProcess proc;
    proc.start("ping", QStringList() << "-c" << "4" << "-W" << "3" << host);
    proc.waitForFinished(20000);
    output->setPlainText(proc.readAllStandardOutput());
}

void NetworkAdminDialog::runTraceroute(QPlainTextEdit *output, const QString &host)
{
    output->setPlainText(tr("Tracing route to %1 (may take a while)...\n").arg(host));
    QProcess proc;
    proc.start("mtr", QStringList() << "-r" << "-c" << "1" << "--no-dns" << host);
    proc.waitForFinished(30000);
    QString result = proc.readAllStandardOutput();
    if (result.isEmpty()) {
        proc.start("traceroute", QStringList() << "-n" << "-m" << "20" << host);
        proc.waitForFinished(30000);
        result = proc.readAllStandardOutput();
    }
    output->setPlainText(result.isEmpty() ? tr("(no output — check if mtr or traceroute is installed)") : result);
}

void NetworkAdminDialog::runDnsLookup(QPlainTextEdit *output, const QString &host)
{
    output->setPlainText(tr("Looking up %1...\n").arg(host));
    QProcess proc;
    proc.start("dig", QStringList() << host);
    proc.waitForFinished(10000);
    QString result = proc.readAllStandardOutput();
    output->setPlainText(result.isEmpty() ? tr("(no result)") : result);
}

void NetworkAdminDialog::runPortScan(QPlainTextEdit *output, const QString &host)
{
    output->setPlainText(tr("Scanning common ports on %1...\n").arg(host));
    // Use bash /dev/tcp for port scanning
    QString cmd = QString(
        "for port in 21 22 23 25 53 80 110 143 443 445 993 995 3306 3389 5432 5900 8080 8443; do\n"
        "  (echo >/dev/tcp/%1/$port) 2>/dev/null && echo \"Port $port: OPEN\" || echo \"Port $port: closed\"\n"
        "done"
    ).arg(host);
    QProcess proc;
    proc.start("bash", QStringList() << "-c" << cmd);
    proc.waitForFinished(30000);
    output->setPlainText(proc.readAllStandardOutput());
}
