#include "panelwidget.h"
#include "filesystemmanager.h"
#include "texteditorwindow.h"
#include <QDir>
#include <QHeaderView>
#include <QApplication>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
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
#include <QAbstractFileIconProvider>
#include <QProcess>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDrag>
#include <QAbstractItemView>
#include <QSortFilterProxyModel>
#include <QProgressDialog>
#include <QSet>

// ============================================================
// DragDropTreeView — supports internal and cross-panel drag-drop
// ============================================================

DragDropTreeView::DragDropTreeView(QWidget *parent)
    : QTreeView(parent)
{
    setAcceptDrops(true);
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setDropIndicatorShown(true);
}

void DragDropTreeView::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
    else
        QTreeView::dragEnterEvent(event);
}

void DragDropTreeView::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
    else
        QTreeView::dragMoveEvent(event);
}

void DragDropTreeView::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasUrls()) {
        QTreeView::dropEvent(event);
        return;
    }

    // Determine target directory
    QString targetDir;
    QModelIndex dropIndex = indexAt(event->position().toPoint());

    // Model may be a proxy (DirFirstProxyModel); resolve to the QFileSystemModel source
    QAbstractProxyModel *proxy = qobject_cast<QAbstractProxyModel *>(model());
    QFileSystemModel *fsModel = proxy
        ? qobject_cast<QFileSystemModel *>(proxy->sourceModel())
        : qobject_cast<QFileSystemModel *>(model());
    if (!fsModel) {
        event->ignore();
        return;
    }

    if (dropIndex.isValid()) {
        // Map proxy index back to source index before querying the file system model
        QModelIndex srcIndex = proxy ? proxy->mapToSource(dropIndex) : dropIndex;
        QString dropPath = fsModel->filePath(srcIndex);
        if (QFileInfo(dropPath).isDir())
            targetDir = dropPath;
        else
            targetDir = QFileInfo(dropPath).absolutePath();
    } else {
        // Dropped on empty area — use root path of the model
        targetDir = fsModel->rootPath();
    }

    // Collect source paths
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }

    if (paths.isEmpty()) {
        event->ignore();
        return;
    }

    Qt::DropAction action = (event->proposedAction() == Qt::CopyAction) ? Qt::CopyAction : Qt::MoveAction;

    // Emit signal so PanelWidget can perform the actual copy/move
    emit filesDropped(paths, targetDir, action);

    event->acceptProposedAction();
}
// Custom icon provider using our PNG resources
class AppIconProvider : public QAbstractFileIconProvider
{
public:
    QIcon icon(IconType type) const override {
        if (type == Folder) return QIcon(":/icons/folder.png");
        return QIcon(":/icons/file.png");
    }
    QIcon icon(const QFileInfo &info) const override {
        if (info.isDir()) return QIcon(":/icons/folder.png");
        QString ext = info.suffix().toLower();
        if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp"||ext=="svg") return QIcon(":/icons/image.png");
        if (ext=="pdf") return QIcon(":/icons/pdf.png");
        if (ext=="doc"||ext=="docx"||ext=="txt"||ext=="rtf"||ext=="odt") return QIcon(":/icons/text.png");
        if (ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar"||ext=="gz"||ext=="bz2") return QIcon(":/icons/archive.png");
        if (ext=="sh"||ext=="exe"||ext=="bin"||ext=="AppImage") return QIcon(":/icons/executable.png");
        if (ext=="mp3"||ext=="wav"||ext=="ogg"||ext=="flac"||ext=="aac") return QIcon(":/icons/audio.png");
        if (ext=="mp4"||ext=="avi"||ext=="mkv"||ext=="mov"||ext=="wmv") return QIcon(":/icons/video.png");
        if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js"||ext=="ts"||ext=="java"||ext=="rs"||ext=="go") return QIcon(":/icons/code.png");
        return QIcon(":/icons/file.png");
    }
};

// Delegate that applies file-type colors but forces black when selected
class FileViewDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    static QColor colorForFile(const QFileInfo &fi)
    {
        if (fi.isDir()) return QColor(0,80,200);
        QString ext = fi.suffix().toLower();
        if (ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="gif"||ext=="bmp"||ext=="svg") return QColor(200,110,0);
        if (ext=="pdf"||ext=="zip"||ext=="rar"||ext=="7z"||ext=="tar"||ext=="gz"||ext=="bz2") return QColor(200,20,60);
        if (ext=="doc"||ext=="docx"||ext=="txt"||ext=="rtf"||ext=="odt") return QColor(30,155,60);
        if (ext=="sh"||ext=="exe"||ext=="bin"||ext=="AppImage") return QColor(130,50,180);
        if (ext=="mp3"||ext=="wav"||ext=="ogg"||ext=="flac"||ext=="aac") return QColor(200,40,0);
        if (ext=="mp4"||ext=="avi"||ext=="mkv"||ext=="mov"||ext=="wmv") return QColor(50,160,210);
        if (ext=="cpp"||ext=="c"||ext=="h"||ext=="py"||ext=="js"||ext=="ts"||ext=="java"||ext=="rs"||ext=="go") return QColor(0,155,60);
        return QColor(0,0,0);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        if (index.column() == 0) {
            const QFileSystemModel *model = qobject_cast<const QFileSystemModel *>(index.model());
            if (model) {
                QColor c = colorForFile(model->fileInfo(index));
                if (opt.state & QStyle::State_Selected) c = Qt::black;
                opt.palette.setColor(QPalette::Text, c);
                opt.palette.setColor(QPalette::WindowText, c);
            }
        }
        QApplication::style()->drawControl(QStyle::CE_ItemViewItem, &opt, painter);
    }
};

