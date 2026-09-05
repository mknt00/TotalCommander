#include "filesearchdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QProcess>
#include <QDesktopServices>
#include <QUrl>
#include <QMenu>
#include <QApplication>
#include <QClipboard>

FileSearchDialog::FileSearchDialog(const QString &startDir, QWidget *parent)
    : QDialog(parent), m_searching(false)
{
    setWindowTitle(tr("File Search"));
    setMinimumSize(800, 500);
    resize(900, 600);
    setupUI();
    m_startDir->setText(startDir);
}

constexpr int FileSearchDialog::MAX_RESULTS;

FileSearchDialog::~FileSearchDialog()
{
    // Ask the worker to stop first so wait() returns promptly instead of
    // blocking until the whole tree walk finishes.
    if (m_worker)
        m_worker->m_stop = true;
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        if (!m_workerThread->wait(5000)) {
            m_workerThread->terminate();
            m_workerThread->wait();
        }
    }
}

void FileSearchDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // Search criteria
    QHBoxLayout *nameLayout = new QHBoxLayout;
    nameLayout->addWidget(new QLabel(tr("Name:")));
    m_namePattern = new QLineEdit;
    m_namePattern->setPlaceholderText(tr("*.txt, *.cpp, etc. (wildcards: * ?)"));
    nameLayout->addWidget(m_namePattern);
    nameLayout->addWidget(new QLabel(tr("Content:")));
    m_contentPattern = new QLineEdit;
    m_contentPattern->setPlaceholderText(tr("Text to find in files"));
    nameLayout->addWidget(m_contentPattern);
    mainLayout->addLayout(nameLayout);

    QHBoxLayout *dirLayout = new QHBoxLayout;
    dirLayout->addWidget(new QLabel(tr("Start:")));
    m_startDir = new QLineEdit;
    dirLayout->addWidget(m_startDir);
    QPushButton *browseBtn = new QPushButton(tr("Browse"));
    dirLayout->addWidget(browseBtn);
    connect(browseBtn, &QPushButton::clicked, [=]() {
        QString dir = QFileDialog::getExistingDirectory(this, tr("Select Directory"), m_startDir->text());
        if (!dir.isEmpty()) m_startDir->setText(dir);
    });
    mainLayout->addLayout(dirLayout);

    QHBoxLayout *optLayout = new QHBoxLayout;
    m_regexCheck = new QCheckBox(tr("Regex"));
    m_caseCheck = new QCheckBox(tr("Case sensitive"));
    m_subdirCheck = new QCheckBox(tr("Search subdirs"));
    m_subdirCheck->setChecked(true);
    optLayout->addWidget(m_regexCheck);
    optLayout->addWidget(m_caseCheck);
    optLayout->addWidget(m_subdirCheck);
    optLayout->addStretch();
    optLayout->addWidget(new QLabel(tr("Size:")));
    m_sizeCombo = new QComboBox;
    m_sizeCombo->addItems({tr("Any"), tr(">"), tr("<"), tr("=")});
    optLayout->addWidget(m_sizeCombo);
    m_sizeValue = new QLineEdit;
    m_sizeValue->setMaximumWidth(80);
    optLayout->addWidget(m_sizeValue);
    m_sizeUnit = new QComboBox;
    m_sizeUnit->addItems({"B", "KB", "MB", "GB"});
    m_sizeUnit->setCurrentIndex(2);
    optLayout->addWidget(m_sizeUnit);
    mainLayout->addLayout(optLayout);

    // Buttons
    QHBoxLayout *btnLayout = new QHBoxLayout;
    m_searchBtn = new QPushButton(tr("Search"));
    m_stopBtn = new QPushButton(tr("Stop"));
    m_stopBtn->setEnabled(false);
    btnLayout->addWidget(m_searchBtn);
    btnLayout->addWidget(m_stopBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    // Results table
    m_resultsTable = new QTableWidget(0, 4);
    m_resultsTable->setHorizontalHeaderLabels({tr("Name"), tr("Path"), tr("Size"), tr("Modified")});
    m_resultsTable->horizontalHeader()->setStretchLastSection(true);
    m_resultsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultsTable->setContextMenuPolicy(Qt::CustomContextMenu);
    m_resultsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    mainLayout->addWidget(m_resultsTable);

    // Status
    m_statusLabel = new QLabel(tr("Ready."));
    mainLayout->addWidget(m_statusLabel);

    connect(m_searchBtn, &QPushButton::clicked, this, &FileSearchDialog::startSearch);
    connect(m_stopBtn, &QPushButton::clicked, this, &FileSearchDialog::stopSearch);
    connect(m_resultsTable, &QTableWidget::cellDoubleClicked, this, &FileSearchDialog::openSelected);
    connect(m_resultsTable, &QTableWidget::customContextMenuRequested, [=](const QPoint &pos) {
        QMenu menu;
        menu.addAction(tr("Open"), this, &FileSearchDialog::openSelected);
        menu.addAction(tr("Open containing folder"), this, &FileSearchDialog::openContainingFolder);
        menu.addAction(tr("Copy path"), [=]() {
            auto item = m_resultsTable->item(m_resultsTable->currentRow(), 1);
            if (item) QApplication::clipboard()->setText(item->text());
        });
        menu.exec(m_resultsTable->mapToGlobal(pos));
    });
}

