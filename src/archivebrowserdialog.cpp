#include "archivebrowserdialog.h"

#include "texteditorwindow.h"
#include "progressdialog.h"
#include "filelistmodels.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QApplication>
#include <QPushButton>
#include <QRegularExpression>
#include <algorithm>

ArchiveBrowserDialog::ArchiveBrowserDialog(const QString &archivePath,
                                           const QString &defaultDestDir,
                                           QWidget *parent)
    : QDialog(parent)
    , m_archivePath(archivePath)
    , m_defaultDest(defaultDestDir)
{
    m_format = ArchiveContent::detectFormat(archivePath);
    setWindowTitle(tr("Archive Browser — %1 [%2]")
                       .arg(QFileInfo(archivePath).fileName(),
                            ArchiveContent::formatName(m_format)));
    resize(760, 540);
    setupUi();

    // Listing runs on the worker thread; the table fills in when it reports.
    m_thread = new QThread(this);
    auto *worker = new ArchiveContent;
    worker->setArchive(archivePath);
    worker->moveToThread(m_thread);
    m_worker = worker;

    connect(m_thread, &QThread::started, worker, &ArchiveContent::load);
    connect(worker, &ArchiveContent::listed, this, &ArchiveBrowserDialog::onListed);
    connect(worker, &ArchiveContent::extractProgress, this, &ArchiveBrowserDialog::onExtractProgress);
    connect(worker, &ArchiveContent::extractFinished, this, &ArchiveBrowserDialog::onExtractFinished);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);

    m_thread->start();
}

ArchiveBrowserDialog::~ArchiveBrowserDialog()
{
    if (m_worker)
        m_worker->cancel();
    if (m_thread && m_thread->isRunning()) {
        m_thread->quit();
        if (!m_thread->wait(3000)) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
}

void ArchiveBrowserDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *topLayout = new QHBoxLayout;
    m_upBtn = new QPushButton(tr("Up"));
    m_upBtn->setEnabled(false);
    topLayout->addWidget(m_upBtn);
    m_pathLabel = new QLabel(QStringLiteral("/"));
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    topLayout->addWidget(m_pathLabel, 1);
    mainLayout->addLayout(topLayout);

    m_table = new QTableWidget(0, 3);
    m_table->setHorizontalHeaderLabels({tr("Name"), tr("Size"), tr("Modified")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSortingEnabled(false);
    mainLayout->addWidget(m_table);

    QHBoxLayout *optLayout = new QHBoxLayout;
    m_overwriteCheck = new QCheckBox(tr("Overwrite existing files"));
    m_overwriteCheck->setChecked(true);
    optLayout->addWidget(m_overwriteCheck);
    optLayout->addStretch();
    mainLayout->addLayout(optLayout);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    m_extractSelectedBtn = new QPushButton(tr("Extract Selected..."));
    m_extractSelectedBtn->setEnabled(false);
    m_extractAllBtn = new QPushButton(tr("Extract All..."));
    m_extractAllBtn->setEnabled(false);
    btnLayout->addWidget(m_extractSelectedBtn);
    btnLayout->addWidget(m_extractAllBtn);
    btnLayout->addStretch();
    QPushButton *closeBtn = new QPushButton(tr("Close"));
    btnLayout->addWidget(closeBtn);
    mainLayout->addLayout(btnLayout);

    m_statusLabel = new QLabel(tr("Reading archive..."));
    mainLayout->addWidget(m_statusLabel);

    connect(m_table, &QTableWidget::cellDoubleClicked, this, &ArchiveBrowserDialog::onItemDoubleClicked);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        m_extractSelectedBtn->setEnabled(!selectedEntryPaths().isEmpty());
    });
    connect(m_upBtn, &QPushButton::clicked, this, &ArchiveBrowserDialog::goUp);
    connect(m_extractSelectedBtn, &QPushButton::clicked, this, &ArchiveBrowserDialog::extractSelected);
    connect(m_extractAllBtn, &QPushButton::clicked, this, &ArchiveBrowserDialog::extractAll);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);
}

