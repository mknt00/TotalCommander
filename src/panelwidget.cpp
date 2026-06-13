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
#include <QIcon>

// Custom delegate for enhanced file listing
class FileItemDelegate : public QStyledItemDelegate
{
public:
    FileItemDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        // Get the file path from the model
        QString filePath = index.data(Qt::UserRole + 1).toString();

        // Get file info
        QFileInfo fileInfo(filePath);

        // Draw background
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, option.palette.highlight());
        } else {
            painter->fillRect(option.rect, option.palette.base());
        }

        // Draw icon
        QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        QRect iconRect = option.rect.adjusted(2, 2, -2, -2);
        icon.paint(painter, iconRect, Qt::AlignLeft | Qt::AlignVCenter);

        // Draw text with better spacing to avoid overlap
        QRect textRect = option.rect.adjusted(25, 0, -5, 0);  // Reduced right margin to prevent overlap
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, index.data(Qt::DisplayRole).toString());

        // Draw additional columns for size, type, and date
        if (index.column() >= 1) {
            painter->setPen(option.palette.text().color());
            QString text;
            switch (index.column()) {
            case 1: // Size column
                if (fileInfo.isDir()) {
                    text = tr("Directory");
                } else {
                    qint64 size = fileInfo.size();
                    if (size < 1024) {
                        text = QString::number(size) + " B";
                    } else if (size < 1024 * 1024) {
                        text = QString::number(size / 1024.0, 'f', 1) + " KB";
                    } else if (size < 1024 * 1024 * 1024) {
                        text = QString::number(size / (1024.0 * 1024.0), 'f', 1) + " MB";
                    } else {
                        text = QString::number(size / (1024.0 * 1024.0 * 1024.0), 'f', 1) + " GB";
                    }
                }
                break;
            case 2: // Type column
                if (fileInfo.isDir()) {
                    text = tr("Directory");
                } else {
                    QString extension = fileInfo.suffix().toLower();
                    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp") {
                        text = tr("Image");
                    } else if (extension == "pdf") {
                        text = tr("PDF");
                    } else if (extension == "doc" || extension == "docx") {
                        text = tr("Document");
                    } else if (extension == "txt") {
                        text = tr("Text");
                    } else if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar") {
                        text = tr("Archive");
                    } else if (extension == "sh" || extension == "exe" || extension == "bin") {
                        text = tr("Executable");
                    } else if (extension == "mp3" || extension == "wav" || extension == "ogg") {
                        text = tr("Audio");
                    } else if (extension == "mp4" || extension == "avi" || extension == "mkv") {
                        text = tr("Video");
                    } else {
                        text = tr("File");
                    }
                }
                break;
            case 3: // Date column
                text = fileInfo.lastModified().toString("yyyy-MM-dd");
                break;
            }
            // Use right-aligned text with reduced padding to prevent overlap
            painter->drawText(option.rect.adjusted(25, 0, -5, 0), Qt::AlignRight | Qt::AlignVCenter, text);
        }
    }
};

PanelWidget::PanelWidget(QWidget *parent)
    : QWidget(parent)
    , m_fileSystemManager(new FileSystemManager(this))
    , m_showHiddenFiles(false)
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

    m_fileView = new QTreeView(this);
    m_fileView->setModel(m_fileModel);
    m_fileView->setRootIndex(m_fileModel->index(QDir::homePath()));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileView->setHeaderHidden(false);
    m_fileView->setSortingEnabled(true);
    m_fileView->setIndentation(15); // Better indentation for tree view

    // Set column widths - with better spacing to prevent overlap
    m_fileView->setColumnWidth(0, 200); // Name column
    m_fileView->setColumnWidth(1, 80); // Size column
    m_fileView->setColumnWidth(2, 80); // Type column
    m_fileView->setColumnWidth(3, 120); // Date column

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());

    m_layout = new QVBoxLayout(this);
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
    // Set headers for the columns
    m_fileModel->setHeaderData(0, Qt::Horizontal, tr("Name"));
    m_fileModel->setHeaderData(1, Qt::Horizontal, tr("Size"));
    m_fileModel->setHeaderData(2, Qt::Horizontal, tr("Type"));
    m_fileModel->setHeaderData(3, Qt::Horizontal, tr("Date"));

    // Set headers to be more compact
    m_fileView->header()->setSectionResizeMode(QHeaderView::Stretch);
    m_fileView->header()->setStretchLastSection(false);
}

