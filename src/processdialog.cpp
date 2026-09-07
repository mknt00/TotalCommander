#include "processdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QProcess>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QScrollBar>
#include <QDateTime>
#include <QThread>
#include <unistd.h>
#include <QHideEvent>
#include <QShowEvent>
#include <functional>
#include <algorithm>

// Row field indices shared between the worker and the dialog.
static constexpr int F_PID = 0, F_PPID = 1, F_USER = 2, F_CPU = 3, F_MEM = 4,
                     F_COMM = 5, F_PORTS = 6, F_CMD = 7;

// ---------------------------------------------------------------------------
// NumericItem — numeric sorting for the PID/CPU%/MEM% columns (string sorting
// would order "10.0" before "9.0").
// ---------------------------------------------------------------------------
class NumericItem : public QTableWidgetItem
{
public:
    explicit NumericItem(double value) : m_value(value) {}
    void setValue(double v) { m_value = v; }
    bool operator<(const QTableWidgetItem &other) const override
    {
        const auto *o = dynamic_cast<const NumericItem *>(&other);
        return o ? m_value < o->m_value : QTableWidgetItem::operator<(other);
    }
private:
    double m_value;
};

// ---------------------------------------------------------------------------
// ProcessWorker — persistent worker: one collect() per tick.
//
// A single `ps` supplies pid/ppid/user/mem/args; real-time CPU% comes from
// /proc/<pid>/stat deltas between ticks (ps pcpu is a lifetime average).
// `ss -tunlp` provides listening ports (TCP LISTEN + UDP UNCONN) plus
// established-connection (TCP ESTAB) counts. Note: `-l` is required —
// without it `ss` lists only connected sockets and never the listeners.
// ---------------------------------------------------------------------------
class ProcessWorker : public QObject
{
    Q_OBJECT
public:
    std::atomic_bool stop{false};

public slots:
    void collect()
    {
        const QList<QStringList> rows = buildRows();
        if (!stop)
            emit ready(rows);
        emit done();
    }

signals:
    void ready(const QList<QStringList> &rows);
    void done();
    void toolUnavailable(const QString &tool);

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

    // utime + stime in clock ticks (fields 14/15 of /proc/<pid>/stat; the
    // comm field can contain spaces, so parse after the last ')').
    static bool readCpuTicks(int pid, qint64 *out)
    {
        QFile f(QStringLiteral("/proc/%1/stat").arg(pid));
        if (!f.open(QIODevice::ReadOnly)) return false;
        const QByteArray all = f.read(2048);
        const int close = all.lastIndexOf(')');
        if (close < 0) return false;
        const QList<QByteArray> rest = all.mid(close + 2).split(' ');
        if (rest.size() < 13) return false;
        *out = rest.at(11).toLongLong() + rest.at(12).toLongLong();
        return true;
    }

