#include "processdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QProcess>
#include <QFile>
#include <QRegularExpression>

// ---------------------------------------------------------------------------
// ProcessWorker — collects process/port data on a background thread.
// ---------------------------------------------------------------------------
class ProcessWorker : public QObject
{
    Q_OBJECT
public:
    std::atomic_bool stop{false};

public slots:
    void run()
    {
        const QList<QStringList> rows = collect();
        if (!stop)
            emit ready(rows);
        emit done();
    }

signals:
    void ready(const QList<QStringList> &rows);
    void done();

private:
    QString runCmd(const QString &cmd, const QStringList &args)
    {
        QProcess proc;
        proc.start(cmd, args);
        if (!proc.waitForStarted(3000)) return QString();
        while (proc.state() == QProcess::Running && !stop)
            proc.waitForFinished(100);
        return QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();
    }

    QList<QStringList> collect()
    {
        // Build port map: ss once, parse PIDs from users:(("name",pid=NNN,fd=M))
        QMap<int, QString> portMap;
        const QString ssOutput = runCmd("ss", {"-tlnp"});
        QRegularExpression pidRe("pid=(\\d+)");
        for (const QString &line : ssOutput.split('\n', Qt::SkipEmptyParts)) {
            if (!line.contains("LISTEN")) continue;
            QStringList fields = line.split(' ', Qt::SkipEmptyParts);
            if (fields.size() < 4) continue;
            QString localAddr = fields[3];
            int lastColon = localAddr.lastIndexOf(':');
            if (lastColon < 0) continue;
            QString port = localAddr.mid(lastColon + 1).trimmed();
            if (port.isEmpty() || port == "*") continue;
            QRegularExpressionMatchIterator it = pidRe.globalMatch(line);
            while (it.hasNext()) {
                int pid = it.next().captured(1).toInt();
                if (pid <= 0) continue;
                QString existing = portMap.value(pid);
                if (existing.isEmpty())
                    portMap[pid] = port;
                else if (!existing.contains(port))
                    portMap[pid] = existing + ", " + port;
            }
        }

        // Full command lines
        QMap<int, QString> cmdlineMap;
        const QString psArgs = runCmd("ps", {"-eo", "pid,args", "--no-headers"});
        for (const QString &line : psArgs.split('\n', Qt::SkipEmptyParts)) {
            QString trimmed = line.trimmed();
            int spaceIdx = trimmed.indexOf(' ');
            if (spaceIdx < 0) continue;
            int pid = trimmed.left(spaceIdx).toInt();
            if (pid <= 0) continue;
            QString cmd = trimmed.mid(spaceIdx + 1).trimmed();
            if (!cmd.isEmpty())
                cmdlineMap[pid] = cmd;
        }

        // Basic listing
        QList<QStringList> rows;
        const QString output = runCmd("ps", {"-eo", "pid,user,pcpu,pmem,comm", "--no-headers"});
        for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
            QStringList parts = line.split(' ', Qt::SkipEmptyParts);
            if (parts.size() < 5) continue;
            int pid = parts[0].toInt();
            rows << QStringList{parts[0], parts[1], parts[2], parts[3],
                                parts.mid(4).join(' '),
                                portMap.value(pid, "-"),
                                cmdlineMap.value(pid, "-")};
        }
        return rows;
    }
};
#include "processdialog.moc"

// ---------------------------------------------------------------------------

ProcessDialog::ProcessDialog(QWidget *parent) : QDialog(parent)
    , m_lastSelectedPid(-1)
{
    setWindowTitle(tr("Process Manager"));
    setMinimumSize(900, 500);
    setupUI();
    startWorker();
    refresh();
}

ProcessDialog::~ProcessDialog()
{
    if (m_worker)
        m_worker->stop = true;
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        if (!m_workerThread->wait(3000)) {
            m_workerThread->terminate();
            m_workerThread->wait();
        }
    }
}

void ProcessDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *topLayout = new QHBoxLayout;
    topLayout->addWidget(new QLabel(tr("Search:")));
    m_searchBox = new QLineEdit;
    m_searchBox->setPlaceholderText(tr("Filter processes..."));
    topLayout->addWidget(m_searchBox);
    m_refreshBtn = new QPushButton(tr("Refresh"));
    topLayout->addWidget(m_refreshBtn);
    m_killBtn = new QPushButton(tr("Kill Process"));
    topLayout->addWidget(m_killBtn);
    mainLayout->addLayout(topLayout);

    m_table = new QTableWidget(0, 7);
    m_table->setHorizontalHeaderLabels({tr("PID"), tr("User"), tr("CPU%"), tr("MEM%"), tr("Command"), tr("Ports"), tr("Full Command")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSortingEnabled(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);

    m_contextMenu = new QMenu(this);
    m_contextMenu->addAction(tr("Process Details"), this, &ProcessDialog::showProcessDetails);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction(tr("Kill Process"), this, &ProcessDialog::killSelected);

    mainLayout->addWidget(m_table);

    m_statusLabel = new QLabel;
    mainLayout->addWidget(m_statusLabel);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &ProcessDialog::refresh);
    connect(m_refreshBtn, &QPushButton::clicked, this, &ProcessDialog::refresh);
    connect(m_killBtn, &QPushButton::clicked, this, &ProcessDialog::killSelected);
    connect(m_searchBox, &QLineEdit::textChanged, this, &ProcessDialog::searchFilter);
    connect(m_table, &QTableWidget::customContextMenuRequested, this, &ProcessDialog::showContextMenu);
}