void PanelWidget::setupFileIcons()
{
    // Set up icons for common file types - using system icons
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
    // Set up color coding for different file types
    m_fileTypeColors["directory"] = QColor(100, 180, 255);  // Blue for directories
    m_fileTypeColors["image"] = QColor(255, 180, 100);          // Orange for images
    m_fileTypeColors["document"] = QColor(100, 255, 180); // Green for documents
    m_fileTypeColors["archive"] = QColor(255, 100, 180);        // Pink for archives
    m_fileTypeColors["executable"] = QColor(180, 100, 255);   // Purple for executables
    m_fileTypeColors["audio"] = QColor(255, 200, 100);     // Yellow for audio
    m_fileTypeColors["video"] = QColor(100, 255, 255);    // Cyan for video
    m_fileTypeColors["code"] = QColor(200, 255, 100);  // Light green for code
    m_fileTypeColors["file"] = QColor(200, 200, 200);              // Gray for regular files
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
    m_moveAction = m_contextMenu->addAction(tr("Move"));
    m_deleteAction = m_contextMenu->addAction(tr("Delete"));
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
    m_backAction = m_toolBar->addAction(tr("Back"));
    m_backAction->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    m_backAction->setToolTip(tr("Go back"));

    m_forwardAction = m_toolBar->addAction(tr("Forward"));
    m_forwardAction->setIcon(style()->standardIcon(QStyle::SP_ArrowForward));
    m_forwardAction->setToolTip(tr("Go forward"));

    m_toolBar->addSeparator();

    QAction *copyAction = m_toolBar->addAction(tr("Copy"));
    copyAction->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    copyAction->setToolTip(tr("Copy"));

    QAction *moveAction = m_toolBar->addAction(tr("Move"));
    moveAction->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    moveAction->setToolTip(tr("Move"));

    QAction *deleteAction = m_toolBar->addAction(tr("Delete"));
    deleteAction->setIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));
    deleteAction->setToolTip(tr("Delete"));

    QAction *refreshAction = m_toolBar->addAction(tr("Refresh"));
    refreshAction->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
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
    // This function is called when an item is activated (single-clicked)
    // but we don't need specific implementation for now
}

void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

void PanelWidget::copySelected()
{
    // Implementation for copy operation
    // This would get the selected files and copy them
    QMessageBox::information(this, tr("Copy"), tr("Copy functionality not implemented yet"));
}

void PanelWidget::moveSelected()
{
    // Implementation for move operation
    // This would get the selected files and move them
    QMessageBox::information(this, tr("Move"), tr("Move functionality not implemented yet"));
}

void PanelWidget::deleteSelected()
{
    // Implementation for delete operation
    // This would get the selected files and delete them
    QMessageBox::information(this, tr("Delete"), tr("Delete functionality not implemented yet"));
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
            QMessageBox::information(this, tr("Create Directory"), tr("Directory created successfully"));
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
        QString path = m_navigationBackHistory.pop();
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
    m_fileModel->setFilter(m_showHiddenFiles ? QDir::AllEntries : QDir::AllEntries | QDir::Hidden);
}

void PanelWidget::addNavigationHistory(const QString &path)
{
    m_navigationBackHistory.push(path);
    // Clear forward history when going to a new directory
    while (!m_navigationForwardHistory.isEmpty()) {
        m_navigationForwardHistory.pop();
    }
}

bool PanelWidget::canNavigateBack()
{
    return !m_navigationBackHistory.isEmpty() && m_navigationBackHistory.size() > 1;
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

QIcon PanelWidget::getFileIcon(const QString &filePath)
{
    QFileInfo fileInfo(filePath);
    QString fileName = fileInfo.fileName();

    // Check file extension to determine icon
    QString extension = fileInfo.suffix().toLower();

    if (fileInfo.isDir()) {
        return m_fileIcons["directory"];
    }

    // Determine file type based on extension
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
    QString fileName = fileInfo.fileName();

    if (fileInfo.isDir()) {
        return m_fileTypeColors["directory"];
    }

    // Determine file type based on extension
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