    QList<QStringList> buildRows()
    {
        // --- ports: listening ports (TCP LISTEN / UDP UNCONN) and
        //     established-connection (TCP ESTAB) counts per PID ---
        QMap<int, QString> portMap;
        QMap<int, int> estCount;
        const QString ssOutput = runCmd("ss", {"-tunlp"});
        static const QRegularExpression pidRe("pid=(\\d+)");
        for (const QString &line : ssOutput.split('\n', Qt::SkipEmptyParts)) {
            const QStringList fields = line.split(' ', Qt::SkipEmptyParts);
            if (fields.size() < 4) continue;
            // `ss` prepends a "Netid" column (tcp/udp/...) when more than one
            // address family is requested (-t -u together); with a single
            // family the first column is the state. Normalize both layouts.
            const bool hasNetid = (fields[0] == "tcp" || fields[0] == "udp"
                                    || fields[0] == "raw" || fields[0] == "sctp");
            const int o = hasNetid ? 1 : 0;
            const QString state = fields[o];
            // LISTEN (TCP) and UNCONN (UDP) are listening sockets whose local
            // port we surface; ESTAB connections are only counted.
            const bool listening = (state == "LISTEN" || state == "UNCONN");
            const bool established = (state == "ESTAB");
            if (!listening && !established) continue;
            QString localAddr = fields[o + 3];
            const int lastColon = localAddr.lastIndexOf(':');
            if (lastColon < 0) continue;
            const QString port = localAddr.mid(lastColon + 1).trimmed();
            if (port.isEmpty() || port == "*") continue;
            QRegularExpressionMatchIterator it = pidRe.globalMatch(line);
            while (it.hasNext()) {
                int pid = it.next().captured(1).toInt();
                if (pid <= 0) continue;
                if (listening) {
                    QString existing = portMap.value(pid);
                    if (existing.isEmpty())
                        portMap[pid] = port;
                    else if (!existing.contains(port))
                        portMap[pid] = existing + ", " + port;
                } else {
                    estCount[pid]++;
                }
            }
        }
        if (ssOutput.isEmpty() && !m_warnedSs) {
            m_warnedSs = true;
            emit toolUnavailable("ss");
        }

        // --- process list: one ps call ---
        const long hz = sysconf(_SC_CLK_TCK) > 0 ? sysconf(_SC_CLK_TCK) : 100;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const double wallSec = m_lastWallMs > 0 ? (now - m_lastWallMs) / 1000.0 : 0.0;

        QHash<qint64, qint64> curCpu;
        QList<QStringList> rows;
        const QString output = runCmd("ps", {"-eo", "pid=,ppid=,user=,pcpu=,pmem=,args=", "--no-headers"});
        for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
            QStringList parts = line.split(' ', Qt::SkipEmptyParts);
            if (parts.size() < 6) continue;
            bool ok = false;
            const int pid = parts[0].toInt(&ok);
            if (!ok || pid <= 0) continue;
            const int ppid = parts[1].toInt();
            const double psCpu = parts[3].toDouble();

            // Real-time CPU: delta of utime+stime over the wall interval;
            // first tick falls back to the lifetime average from ps.
            double cpuPct = 0.0;
            qint64 ticks = 0;
            if (readCpuTicks(pid, &ticks)) {
                curCpu[pid] = ticks;
                if (m_prevCpu.contains(pid) && wallSec > 0.05) {
                    cpuPct = 100.0 * double(ticks - m_prevCpu.value(pid)) / hz / wallSec;
                    cpuPct = qBound(0.0, cpuPct, 999.0);
                } else {
                    cpuPct = psCpu;
                }
            } else {
                cpuPct = psCpu;
            }

            const QString args = parts.mid(5).join(' ');
            const QString comm = QFileInfo(args.split(' ', Qt::SkipEmptyParts).value(0, args)).fileName();
            QString ports = portMap.value(pid, "-");
            if (estCount.value(pid) > 0)
                ports += QStringLiteral(" | %1 est").arg(estCount.value(pid));

            rows << QStringList{
                QString::number(pid), QString::number(ppid),
                parts[2], QString::number(cpuPct, 'f', 1), parts[4],
                comm, ports, args };
        }
        m_prevCpu = curCpu;
        m_lastWallMs = now;
        return rows;
    }

    QHash<qint64, qint64> m_prevCpu;   // pid → utime+stime at the last tick
    qint64 m_lastWallMs = 0;
    bool m_warnedSs = false;
};
#include "processdialog.moc"

// ---------------------------------------------------------------------------

ProcessDialog::ProcessDialog(QWidget *parent) : QDialog(parent)
    , m_lastSelectedPid(-1)
{
    setWindowTitle(tr("Process Manager"));
    setMinimumSize(900, 500);
    setupUI();
    createWorker();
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

int ProcessDialog::rowCount() const
{
    return m_table ? m_table->rowCount() : 0;
}

void ProcessDialog::hideEvent(QHideEvent *event)
{
    // No point spawning ps/ss every 3 s while the dialog is hidden.
    m_timer->stop();
    QDialog::hideEvent(event);
}

void ProcessDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refresh();
}

void ProcessDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *topLayout = new QHBoxLayout;
    topLayout->addWidget(new QLabel(tr("Search:")));
    m_searchBox = new QLineEdit;
    m_searchBox->setPlaceholderText(tr("Filter processes..."));
    topLayout->addWidget(m_searchBox);
    m_treeBtn = new QPushButton(tr("Tree View"));
    m_treeBtn->setCheckable(true);
    m_treeBtn->setToolTip(tr("Group processes by parent (flat list / tree)"));
    topLayout->addWidget(m_treeBtn);
    m_refreshBtn = new QPushButton(tr("Refresh"));
    topLayout->addWidget(m_refreshBtn);
    m_killBtn = new QPushButton(tr("Kill Process"));
    topLayout->addWidget(m_killBtn);
    mainLayout->addLayout(topLayout);

    m_table = new QTableWidget(0, 7);
    m_table->setHorizontalHeaderLabels({tr("PID"), tr("User"), tr("CPU%"), tr("MEM%"), tr("Command"), tr("Ports"), tr("Full Command")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSortingEnabled(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->verticalHeader()->setVisible(false);

    // Tree alternative: parent-child grouping, updated per tick.
    m_tree = new QTreeWidget;
    m_tree->setColumnCount(6);
    m_tree->setHeaderLabels({tr("PID"), tr("User"), tr("CPU%"), tr("MEM%"), tr("Command"), tr("Ports")});
    m_tree->header()->setStretchLastSection(true);
    m_tree->setAlternatingRowColors(false);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_table);   // 0 = flat
    m_stack->addWidget(m_tree);    // 1 = tree
    mainLayout->addWidget(m_stack, 1);

    m_contextMenu = new QMenu(this);
    m_contextMenu->addAction(tr("Process Details"), this, &ProcessDialog::showProcessDetails);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction(tr("Kill Process"), this, &ProcessDialog::killSelected);

    m_statusLabel = new QLabel;
    mainLayout->addWidget(m_statusLabel);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &ProcessDialog::refresh);
    connect(m_refreshBtn, &QPushButton::clicked, this, &ProcessDialog::refresh);
    connect(m_killBtn, &QPushButton::clicked, this, &ProcessDialog::killSelected);
    connect(m_searchBox, &QLineEdit::textChanged, this, &ProcessDialog::searchFilter);
    connect(m_table, &QTableWidget::customContextMenuRequested, this, &ProcessDialog::showContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (m_tree->itemAt(pos)) {
            m_tree->setCurrentItem(m_tree->itemAt(pos));
            m_contextMenu->exec(m_tree->viewport()->mapToGlobal(pos));
        }
    });
    connect(m_treeBtn, &QPushButton::toggled, this, [this](bool tree) {
        m_treeMode = tree;
        m_stack->setCurrentIndex(tree ? 1 : 0);
        if (tree) populateTree(m_lastRows);
        searchFilter();
    });
}

void ProcessDialog::createWorker()
{
    m_workerThread = new QThread(this);
    auto *worker = new ProcessWorker;
    worker->moveToThread(m_workerThread);
    m_worker = worker;

    connect(worker, &ProcessWorker::ready, this, &ProcessDialog::applyResults);
    connect(worker, &ProcessWorker::done, this, [this]() { m_refreshPending = false; });
    connect(worker, &ProcessWorker::toolUnavailable, this, [this](const QString &tool) {
        m_toolNotes = tr(" (%1 unavailable — related columns are limited)").arg(tool);
    });
    m_workerThread->start();
}

// One collection per tick on the persistent worker thread.
void ProcessDialog::startWorkerTick()
{
    if (!m_worker) return;
    if (m_refreshPending.exchange(true))
        return;  // previous collection still in flight — keep showing data
    QMetaObject::invokeMethod(m_worker, "collect", Qt::QueuedConnection);
}

void ProcessDialog::refresh()
{
    saveSelection();
    startWorkerTick();
    if (!m_timer->isActive())
        m_timer->start(3000);
}

// Diff update: match rows by PID, update cells in place, append new rows and
// remove stale ones. Keeps the scroll position and avoids the flicker of a
// full rebuild every tick.
void ProcessDialog::applyResults(const QList<QStringList> &rows)
{
    m_lastRows = rows;
    if (m_treeMode)
        populateTree(rows);
    else
        applyTableRows(rows);

    const QString status = tr("%1 processes running.").arg(rows.size()) + m_toolNotes;
    m_statusLabel->setText(status);
    restoreSelection();
    searchFilter();
}