// Proxy model that always sorts directories first, then files
class DirFirstProxyModel : public QSortFilterProxyModel
{
public:
    DirFirstProxyModel(QObject *parent = nullptr) : QSortFilterProxyModel(parent) {}

protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override
    {
        QFileSystemModel *fsModel = qobject_cast<QFileSystemModel *>(sourceModel());
        if (!fsModel) return QSortFilterProxyModel::lessThan(left, right);

        QFileInfo leftInfo  = fsModel->fileInfo(left);
        QFileInfo rightInfo = fsModel->fileInfo(right);

        bool leftIsDir  = leftInfo.isDir();
        bool rightIsDir = rightInfo.isDir();

        // Directories always come before files
        if (leftIsDir && !rightIsDir) return sortOrder() == Qt::AscendingOrder;
        if (!leftIsDir && rightIsDir) return sortOrder() != Qt::AscendingOrder;

        // Both are same type — compare by the active sort column
        if (leftIsDir && rightIsDir) {
            // Both directories: sort by name alphabetically
            return QString::compare(leftInfo.fileName(), rightInfo.fileName(), Qt::CaseInsensitive) < 0;
        }

        // Both files: use default sorting behavior
        return QSortFilterProxyModel::lessThan(left, right);
    }
};

// Model with icon provider + foreground colors + permissions column
class ColoredFSModel : public QFileSystemModel
{
public:
    ColoredFSModel(QObject *parent = nullptr) : QFileSystemModel(parent) {
        setIconProvider(new AppIconProvider());
    }
    int columnCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return QFileSystemModel::columnCount(parent) + 1;
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == 4)
            return QObject::tr("Attributes");
        return QFileSystemModel::headerData(section, orientation, role);
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (index.column() == 0) {
            if (role == Qt::FontRole) {
                QFont f; if (fileInfo(index).isDir()) f.setBold(true); return f;
            }
        }
        if (index.column() == 4 && role == Qt::DisplayRole) {
            QFileInfo fi = fileInfo(index);
            return permissionsString(fi.permissions());
        }
        return QFileSystemModel::data(index, role);
    }
    static QString permissionsString(QFileDevice::Permissions perms)
    {
        QString s;
        s += (perms & QFileDevice::ReadOwner)  ? 'r' : '-';
        s += (perms & QFileDevice::WriteOwner) ? 'w' : '-';
        s += (perms & QFileDevice::ExeOwner)   ? 'x' : '-';
        s += (perms & QFileDevice::ReadGroup)  ? 'r' : '-';
        s += (perms & QFileDevice::WriteGroup) ? 'w' : '-';
        s += (perms & QFileDevice::ExeGroup)   ? 'x' : '-';
        s += (perms & QFileDevice::ReadOther)  ? 'r' : '-';
        s += (perms & QFileDevice::WriteOther) ? 'w' : '-';
        s += (perms & QFileDevice::ExeOther)   ? 'x' : '-';
        return s;
    }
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
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(home)));
    m_pathEdit->setText(home);
    m_navigationBackHistory.push(home);
}

PanelWidget::~PanelWidget() {}

void PanelWidget::setupUI()
{
    m_fileModel = new ColoredFSModel(this);
    m_fileModel->setRootPath(QDir::rootPath());
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_fileModel->setResolveSymlinks(true);

    // Proxy model to keep directories always sorted at top
    m_proxyModel = new DirFirstProxyModel(this);
    m_proxyModel->setSourceModel(m_fileModel);
    m_proxyModel->setSortCaseSensitivity(Qt::CaseInsensitive);

    m_fileView = new DragDropTreeView(this);
    m_fileView->setModel(m_proxyModel);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(QDir::homePath())));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileView->setHeaderHidden(false);
    m_fileView->setSortingEnabled(true);
    m_fileView->setIndentation(15);
    m_fileView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_fileView->setAlternatingRowColors(true);
    m_fileView->setAnimated(true);
    m_fileView->setAllColumnsShowFocus(true);
    m_fileView->setIconSize(QSize(24, 24));

    // Custom delegate for white text on selected items
    m_fileView->setItemDelegate(new FileViewDelegate(m_fileView));

    // Column widths
    m_fileView->setColumnWidth(0, 260);
    m_fileView->setColumnWidth(1, 90);
    m_fileView->setColumnWidth(2, 90);
    m_fileView->setColumnWidth(3, 130);
    m_fileView->setColumnWidth(4, 100);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());
    m_pathEdit->setStyleSheet(
        "QLineEdit { border:1px solid #d0d0d0; border-radius:4px; padding:4px 8px; background:white; font-size:14px; }"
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
    m_fileTypeColors["directory"] = QColor(0, 80, 200);
    m_fileTypeColors["image"] = QColor(200, 110, 0);
    m_fileTypeColors["document"] = QColor(30, 155, 60);
    m_fileTypeColors["archive"] = QColor(200, 20, 60);
    m_fileTypeColors["executable"] = QColor(130, 50, 180);
    m_fileTypeColors["audio"] = QColor(200, 40, 0);
    m_fileTypeColors["video"] = QColor(50, 160, 210);
    m_fileTypeColors["code"] = QColor(0, 155, 60);
    m_fileTypeColors["file"] = QColor(0, 0, 0);
}

