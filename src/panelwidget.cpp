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
#include <QFileIconProvider>

// Custom icon provider that returns our Papirus icons for file types
class PapirusIconProvider : public QFileIconProvider
{
public:
    void setIcons(const QMap<QString, QIcon> &icons) { m_icons = icons; }

    QIcon icon(IconType type) const override {
        if (type == Folder) return m_icons.value("directory", QFileIconProvider::icon(type));
        return QFileIconProvider::icon(type);
    }

    QIcon icon(const QFileInfo &info) const override {
        if (info.isDir()) return m_icons.value("directory", QFileIconProvider::icon(info));
        QString ext = info.suffix().toLower();
        if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp"||ext=="svg") return m_icons.value("image", QFileIconProvider::icon(info));
        if (ext=="pdf") return m_icons.value("pdf", QFileIconProvider::icon(info));
        if (ext=="doc"||ext=="docx"||ext=="txt"||ext=="rtf"||ext=="odt") return m_icons.value("document", QFileIconProvider::icon(info));
        if (ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar"||ext=="gz"||ext=="bz2") return m_icons.value("archive", QFileIconProvider::icon(info));
        if (ext=="sh"||ext=="exe"||ext=="bin"||ext=="AppImage") return m_icons.value("executable", QFileIconProvider::icon(info));
        if (ext=="mp3"||ext=="wav"||ext=="ogg"||ext=="flac"||ext=="aac") return m_icons.value("audio", QFileIconProvider::icon(info));
        if (ext=="mp4"||ext=="avi"||ext=="mkv"||ext=="mov"||ext=="wmv") return m_icons.value("video", QFileIconProvider::icon(info));
        if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js"||ext=="ts"||ext=="java"||ext=="rs"||ext=="go") return m_icons.value("code", QFileIconProvider::icon(info));
        return m_icons.value("file", QFileIconProvider::icon(info));
    }

private:
    QMap<QString, QIcon> m_icons;
};

// Delegate that paints colored names for column 0 only
class ColoredNameDelegate : public QStyledItemDelegate
{
public:
    ColoredNameDelegate(PanelWidget *panel, QObject *parent = nullptr)
        : QStyledItemDelegate(parent), m_panel(panel) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (index.column() != 0) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        painter->save();
        QFileSystemModel *model = const_cast<QFileSystemModel*>(static_cast<const QFileSystemModel*>(index.model()));
        QString filePath = model ? model->filePath(index) : QString();
        QFileInfo fi(filePath);
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, QColor(0,120,215));
            painter->setPen(Qt::white);
        } else {
            if (option.features & QStyleOptionViewItem::Alternate)
                painter->fillRect(option.rect, QColor(245,246,247));
            painter->setPen(m_panel->getFileColor(filePath));
        }
        // Paint icon from the model (DecorationRole)
        QVariant iconVar = index.data(Qt::DecorationRole);
        if (iconVar.isValid()) {
            QIcon icon = qvariant_cast<QIcon>(iconVar);
            if (!icon.isNull()) {
                int iconSize = 22;
                QRect iconRect(option.rect.x()+4, option.rect.y()+(option.rect.height()-iconSize)/2, iconSize, iconSize);
                icon.paint(painter, iconRect);
            }
        }
        QFont font = option.font;
        if (fi.isDir()) font.setBold(true);
        painter->setFont(font);
        QRect textRect = option.rect.adjusted(32, 0, -4, 0);
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                         index.data(Qt::DisplayRole).toString());
        painter->restore();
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
    m_navigationBackHistory.push(home);
}

PanelWidget::~PanelWidget() {}

void PanelWidget::setupUI()
{
    // Setup icon provider before creating the model
    m_iconProvider = new PapirusIconProvider();
    m_iconProvider->setIcons(m_fileIcons);

    m_fileModel = new QFileSystemModel(this);
    m_fileModel->setIconProvider(m_iconProvider);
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
    m_fileView->setIconSize(QSize(24, 24));

    // Apply colored name delegate (icons come from model via icon provider)
    m_fileView->setItemDelegate(new ColoredNameDelegate(this, m_fileView));

    // Column widths
    m_fileView->setColumnWidth(0, 260);
    m_fileView->setColumnWidth(1, 90);
    m_fileView->setColumnWidth(2, 90);
    m_fileView->setColumnWidth(3, 130);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());
    m_pathEdit->setStyleSheet(
        "QLineEdit { border:1px solid #d0d0d0; border-radius:4px; padding:4px 8px; background:white; font-size:13px; }"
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
        "  background:#f0f0f0; color:#555; padding:4px 8px;"
        "  border:none; border-bottom:1px solid #d0d0d0;"
        "  font-weight:normal; font-size:12px;"
        "}"
    );
}

