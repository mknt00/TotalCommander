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
#include <QProcess>
#include <QStyleFactory>
#include <QAbstractButton>

// Custom delegate for color-coded file names only
class FileItemDelegate : public QStyledItemDelegate
{
public:
    FileItemDelegate(PanelWidget *panel) : QStyledItemDelegate(panel), m_panel(panel) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (index.column() == 0) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);

            QFileInfo fileInfo = m_panel->getFileInfoForIndex(index);
            QColor textColor = m_panel->getFileColor(fileInfo.absoluteFilePath());

            if (option.state & QStyle::State_Selected) {
                // Draw selection background with rounded look
                QColor selBg = QColor(0, 120, 215);
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->setBrush(selBg);
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(option.rect.adjusted(2, 1, -2, -1), 4, 4);
                painter->restore();
                opt.palette.setColor(QPalette::Text, Qt::white);
            } else {
                // Alternating row colors (macOS style - subtle alternating)
                if (option.features & QStyleOptionViewItem::Alternate) {
                    painter->fillRect(option.rect, QColor(245, 246, 247));
                }
                opt.palette.setColor(QPalette::Text, textColor);
            }

            // Draw icon
            QIcon icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
            if (!icon.isNull()) {
                int iconSize = 20;
                QRect iconRect(option.rect.x() + 6, option.rect.y() + (option.rect.height() - iconSize) / 2, iconSize, iconSize);
                icon.paint(painter, iconRect);
            }

            // Draw file name text
            QFont font = opt.font;
            if (fileInfo.isDir()) {
                font.setBold(true);
            }
            painter->setFont(font);

            QRect textRect = option.rect.adjusted(32, 0, -4, 0);
            QString text = index.data(Qt::DisplayRole).toString();
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);

        } else {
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
    QString home = QDir::homePath();
    m_fileModel->setRootPath(home);
    m_fileView->setRootIndex(m_fileModel->index(home));
    m_pathEdit->setText(home);
    // Initialize navigation history
    m_navigationBackHistory.push(home);
}

PanelWidget::~PanelWidget()
{
}

void PanelWidget::setupUI()
{
    m_fileModel = new QFileSystemModel(this);
    m_fileModel->setRootPath(QDir::rootPath());
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_fileModel->setResolveSymlinks(true);

    m_fileView = new QTreeView(this);
    m_fileView->setModel(m_fileModel);
    m_fileView->setRootIndex(m_fileModel->index(QDir::homePath()));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileView->setHeaderHidden(false);
    m_fileView->setSortingEnabled(true);
    m_fileView->setIndentation(15);
    m_fileView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_fileView->setAlternatingRowColors(true);
    m_fileView->setAnimated(true);
    m_fileView->setAllColumnsShowFocus(true);

    // macOS style: no grid lines
    // macOS style - clean look

    // Set column widths
    m_fileView->setColumnWidth(0, 260);
    m_fileView->setColumnWidth(1, 90);
    m_fileView->setColumnWidth(2, 90);
    m_fileView->setColumnWidth(3, 130);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());
    m_pathEdit->setStyleSheet(
        "QLineEdit {"
        "  border: 1px solid #d0d0d0;"
        "  border-radius: 4px;"
        "  padding: 4px 8px;"
        "  background: white;"
        "  font-size: 13px;"
        "}"
    );

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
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
    m_fileModel->setHeaderData(3, Qt::Horizontal, tr("Date Modified"));

    QHeaderView *header = m_fileView->header();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(true);
    header->setStyleSheet(
        "QHeaderView::section {"
        "  background: #f0f0f0;"
        "  color: #555;"
        "  padding: 4px 8px;"
        "  border: none;"
        "  border-bottom: 1px solid #d0d0d0;"
        "  font-weight: normal;"
        "  font-size: 12px;"
        "}"
    );
}

void PanelWidget::setupFileIcons()
{
    // Use real icons from Papirus icon theme
    m_fileIcons["directory"] = QIcon(":/icons/folder.png");
    m_fileIcons["file"] = QIcon(":/icons/file.png");
    m_fileIcons["image"] = QIcon(":/icons/image.png");
    m_fileIcons["document"] = QIcon(":/icons/text.png");
    m_fileIcons["pdf"] = QIcon(":/icons/pdf.png");
    m_fileIcons["archive"] = QIcon(":/icons/archive.png");
    m_fileIcons["executable"] = QIcon(":/icons/executable.png");
    m_fileIcons["audio"] = QIcon(":/icons/audio.png");
    m_fileIcons["video"] = QIcon(":/icons/video.png");
    m_fileIcons["code"] = QIcon(":/icons/code.png");
}