bool PanelWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_fileView && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->matches(QKeySequence::Copy)) {
            copySelected();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Cut)) {
            moveSelected();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Paste)) {
            pasteClipboard();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Delete)) {
            deleteSelected();
            return true;
        }
        if (keyEvent->key() == Qt::Key_F2) {
            renameSelected();
            return true;
        }
        if (keyEvent->key() == Qt::Key_F5) {
            copySelected(); // F5 = copy in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F6) {
            moveSelected(); // F6 = move in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F7) {
            createDirectory(); // F7 = new directory in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F8) {
            deleteSelected(); // F8 = delete in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_Backspace) {
            navigateBack(); // Backspace = go to parent directory
            return true;
        }
        if (keyEvent->matches(QKeySequence::Refresh)) {
            refreshDirectory();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Space) {
            // Toggle selection of current item
            QModelIndex idx = m_fileView->currentIndex();
            if (idx.isValid()) {
                QItemSelectionModel *sel = m_fileView->selectionModel();
                sel->select(idx, sel->isSelected(idx) ? QItemSelectionModel::Deselect
                                                      : QItemSelectionModel::Select);
            }
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            QModelIndex idx = m_fileView->currentIndex();
            if (idx.isValid()) onItemDoubleClicked(idx);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PanelWidget::setupConnections()
{
    // Install event filter to intercept keyboard events from QTreeView
    m_fileView->installEventFilter(this);

    connect(m_fileView, &QTreeView::doubleClicked, this, &PanelWidget::onItemDoubleClicked);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, [=]() {
        onDirectoryChanged(m_pathEdit->text());
    });
    connect(m_fileView, &QTreeView::customContextMenuRequested, this, &PanelWidget::onContextMenuRequested);

    // Drag-and-drop
    DragDropTreeView *ddView = qobject_cast<DragDropTreeView*>(m_fileView);
    if (ddView) {
        connect(ddView, &DragDropTreeView::filesDropped, this, &PanelWidget::onFilesDropped);
    }
}

void PanelWidget::zipSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QString targetDir = currentDirectory();

    QStringList filePaths;
    for (const QModelIndex &idx : selected) {
        filePaths.append(m_fileModel->filePath(mapToSource(idx)));
    }

    QString zipFileName = QFileDialog::getSaveFileName(this, tr("Save ZIP File"), targetDir, tr("ZIP Files (*.zip)"));
    if (zipFileName.isEmpty()) return;

    if (!zipFileName.endsWith(".zip", Qt::CaseInsensitive)) {
        zipFileName += ".zip";
    }

    QProgressDialog progress(tr("Creating ZIP archive..."), tr("Cancel"), 0, filePaths.size(), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    bool cancelled = false;

    bool success = true;
    {
        QuaZip zip(zipFileName);
        if (!zip.open(QuaZip::mdCreate)) {
            QMessageBox::critical(this, tr("Error"), tr("Failed to create ZIP file."));
            return;
        }

        for (int i = 0; i < filePaths.size(); ++i) {
            if (progress.wasCanceled()) { cancelled = true; break; }
            QString filePath = filePaths[i];
            QFileInfo fileInfo(filePath);
            if (fileInfo.isDir()) {
                addDirectoryToZip(zip, filePath, fileInfo.fileName());
            } else {
                QFile inFile(filePath);
                if (!inFile.open(QIODevice::ReadOnly)) continue;

                QuaZipFile outFile(&zip);
                QuaZipNewInfo info(fileInfo.fileName(), filePath);
                if (!outFile.open(QIODevice::WriteOnly, info)) {
                    inFile.close();
                    success = false;
                    break;
                }
                outFile.write(inFile.readAll());
                outFile.close();
                inFile.close();
            }
            progress.setValue(i + 1);
            QApplication::processEvents();
        }
        zip.close();
    }

    progress.close();
    if (cancelled) {
        QFile::remove(zipFileName); // remove incomplete archive
        QMessageBox::information(this, tr("Cancelled"), tr("ZIP creation cancelled."));
    } else if (success) {
        QMessageBox::information(this, tr("Success"), tr("ZIP file created successfully!"));
    } else {
        QMessageBox::critical(this, tr("Error"), tr("Failed to create ZIP file."));
    }
    refreshDirectory();
}

