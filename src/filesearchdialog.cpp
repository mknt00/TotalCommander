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
#include <QRegExp>

FileSearchDialog::FileSearchDialog(const QString &startDir, QWidget *parent)
    : QDialog(parent), m_searching(false)
{
    setWindowTitle(tr("File Search"));
    setMinimumSize(800, 500);
    resize(900, 600);
    setupUI();
}

FileSearchDialog::~FileSearchDialog()
{
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        m_workerThread->wait();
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
    m_startDir = new QLineEdit(m_startDir);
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
    m_worker->m_stop = true;
}

void FileSearchDialog::onResultFound(const QString &path, qint64 size, const QDateTime &modified)
{
    int row = m_resultsTable->rowCount();
    m_resultsTable->insertRow(row);
    QFileInfo fi(path);
    m_resultsTable->setItem(row, 0, new QTableWidgetItem(fi.fileName()));
    m_resultsTable->setItem(row, 1, new QTableWidgetItem(path));
    m_resultsTable->setItem(row, 2, new QTableWidgetItem(
        size >= 1024*1024 ? QString::number(size/1024/1024.0, 'f', 1) + " MB" :
        size >= 1024 ? QString::number(size/1024.0, 'f', 1) + " KB" :
        QString::number(size) + " B"));
    m_resultsTable->setItem(row, 3, new QTableWidgetItem(modified.toString("yyyy-MM-dd hh:mm")));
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
    m_namePattern = namePattern;
    m_contentPattern = contentPattern;
    m_regex = regex;
    m_caseSensitive = caseSensitive;
    m_startDir = startDir;
    m_subdirs = subdirs;
    m_sizeFilterMode = sizeFilterMode;
    m_sizeFilterValue = sizeFilterValue;
    m_stop = false;
}

void SearchWorker::doSearch()
{
    searchDir(m_startDir);
    emit searchFinished();
}

void SearchWorker::searchDir(const QString &dir)
{
    if (m_stop) return;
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
                emit resultFound(path, fi.size(), fi.lastModified());
            }
        }
    }
}

bool SearchWorker::matches(const QFileInfo &fi)
{
    // Name match
    if (!m_namePattern.isEmpty()) {
        QRegExp re;
        if (m_regex) {
            re = QRegExp(m_namePattern, m_caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive);
        } else {
            re = QRegExp(m_namePattern, m_caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive,
                         QRegExp::Wildcard);
        }
        if (!re.exactMatch(fi.fileName())) return false;
    }
    // Content match — read in chunks to avoid loading huge files into memory
    if (!m_contentPattern.isEmpty()) {
        QFile f(fi.filePath());
        if (f.open(QIODevice::ReadOnly)) {
            QByteArray searchTerm = m_contentPattern.toUtf8();
            QByteArray buf;
            buf.resize(1024 * 1024); // 1 MB chunks
            QByteArray overlap; // keep a bit of previous chunk for cross-boundary matches
            bool found = false;
            qint64 n;
            while ((n = f.read(buf.data(), buf.size())) > 0) {
                QByteArray chunk = buf.left(n);
                QByteArray combined = overlap + chunk;
                if (m_caseSensitive) {
                    if (combined.contains(searchTerm)) { found = true; break; }
                } else {
                    if (combined.toLower().contains(searchTerm.toLower())) { found = true; break; }
                }
                // Keep the tail (searchTerm length) for cross-boundary matches
                overlap = chunk.right(qMin<qint64>(chunk.size(), searchTerm.size()));
                if (m_stop) break;
            }
            if (!found) return false;
        } else return false;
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
