#include "syncdialog.h"
#include "progressdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QLineEdit>
#include <QTreeWidget>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QApplication>
#include <QThread>
#include <QSet>
#include <QFileInfoList>
#include <atomic>
#include <cstring>

// ---------------------------------------------------------------------------
// SyncCopyWorker — copies files/directories on a background thread.
// ---------------------------------------------------------------------------
class SyncCopyWorker : public QObject
{
    Q_OBJECT
public:
    QList<QPair<QString,QString>> pairs;   // (source, destination)
    std::atomic_bool stop{false};
    int copied = 0;
    int failed = 0;

public slots:
    void run()
    {
        for (int i = 0; i < pairs.size(); i++) {
            if (stop) break;
            if (copyRecursively(pairs[i].first, pairs[i].second))
                copied++;
            else
                failed++;
            emit progress(i + 1, pairs.size(), pairs[i].first);
        }
        emit finished(copied, failed, stop.load());
    }

signals:
    void progress(int done, int total, const QString &currentFile);
    void finished(int copied, int failed, bool canceled);

private:
    // QFile::copy never overwrites and cannot copy directories, so refreshes
    // ("newer on the other side") and folders need explicit handling.
    bool copyRecursively(const QString &src, const QString &dst)
    {
        if (stop) return false;
        QFileInfo sfi(src);
        if (sfi.isSymLink()) {
            QFile::remove(dst);
            return QFile::link(sfi.symLinkTarget(), dst);
        }
        if (sfi.isDir()) {
            if (!QDir().mkpath(dst)) return false;
            bool allOk = true;
            const QFileInfoList entries =
                QDir(src).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QFileInfo &fi : entries) {
                if (stop) return false;
                if (!copyRecursively(fi.absoluteFilePath(),
                                     QDir(dst).absoluteFilePath(fi.fileName())))
                    allOk = false;
            }
            return allOk;
        }
        if (sfi.isFile()) {
            if (QFile::exists(dst) && !QFile::remove(dst))
                return false;
            return QFile::copy(src, dst);
        }
        return false;
    }
};
#include "syncdialog.moc"

// ---------------------------------------------------------------------------

SyncDialog::SyncDialog(const QString &leftDir, const QString &rightDir, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Directory Synchronization"));
    setMinimumSize(800, 500);
    resize(900, 600);
    setupUI();
    m_leftDir->setText(leftDir);
    m_rightDir->setText(rightDir);
}

SyncDialog::~SyncDialog()
{
    // Stop the worker directly (atomic flag); quit() alone cannot interrupt
    // run(), and destroying a running QThread aborts the process.
    if (m_worker)
        m_worker->stop = true;
    if (m_syncThread && m_syncThread->isRunning()) {
        m_syncThread->quit();
        if (!m_syncThread->wait(3000)) {
            m_syncThread->terminate();
            m_syncThread->wait();
        }
    }
}

void SyncDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *dirLayout = new QHBoxLayout;
    dirLayout->addWidget(new QLabel(tr("Left:")));
    m_leftDir = new QLineEdit;
    dirLayout->addWidget(m_leftDir);
    dirLayout->addWidget(new QLabel(tr("Right:")));
    m_rightDir = new QLineEdit;
    dirLayout->addWidget(m_rightDir);
    QPushButton *browseL = new QPushButton(tr("Browse"));
    QPushButton *browseR = new QPushButton(tr("Browse"));
    dirLayout->addWidget(browseL);
    dirLayout->addWidget(browseR);
    mainLayout->addLayout(dirLayout);

    QHBoxLayout *optLayout = new QHBoxLayout;
    m_checkNewer = new QCheckBox(tr("Copy only newer files"));
    m_checkContent = new QCheckBox(tr("Compare by content"));
    m_checkNewer->setChecked(true);
    optLayout->addWidget(m_checkNewer);
    optLayout->addWidget(m_checkContent);
    QPushButton *compareBtn = new QPushButton(tr("Compare"));
    optLayout->addWidget(compareBtn);
    optLayout->addStretch();
    mainLayout->addLayout(optLayout);

    m_diffTree = new QTreeWidget;
    m_diffTree->setHeaderLabels({tr("File"), tr("Left"), tr("Right"), tr("Action")});
    m_diffTree->header()->setStretchLastSection(true);
    mainLayout->addWidget(m_diffTree);

    QHBoxLayout *syncLayout = new QHBoxLayout;
    QPushButton *syncLeftBtn = new QPushButton(tr("<< Sync Left"));
    QPushButton *syncRightBtn = new QPushButton(tr("Sync Right >>"));
    QPushButton *syncBothBtn = new QPushButton(tr("Synchronize Both"));
    syncLayout->addWidget(syncLeftBtn);
    syncLayout->addWidget(syncRightBtn);
    syncLayout->addWidget(syncBothBtn);
    syncLayout->addStretch();
    mainLayout->addLayout(syncLayout);

    m_statusLabel = new QLabel(tr("Click Compare to start."));
    mainLayout->addWidget(m_statusLabel);

    connect(compareBtn, &QPushButton::clicked, this, &SyncDialog::compare);
    connect(syncLeftBtn, &QPushButton::clicked, this, &SyncDialog::syncLeft);
    connect(syncRightBtn, &QPushButton::clicked, this, &SyncDialog::syncRight);
    connect(syncBothBtn, &QPushButton::clicked, this, &SyncDialog::syncBoth);
    connect(browseL, &QPushButton::clicked, [=]() {
        QString d = QFileDialog::getExistingDirectory(this, tr("Left Directory"), m_leftDir->text());
        if (!d.isEmpty()) m_leftDir->setText(d);
    });
    connect(browseR, &QPushButton::clicked, [=]() {
        QString d = QFileDialog::getExistingDirectory(this, tr("Right Directory"), m_rightDir->text());
        if (!d.isEmpty()) m_rightDir->setText(d);
    });
}

void SyncDialog::compare()
{
    m_diffTree->clear();
    QString left = m_leftDir->text();
    QString right = m_rightDir->text();
    if (left.isEmpty() || right.isEmpty()) return;

    QDir leftDir(left), rightDir(right);
    QStringList leftFiles = leftDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    QStringList rightFiles = rightDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    // QSet lookups keep the merge loop O(n) instead of O(n²).
    QSet<QString> leftSet(leftFiles.begin(), leftFiles.end());
    QSet<QString> rightSet(rightFiles.begin(), rightFiles.end());
    QSet<QString> allFiles = leftSet | rightSet;

    int diffCount = 0;
    for (const QString &name : allFiles) {
        bool inLeft = leftSet.contains(name);
        bool inRight = rightSet.contains(name);
        QString leftInfo, rightInfo, action;

        if (inLeft && !inRight) {
            QFileInfo fi(leftDir.filePath(name));
            leftInfo = fi.isDir() ? tr("Dir") : QString::number(fi.size());
            action = tr(">> Copy Right");
            diffCount++;
        } else if (!inLeft && inRight) {
            QFileInfo fi(rightDir.filePath(name));
            rightInfo = fi.isDir() ? tr("Dir") : QString::number(fi.size());
            action = tr("<< Copy Left");
            diffCount++;
        } else {
            QFileInfo lfi(leftDir.filePath(name));
            QFileInfo rfi(rightDir.filePath(name));
            leftInfo = lfi.isDir() ? tr("Dir") : QString::number(lfi.size());
            rightInfo = rfi.isDir() ? tr("Dir") : QString::number(rfi.size());
            if (lfi.isDir() && rfi.isDir()) continue;
            if (m_checkNewer->isChecked() && lfi.lastModified() > rfi.lastModified()) {
                action = tr(">> Newer on Left");
                diffCount++;
            } else if (m_checkNewer->isChecked() && rfi.lastModified() > lfi.lastModified()) {
                action = tr("<< Newer on Right");
                diffCount++;
            } else if (lfi.size() != rfi.size()) {
                action = tr("Different size");
                diffCount++;
            } else if (m_checkContent->isChecked() && lfi.isFile() && rfi.isFile()
                       && filesDiffer(lfi.absoluteFilePath(), rfi.absoluteFilePath())) {
                action = tr("Different content");
                diffCount++;
            }
        }
        if (!action.isEmpty()) {
            QTreeWidgetItem *item = new QTreeWidgetItem({name, leftInfo, rightInfo, action});
            m_diffTree->addTopLevelItem(item);
        }
    }
    m_statusLabel->setText(tr("%1 differences found.").arg(diffCount));
}