void ProcessDialog::applyTableRows(const QList<QStringList> &rows)
{
    QScrollBar *vs = m_table->verticalScrollBar();
    const int scrollPos = vs ? vs->value() : 0;

    m_table->setSortingEnabled(false);

    // Existing rows by PID.
    QHash<int, int> rowByPid;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        if (m_table->item(r, 0))
            rowByPid[m_table->item(r, 0)->data(Qt::UserRole).toInt()] = r;
    }

    QSet<int> seen;
    for (const QStringList &r : rows) {
        const int pid = r[F_PID].toInt();
        seen.insert(pid);
        const int row = rowByPid.contains(pid) ? rowByPid.value(pid) : m_table->rowCount();

        if (row == m_table->rowCount() && !rowByPid.contains(pid)) {
            m_table->insertRow(row);
            auto *pidItem = new NumericItem(pid);
            pidItem->setData(Qt::UserRole, pid);
            m_table->setItem(row, 0, pidItem);
            m_table->setItem(row, 1, new QTableWidgetItem());
            auto *cpuItem = new NumericItem(0.0);
            m_table->setItem(row, 2, cpuItem);
            auto *memItem = new NumericItem(0.0);
            m_table->setItem(row, 3, memItem);
            m_table->setItem(row, 4, new QTableWidgetItem());
            m_table->setItem(row, 5, new QTableWidgetItem());
            m_table->setItem(row, 6, new QTableWidgetItem());
        }

        auto setCell = [this, row](int col, const QString &text) {
            QTableWidgetItem *it = m_table->item(row, col);
            if (it && it->text() != text)
                it->setText(text);
        };
        auto setNumeric = [this, row](int col, double value, const QString &text) {
            auto *it = static_cast<NumericItem *>(m_table->item(row, col));
            if (!it) return;
            if (it->text() != text) it->setText(text);
            it->setValue(value);
        };

        setCell(1, r[F_USER]);
        setNumeric(2, r[F_CPU].toDouble(), r[F_CPU]);
        setNumeric(3, r[F_MEM].toDouble(), r[F_MEM]);
        setCell(4, r[F_COMM]);
        setCell(5, r[F_PORTS]);
        setCell(6, r[F_CMD]);
        if (m_table->item(row, 0)->text() != r[F_PID])
            m_table->item(row, 0)->setText(r[F_PID]);
        m_table->item(row, 2)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->item(row, 3)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->item(row, 5)->setTextAlignment(Qt::AlignCenter);
        m_table->item(row, 6)->setToolTip(r[F_CMD]);
    }

    // Remove rows whose process disappeared.
    for (int r = m_table->rowCount() - 1; r >= 0; --r) {
        if (!m_table->item(r, 0)) continue;
        const int pid = m_table->item(r, 0)->data(Qt::UserRole).toInt();
        if (!seen.contains(pid))
            m_table->removeRow(r);
    }

    m_table->setSortingEnabled(true);
    if (vs) vs->setValue(scrollPos);
}