void ProcessDialog::refresh()
{
    saveSelection();
    startWorker();
    m_timer->start(3000);
}

// Collect process data on the worker thread; the table is rebuilt from the
// result when the worker reports back.
void ProcessDialog::startWorker()
{
    if (!m_workerThread) {
        m_workerThread = new QThread(this);
        auto *worker = new ProcessWorker;
        worker->moveToThread(m_workerThread);
        m_worker = worker;

        connect(m_workerThread, &QThread::started, worker, &ProcessWorker::run);
        connect(worker, &ProcessWorker::ready, this, &ProcessDialog::applyResults);
        connect(worker, &ProcessWorker::done, this, [this]() { m_refreshPending = false; });
        connect(worker, &ProcessWorker::done, m_workerThread, &QThread::quit);
        connect(m_workerThread, &QThread::finished, this, [this]() { m_refreshPending = false; });
    }
    if (m_refreshPending.exchange(true))
        return;  // previous collection still in flight — keep showing data
    m_workerThread->start();
}

void ProcessDialog::applyResults(const QList<QStringList> &rows)
{
    m_table->setSortingEnabled(false);
    m_table->setRowCount(0);
    for (const QStringList &r : rows) {
        int pid = r[0].toInt();
        int row = m_table->rowCount();
        m_table->insertRow(row);

        QTableWidgetItem *pidItem = new QTableWidgetItem(r[0]);
        pidItem->setData(Qt::UserRole, pid);
        pidItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(row, 0, pidItem);

        m_table->setItem(row, 1, new QTableWidgetItem(r[1]));

        QTableWidgetItem *cpuItem = new QTableWidgetItem(r[2]);
        cpuItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(row, 2, cpuItem);

        QTableWidgetItem *memItem = new QTableWidgetItem(r[3]);
        memItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(row, 3, memItem);

        m_table->setItem(row, 4, new QTableWidgetItem(r[4]));

        QTableWidgetItem *portItem = new QTableWidgetItem(r[5]);
        portItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(row, 5, portItem);

        QTableWidgetItem *cmdItem = new QTableWidgetItem(r[6]);
        cmdItem->setToolTip(r[6]);
        m_table->setItem(row, 6, cmdItem);
    }
    m_table->setSortingEnabled(true);
    m_statusLabel->setText(tr("%1 processes running.").arg(m_table->rowCount()));
    restoreSelection();
    searchFilter();
}

QString ProcessDialog::runCommand(const QString &cmd, const QStringList &args)
{
    QProcess proc;
    proc.start(cmd, args);
    if (!proc.waitForStarted(3000)) return QString();
    proc.waitForFinished(5000);
    return QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();
}

QString ProcessDialog::runCommandWithSudo(const QString &cmd, const QStringList &args)
{
    QProcess proc;
    QStringList sudoArgs = QStringList() << "-S" << cmd << args;
    proc.start("sudo", sudoArgs);
    if (proc.waitForStarted(3000)) {
        proc.write((m_sudoPassword + "\n").toUtf8());
        proc.closeWriteChannel();
        proc.waitForFinished(5000);
    }
    return QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();
}

void ProcessDialog::searchFilter()
{
    QString filter = m_searchBox->text().toLower();
    for (int i = 0; i < m_table->rowCount(); i++) {
        bool match = false;
        for (int j = 0; j < m_table->columnCount(); j++) {
            if (m_table->item(i, j) && m_table->item(i, j)->text().toLower().contains(filter)) {
                match = true;
                break;
            }
        }
        m_table->setRowHidden(i, !match);
    }
}

void ProcessDialog::saveSelection()
{
    int row = m_table->currentRow();
    if (row >= 0 && m_table->item(row, 0)) {
        m_lastSelectedPid = m_table->item(row, 0)->data(Qt::UserRole).toInt();
    }
}

void ProcessDialog::restoreSelection()
{
    if (m_lastSelectedPid < 0) return;
    for (int i = 0; i < m_table->rowCount(); i++) {
        if (m_table->item(i, 0) && m_table->item(i, 0)->data(Qt::UserRole).toInt() == m_lastSelectedPid) {
            m_table->selectRow(i);
            return;
        }
    }
}