bool SyncDialog::filesDiffer(const QString &a, const QString &b)
{
    QFile fa(a), fb(b);
    if (!fa.open(QIODevice::ReadOnly) || !fb.open(QIODevice::ReadOnly))
        return true;
    char bufA[64 * 1024], bufB[64 * 1024];
    while (!fa.atEnd() || !fb.atEnd()) {
        qint64 na = fa.read(bufA, sizeof(bufA));
        qint64 nb = fb.read(bufB, sizeof(bufB));
        if (na != nb || memcmp(bufA, bufB, na) != 0)
            return true;
    }
    return false;
}

// Collect (source, destination) pairs for every diff whose action text contains marker.
// marker = "<<" means copy from right to left;  ">>" means copy from left to right.
QList<QPair<QString,QString>> SyncDialog::collectPairs(const QString &leftDir,
                                                       const QString &rightDir,
                                                       const QString &marker)
{
    QList<QPair<QString,QString>> pairs;
    for (int i = 0; i < m_diffTree->topLevelItemCount(); i++) {
        QTreeWidgetItem *item = m_diffTree->topLevelItem(i);
        if (!item->text(3).contains(marker)) continue;
        QString name = item->text(0);
        if (marker == "<<")
            pairs.append({rightDir + "/" + name, leftDir + "/" + name});
        else
            pairs.append({leftDir + "/" + name, rightDir + "/" + name});
    }
    return pairs;
}

// Run a background copy of the given (src, dst) pairs.
void SyncDialog::runSyncWorker(const QList<QPair<QString,QString>> &pairs, const QString &title)
{
    if (pairs.isEmpty()) {
        QMessageBox::information(this, tr("Sync"), tr("Nothing to synchronize."));
        return;
    }
    if (m_syncThread && m_syncThread->isRunning()) {
        QMessageBox::information(this, tr("Sync"), tr("A sync operation is already running."));
        return;
    }

    ProgressDialog *progress = new ProgressDialog(title, tr("Cancel"), 0, pairs.size(), this);
    progress->setAttribute(Qt::WA_DeleteOnClose);

    m_syncThread = new QThread(this);
    auto *worker = new SyncCopyWorker;
    worker->pairs = pairs;
    worker->moveToThread(m_syncThread);
    m_worker = worker;

    connect(m_syncThread, &QThread::started, worker, &SyncCopyWorker::run);
    connect(worker, &SyncCopyWorker::progress, progress,
            [progress](int done, int total, const QString &cur) {
                Q_UNUSED(total);
                progress->setValue(done);
                progress->setLabelText(tr("Copying: %1").arg(cur));
            });
    connect(progress, &ProgressDialog::canceled, worker, [worker]() { worker->stop = true; });
    connect(worker, &SyncCopyWorker::finished, this,
            [this](int copied, int failed, bool canceled) {
                if (canceled) return;   // progress dialog handles its own close
                compare();
                if (failed > 0)
                    QMessageBox::warning(this, tr("Sync"),
                        tr("Copied %1, failed %2 (check permissions).").arg(copied).arg(failed));
                else
                    QMessageBox::information(this, tr("Sync"),
                        tr("Copied %1 files successfully.").arg(copied));
            });
    connect(worker, &SyncCopyWorker::finished, progress, [progress]() { progress->close(); });
    connect(worker, &SyncCopyWorker::finished, m_syncThread, &QThread::quit);
    connect(worker, &SyncCopyWorker::finished, worker, &QObject::deleteLater);
    connect(m_syncThread, &QThread::finished, m_syncThread, &QObject::deleteLater);
    connect(m_syncThread, &QThread::finished, this, [this]() { m_syncThread = nullptr; });

    m_syncThread->start();
}

void SyncDialog::syncLeft()
{
    QString left = m_leftDir->text();
    QString right = m_rightDir->text();
    runSyncWorker(collectPairs(left, right, "<<"), tr("Synchronizing to left..."));
}

void SyncDialog::syncRight()
{
    QString left = m_leftDir->text();
    QString right = m_rightDir->text();
    runSyncWorker(collectPairs(left, right, ">>"), tr("Synchronizing to right..."));
}

void SyncDialog::syncBoth()
{
    QString left = m_leftDir->text();
    QString right = m_rightDir->text();
    QList<QPair<QString,QString>> pairs = collectPairs(left, right, "<<") + collectPairs(left, right, ">>");
    runSyncWorker(pairs, tr("Synchronizing both sides..."));
}