// Parent-child grouping: two passes (create all items, then attach) keep the
// listing order stable; the current PID is restored across ticks.
void ProcessDialog::populateTree(const QList<QStringList> &rows)
{
    const int currentPid = m_tree->currentItem()
        ? m_tree->currentItem()->data(0, Qt::UserRole).toInt()
        : m_lastSelectedPid;

    m_tree->clear();
    QHash<int, QTreeWidgetItem *> byPid;
    byPid.reserve(rows.size());
    for (const QStringList &r : rows) {
        auto *item = new QTreeWidgetItem(QStringList{
            r[F_PID], r[F_USER], r[F_CPU], r[F_MEM], r[F_COMM], r[F_PORTS]});
        item->setData(0, Qt::UserRole, r[F_PID].toInt());
        item->setToolTip(4, r[F_CMD]);
        byPid[r[F_PID].toInt()] = item;
    }
    for (const QStringList &r : rows) {
        QTreeWidgetItem *item = byPid.value(r[F_PID].toInt());
        QTreeWidgetItem *parent = byPid.value(r[F_PPID].toInt());
        if (parent && parent != item)
            parent->addChild(item);
        else
            m_tree->addTopLevelItem(item);
    }
    if (currentPid > 0 && byPid.contains(currentPid)) {
        m_tree->setCurrentItem(byPid.value(currentPid));
        byPid.value(currentPid)->setExpanded(true);
    }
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
    const QString filter = m_searchBox->text().toLower();
    if (m_treeMode) {
        applyTreeFilter();
        return;
    }
    for (int i = 0; i < m_table->rowCount(); i++) {
        bool match = filter.isEmpty();
        for (int j = 0; j < m_table->columnCount() && !match; j++) {
            if (m_table->item(i, j) && m_table->item(i, j)->text().toLower().contains(filter))
                match = true;
        }
        m_table->setRowHidden(i, !match);
    }
}

