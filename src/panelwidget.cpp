#include "panelwidget.h"
#include "filesystemmanager.h"
#include <QDir>
#include <QHeaderView>
#include <QApplication>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QMessageBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QToolBar>
#include <QFileInfo>
#include <QDateTime>
#include <QIcon>
#include <QPixmap>
#include <QColor>
#include <QStyle>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QStandardPaths>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>

// Custom delegate for color-coded file names only
// Does NOT paint over columns 1-3 (Size, Type, Date) - lets QFileSystemModel handle those
class FileItemDelegate : public QStyledItemDelegate
{
public:
    FileItemDelegate(PanelWidget *panel) : QStyledItemDelegate(panel), m_panel(panel) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        // Only handle color for column 0 (Name column)
        // Let QFileSystemModel handle columns 1-3 (Size, Type, Date) natively
        if (index.column() == 0) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);

            // Get file path
            QFileInfo fileInfo = m_panel->getFileInfoForIndex(index);

            // Apply color based on file type
            QColor textColor = m_panel->getFileColor(fileInfo.absoluteFilePath());
            if (option.state & QStyle::State_Selected) {
                opt.palette.setColor(QPalette::Text, option.palette.highlightedText().color());
            } else {
                opt.palette.setColor(QPalette::Text, textColor);
            }

            // Draw with color applied
            QStyledItemDelegate::paint(painter, opt, index);
        } else {
            // For columns 1-3, draw normally without extra painting
            QStyledItemDelegate::paint(painter, option, index);
        }
    }

private:
    PanelWidget *m_panel;
};

PanelWidget::PanelWidget(QWidget *parent)
    : QWidget(parent)
    , m_fileSystemManager(new FileSystemManager(this))
    , m_showHiddenFiles(false)
    , m_cutMode(false)
{
    setupUI();
    setupConnections();
    setupContextMenu();
    setupToolBar();
    setupColumnHeaders();
    setupFileIcons();
    setupFileColorCoding();
    setupItemDelegate();

    // Set initial directory to home
    setDirectory(QDir::homePath());
}

PanelWidget::~PanelWidget()
{
}

void PanelWidget::setupUI()
{
    m_fileModel = new QFileSystemModel(this);
    m_fileModel->setRootPath(QDir::rootPath());
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);

    m_fileView = new QTreeView(this);
    m_fileView->setModel(m_fileModel);
    m_fileView->setRootIndex(m_fileModel->index(QDir::homePath()));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileView->setHeaderHidden(false);
    m_fileView->setSortingEnabled(true);
    m_fileView->setIndentation(15);
    m_fileView->setSelectionMode(QAbstractItemView::ExtendedSelection);

    // Set column widths
    m_fileView->setColumnWidth(0, 220);
    m_fileView->setColumnWidth(1, 80);
    m_fileView->setColumnWidth(2, 80);
    m_fileView->setColumnWidth(3, 100);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->addWidget(m_pathEdit);
    m_layout->addWidget(m_fileView);

    setLayout(m_layout);
}

void PanelWidget::setupItemDelegate()
{
    FileItemDelegate *delegate = new FileItemDelegate(this);
    m_fileView->setItemDelegate(delegate);
}

void PanelWidget::setupColumnHeaders()
{
    m_fileModel->setHeaderData(0, Qt::Horizontal, tr("Name"));
    m_fileModel->setHeaderData(1, Qt::Horizontal, tr("Size"));
    m_fileModel->setHeaderData(2, Qt::Horizontal, tr("Type"));
    m_fileModel->setHeaderData(3, Qt::Horizontal, tr("Date"));

    m_fileView->header()->setSectionResizeMode(QHeaderView::Interactive);
    m_fileView->header()->setStretchLastSection(true);
}

