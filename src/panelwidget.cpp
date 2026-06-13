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

// Custom file system model that provides colored names and custom icons
class ColorFileSystemModel : public QFileSystemModel
{
public:
    ColorFileSystemModel(QObject *parent = nullptr) : QFileSystemModel(parent) {}

    void setColorMap(const QMap<QString, QColor> &colors) { m_typeColors = colors; }
    void setIconMap(const QMap<QString, QIcon> &icons) { m_typeIcons = icons; }

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override
    {
        if (role == Qt::ForegroundRole && index.column() == 0) {
            QFileInfo info = fileInfo(index);
            QString path = info.absoluteFilePath();
            QColor color = getColorForPath(path);
            return color;
        }

        if (role == Qt::DecorationRole && index.column() == 0) {
            QFileInfo info = fileInfo(index);
            QString path = info.absoluteFilePath();
            QIcon icon = getIconForPath(path);
            if (!icon.isNull())
                return QVariant::fromValue(icon);
        }

        return QFileSystemModel::data(index, role);
    }

private:
    QColor getColorForPath(const QString &path) const
    {
        QFileInfo fi(path);
        if (fi.isDir()) return m_typeColors.value("directory", QColor(0, 122, 255));

        QString ext = fi.suffix().toLower();
        if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" || ext == "svg")
            return m_typeColors.value("image", QColor(255, 149, 0));
        if (ext == "pdf")
            return m_typeColors.value("pdf", QColor(255, 45, 85));
        if (ext == "doc" || ext == "docx" || ext == "txt" || ext == "rtf" || ext == "odt")
            return m_typeColors.value("document", QColor(52, 199, 89));
        if (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || ext == "gz" || ext == "bz2")
            return m_typeColors.value("archive", QColor(255, 45, 85));
        if (ext == "sh" || ext == "exe" || ext == "bin" || ext == "AppImage")
            return m_typeColors.value("executable", QColor(175, 82, 222));
        if (ext == "mp3" || ext == "wav" || ext == "ogg" || ext == "flac" || ext == "aac")
            return m_typeColors.value("audio", QColor(255, 69, 0));
        if (ext == "mp4" || ext == "avi" || ext == "mkv" || ext == "mov" || ext == "wmv")
            return m_typeColors.value("video", QColor(90, 200, 250));
        if (ext == "cpp" || ext == "c" || ext == "h" || ext == "py" || ext == "js" || ext == "ts" || ext == "java" || ext == "rs" || ext == "go")
            return m_typeColors.value("code", QColor(0, 200, 83));

        return m_typeColors.value("file", QColor(142, 142, 147));
    }

    QIcon getIconForPath(const QString &path) const
    {
        QFileInfo fi(path);
        if (fi.isDir()) return m_typeIcons.value("directory");

        QString ext = fi.suffix().toLower();
        if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" || ext == "svg")
            return m_typeIcons.value("image");
        if (ext == "pdf")
            return m_typeIcons.value("pdf");
        if (ext == "doc" || ext == "docx" || ext == "txt" || ext == "rtf" || ext == "odt")
            return m_typeIcons.value("document");
        if (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || ext == "gz" || ext == "bz2")
            return m_typeIcons.value("archive");
        if (ext == "sh" || ext == "exe" || ext == "bin" || ext == "AppImage")
            return m_typeIcons.value("executable");
        if (ext == "mp3" || ext == "wav" || ext == "ogg" || ext == "flac" || ext == "aac")
            return m_typeIcons.value("audio");
        if (ext == "mp4" || ext == "avi" || ext == "mkv" || ext == "mov" || ext == "wmv")
            return m_typeIcons.value("video");
        if (ext == "cpp" || ext == "c" || ext == "h" || ext == "py" || ext == "js" || ext == "ts" || ext == "java" || ext == "rs" || ext == "go")
            return m_typeIcons.value("code");

        return m_typeIcons.value("file");
    }

    QMap<QString, QColor> m_typeColors;
    QMap<QString, QIcon> m_typeIcons;
};