void PanelWidget::addDirectoryToZip(QuaZip &zip, const QString &dirPath, const QString &basePath)
{
    QDir dir(dirPath);
    for (const QFileInfo &fileInfo : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString entryPath = basePath + "/" + fileInfo.fileName();
        if (fileInfo.isDir()) {
            addDirectoryToZip(zip, fileInfo.absoluteFilePath(), entryPath);
        } else {
            QFile inFile(fileInfo.absoluteFilePath());
            if (!inFile.open(QIODevice::ReadOnly)) continue;

            QuaZipFile outFile(&zip);
            QuaZipNewInfo info(entryPath, fileInfo.absoluteFilePath());
            if (outFile.open(QIODevice::WriteOnly, info)) {
                outFile.write(inFile.readAll());
                outFile.close();
            }
            inFile.close();
        }
    }
}

void PanelWidget::unzipSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    QFileInfo fileInfo(filePath);

    // Check if it's a supported archive file
    QString ext = fileInfo.suffix().toLower();
    // Handle compound extensions like .tar.gz, .tar.bz2
    QString baseName = fileInfo.completeBaseName().toLower();
    QString compoundExt;
    if (baseName.endsWith(".tar")) {
        compoundExt = "tar." + ext;
    }

    bool isSupported = (ext == "zip" || ext == "rar" || ext == "7z"
                        || ext == "tar" || compoundExt == "tar.gz" || compoundExt == "tar.bz2");
    if (!isSupported) {
        QMessageBox::warning(this, tr("Invalid File"), tr("Selected file is not a supported archive format."));
        return;
    }

    // Get target directory (current directory)
    QString targetDir = currentDirectory();

    // Show a real progress dialog (indeterminate — extraction runs in a subprocess)
    QProgressDialog progress(tr("Extracting archive..."), tr("Cancel"), 0, 0, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(200);
    progress.setCancelButtonText(tr("Cancel"));

    // Extract archive
    bool success = false;
    QString errorDetail;
    if (ext == "zip") {
        success = extractZipArchive(filePath, targetDir);
        if (!success) errorDetail = tr("The archive may be corrupted or not a valid ZIP.");
    } else if (ext == "rar" || ext == "7z") {
        // Use unrar or 7z command-line tool
        QString cmd = (ext == "rar") ? "unrar" : "7z";
        QStringList args;
        if (ext == "rar") {
            args << "x" << "-o+" << "-y" << filePath << targetDir + "/";
        } else {
            args << "x" << "-o" + targetDir << "-y" << filePath;
        }
        QProcess proc;
        proc.start(cmd, args);
        while (!proc.waitForFinished(100)) {
            QApplication::processEvents();
            if (progress.wasCanceled()) { proc.kill(); break; }
        }
        success = (proc.exitCode() == 0);
        if (!success && proc.exitCode() != 0)
            errorDetail = tr("Command \"%1\" failed (exit code %2). "
                             "The archive may be corrupted or the tool is not installed.").arg(cmd).arg(proc.exitCode());
    } else if (ext == "tar" || compoundExt == "tar.gz" || compoundExt == "tar.bz2") {
        // Use tar command-line tool
        QStringList args;
        args << "xf" << filePath << "-C" << targetDir;
        if (compoundExt == "tar.gz") args.prepend("-z");
        else if (compoundExt == "tar.bz2") args.prepend("-j");
        QProcess proc;
        proc.start("tar", args);
        while (!proc.waitForFinished(100)) {
            QApplication::processEvents();
            if (progress.wasCanceled()) { proc.kill(); break; }
        }
        success = (proc.exitCode() == 0);
        if (!success && proc.exitCode() != 0)
            errorDetail = tr("Command \"tar\" failed (exit code %2).").arg(proc.exitCode());
    }

    progress.close();
    if (success) {
        QMessageBox::information(this, tr("Success"), tr("Archive extracted successfully!"));
    } else {
        QMessageBox::warning(this, tr("Error"),
            tr("Failed to extract archive.\n%1").arg(errorDetail));
    }
    refreshDirectory();
}

bool PanelWidget::extractZipArchive(const QString &archivePath, const QString &targetDir)
{
    // Use JlCompress to extract the entire archive
    QStringList extracted = JlCompress::extractDir(archivePath, targetDir);
    return !extracted.isEmpty();
}