void PanelWidget::setupFileColorCoding()
{
    m_fileTypeColors["directory"] = QColor(0, 122, 255);
    m_fileTypeColors["image"] = QColor(255, 149, 0);
    m_fileTypeColors["document"] = QColor(52, 199, 89);
    m_fileTypeColors["archive"] = QColor(255, 45, 85);
    m_fileTypeColors["executable"] = QColor(175, 82, 222);
    m_fileTypeColors["audio"] = QColor(255, 69, 0);
    m_fileTypeColors["video"] = QColor(90, 200, 250);
    m_fileTypeColors["code"] = QColor(0, 200, 83);
    m_fileTypeColors["file"] = QColor(142, 142, 147);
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

    m_pasteAction = m_contextMenu->addAction(tr("Paste"));
    m_pasteAction->setShortcut(QKeySequence::Paste);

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
    connect(m_pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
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
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize(QSize(16, 16));
    m_toolBar->setStyleSheet(
        "QToolBar {"
        "  background: #f5f5f5;"
        "  border-bottom: 1px solid #ddd;"
        "  padding: 2px;"
        "  spacing: 2px;"
        "}"
        "QToolButton {"
        "  border: 1px solid transparent;"
        "  border-radius: 4px;"
        "  padding: 4px 8px;"
        "  font-size: 12px;"
        "  color: #333;"
        "}"
        "QToolButton:hover {"
        "  background: #e0e0e0;"
        "  border: 1px solid #ccc;"
        "}"
        "QToolButton:pressed {"
        "  background: #d0d0d0;"
        "}"
    );

    // Navigation arrows with text
    m_backAction = m_toolBar->addAction(tr("◀ Back"));
    m_backAction->setToolTip(tr("Go back to previous directory"));
    m_backAction->setEnabled(false);

    m_forwardAction = m_toolBar->addAction(tr("Forward ▶"));
    m_forwardAction->setToolTip(tr("Go forward to next directory"));
    m_forwardAction->setEnabled(false);

    m_toolBar->addSeparator();

    QAction *copyAction = m_toolBar->addAction(tr("Copy"));
    QAction *moveAction = m_toolBar->addAction(tr("Cut"));
    QAction *pasteAction = m_toolBar->addAction(tr("Paste"));
    QAction *deleteAction = m_toolBar->addAction(tr("Delete"));
    QAction *refreshAction = m_toolBar->addAction(tr("Refresh"));

    connect(m_backAction, &QAction::triggered, this, &PanelWidget::navigateBack);
    connect(m_forwardAction, &QAction::triggered, this, &PanelWidget::navigateForward);
    connect(copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
    connect(deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);

    m_layout->insertWidget(0, m_toolBar);
}

void PanelWidget::onDirectoryChanged(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        setDirectory(path);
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

    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths) {
        urls.append(QUrl::fromLocalFile(path));
    }
    mimeData->setUrls(urls);
    clipboard->setMimeData(mimeData);
}

void PanelWidget::pasteClipboard()
{
    if (m_clipboardPaths.isEmpty()) {
        // Try system clipboard
        QClipboard *clipboard = QApplication::clipboard();
        const QMimeData *mimeData = clipboard->mimeData();
        if (mimeData && mimeData->hasUrls()) {
            m_clipboardPaths.clear();
            for (const QUrl &url : mimeData->urls()) {
                if (url.isLocalFile()) {
                    m_clipboardPaths.append(url.toLocalFile());
                }
            }
        }
    }

    if (m_clipboardPaths.isEmpty()) return;

    QString destDir = currentDirectory();

    for (const QString &srcPath : m_clipboardPaths) {
        QFileInfo fi(srcPath);
        QString destPath = QDir(destDir).absoluteFilePath(fi.fileName());

        if (m_cutMode) {
            // Move file
            if (fi.isDir()) {
                QDir dir(srcPath);
                QDir().mkpath(destPath);
                copyDirRecursive(srcPath, destPath);
                dir.removeRecursively();
            } else {
                QFile::rename(srcPath, destPath);
            }
        } else {
            // Copy file
            if (fi.isDir()) {
                QDir().mkpath(destPath);
                copyDirRecursive(srcPath, destPath);
            } else {
                QFile::copy(srcPath, destPath);
            }
        }
    }

    if (m_cutMode) {
        m_clipboardPaths.clear();
        m_cutMode = false;
    }

    refreshDirectory();
}

void PanelWidget::copyDirRecursive(const QString &src, const QString &dst)
{
    QDir srcDir(src);
    QDir dstDir(dst);
    QStringList entries = srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);

    for (const QString &entry : entries) {
        QString srcEntry = srcDir.absoluteFilePath(entry);
        QString dstEntry = dstDir.absoluteFilePath(entry);
        if (QFileInfo(srcEntry).isDir()) {
            QDir().mkpath(dstEntry);
            copyDirRecursive(srcEntry, dstEntry);
        } else {
            QFile::copy(srcEntry, dstEntry);
        }
    }
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QStringList paths;
    qint64 totalSize = 0;
    int dirCount = 0;
    int fileCount = 0;

    for (const QModelIndex &idx : selected) {
        QString path = m_fileModel->filePath(idx);
        paths.append(path);
        QFileInfo fi(path);
        if (fi.isDir()) {
            dirCount++;
        } else {
            fileCount++;
            totalSize += fi.size();
        }
    }

    // Build confirmation message
    QString msg;
    if (paths.size() == 1) {
        QFileInfo fi(paths[0]);
        msg = tr("Are you sure you want to delete \"%1\"?").arg(fi.fileName());
        if (fi.isDir()) {
            msg += tr("\n\nThis will permanently delete this folder and all its contents.");
        }
    } else {
        msg = tr("Are you sure you want to delete %1 item(s)?\n").arg(paths.size());
        if (dirCount > 0) {
            msg += tr("\n%1 folder(s)").arg(dirCount);
        }
        if (fileCount > 0) {
            msg += tr("\n%1 file(s)").arg(fileCount);
        }
        msg += tr("\n\nThis action cannot be undone.");
    }

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("Delete"));
    msgBox.setText(msg);
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(tr("Delete"));

    if (msgBox.exec() != QMessageBox::Yes) return;

    // Delete files/folders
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
    m_fileModel->setRootPath(currentPath);
    m_fileView->setRootIndex(m_fileModel->index(currentPath));
}