void PanelWidget::setupFileIcons()
{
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
        "QToolBar { background:#f5f5f5; border-bottom:1px solid #ddd; padding:2px; spacing:2px; }"
        "QToolButton { border:1px solid transparent; border-radius:4px; padding:4px 8px; font-size:12px; color:#333; }"
        "QToolButton:hover { background:#e0e0e0; border:1px solid #ccc; }"
        "QToolButton:pressed { background:#d0d0d0; }"
    );

    m_backAction = m_toolBar->addAction(tr("◀ Back"));
    m_backAction->setToolTip(tr("Go back"));
    m_backAction->setEnabled(false);

    m_forwardAction = m_toolBar->addAction(tr("Forward ▶"));
    m_forwardAction->setToolTip(tr("Go forward"));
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
    if (dir.exists()) setDirectory(path);
}

void PanelWidget::onItemDoubleClicked(const QModelIndex &index)
{
    QString path = m_fileModel->filePath(index);
    if (m_fileModel->isDir(index)) {
        addNavigationHistory(path);
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
        updateNavButtonState();
    } else {
        emit fileActivated(path);
    }
}

void PanelWidget::onItemActivated(const QModelIndex &) {}
void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

QFileInfo PanelWidget::getFileInfoForIndex(const QModelIndex &index) const
{
    if (!index.isValid()) return QFileInfo();
    return m_fileModel->fileInfo(index);
}

void PanelWidget::copySelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    m_clipboardPaths.clear();
    m_cutMode = false;
    for (const QModelIndex &idx : selected)
        m_clipboardPaths.append(m_fileModel->filePath(idx));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths)
        urls.append(QUrl::fromLocalFile(path));
    mimeData->setUrls(urls);
    clipboard->setMimeData(mimeData);
}

void PanelWidget::moveSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    m_clipboardPaths.clear();
    m_cutMode = true;
    for (const QModelIndex &idx : selected)
        m_clipboardPaths.append(m_fileModel->filePath(idx));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths)
        urls.append(QUrl::fromLocalFile(path));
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
                if (url.isLocalFile())
                    m_clipboardPaths.append(url.toLocalFile());
            }
        }
    }
    if (m_clipboardPaths.isEmpty()) return;

    QString destDir = currentDirectory();
    for (const QString &srcPath : m_clipboardPaths) {
        QFileInfo fi(srcPath);
        QString destPath = QDir(destDir).absoluteFilePath(fi.fileName());
        if (m_cutMode) {
            if (fi.isDir()) { QDir dir(srcPath); QDir().mkpath(destPath); copyDirRecursive(srcPath, destPath); dir.removeRecursively(); }
            else { QFile::rename(srcPath, destPath); }
        } else {
            if (fi.isDir()) { QDir().mkpath(destPath); copyDirRecursive(srcPath, destPath); }
            else { QFile::copy(srcPath, destPath); }
        }
    }
    if (m_cutMode) { m_clipboardPaths.clear(); m_cutMode = false; }
    refreshDirectory();
}

void PanelWidget::copyDirRecursive(const QString &src, const QString &dst)
{
    QDir srcDir(src);
    QDir dstDir(dst);
    for (const QString &entry : srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString srcE = srcDir.absoluteFilePath(entry);
        QString dstE = dstDir.absoluteFilePath(entry);
        if (QFileInfo(srcE).isDir()) { QDir().mkpath(dstE); copyDirRecursive(srcE, dstE); }
        else { QFile::copy(srcE, dstE); }
    }
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QStringList paths;
    int dirCount = 0, fileCount = 0;
    for (const QModelIndex &idx : selected) {
        QString path = m_fileModel->filePath(idx);
        paths.append(path);
        if (QFileInfo(path).isDir()) dirCount++; else fileCount++;
    }
    QString msg;
    if (paths.size() == 1) {
        QFileInfo fi(paths[0]);
        msg = tr("Are you sure you want to delete \"%1\"?").arg(fi.fileName());
        if (fi.isDir()) msg += tr("\n\nThis will permanently delete this folder and all its contents.");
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
        if (fi.isDir()) QDir(path).removeRecursively();
        else QFile::remove(path);
    }
    refreshDirectory();
}

void PanelWidget::createDirectory()
{
    bool ok;
    QString name = QInputDialog::getText(this, tr("Create Directory"), tr("Directory name:"), QLineEdit::Normal, QString(), &ok);
    if (ok && !name.isEmpty()) {
        QString fullPath = QDir(currentDirectory()).absoluteFilePath(name);
        if (m_fileSystemManager->createDirectory(fullPath)) refreshDirectory();
        else QMessageBox::warning(this, tr("Create Directory"), tr("Failed to create directory"));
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
    if (!canNavigateBack()) return;
    m_navigationForwardHistory.push(currentDirectory());
    m_navigationBackHistory.pop();
    QString path = m_navigationBackHistory.top();
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_fileModel->index(path));
    m_pathEdit->setText(path);
    emit directoryChanged(path);
    updateNavButtonState();
}

void PanelWidget::navigateForward()
{
    if (!canNavigateForward()) return;
    m_navigationBackHistory.push(currentDirectory());
    QString path = m_navigationForwardHistory.pop();
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_fileModel->index(path));
    m_pathEdit->setText(path);
    emit directoryChanged(path);
    updateNavButtonState();
}

void PanelWidget::updateNavButtonState()
{
    if (m_backAction) m_backAction->setEnabled(canNavigateBack());
    if (m_forwardAction) m_forwardAction->setEnabled(canNavigateForward());
}