void PanelWidget::setupContextMenu()
{
    m_contextMenu = new QMenu(this);
    m_openAction = m_contextMenu->addAction(tr("Open"));
    m_openWithAction = m_contextMenu->addAction(tr("Open With..."));
    m_openInEditorAction = m_contextMenu->addAction(tr("Open in Editor"));
    m_contextMenu->addSeparator();
    m_copyAction = m_contextMenu->addAction(tr("Copy"));
    m_copyAction->setShortcut(QKeySequence::Copy);
    m_moveAction = m_contextMenu->addAction(tr("Cut"));
    m_moveAction->setShortcut(QKeySequence::Cut);
    m_pasteAction = m_contextMenu->addAction(tr("Paste"));
    m_pasteAction->setShortcut(QKeySequence::Paste);
    m_deleteAction = m_contextMenu->addAction(tr("Delete"));
    m_deleteAction->setShortcut(QKeySequence::Delete);
    m_renameAction = m_contextMenu->addAction(tr("Rename"));
    m_renameAction->setShortcut(QKeySequence(Qt::Key_F2));
    m_contextMenu->addSeparator();
    m_zipAction = m_contextMenu->addAction(tr("Compress to ZIP"));
    m_unzipAction = m_contextMenu->addAction(tr("Extract"));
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

    // Add actions to widget AND tree view so keyboard shortcuts work
    addAction(m_copyAction);
    addAction(m_moveAction);
    addAction(m_pasteAction);
    addAction(m_deleteAction);
    addAction(m_renameAction);
    m_fileView->addAction(m_copyAction);
    m_fileView->addAction(m_moveAction);
    m_fileView->addAction(m_pasteAction);
    m_fileView->addAction(m_deleteAction);
    m_fileView->addAction(m_renameAction);

    connect(m_openAction, &QAction::triggered, this, &PanelWidget::openSelected);
    connect(m_openWithAction, &QAction::triggered, this, &PanelWidget::openSelectedWith);
    connect(m_openInEditorAction, &QAction::triggered, this, &PanelWidget::openInEditor);
    connect(m_copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(m_moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(m_pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
    connect(m_deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(m_renameAction, &QAction::triggered, this, &PanelWidget::renameSelected);
    connect(m_zipAction, &QAction::triggered, this, &PanelWidget::zipSelected);
    connect(m_unzipAction, &QAction::triggered, this, &PanelWidget::unzipSelected);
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
    m_toolBar->setIconSize(QSize(32, 32));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setStyleSheet(
        "QToolBar { background:#f5f5f5; border-bottom:1px solid #ddd; padding:2px; spacing:2px; }"
        "QToolButton { border:1px solid transparent; border-radius:4px; padding:4px; }"
        "QToolButton:hover { background:#e0e0e0; border:1px solid #ccc; }"
        "QToolButton:pressed { background:#d0d0d0; }"
    );

    m_backAction = m_toolBar->addAction(QIcon(":/icons/tool_back.svg"), QString());
    m_backAction->setToolTip(tr("Back"));
    m_backAction->setEnabled(false);

    m_forwardAction = m_toolBar->addAction(QIcon(":/icons/tool_forward.svg"), QString());
    m_forwardAction->setToolTip(tr("Forward"));
    m_forwardAction->setEnabled(false);

    m_toolBar->addSeparator();

    QAction *copyAction = m_toolBar->addAction(QIcon(":/icons/tool_copy.svg"), QString());
    copyAction->setToolTip(tr("Copy"));
    QAction *moveAction = m_toolBar->addAction(QIcon(":/icons/tool_cut.svg"), QString());
    moveAction->setToolTip(tr("Cut"));
    QAction *pasteAction = m_toolBar->addAction(QIcon(":/icons/tool_paste.svg"), QString());
    pasteAction->setToolTip(tr("Paste"));
    QAction *deleteAction = m_toolBar->addAction(QIcon(":/icons/tool_delete.svg"), QString());
    deleteAction->setToolTip(tr("Delete"));
    QAction *refreshAction = m_toolBar->addAction(QIcon(":/icons/tool_refresh.svg"), QString());
    refreshAction->setToolTip(tr("Refresh"));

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
    QModelIndex src = mapToSource(index);
    QString path = m_fileModel->filePath(src);
    if (m_fileModel->isDir(src)) {
        addNavigationHistory(path);
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
        updateNavButtonState();
    } else {
        QProcess::startDetached("xdg-open", {path});
    }
}

void PanelWidget::onItemActivated(const QModelIndex &) {}
void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    QModelIndex idx = m_fileView->indexAt(point);
    QModelIndex srcIdx = mapToSource(idx);
    m_openAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));
    m_openWithAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));
    m_openInEditorAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));

    // Enable/disable ZIP action based on whether we have selected files/directories
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    m_zipAction->setEnabled(!selected.isEmpty());
    m_renameAction->setEnabled(selected.size() == 1);

    // Enable/disable UNZIP action based on whether selected file is an archive
    bool isArchive = false;
    if (!selected.isEmpty()) {
        QModelIndex srcSel = mapToSource(selected.first());
        QString filePath = m_fileModel->filePath(srcSel);
        QFileInfo fileInfo(filePath);
        QString ext = fileInfo.suffix().toLower();
        QString baseName = fileInfo.completeBaseName().toLower();
        bool isCompoundTar = (baseName.endsWith(".tar") && (ext == "gz" || ext == "bz2"));
        isArchive = (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || isCompoundTar);
    }
    m_unzipAction->setEnabled(isArchive);
    
    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

void PanelWidget::openSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString path = m_fileModel->filePath(mapToSource(selected.first()));
    QProcess::startDetached("xdg-open", {path});
}