PanelWidget::PanelWidget(QWidget *parent)
    : QWidget(parent)
    , m_fileSystemManager(new FileSystemManager(this))
    , m_showHiddenFiles(false)
    , m_cutMode(false)
{
    setupFileIcons();
    setupFileColorCoding();
    setupUI();
    setupConnections();
    setupContextMenu();
    setupToolBar();
    setupColumnHeaders();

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
    m_colorModel = new ColorFileSystemModel(this);
    m_colorModel->setRootPath(QDir::rootPath());
    m_colorModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_colorModel->setResolveSymlinks(true);
    m_colorModel->setColorMap(m_fileTypeColors);
    m_colorModel->setIconMap(m_fileIcons);
    m_fileModel = m_colorModel;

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
    m_fileView->setIconSize(QSize(24, 24));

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
    // Real icons from Papirus icon theme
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
        addNavigationHistory(path);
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
            if (fi.isDir()) {
                QDir dir(srcPath);
                QDir().mkpath(destPath);
                copyDirRecursive(srcPath, destPath);
                dir.removeRecursively();
            } else {
                QFile::rename(srcPath, destPath);
            }
        } else {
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
        }
    }

    QString msg;
    if (paths.size() == 1) {
        QFileInfo fi(paths[0]);
        msg = tr("Are you sure you want to delete \"%1\"?").arg(fi.fileName());
        if (fi.isDir()) {
            msg += tr("\n\nThis will permanently delete this folder and all its contents.");
        }
    } else {
        msg = tr("Are you sure you want to delete %1 item(s)?").arg(paths.size());
        if (dirCount > 0) msg += tr("\n%1 folder(s)").arg(dirCount);
        if (fileCount > 0) msg += tr("\n%1 file(s)").arg(fileCount);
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
        QString current = currentDirectory();
        m_navigationForwardHistory.push(current);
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
        QString current = currentDirectory();
        addNavigationHistory(current);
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

    if (fileInfo.isDir())
        return m_fileIcons.value("directory");

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp" || extension == "svg")
        return m_fileIcons.value("image");
    if (extension == "pdf")
        return m_fileIcons.value("pdf");
    if (extension == "doc" || extension == "docx" || extension == "txt" || extension == "rtf" || extension == "odt")
        return m_fileIcons.value("document");
    if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar" || extension == "gz" || extension == "bz2")
        return m_fileIcons.value("archive");
    if (extension == "sh" || extension == "exe" || extension == "bin" || extension == "AppImage")
        return m_fileIcons.value("executable");
    if (extension == "mp3" || extension == "wav" || extension == "ogg" || extension == "flac" || extension == "aac")
        return m_fileIcons.value("audio");
    if (extension == "mp4" || extension == "avi" || extension == "mkv" || extension == "mov" || extension == "wmv")
        return m_fileIcons.value("video");
    if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js" || extension == "ts" || extension == "java" || extension == "rs" || extension == "go")
        return m_fileIcons.value("code");

    return m_fileIcons.value("file");
}

QColor PanelWidget::getFileColor(const QString &filePath)
{
    QFileInfo fileInfo(filePath);
    if (fileInfo.isDir()) return m_fileTypeColors.value("directory");

    QString extension = fileInfo.suffix().toLower();

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp" || extension == "svg")
        return m_fileTypeColors.value("image");
    if (extension == "pdf")
        return m_fileTypeColors.value("archive");
    if (extension == "doc" || extension == "docx" || extension == "txt" || extension == "rtf" || extension == "odt")
        return m_fileTypeColors.value("document");
    if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar" || extension == "gz" || extension == "bz2")
        return m_fileTypeColors.value("archive");
    if (extension == "sh" || extension == "exe" || extension == "bin" || extension == "AppImage")
        return m_fileTypeColors.value("executable");
    if (extension == "mp3" || extension == "wav" || extension == "ogg" || extension == "flac" || extension == "aac")
        return m_fileTypeColors.value("audio");
    if (extension == "mp4" || extension == "avi" || extension == "mkv" || extension == "mov" || extension == "wmv")
        return m_fileTypeColors.value("video");
    if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js" || extension == "ts" || extension == "java" || extension == "rs" || extension == "go")
        return m_fileTypeColors.value("code");

    return m_fileTypeColors.value("file");
}

QString PanelWidget::getFileType(const QString &filePath)
{
    QFileInfo fileInfo(filePath);

    if (fileInfo.isDir()) return tr("Directory");

    QString extension = fileInfo.suffix().toLower();

    if (extension == "jpg" || extension == "jpeg" || extension == "png" || extension == "gif" || extension == "bmp")
        return tr("Image");
    if (extension == "pdf") return tr("PDF");
    if (extension == "doc" || extension == "docx") return tr("Document");
    if (extension == "txt") return tr("Text");
    if (extension == "zip" || extension == "rar" || extension == "7z" || extension == "tar")
        return tr("Archive");
    if (extension == "sh" || extension == "exe" || extension == "bin")
        return tr("Executable");
    if (extension == "mp3" || extension == "wav" || extension == "ogg")
        return tr("Audio");
    if (extension == "mp4" || extension == "avi" || extension == "mkv")
        return tr("Video");
    if (extension == "cpp" || extension == "c" || extension == "h" || extension == "py" || extension == "js")
        return tr("Code");

    return tr("File");
}

QString PanelWidget::getFormattedFileSize(qint64 size)
{
    if (size < 1024) return QString::number(size) + " B";
    if (size < 1024 * 1024) return QString::number(size / 1024.0, 'f', 1) + " KB";
    if (size < 1024 * 1024 * 1024) return QString::number(size / (1024.0 * 1024.0), 'f', 1) + " MB";
    return QString::number(size / (1024.0 * 1024.0 * 1024.0), 'f', 1) + " GB";
}

QString PanelWidget::getFormattedDateTime(const QDateTime &dateTime)
{
    return dateTime.toString("yyyy-MM-dd hh:mm:ss");
}