void ArchiveBrowserDialog::onListed(QList<ArchiveEntry> entries, const QString &error)
{
    if (!error.isEmpty()) {
        m_statusLabel->setText(error);
        return;
    }
    m_entries = entries;
    populate();
    m_statusLabel->setText(tr("%1 entries.").arg(m_entries.size()));
    m_extractAllBtn->setEnabled(true);
}

// Fill the table with the children of the current virtual directory:
// ".." first, then directories, then files.
void ArchiveBrowserDialog::populate()
{
    m_table->setRowCount(0);
    m_pathLabel->setText(QStringLiteral("archive:/") + m_currentDir);
    m_upBtn->setEnabled(!m_currentDir.isEmpty());

    QList<ArchiveEntry> children;
    for (const ArchiveEntry &e : m_entries) {
        if (!m_currentDir.isEmpty() && !e.path.startsWith(m_currentDir + '/'))
            continue;
        if (m_currentDir.isEmpty() && e.path.contains('/'))
            continue;  // root level only
        QString child = e.path.mid(m_currentDir.isEmpty() ? 0 : m_currentDir.length() + 1);
        if (child.isEmpty() || child.contains('/'))
            continue;  // not an immediate child
        children.append(e);
    }
    std::sort(children.begin(), children.end(), [](const ArchiveEntry &a, const ArchiveEntry &b) {
        if (a.isDir != b.isDir) return a.isDir;
        return a.path.compare(b.path, Qt::CaseInsensitive) < 0;
    });

    if (!m_currentDir.isEmpty()) {
        int row = m_table->rowCount();
        m_table->insertRow(row);
        QTableWidgetItem *up = new QTableWidgetItem(QStringLiteral(".."));
        up->setData(Qt::UserRole, QStringLiteral(".."));
        m_table->setItem(row, 0, up);
        m_table->setItem(row, 1, new QTableWidgetItem(QString()));
        m_table->setItem(row, 2, new QTableWidgetItem(QString()));
    }

    for (const ArchiveEntry &e : children) {
        QString child = e.path.mid(m_currentDir.isEmpty() ? 0 : m_currentDir.length() + 1);
        int row = m_table->rowCount();
        m_table->insertRow(row);

        QIcon icon = e.isDir ? iconForCategory(CatDir)
                             : iconForCategory(categoryFor(QFileInfo(e.path)));
        QTableWidgetItem *nameItem = new QTableWidgetItem(icon, child);
        nameItem->setData(Qt::UserRole, e.path);
        m_table->setItem(row, 0, nameItem);
        m_table->setItem(row, 1, new QTableWidgetItem(e.isDir ? QString() : formatSize(e.size)));
        m_table->setItem(row, 2, new QTableWidgetItem(
            e.modified.isValid() ? e.modified.toString("yyyy-MM-dd  HH:mm") : QString()));
    }
}

QString ArchiveBrowserDialog::formatSize(qint64 bytes)
{
    if (bytes >= 1024LL * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024 * 1024), 'f', 1) + " GB";
    if (bytes >= 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024), 'f', 1) + " MB";
    if (bytes >= 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + " KB";
    return QString::number(bytes) + " B";
}

void ArchiveBrowserDialog::onItemDoubleClicked(int row, int column)
{
    Q_UNUSED(column);
    QTableWidgetItem *item = m_table->item(row, 0);
    if (!item) return;
    const QString path = item->data(Qt::UserRole).toString();

    if (path == QStringLiteral("..")) {
        goUp();
        return;
    }

    // Find the entry (dirs navigate, files preview)
    for (const ArchiveEntry &e : m_entries) {
        if (e.path != path) continue;
        if (e.isDir) {
            m_currentDir = path;
            populate();
        } else {
            previewEntry(path, e.size);
        }
        return;
    }
}