void PanelWidget::openSelectedWith()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    QString program = QFileDialog::getOpenFileName(this, tr("Choose program"));
    if (!program.isEmpty())
        QProcess::startDetached(program, {filePath});
}

void PanelWidget::openInEditor()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    TextEditorWindow *editor = new TextEditorWindow(filePath);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->show();
}

QStringList PanelWidget::selectedFilePaths() const
{
    QStringList paths;
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    for (const QModelIndex &idx : selected) {
        paths.append(m_fileModel->filePath(mapToSource(idx)));
    }
    return paths;
}

QFileInfo PanelWidget::getFileInfoForIndex(const QModelIndex &index) const
{
    if (!index.isValid()) return QFileInfo();
    return m_fileModel->fileInfo(mapToSource(index));
}

QModelIndex PanelWidget::mapToSource(const QModelIndex &proxyIndex) const
{
    return m_proxyModel ? m_proxyModel->mapToSource(proxyIndex) : proxyIndex;
}

void PanelWidget::copySelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    m_clipboardPaths.clear();
    m_cutMode = false;
    for (const QModelIndex &idx : selected)
        m_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths)
        urls.append(QUrl::fromLocalFile(path));
    mimeData->setUrls(urls);
    // Store cut-mode flag in custom MIME type for cross-panel paste
    mimeData->setData("application/x-totalcommander-cut", "0");
    clipboard->setMimeData(mimeData);
}

void PanelWidget::moveSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    m_clipboardPaths.clear();
    m_cutMode = true;
    for (const QModelIndex &idx : selected)
        m_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : m_clipboardPaths)
        urls.append(QUrl::fromLocalFile(path));
    mimeData->setUrls(urls);
    // Store cut-mode flag — "1" so the other panel knows this is a cut operation
    mimeData->setData("application/x-totalcommander-cut", "1");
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

    // Check if we're in cut mode — either local flag or clipboard custom MIME type
    bool isCutOp = false;
    if (!m_clipboardPaths.isEmpty()) {
        QClipboard *clipboard = QApplication::clipboard();
        const QMimeData *mimeData = clipboard->mimeData();
        if (mimeData && mimeData->hasFormat("application/x-totalcommander-cut")) {
            isCutOp = mimeData->data("application/x-totalcommander-cut") == "1";
        }
    }
    isCutOp = isCutOp || m_cutMode;

    QString destDir = currentDirectory();
    int copied = 0, failed = 0;

    // Pre-count total files for directories so the progress bar is meaningful
    int totalFiles = 0;
    for (const QString &srcPath : m_clipboardPaths) {
        QFileInfo fi(srcPath);
        if (fi.isDir()) totalFiles += countFilesInDir(srcPath);
        else totalFiles++;
    }

    QProgressDialog progress(tr("Copying files..."), tr("Cancel"), 0, totalFiles, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300); // only show if operation takes >300ms
    bool cancelled = false;
    int doneCount = 0;

    for (const QString &srcPath : m_clipboardPaths) {
        if (cancelled) break;
        QFileInfo fi(srcPath);
        QString destPath = QDir(destDir).absoluteFilePath(fi.fileName());

        // Same-dir paste guard: if dest resolves to the source itself, skip
        if (QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath() && !isCutOp) {
            continue;
        }

        // Overwrite confirmation
        if (QFileInfo::exists(destPath)) {
            if (isCutOp && QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath()) {
                continue; // moving onto itself
            }
            QMessageBox::StandardButton answer = QMessageBox::question(
                this, tr("Overwrite"),
                tr("\"%1\" already exists in %2. Overwrite?").arg(fi.fileName(), destDir),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
            if (answer == QMessageBox::Cancel) { m_cutMode = false; break; }
            if (answer != QMessageBox::Yes) { failed++; continue; }
            QFileInfo dInfo(destPath);
            if (dInfo.isDir()) QDir(destPath).removeRecursively();
            else QFile::remove(destPath);
        }

        bool ok = false;
        if (isCutOp) {
            if (fi.isDir()) {
                QDir().mkpath(destPath);
                copyDirRecursiveProgress(srcPath, destPath, doneCount, totalFiles, &progress, cancelled);
                ok = !cancelled;
                if (ok) QFile::moveToTrash(srcPath);
                if (ok && QDir(srcPath).exists()) QDir(srcPath).removeRecursively();
            } else {
                // Try rename first (fast, same filesystem), fall back to copy+trash
                if (QFile::rename(srcPath, destPath)) { ok = true; }
                else if (QFile::copy(srcPath, destPath)) { ok = true; QFile::moveToTrash(srcPath); }
                doneCount++;
                progress.setValue(doneCount);
                QApplication::processEvents();
            }
        } else {
            if (fi.isDir()) {
                QDir().mkpath(destPath);
                copyDirRecursiveProgress(srcPath, destPath, doneCount, totalFiles, &progress, cancelled);
                ok = !cancelled;
            } else {
                ok = QFile::copy(srcPath, destPath);
                doneCount++;
                progress.setValue(doneCount);
                QApplication::processEvents();
            }
        }
        if (ok) copied++; else if (!cancelled) failed++;
    }
    progress.close();
    if (m_cutMode || isCutOp) { m_clipboardPaths.clear(); m_cutMode = false; }
    if (cancelled) {
        QMessageBox::information(this, tr("Cancelled"), tr("Operation cancelled by user."));
    } else if (failed > 0) {
        QMessageBox::warning(this, tr("Warning"),
            tr("%1 item(s) failed. Check file permissions / disk space.").arg(failed));
    }
    refreshDirectory();
}