void FileSearchDialog::startSearch()
{
    if (m_namePattern->text().isEmpty() && m_contentPattern->text().isEmpty()) {
        QMessageBox::warning(this, tr("Search"), tr("Enter a name or content pattern."));
        return;
    }
    m_resultsTable->setRowCount(0);
    m_searching = true;
    m_searchBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_statusLabel->setText(tr("Searching..."));

    m_worker = new SearchWorker;
    m_workerThread = new QThread(this);
    m_worker->moveToThread(m_workerThread);

    qint64 sizeVal = m_sizeValue->text().toLongLong();
    int unit = m_sizeUnit->currentIndex();
    for (int i = 0; i < unit; i++) sizeVal *= 1024;

    m_worker->setPattern(m_namePattern->text(), m_contentPattern->text(),
                         m_regexCheck->isChecked(), m_caseCheck->isChecked(),
                         m_startDir->text(), m_subdirCheck->isChecked(),
                         m_sizeCombo->currentIndex(), sizeVal);

    connect(m_workerThread, &QThread::started, m_worker, &SearchWorker::doSearch);
    connect(m_worker, &SearchWorker::resultFound, this, &FileSearchDialog::onResultFound);
    connect(m_worker, &SearchWorker::searchFinished, this, &FileSearchDialog::onSearchFinished);
    connect(m_worker, &SearchWorker::searchFinished, m_workerThread, &QThread::quit);
    connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

    m_workerThread->start();
}

void FileSearchDialog::stopSearch()
{
    // QPointer: null after the worker's deleteLater, e.g. when a previous
    // search already completed.
    if (m_worker)
        m_worker->m_stop = true;
}

void FileSearchDialog::onResultFound(const QString &fileName, const QString &path,
                                     qint64 size, const QDateTime &modified)
{
    // Hard cap: an unbounded table would eat memory and freeze the GUI.
    if (m_resultsTable->rowCount() >= MAX_RESULTS) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            m_statusLabel->setText(tr("Result limit (%1) reached — refine the search.").arg(MAX_RESULTS));
            stopSearch();
        }
        return;
    }
    int row = m_resultsTable->rowCount();
    m_resultsTable->insertRow(row);
    m_resultsTable->setItem(row, 0, new QTableWidgetItem(fileName));
    m_resultsTable->setItem(row, 1, new QTableWidgetItem(path));
    m_resultsTable->setItem(row, 2, new QTableWidgetItem(
        size >= 1024*1024 ? QString::number(size/1024/1024.0, 'f', 1) + " MB" :
        size >= 1024 ? QString::number(size/1024.0, 'f', 1) + " KB" :
        QString::number(size) + " B"));
    m_resultsTable->setItem(row, 3, new QTableWidgetItem(modified.toString("yyyy-MM-dd hh:mm")));
    if ((row + 1) % 10 == 0)  // throttle label updates for huge result sets
        m_statusLabel->setText(tr("Found %1 files...").arg(row + 1));
}