void PanelWidget::navigateBack()
{
    if (canNavigateBack()) {
        m_navigationForwardHistory.push(currentDirectory());
        m_navigationBackHistory.pop();
        QString path = m_navigationBackHistory.top();
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
        updateNavButtonState();
    }
}

void PanelWidget::navigateForward()
{
    if (canNavigateForward()) {
        m_navigationBackHistory.push(currentDirectory());
        QString path = m_navigationForwardHistory.pop();
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
        updateNavButtonState();
    }
}

void PanelWidget::updateNavButtonState()
{
    if (m_backAction) m_backAction->setEnabled(canNavigateBack());
    if (m_forwardAction) m_forwardAction->setEnabled(canNavigateForward());
}

void PanelWidget::sortByName()
{
    m_fileView->sortByColumn(0, Qt::AscendingOrder);
}

void PanelWidget::sortBySize()
{
    m_fileView->sortByColumn(1, Qt::DescendingOrder);
}

void PanelWidget::sortByType()
{
    m_fileView->sortByColumn(2, Qt::AscendingOrder);
}

void PanelWidget::sortByDate()
{
    m_fileView->sortByColumn(3, Qt::DescendingOrder);
}

void PanelWidget::toggleHiddenFiles()
{
    m_showHiddenFiles = !m_showHiddenFiles;
    m_fileModel->setFilter(m_showHiddenFiles ?
        QDir::AllEntries | QDir::NoDotAndDotDot :
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    refreshDirectory();
}

void PanelWidget::addNavigationHistory(const QString &path)
{
    if (m_navigationBackHistory.isEmpty() || m_navigationBackHistory.top() != path) {
        m_navigationBackHistory.push(path);
    }
    m_navigationForwardHistory.clear();
    updateNavButtonState();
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
        // Record current directory in history before changing
        QString current = currentDirectory();
        if (current != path) {
            addNavigationHistory(current);
        }
        addNavigationHistory(path);

        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
        updateNavButtonState();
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

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp" || extension == "svg") {
        return m_fileIcons["image"];
    } else if (extension == "pdf") {
        return m_fileIcons["pdf"];
    } else if (extension == "doc" || extension == "docx" || extension == "txt" || extension == "rtf" || extension == "odt") {
        return m_fileIcons["document"];
    } else if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar" || extension == "gz" || extension == "bz2") {
        return m_fileIcons["archive"];
    } else if (extension == "sh" || extension == "exe" || extension == "bin" || extension == "AppImage") {
        return m_fileIcons["executable"];
    } else if (extension == "mp3" || extension == "wav" || extension == "ogg" || extension == "flac" || extension == "aac") {
        return m_fileIcons["audio"];
    } else if (extension == "mp4" || extension == "avi" || extension == "mkv" || extension == "mov" || extension == "wmv") {
        return m_fileIcons["video"];
    } else if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js" || extension == "ts" || extension == "java" || extension == "rs" || extension == "go") {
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