bool PanelWidget::copyDirRecursive(const QString &src, const QString &dst)
{
    QDir srcDir(src);
    QDir dstDir(dst);
    bool allOk = true;
    for (const QString &entry : srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString srcE = srcDir.absoluteFilePath(entry);
        QString dstE = dstDir.absoluteFilePath(entry);
        if (QFileInfo(srcE).isDir()) {
            QDir().mkpath(dstE);
            if (!copyDirRecursive(srcE, dstE)) allOk = false;
        } else {
            if (!QFile::copy(srcE, dstE)) allOk = false;
        }
    }
    return allOk;
}

void PanelWidget::copyDirRecursiveProgress(const QString &src, const QString &dst,
                                           int &done, int total, QProgressDialog *dlg, bool &cancelled)
{
    if (cancelled) return;
    QDir srcDir(src);
    QDir dstDir(dst);
    for (const QString &entry : srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (cancelled) return;
        QString srcE = srcDir.absoluteFilePath(entry);
        QString dstE = dstDir.absoluteFilePath(entry);
        if (QFileInfo(srcE).isDir()) {
            QDir().mkpath(dstE);
            copyDirRecursiveProgress(srcE, dstE, done, total, dlg, cancelled);
        } else {
            QFile::copy(srcE, dstE);
            done++;
            if (dlg) {
                dlg->setValue(done);
                QApplication::processEvents();
                if (dlg->wasCanceled()) cancelled = true;
            }
        }
    }
}

int PanelWidget::countFilesInDir(const QString &dir)
{
    int count = 0;
    QDir d(dir);
    for (const QString &entry : d.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString path = d.absoluteFilePath(entry);
        if (QFileInfo(path).isDir()) count += countFilesInDir(path);
        else count++;
    }
    return count;
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QStringList paths;
    int dirCount = 0, fileCount = 0;
    for (const QModelIndex &idx : selected) {
        QString path = m_fileModel->filePath(mapToSource(idx));
        paths.append(path);
        if (QFileInfo(path).isDir()) dirCount++; else fileCount++;
    }
    QString msg;
    if (paths.size() == 1) {
        QFileInfo fi(paths[0]);
        msg = tr("Are you sure you want to move \"%1\" to trash?").arg(fi.fileName());
        if (fi.isDir()) msg += tr("\n\nThis will move this folder and all its contents to trash.");
    } else {
        msg = tr("Are you sure you want to move %1 item(s) to trash?").arg(paths.size());
        if (dirCount > 0) msg += tr("\n%1 folder(s)").arg(dirCount);
        if (fileCount > 0) msg += tr("\n%1 file(s)").arg(fileCount);
    }
    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("Move to Trash"));
    msgBox.setText(msg);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(tr("Move to Trash"));
    if (msgBox.exec() != QMessageBox::Yes) return;
    int failed = 0;
    for (const QString &path : paths) {
        QFileInfo fi(path);
        if (QFile::moveToTrash(path)) continue; // success — moved to trash
        // Fallback: if trash fails, permanent delete
        bool ok = fi.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
        if (!ok) failed++;
    }
    if (failed > 0)
        QMessageBox::warning(this, tr("Error"),
            tr("%1 item(s) could not be moved to trash (permission denied).").arg(failed));
    refreshDirectory();
}

void PanelWidget::renameSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString oldPath = m_fileModel->filePath(mapToSource(selected.first()));
    QFileInfo fi(oldPath);
    bool ok;
    QString newName = QInputDialog::getText(this, tr("Rename"), tr("New name:"), QLineEdit::Normal, fi.fileName(), &ok);
    if (!ok || newName.isEmpty() || newName == fi.fileName()) return;
    QString newPath = fi.absolutePath() + "/" + newName;
    if (QFile::rename(oldPath, newPath)) {
        refreshDirectory();
    } else {
        QMessageBox::warning(this, tr("Error"), tr("Failed to rename \"%1\".").arg(fi.fileName()));
    }
}