void FileSearchDialog::onSearchFinished()
{
    m_searching = false;
    m_searchBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);
    m_statusLabel->setText(tr("Found %1 files.").arg(m_resultsTable->rowCount()));
}

void FileSearchDialog::openSelected()
{
    int row = m_resultsTable->currentRow();
    if (row < 0) return;
    QString path = m_resultsTable->item(row, 1)->text();
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void FileSearchDialog::openContainingFolder()
{
    int row = m_resultsTable->currentRow();
    if (row < 0) return;
    QString path = m_resultsTable->item(row, 1)->text();
    QProcess::startDetached("xdg-open", {QFileInfo(path).absolutePath()});
}

// SearchWorker
void SearchWorker::setPattern(const QString &namePattern, const QString &contentPattern,
                               bool regex, bool caseSensitive, const QString &startDir,
                               bool subdirs, int sizeFilterMode, qint64 sizeFilterValue)
{
    // Compile the name pattern once; it is matched against every file below.
    m_hasName = !namePattern.isEmpty();
    if (m_hasName) {
        m_nameRe = regex
            ? QRegularExpression(namePattern,
                  caseSensitive ? QRegularExpression::NoPatternOption
                                : QRegularExpression::CaseInsensitiveOption)
            : QRegularExpression::fromWildcard(namePattern,
                  caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive);
    }

    // Prepare the content term once (lowercased up-front if needed).
    m_hasContent = !contentPattern.isEmpty();
    m_contentTerm = caseSensitive ? contentPattern.toUtf8()
                                  : contentPattern.toLower().toUtf8();

    m_startDir = startDir;
    m_subdirs = subdirs;
    m_sizeFilterMode = sizeFilterMode;
    m_sizeFilterValue = sizeFilterValue;
    m_stop = false;
    m_visited.clear();
}

void SearchWorker::doSearch()
{
    searchDir(m_startDir);
    emit searchFinished();
}

void SearchWorker::searchDir(const QString &dir)
{
    if (m_stop) return;

    QString canon = QFileInfo(dir).canonicalFilePath();
    if (!canon.isEmpty()) {
        if (m_visited.contains(canon)) return;  // symlink loop guard
        m_visited.insert(canon);
    }

    QDir d(dir);
    QStringList entries = d.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        if (m_stop) return;
        QString path = d.absoluteFilePath(entry);
        QFileInfo fi(path);
        if (fi.isDir() && m_subdirs) {
            searchDir(path);
        } else if (fi.isFile()) {
            if (matches(fi)) {
                emit resultFound(fi.fileName(), path, fi.size(), fi.lastModified());
            }
        }
    }
}

bool SearchWorker::matches(const QFileInfo &fi)
{
    // Name match (precompiled in setPattern)
    if (m_hasName && !m_nameRe.match(fi.fileName()).hasMatch())
        return false;

    // Content match — read in chunks to avoid loading huge files into memory.
    // The search term was lowercased once in setPattern, so the case-insensitive
    // branch only needs one lowercase copy of each chunk.
    if (m_hasContent) {
        QFile f(fi.filePath());
        if (!f.open(QIODevice::ReadOnly)) return false;

        QByteArray buf(1024 * 1024, Qt::Uninitialized);  // 1 MB chunks
        QByteArray overlap;  // tail of previous chunk for cross-boundary matches
        bool found = false;
        qint64 n;
        while ((n = f.read(buf.data(), buf.size())) > 0) {
            QByteArray combined = overlap + buf.left(n);
            if (combined.contains(m_contentTerm)) { found = true; break; }
            overlap = combined.right(qMin<qsizetype>(combined.size(), m_contentTerm.size()));
            if (m_stop) break;
        }
        if (!found) return false;
    }

    // Size filter
    if (m_sizeFilterMode > 0) {
        qint64 s = fi.size();
        if (m_sizeFilterMode == 1 && s <= m_sizeFilterValue) return false;
        if (m_sizeFilterMode == 2 && s >= m_sizeFilterValue) return false;
        if (m_sizeFilterMode == 3 && s != m_sizeFilterValue) return false;
    }
    return true;
}