void PanelWidget::setupFileIcons()
{
    // Use system icons for file types
    m_fileIcons["directory"] = style()->standardIcon(QStyle::SP_DirIcon);
    m_fileIcons["file"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["image"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["document"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["archive"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["executable"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["audio"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["video"] = style()->standardIcon(QStyle::SP_FileIcon);
    m_fileIcons["code"] = style()->standardIcon(QStyle::SP_FileIcon);
}

void PanelWidget::setupFileColorCoding()
{
    // Color coding for different file types
    m_fileTypeColors["directory"] = QColor(70, 150, 255);
    m_fileTypeColors["image"] = QColor(255, 160, 60);
    m_fileTypeColors["document"] = QColor(60, 220, 140);
    m_fileTypeColors["archive"] = QColor(255, 80, 160);
    m_fileTypeColors["executable"] = QColor(160, 80, 240);
    m_fileTypeColors["audio"] = QColor(255, 190, 70);
    m_fileTypeColors["video"] = QColor(70, 230, 230);
    m_fileTypeColors["code"] = QColor(180, 240, 80);
    m_fileTypeColors["file"] = QColor(180, 180, 180);
}

void PanelWidget::setupConnections()
{
    connect(m_fileView, &QTreeView::doubleClicked, this, &PanelWidget::onItemDoubleClicked);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, [=]() {
        onDirectoryChanged(m_pathEdit->text());
    });
    connect(m_fileView, &QTreeView::customContextMenuRequested, this, &PanelWidget::onContextMenuRequested);
}

void PanelWidget::setupContextMenu()
{
    m_contextMenu = new QMenu(this);

    m_copyAction = m_contextMenu->addAction(tr("Copy"));
    m_copyAction->setShortcut(QKeySequence::Copy);
    m_moveAction = m_contextMenu->addAction(tr("Cut"));
    m_moveAction->setShortcut(QKeySequence::Cut);
    m_deleteAction = m_contextMenu->addAction(tr("Delete"));
    m_deleteAction->setShortcut(QKeySequence::Delete);
    m_contextMenu->addSeparator();
    m_createDirAction = m_contextMenu->addAction(tr("New Directory"));
    m_contextMenu->addSeparator();
    m_sortByNameAction = m_contextMenu->addAction(tr("Sort by Name"));
    m_sortBySizeAction = m_contextMenu->addAction(tr("Sort by Size"));
    m_sortByTypeAction = m_contextMenu->addAction(tr("Sort by Type"));
    m_sortByDateAction = m_contextMenu->addAction(tr("Sort by Date"));
    m_contextMenu->addSeparator();
    m_toggleHiddenAction = m_contextMenu->addAction(tr("Toggle Hidden Files"));
    m_refreshAction = m_contextMenu->addAction(tr("Refresh"));

    connect(m_copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(m_moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(m_deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(m_createDirAction, &QAction::triggered, this, &PanelWidget::createDirectory);
    connect(m_sortByNameAction, &QAction::triggered, this, &PanelWidget::sortByName);
    connect(m_sortBySizeAction, &QAction::triggered, this, &PanelWidget::sortBySize);
    connect(m_sortByTypeAction, &QAction::triggered, this, &PanelWidget::sortByType);
    connect(m_sortByDateAction, &QAction::triggered, this, &PanelWidget::sortByDate);
    connect(m_toggleHiddenAction, &QAction::triggered, this, &PanelWidget::toggleHiddenFiles);
    connect(m_refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
}

void PanelWidget::setupToolBar()
{
    m_toolBar = new QToolBar(this);
    m_toolBar->setWindowTitle(tr("Panel Toolbar"));

    // Add navigation arrows
    m_backAction = m_toolBar->addAction(tr("◀"));
    m_backAction->setToolTip(tr("Go back"));

    m_forwardAction = m_toolBar->addAction(tr("▶"));
    m_forwardAction->setToolTip(tr("Go forward"));

    m_toolBar->addSeparator();

    QAction *copyAction = m_toolBar->addAction(tr("Copy"));
    copyAction->setToolTip(tr("Copy"));

    QAction *moveAction = m_toolBar->addAction(tr("Cut"));
    moveAction->setToolTip(tr("Cut"));

    QAction *deleteAction = m_toolBar->addAction(tr("Delete"));
    deleteAction->setToolTip(tr("Delete"));

    QAction *refreshAction = m_toolBar->addAction(tr("Refresh"));
    refreshAction->setToolTip(tr("Refresh"));

    connect(m_backAction, &QAction::triggered, this, &PanelWidget::navigateBack);
    connect(m_forwardAction, &QAction::triggered, this, &PanelWidget::navigateForward);
    connect(copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);

    m_layout->insertWidget(0, m_toolBar);
}

void PanelWidget::onDirectoryChanged(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        addNavigationHistory(path);
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
    }
}

void PanelWidget::onItemDoubleClicked(const QModelIndex &index)
{
    QString path = m_fileModel->filePath(index);
    if (m_fileModel->isDir(index)) {
        setDirectory(path);
    } else {
        emit fileActivated(path);
    }
}

void PanelWidget::onItemActivated(const QModelIndex &index)
{
}

void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

QFileInfo PanelWidget::getFileInfoForIndex(const QModelIndex &index) const
{
    if (!index.isValid())
        return QFileInfo();
    return m_fileModel->fileInfo(index);
}

void PanelWidget::copySelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    m_clipboardPaths.clear();
    m_cutMode = false;

    for (const QModelIndex &idx : selected) {
        m_clipboardPaths.append(m_fileModel->filePath(idx));
    }

    // Store in system clipboard
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths) {
        urls.append(QUrl::fromLocalFile(path));
    }
    mimeData->setUrls(urls);
    clipboard->setMimeData(mimeData);

    m_statusMessage = tr("Copied %1 file(s)").arg(m_clipboardPaths.size());
}

void PanelWidget::moveSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    m_clipboardPaths.clear();
    m_cutMode = true;

    for (const QModelIndex &idx : selected) {
        m_clipboardPaths.append(m_fileModel->filePath(idx));
    }

    // Store in system clipboard
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths) {
        urls.append(QUrl::fromLocalFile(path));
    }
    mimeData->setUrls(urls);
    clipboard->setMimeData(mimeData);

    m_statusMessage = tr("Cut %1 file(s)").arg(m_clipboardPaths.size());
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QStringList paths;
    for (const QModelIndex &idx : selected) {
        paths.append(m_fileModel->filePath(idx));
    }

    QString msg = tr("Delete %1 file(s)?").arg(paths.size());
    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Delete"), msg,
                                                              QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) return;

    for (const QString &path : paths) {
        QFileInfo fi(path);
        if (fi.isDir()) {
            QDir dir(path);
            dir.removeRecursively();
        } else {
            QFile::remove(path);
        }
    }

    refreshDirectory();
    m_statusMessage = tr("Deleted %1 file(s)").arg(paths.size());
}

void PanelWidget::createDirectory()
{
    bool ok;
    QString directoryName = QInputDialog::getText(this, tr("Create Directory"),
                                                tr("Directory name:"), QLineEdit::Normal,
                                                QString(), &ok);
    if (ok && !directoryName.isEmpty()) {
        QString currentPath = currentDirectory();
        QString fullPath = QDir(currentPath).absoluteFilePath(directoryName);
        if (m_fileSystemManager->createDirectory(fullPath)) {
            refreshDirectory();
        } else {
            QMessageBox::warning(this, tr("Create Directory"), tr("Failed to create directory"));
        }
    }
}

void PanelWidget::refreshDirectory()
{
    QString currentPath = currentDirectory();
    setDirectory(currentPath);
}

void PanelWidget::navigateBack()
{
    if (canNavigateBack()) {
        // Pop current directory (the top is the current dir)
        m_navigationBackHistory.pop();
        QString path = m_navigationBackHistory.top();
        m_navigationForwardHistory.push(currentDirectory());
        setDirectory(path);
    }
}

void PanelWidget::navigateForward()
{
    if (canNavigateForward()) {
        QString path = m_navigationForwardHistory.pop();
        m_navigationBackHistory.push(currentDirectory());
        setDirectory(path);
    }
}

void PanelWidget::sortByName()
{
    m_fileView->sortByColumn(0, Qt::AscendingOrder);
}

void PanelWidget::sortBySize()
{
    m_fileView->sortByColumn(1, Qt::AscendingOrder);
}

void PanelWidget::sortByType()
{
    m_fileView->sortByColumn(2, Qt::AscendingOrder);
}

void PanelWidget::sortByDate()
{
    m_fileView->sortByColumn(3, Qt::AscendingOrder);
}

void PanelWidget::toggleHiddenFiles()
{
    m_showHiddenFiles = !m_showHiddenFiles;
    m_fileModel->setFilter(m_showHiddenFiles ?
        QDir::AllEntries | QDir::NoDotAndDotDot :
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
}

void PanelWidget::addNavigationHistory(const QString &path)
{
    if (m_navigationBackHistory.isEmpty() || m_navigationBackHistory.top() != path) {
        m_navigationBackHistory.push(path);
    }
    // Clear forward history when navigating to a new directory
    m_navigationForwardHistory.clear();
}

bool PanelWidget::canNavigateBack()
{
    return m_navigationBackHistory.size() > 1;
}

bool PanelWidget::canNavigateForward()
{
    return !m_navigationForwardHistory.isEmpty();
}

void PanelWidget::setDirectory(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
    }
}

QString PanelWidget::currentDirectory() const
{
    return m_pathEdit->text();
}

QStringList PanelWidget::getClipboardPaths() const
{
    return m_clipboardPaths;
}

bool PanelWidget::isCutMode() const
{
    return m_cutMode;
}

void PanelWidget::clearClipboard()
{
    m_clipboardPaths.clear();
    m_cutMode = false;
}

QIcon PanelWidget::getFileIcon(const QString &filePath)
{
    QFileInfo fileInfo(filePath);
    QString extension = fileInfo.suffix().toLower();

    if (fileInfo.isDir()) {
        return m_fileIcons["directory"];
    }

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp") {
        return m_fileIcons["image"];
    } else if (extension == "pdf" || extension == "doc" || extension == "docx" || extension == "txt" || extension == "rtf") {
        return m_fileIcons["document"];
    } else if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar") {
        return m_fileIcons["archive"];
    } else if (extension == "sh" || extension == "exe" || extension == "bin") {
        return m_fileIcons["executable"];
    } else if (extension == "mp3" || extension == "wav" || extension == "ogg") {
        return m_fileIcons["audio"];
    } else if (extension == "mp4" || extension == "avi" || extension == "mkv") {
        return m_fileIcons["video"];
    } else if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js") {
        return m_fileIcons["code"];
    } else {
        return m_fileIcons["file"];
    }
}