void ProcessDialog::applyTreeFilter()
{
    const QString filter = m_searchBox->text().toLower();
    std::function<void(QTreeWidgetItem *, bool)> walk =
        [&](QTreeWidgetItem *item, bool parentMatch) {
        const bool selfMatch = parentMatch || filter.isEmpty()
            || [&item, &filter]() {
                   for (int c = 0; c < item->columnCount(); ++c)
                       if (item->text(c).toLower().contains(filter)) return true;
                   return false;
               }();
        item->setHidden(!selfMatch);
        for (int i = 0; i < item->childCount(); ++i)
            walk(item->child(i), selfMatch);
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        walk(m_tree->topLevelItem(i), false);
}

void ProcessDialog::saveSelection()
{
    m_lastSelectedPid = currentPid();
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

int ProcessDialog::currentPid() const
{
    if (m_treeMode) {
        QTreeWidgetItem *item = m_tree->currentItem();
        return item ? item->data(0, Qt::UserRole).toInt() : -1;
    }
    int row = m_table->currentRow();
    if (row < 0 || !m_table->item(row, 0)) return -1;
    return m_table->item(row, 0)->data(Qt::UserRole).toInt();
}

QList<int> ProcessDialog::selectedPids() const
{
    QList<int> pids;
    if (m_treeMode) {
        for (QTreeWidgetItem *item : m_tree->selectedItems())
            pids.append(item->data(0, Qt::UserRole).toInt());
    } else {
        for (const QModelIndex &idx : m_table->selectionModel()->selectedRows(0)) {
            if (m_table->item(idx.row(), 0))
                pids.append(m_table->item(idx.row(), 0)->data(Qt::UserRole).toInt());
        }
    }
    pids.removeAll(0);
    std::sort(pids.begin(), pids.end());
    pids.erase(std::unique(pids.begin(), pids.end()), pids.end());
    return pids;
}

QString ProcessDialog::processName(int pid) const
{
    for (const QStringList &r : m_lastRows)
        if (r[F_PID].toInt() == pid)
            return r[F_COMM];
    return QString();
}

bool ProcessDialog::alive(int pid)
{
    return QFileInfo::exists(QStringLiteral("/proc/%1").arg(pid));
}

// kill -s <signal> <pid>; sudo variant pipes the password via stdin (-S).
void ProcessDialog::sendSignal(int pid, const QString &signalName, bool useSudo)
{
    const QString pidStr = QString::number(pid);
    if (useSudo)
        runCommandWithSudo("kill", {"-s", signalName, pidStr});
    else
        runCommand("kill", {"-s", signalName, pidStr});
}

void ProcessDialog::showContextMenu(const QPoint &pos)
{
    if (m_treeMode) {
        if (!m_tree->itemAt(pos)) return;
        m_tree->setCurrentItem(m_tree->itemAt(pos));
        m_contextMenu->exec(m_tree->viewport()->mapToGlobal(pos));
        return;
    }
    const int row = m_table->rowAt(pos.y());
    if (row < 0) return;
    m_table->selectRow(row);
    m_contextMenu->exec(m_table->viewport()->mapToGlobal(pos));
}

void ProcessDialog::showProcessDetails()
{
    const int pid = currentPid();
    if (pid < 0) return;

    QString user = "-", cpu = "-", mem = "-", cmdline = "-", ports = "-";
    for (const QStringList &r : m_lastRows) {
        if (r[F_PID].toInt() == pid) {
            user = r[F_USER];
            cpu = r[F_CPU];
            mem = r[F_MEM];
            cmdline = r[F_CMD];
            ports = r[F_PORTS];
            break;
        }
    }

    // One call for both uptime and resident memory.
    const QString out = runCommand("ps", {"-o", "etime=,rss=", "-p", QString::number(pid)});
    const QStringList parts = out.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    QString uptime = parts.value(0, "-");
    QString rss = "-";
    if (parts.size() >= 2) {
        long rssKb = parts[1].toLong();
        rss = rssKb > 1024 ? QString("%1 MB").arg(rssKb / 1024.0, 0, 'f', 1)
                           : QString("%1 KB").arg(rssKb);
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

// Multi-process termination: SIGTERM to every selected PID, short grace
// period, then the user decides between force-kill and sudo (default: do
// nothing). The confirmation's default button is "No".
void ProcessDialog::killSelected()
{
    const QList<int> pids = selectedPids();
    if (pids.isEmpty()) return;

    QString listing;
    for (int i = 0; i < pids.size() && i < 8; ++i) {
        const QString name = processName(pids[i]);
        listing += tr("%1 (%2)\n").arg(pids[i]).arg(name.isEmpty() ? "?" : name);
    }
    if (pids.size() > 8)
        listing += tr("…and %1 more\n").arg(pids.size() - 8);

    QMessageBox confirm(this);
    confirm.setWindowTitle(tr("Kill Process"));
    confirm.setText(pids.size() == 1
        ? tr("Terminate process %1?").arg(pids.first())
        : tr("Terminate %1 processes?").arg(pids.size()));
    confirm.setInformativeText(listing);
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) return;

    // Stage 1: ask nicely (SIGTERM), poll for up to ~2 s.
    for (int pid : pids)
        sendSignal(pid, "TERM", false);
    QList<int> survivors = pids;
    for (int poll = 0; poll < 8 && !survivors.isEmpty(); ++poll) {
        QThread::msleep(250);
        survivors.clear();
        for (int pid : pids)
            if (alive(pid)) survivors.append(pid);
    }

    // Stage 2: survivors need a decision — force, sudo, or leave alone.
    if (!survivors.isEmpty()) {
        QMessageBox box(this);
        box.setWindowTitle(tr("Kill Process"));
        box.setText(tr("%1 process(es) are still running after SIGTERM.")
                        .arg(survivors.size()));
        box.setInformativeText(tr("Force kill (SIGKILL) them? Unsaved data may be lost."));
        QPushButton *forceBtn = box.addButton(tr("Force Kill"), QMessageBox::DestructiveRole);
        QPushButton *sudoBtn = box.addButton(tr("Use sudo"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        const QAbstractButton *clicked = box.clickedButton();

        if (clicked == forceBtn) {
            for (int pid : survivors)
                sendSignal(pid, "KILL", false);
        } else if (clicked == sudoBtn) {
            if (m_sudoPassword.isEmpty()) {
                bool ok = false;
                const QString pwd = QInputDialog::getText(this, tr("Sudo Password"),
                    tr("Enter your sudo password to kill the remaining processes:"),
                    QLineEdit::Password, QString(), &ok);
                if (!ok || pwd.isEmpty()) {
                    m_statusLabel->setText(tr("Killing aborted."));
                    return;
                }
                m_sudoPassword = pwd;
            }
            for (int pid : survivors)
                sendSignal(pid, "KILL", true);
        } else {
            m_statusLabel->setText(tr("%1 process(es) left running.").arg(survivors.size()));
            refresh();
            return;
        }
    }

    int killed = 0, still = 0;
    for (int pid : pids)
        alive(pid) ? still++ : killed++;
    m_statusLabel->setText(tr("Killed: %1, still running: %2").arg(killed).arg(still));
    refresh();
}