void PanelWidget::onFilesDropped(const QStringList &paths, const QString &targetDir, Qt::DropAction action)
{
    bool isMove = (action == Qt::MoveAction);
    int failed = 0;

    for (const QString &srcPath : paths) {
        QFileInfo fi(srcPath);
        QString destPath = QDir(targetDir).absoluteFilePath(fi.fileName());

        // Skip if source and target are the same
        if (srcPath == destPath) continue;

        // If destination exists, prompt for confirmation
        if (QFileInfo::exists(destPath)) {
            QMessageBox::StandardButton answer = QMessageBox::question(
                this, tr("Overwrite"),
                tr("\"%1\" already exists. Overwrite?").arg(fi.fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) continue;
            // Remove existing target before copy
            QFileInfo dInfo(destPath);
            if (dInfo.isDir()) QDir(destPath).removeRecursively();
            else QFile::remove(destPath);
        }

        bool ok = false;
        if (isMove) {
            if (fi.isDir()) {
                QDir().mkpath(destPath);
                ok = copyDirRecursive(srcPath, destPath);
                if (ok) QFile::moveToTrash(srcPath); // move original to trash
                if (ok && QDir(srcPath).exists()) QDir(srcPath).removeRecursively();
            } else {
                // Try rename first (fast, same fs), fall back to copy+trash
                if (QFile::rename(srcPath, destPath)) ok = true;
                else if (QFile::copy(srcPath, destPath)) { ok = true; QFile::moveToTrash(srcPath); }
            }
        } else {
            if (fi.isDir()) {
                QDir().mkpath(destPath);
                ok = copyDirRecursive(srcPath, destPath);
            } else {
                ok = QFile::copy(srcPath, destPath);
            }
        }
        if (!ok) failed++;
    }
    if (failed > 0)
        QMessageBox::warning(this, tr("Warning"), tr("%1 item(s) could not be copied/moved (permission or other error).").arg(failed));
    refreshDirectory();
}

void PanelWidget::createDirectory()
{
    bool ok;
    QString name = QInputDialog::getText(this, tr("Create Directory"), tr("Directory name:"), QLineEdit::Normal, QString(), &ok);
    if (ok && !name.isEmpty()) {
        QString fullPath = QDir(currentDirectory()).absoluteFilePath(name);
        QDir dir;
        if (dir.mkdir(fullPath)) {
            refreshDirectory();
        } else {
            // Determine why it failed
            QString reason;
            if (dir.exists(fullPath)) reason = tr("A file or directory with this name already exists.");
            else if (!QFileInfo(currentDirectory()).isWritable()) reason = tr("No write permission in this directory.");
            else reason = tr("Unknown error (permission denied or invalid name).");
            QMessageBox::warning(this, tr("Create Directory"), tr("Failed to create directory.\n%1").arg(reason));
        }
    }
}

void PanelWidget::refreshDirectory()
{
    QString currentPath = currentDirectory();
    m_fileModel->setRootPath(currentPath);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(currentPath)));
}

void PanelWidget::navigateBack()
{
    // Always go back to parent directory (one level up)
    QString currentPath = currentDirectory();
    QDir currentDir(currentPath);
    
    // Check if we can go up (i.e., we're not at root)
    if (currentDir.cdUp()) {
        QString parentPath = currentDir.absolutePath();
        // Add current directory to forward history (so we can go forward back)
        m_navigationForwardHistory.push(currentPath);
        // Navigate to parent directory
        m_navigationBackHistory.push(parentPath);
        m_fileModel->setRootPath(parentPath);
        m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(parentPath)));
        m_pathEdit->setText(parentPath);
        emit directoryChanged(parentPath);
        updateNavButtonState();
    }
    // If we're already at root, don't navigate (but button stays enabled)
}

void PanelWidget::navigateForward()
{
    if (!canNavigateForward()) return;
    m_navigationBackHistory.push(currentDirectory());
    QString path = m_navigationForwardHistory.pop();
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
    m_pathEdit->setText(path);
    emit directoryChanged(path);
    updateNavButtonState();
}

void PanelWidget::updateNavButtonState()
{
    // Always enable the back button as per user requirement
    if (m_backAction) m_backAction->setEnabled(true);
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
        ? QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
        : QDir::AllEntries | QDir::NoDotAndDotDot);
    // Force filter refresh by resetting root path
    QString path = currentDirectory();
    m_fileModel->setRootPath("");
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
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
        m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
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

void PanelWidget::reloadFileColors(const QMap<QString, QColor> &colors)
{
    // Update the internal color map
    for (auto it = colors.begin(); it != colors.end(); ++it)
        m_fileTypeColors[it.key()] = it.value();

    // Force the view to repaint
    m_fileView->viewport()->update();
}

void PanelWidget::reloadFonts(int menuSize, bool menuBold, int toolbarSize, bool toolbarBold,
                               int fileListSize, bool fileListBold)
{
    Q_UNUSED(menuSize);
    Q_UNUSED(menuBold);
    Q_UNUSED(toolbarSize);
    Q_UNUSED(toolbarBold);

    // Update file list font via the main window's stylesheet mechanism
    // The actual application happens in MainWindow::applySettingsToUI()
    // Here we just trigger a viewport refresh
    m_fileView->viewport()->update();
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

QByteArray PanelWidget::headerState() const
{
    return m_fileView->header()->saveState();
}

void PanelWidget::restoreHeaderState(const QByteArray &state)
{
    m_fileView->header()->restoreState(state);
}

void PanelWidget::setColumnWidth(int section, int size)
{
    m_fileView->setColumnWidth(section, size);
}