void PanelWidget::sortByName() { m_fileView->sortByColumn(0, Qt::AscendingOrder); }
void PanelWidget::sortBySize() { m_fileView->sortByColumn(1, Qt::DescendingOrder); }
void PanelWidget::sortByType() { m_fileView->sortByColumn(2, Qt::AscendingOrder); }
void PanelWidget::sortByDate() { m_fileView->sortByColumn(3, Qt::DescendingOrder); }

void PanelWidget::toggleHiddenFiles()
{
    m_showHiddenFiles = !m_showHiddenFiles;
    m_fileModel->setFilter(m_showHiddenFiles
        ? QDir::AllEntries | QDir::NoDotAndDotDot
        : QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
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

bool PanelWidget::canNavigateBack() { return m_navigationBackHistory.size() > 1; }
bool PanelWidget::canNavigateForward() { return !m_navigationForwardHistory.isEmpty(); }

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

QString PanelWidget::currentDirectory() const { return m_pathEdit->text(); }
QStringList PanelWidget::getClipboardPaths() const { return m_clipboardPaths; }
bool PanelWidget::isCutMode() const { return m_cutMode; }
void PanelWidget::clearClipboard() { m_clipboardPaths.clear(); m_cutMode = false; }

QIcon PanelWidget::getFileIcon(const QString &filePath)
{
    QFileInfo fi(filePath);
    if (fi.isDir()) return m_fileIcons.value("directory");
    QString ext = fi.suffix().toLower();
    if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp"||ext=="svg") return m_fileIcons.value("image");
    if (ext=="pdf") return m_fileIcons.value("pdf");
    if (ext=="doc"||ext=="docx"||ext=="txt"||ext=="rtf"||ext=="odt") return m_fileIcons.value("document");
    if (ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar"||ext=="gz"||ext=="bz2") return m_fileIcons.value("archive");
    if (ext=="sh"||ext=="exe"||ext=="bin"||ext=="AppImage") return m_fileIcons.value("executable");
    if (ext=="mp3"||ext=="wav"||ext=="ogg"||ext=="flac"||ext=="aac") return m_fileIcons.value("audio");
    if (ext=="mp4"||ext=="avi"||ext=="mkv"||ext=="mov"||ext=="wmv") return m_fileIcons.value("video");
    if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js"||ext=="ts"||ext=="java"||ext=="rs"||ext=="go") return m_fileIcons.value("code");
    return m_fileIcons.value("file");
}

QColor PanelWidget::getFileColor(const QString &filePath)
{
    QFileInfo fi(filePath);
    if (fi.isDir()) return m_fileTypeColors.value("directory");
    QString ext = fi.suffix().toLower();
    if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp"||ext=="svg") return m_fileTypeColors.value("image");
    if (ext=="pdf") return m_fileTypeColors.value("archive");
    if (ext=="doc"||ext=="docx"||ext=="txt"||ext=="rtf"||ext=="odt") return m_fileTypeColors.value("document");
    if (ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar"||ext=="gz"||ext=="bz2") return m_fileTypeColors.value("archive");
    if (ext=="sh"||ext=="exe"||ext=="bin"||ext=="AppImage") return m_fileTypeColors.value("executable");
    if (ext=="mp3"||ext=="wav"||ext=="ogg"||ext=="flac"||ext=="aac") return m_fileTypeColors.value("audio");
    if (ext=="mp4"||ext=="avi"||ext=="mkv"||ext=="mov"||ext=="wmv") return m_fileTypeColors.value("video");
    if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js"||ext=="ts"||ext=="java"||ext=="rs"||ext=="go") return m_fileTypeColors.value("code");
    return m_fileTypeColors.value("file");
}

QString PanelWidget::getFileType(const QString &filePath)
{
    QFileInfo fi(filePath);
    if (fi.isDir()) return tr("Directory");
    QString ext = fi.suffix().toLower();
    if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp") return tr("Image");
    if (ext=="pdf") return tr("PDF");
    if (ext=="doc"||ext=="docx") return tr("Document");
    if (ext=="txt") return tr("Text");
    if (ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar") return tr("Archive");
    if (ext=="sh"||ext=="exe"||ext=="bin") return tr("Executable");
    if (ext=="mp3"||ext=="wav"||ext=="ogg") return tr("Audio");
    if (ext=="mp4"||ext=="avi"||ext=="mkv") return tr("Video");
    if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js") return tr("Code");
    return tr("File");
}

QString PanelWidget::getFormattedFileSize(qint64 size)
{
    if (size < 1024) return QString::number(size) + " B";
    if (size < 1024*1024) return QString::number(size/1024.0,'f',1)+" KB";
    if (size < 1024LL*1024*1024) return QString::number(size/(1024.0*1024.0),'f',1)+" MB";
    return QString::number(size/(1024.0*1024.0*1024.0),'f',1)+" GB";
}

QString PanelWidget::getFormattedDateTime(const QDateTime &dt)
{
    return dt.toString("yyyy-MM-dd hh:mm:ss");
}