int ProcessDialog::getCurrentPid()
{
    int row = m_table->currentRow();
    if (row < 0) return -1;
    return m_table->item(row, 0)->data(Qt::UserRole).toInt();
}

void ProcessDialog::showContextMenu(const QPoint &pos)
{
    int row = m_table->rowAt(pos.y());
    if (row < 0) return;
    m_table->selectRow(row);
    m_contextMenu->exec(m_table->viewport()->mapToGlobal(pos));
}

void ProcessDialog::showProcessDetails()
{
    int pid = getCurrentPid();
    if (pid < 0) return;

    QString cmdline = "-";
    QString ports = "-";
    QString user = "-", cpu = "-", mem = "-";
    for (int i = 0; i < m_table->rowCount(); i++) {
        if (m_table->item(i, 0) && m_table->item(i, 0)->data(Qt::UserRole).toInt() == pid) {
            user = m_table->item(i, 1)->text();
            cpu = m_table->item(i, 2)->text();
            mem = m_table->item(i, 3)->text();
            cmdline = m_table->item(i, 6)->text();
            ports = m_table->item(i, 5)->text();
            break;
        }
    }

    QString uptime = runCommand("ps", QStringList() << "-o" << "etime=" << "-p" << QString::number(pid));
    if (uptime.isEmpty()) uptime = "-";
    uptime = uptime.trimmed();

    QString rss = runCommand("ps", QStringList() << "-o" << "rss=" << "-p" << QString::number(pid));
    if (!rss.isEmpty()) {
        long rssKb = rss.trimmed().toLong();
        if (rssKb > 1024)
            rss = QString("%1 MB").arg(rssKb / 1024.0, 0, 'f', 1);
        else
            rss = QString("%1 KB").arg(rssKb);
    } else {
        rss = "-";
    }

    QString details = tr(
        "<h3>Process Details (PID: %1)</h3>"
        "<table cellpadding='4'>"
        "<tr><td><b>User:</b></td><td>%2</td></tr>"
        "<tr><td><b>CPU Usage:</b></td><td>%3</td></tr>"
        "<tr><td><b>Memory Usage:</b></td><td>%4</td></tr>"
        "<tr><td><b>Resident Memory:</b></td><td>%5</td></tr>"
        "<tr><td><b>Uptime:</b></td><td>%6</td></tr>"
        "<tr><td><b>Listening Ports:</b></td><td>%7</td></tr>"
        "<tr><td><b>Full Command:</b></td><td style='max-width:400px; word-wrap:break-word;'>%8</td></tr>"
        "</table>"
    ).arg(QString::number(pid), user, cpu, mem, rss, uptime, ports, cmdline.toHtmlEscaped());

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("Process %1").arg(pid));
    msgBox.setTextFormat(Qt::RichText);
    msgBox.setText(details);
    msgBox.setStandardButtons(QMessageBox::Ok);
    msgBox.exec();
}

bool ProcessDialog::killProcess(int pid, bool useSudo)
{
    if (useSudo && m_sudoPassword.isEmpty()) {
        bool ok;
        QString pwd = QInputDialog::getText(this, tr("Sudo Password"),
            tr("Enter your sudo password to kill process %1:").arg(pid),
            QLineEdit::Password, QString(), &ok);
        if (!ok || pwd.isEmpty()) return false;
        m_sudoPassword = pwd;
    }

    QString output;
    if (useSudo) {
        output = runCommandWithSudo("kill", QStringList() << "-9" << QString::number(pid));
    } else {
        output = runCommand("kill", QStringList() << "-9" << QString::number(pid));
    }

    QProcess check;
    check.start("kill", QStringList() << "-0" << QString::number(pid));
    check.waitForFinished(2000);
    if (check.exitCode() == 0) {
        if (!useSudo) {
            QMessageBox::StandardButton reply = QMessageBox::question(this,
                tr("Permission Denied"),
                tr("Failed to kill process %1. Try with sudo?").arg(pid),
                QMessageBox::Yes | QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                return killProcess(pid, true);
            }
        } else {
            QMessageBox::warning(this, tr("Error"),
                tr("Failed to kill process %1 with sudo. Wrong password?").arg(pid));
            m_sudoPassword.clear();
        }
        return false;
    }
    return true;
}

void ProcessDialog::killSelected()
{
    int pid = getCurrentPid();
    if (pid < 0) return;

    QString name;
    for (int i = 0; i < m_table->rowCount(); i++) {
        if (m_table->item(i, 0) && m_table->item(i, 0)->data(Qt::UserRole).toInt() == pid) {
            name = m_table->item(i, 4)->text();
            break;
        }
    }

    if (QMessageBox::question(this, tr("Kill Process"),
        tr("Kill process %1 (%2)?").arg(QString::number(pid), name)) == QMessageBox::Yes) {
        if (killProcess(pid, false)) {
            refresh();
        }
    }
}