void ArchiveBrowserDialog::previewEntry(const QString &path, qint64 size)
{
    if (size > 500LL * 1024 * 1024) {
        QMessageBox::warning(this, tr("Preview"),
            tr("This file is %1 MB — too large to preview.").arg(size / 1024 / 1024));
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString error;
    const QString tempFile = m_worker ? m_worker->extractEntryToTemp(path, &error) : QString();
    QApplication::restoreOverrideCursor();

    if (tempFile.isEmpty()) {
        QMessageBox::warning(this, tr("Preview"), error);
        return;
    }
    // The built-in editor picks text / binary-hex / large-file views itself.
    TextEditorWindow *editor = new TextEditorWindow(tempFile);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->show();
}

void ArchiveBrowserDialog::goUp()
{
    if (m_currentDir.isEmpty()) return;
    const int slash = m_currentDir.lastIndexOf('/');
    m_currentDir = (slash < 0) ? QString() : m_currentDir.left(slash);
    populate();
}

QStringList ArchiveBrowserDialog::selectedEntryPaths() const
{
    QStringList paths;
    for (const QModelIndex &idx : m_table->selectionModel()->selectedRows(0)) {
        QTableWidgetItem *item = m_table->item(idx.row(), 0);
        if (!item) continue;
        const QString p = item->data(Qt::UserRole).toString();
        if (!p.isEmpty() && p != QStringLiteral(".."))
            paths.append(p);
    }
    return paths;
}

void ArchiveBrowserDialog::extractSelected()
{
    const QStringList paths = selectedEntryPaths();
    if (paths.isEmpty()) return;
    startExtraction(paths);
}

void ArchiveBrowserDialog::extractAll()
{
    QStringList paths;
    for (const ArchiveEntry &e : m_entries)
        paths.append(e.path);
    if (paths.isEmpty()) return;
    startExtraction(paths);
}

void ArchiveBrowserDialog::startExtraction(const QStringList &entryPaths)
{
    if (!m_worker) return;

    QString dest = QFileDialog::getExistingDirectory(
        this, tr("Select destination folder"), m_defaultDest);
    if (dest.isEmpty()) return;

    // Count the file entries that will be extracted for the progress bar.
    int total = 0;
    for (const QString &p : entryPaths) {
        const QString clean = QString(p).remove(QRegularExpression("/+$"));
        for (const ArchiveEntry &e : m_entries) {
            if (e.isDir) continue;
            if (e.path == clean || e.path.startsWith(clean + '/'))
                ++total;
        }
    }

    m_extractSelectedBtn->setEnabled(false);
    m_extractAllBtn->setEnabled(false);

    ProgressDialog *progress = new ProgressDialog(
        tr("Extracting archive..."), tr("Cancel"), 0, qMax(total, 1), this);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    connect(progress, &ProgressDialog::canceled, m_worker, [this]() {
        if (m_worker) m_worker->cancel();
    });

    connect(m_worker, &ArchiveContent::extractFinished, progress, [progress]() {
        progress->close();
    });

    // Run the extraction on the worker thread.
    QMetaObject::invokeMethod(m_worker, "extract", Qt::QueuedConnection,
                              Q_ARG(QStringList, entryPaths),
                              Q_ARG(QString, dest),
                              Q_ARG(bool, m_overwriteCheck->isChecked()));
}

void ArchiveBrowserDialog::onExtractProgress(int done, int total, const QString &current)
{
    m_statusLabel->setText(tr("Extracting: %1 (%2/%3)").arg(current).arg(done).arg(total));
}

void ArchiveBrowserDialog::onExtractFinished(bool success, bool cancelled, const QString &errorDetail)
{
    m_extractAllBtn->setEnabled(true);
    m_extractSelectedBtn->setEnabled(!selectedEntryPaths().isEmpty());
    if (cancelled) {
        m_statusLabel->setText(tr("Extraction cancelled."));
        return;
    }
    if (success) {
        m_statusLabel->setText(tr("Extraction completed successfully."));
        QMessageBox::information(this, tr("Extract"), tr("Archive extracted successfully!"));
    } else {
        m_statusLabel->setText(tr("Extraction failed."));
        QMessageBox::critical(this, tr("Error"),
            errorDetail.isEmpty() ? tr("Failed to extract archive.") : errorDetail);
    }
}