QColor PanelWidget::getFileColor(const QString &filePath)
{
    QFileInfo fileInfo(filePath);

    if (fileInfo.isDir()) {
        return m_fileTypeColors["directory"];
    }

    QString extension = fileInfo.suffix().toLower();

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp") {
        return m_fileTypeColors["image"];
    } else if (extension == "pdf" || extension == "doc" || extension == "docx" || extension == "txt" || extension == "rtf") {
        return m_fileTypeColors["document"];
    } else if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar") {
        return m_fileTypeColors["archive"];
    } else if (extension == "sh" || extension == "exe" || extension == "bin") {
        return m_fileTypeColors["executable"];
    } else if (extension == "mp3" || extension == "wav" || extension == "ogg") {
        return m_fileTypeColors["audio"];
    } else if (extension == "mp4" || extension == "avi" || extension == "mkv") {
        return m_fileTypeColors["video"];
    } else if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js") {
        return m_fileTypeColors["code"];
    } else {
        return m_fileTypeColors["file"];
    }
}

QString PanelWidget::getFileType(const QString &filePath)
{
    QFileInfo fileInfo(filePath);

    if (fileInfo.isDir()) {
        return tr("Directory");
    }

    QString extension = fileInfo.suffix().toLower();

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp") {
        return tr("Image");
    } else if (extension == "pdf") {
        return tr("PDF");
    } else if (extension == "doc" || extension == "docx") {
        return tr("Document");
    } else if (extension == "txt") {
        return tr("Text");
    } else if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar") {
        return tr("Archive");
    } else if (extension == "sh" || extension == "exe" || extension == "bin") {
        return tr("Executable");
    } else if (extension == "mp3" || extension == "wav" || extension == "ogg") {
        return tr("Audio");
    } else if (extension == "mp4" || extension == "avi" || extension == "mkv") {
        return tr("Video");
    } else if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js") {
        return tr("Code");
    } else {
        return tr("File");
    }
}

QString PanelWidget::getFormattedFileSize(qint64 size)
{
    if (size < 1024) {
        return QString::number(size) + " B";
    } else if (size < 1024 * 1024) {
        return QString::number(size / 1024.0, 'f', 1) + " KB";
    } else if (size < 1024 * 1024 * 1024) {
        return QString::number(size / (1024.0 * 1024.0), 'f', 1) + " MB";
    } else {
        return QString::number(size / (1024.0 * 1024.0 * 1024.0), 'f', 1) + " GB";
    }
}

QString PanelWidget::getFormattedDateTime(const QDateTime &dateTime)
{
    return dateTime.toString("yyyy-MM-dd hh:mm:ss");
}