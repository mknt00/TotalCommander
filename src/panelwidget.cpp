#include "panelwidget.h"
#include "filesystemmanager.h"
#include "texteditorwindow.h"
#include "fileoperationservice.h"
#include "renamedialog.h"
#include "createdirdialog.h"
#include "extractdialog.h"
#include "progressdialog.h"
#include "inputdialog.h"
#include "fileopworker.h"
#include "archiveworker.h"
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

bool PanelWidget::s_cutMode = false;
QStringList PanelWidget::s_clipboardPaths;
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
#include <QThread>
#include <QHash>
#include <QAtomicInt>
#include <QSettings>
#include <QElapsedTimer>
#include <QTextStream>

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
// ============================================================
// Single source of truth for extension → category mapping.
// ============================================================
enum FileCategory { CatDir, CatImage, CatPdf, CatDoc, CatArchive,
                    CatExe, CatAudio, CatVideo, CatCode, CatOther, CatCount };

static FileCategory categoryFor(const QFileInfo &fi)
{
    if (fi.isDir()) return CatDir;
    // Built once per process; O(1) lookup.
    static const QHash<QString, FileCategory> table = {
        {"jpg",CatImage},{"jpeg",CatImage},{"png",CatImage},{"gif",CatImage},
        {"bmp",CatImage},{"svg",CatImage},{"webp",CatImage},{"tiff",CatImage},
        {"pdf",CatPdf},
        {"doc",CatDoc},{"docx",CatDoc},{"txt",CatDoc},{"rtf",CatDoc},{"odt",CatDoc},
        {"zip",CatArchive},{"rar",CatArchive},{"7z",CatArchive},{"tar",CatArchive},
        {"gz",CatArchive},{"bz2",CatArchive},{"xz",CatArchive},{"zst",CatArchive},
        {"sh",CatExe},{"exe",CatExe},{"bin",CatExe},{"appimage",CatExe},{"AppImage",CatExe},
        {"mp3",CatAudio},{"wav",CatAudio},{"ogg",CatAudio},{"flac",CatAudio},{"aac",CatAudio},{"m4a",CatAudio},
        {"mp4",CatVideo},{"avi",CatVideo},{"mkv",CatVideo},{"mov",CatVideo},{"wmv",CatVideo},{"webm",CatVideo},
        {"cpp",CatCode},{"c",CatCode},{"h",CatCode},{"py",CatCode},{"js",CatCode},
        {"ts",CatCode},{"java",CatCode},{"rs",CatCode},{"go",CatCode},{"rb",CatCode},{"php",CatCode},
    };
    return table.value(fi.suffix().toLower(), CatOther);
}

static const QIcon &iconForCategory(FileCategory cat)
{
    // Cached once, never duplicated.
    static const QIcon icons[] = {
        QIcon(":/icons/folder.png"),     // Dir
        QIcon(":/icons/image.png"),      // Image
        QIcon(":/icons/pdf.png"),        // Pdf
        QIcon(":/icons/text.png"),       // Doc
        QIcon(":/icons/archive.png"),    // Archive
        QIcon(":/icons/executable.png"), // Exe
        QIcon(":/icons/audio.png"),      // Audio
        QIcon(":/icons/video.png"),      // Video
        QIcon(":/icons/code.png"),       // Code
        QIcon(":/icons/file.png"),       // Other
    };
    return icons[cat];
}

static const QColor &colorForCategory(FileCategory cat)
{
    static const QColor colors[] = {
        QColor(0,80,200),    // Dir — blue
        QColor(200,110,0),   // Image — orange
        QColor(200,20,60),   // Pdf — red
        QColor(30,155,60),   // Doc — green
        QColor(200,20,60),   // Archive — red (same as Pdf)
        QColor(130,50,180),  // Exe — purple
        QColor(200,40,0),    // Audio — red-orange
        QColor(50,160,210),  // Video — cyan
        QColor(0,155,60),    // Code — green
        QColor(0,0,0),       // Other — black
    };
    return colors[cat];
}

// ============================================================
// Icon provider — one lookup call instead of chained if-else
// ============================================================
class AppIconProvider : public QAbstractFileIconProvider
{
public:
    QIcon icon(IconType type) const override {
        if (type == Folder) return iconForCategory(CatDir);
        return iconForCategory(CatOther);
    }
    QIcon icon(const QFileInfo &info) const override {
        return iconForCategory(categoryFor(info));
    }
};

// Delegate that applies file-type colors but forces black when selected
class FileViewDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        if (index.column() == 0) {
            const QFileSystemModel *model = qobject_cast<const QFileSystemModel *>(index.model());
            if (model) {
                QColor c = colorForCategory(categoryFor(model->fileInfo(index)));
                if (opt.state & QStyle::State_Selected) c = Qt::black;
                opt.palette.setColor(QPalette::Text, c);
                opt.palette.setColor(QPalette::WindowText, c);
            }
        }
        QApplication::style()->drawControl(QStyle::CE_ItemViewItem, &opt, painter);
    }
};

// ============================================================
// XDG Trash helpers (Linux ~/.local/share/Trash/)
// ============================================================

QString PanelWidget::trashPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Trash/files");
}

QString PanelWidget::trashInfoPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Trash/info");
}

bool PanelWidget::isInTrash() const
{
    QString trash = trashPath();
    QString cur = currentDirectory();
    return cur.startsWith(trash) || cur == trash;
}

// Read the original path from a .trashinfo metadata file.
// Format: [Trash Info]\nPath=/original/path\nDeletionDate=...
QString PanelWidget::originalPathFromTrashInfo(const QString &trashItemPath)
{
    QString infoFile = trashInfoPath() + "/"
                       + QFileInfo(trashItemPath).fileName() + ".trashinfo";
    QFile f(infoFile);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();

    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.startsWith("Path=")) {
            // XDG Trash Path field is URL-encoded (space -> %20, etc.)
            return QUrl::fromPercentEncoding(line.mid(5).toUtf8());
        }
    }
    return QString();
}

// ============================================================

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

// Worker that computes recursive sizes of directories in a background thread
class DirSizeWorker : public QObject
{
    Q_OBJECT
public:
    QStringList dirs;
    QHash<QString, qint64> results;
    // Points at a QAtomicInt owned by PanelWidget: the worker can be deleted
    // while a destructor is waiting on the thread, so the stop flag must
    // outlive it.
    QAtomicInt *stopFlag = nullptr;

public slots:
    void run()
    {
        for (const QString &dir : dirs) {
            if (!stopFlag || stopFlag->loadRelaxed()) break;
            results.insert(dir, computeSize(dir));
            emit dirDone(dir, results.value(dir));
            emit dirProgress(results.size(), dirs.size());
        }
        emit finished();
    }

signals:
    void dirDone(const QString &dir, qint64 size);
    void dirProgress(int done, int total);
    void finished();

private:
    qint64 computeSize(const QString &dir)
    {
        qint64 total = 0;
        QDir d(dir);
        const QFileInfoList entries = d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : entries) {
            if (stopFlag && stopFlag->loadRelaxed()) return total;
            if (fi.isDir() && !fi.isSymLink()) {
                total += computeSize(fi.absoluteFilePath());
            } else if (fi.isFile()) {
                total += fi.size();
            }
        }
        return total;
    }
};

// Model with icon provider + foreground colors + permissions column
class ColoredFSModel : public QFileSystemModel
{
public:
    ColoredFSModel(QObject *parent = nullptr) : QFileSystemModel(parent) {
        setIconProvider(new AppIconProvider());
        m_dirSizes = nullptr;
        m_showDirSizes = nullptr;
    }
    int columnCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return QFileSystemModel::columnCount(parent) + 1;
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == 3)
            return QObject::tr("Date");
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
        // Show computed directory sizes in the Size column when enabled
        if (index.column() == 1 && role == Qt::DisplayRole && m_showDirSizes && m_showDirSizes[0]) {
            QFileInfo fi = fileInfo(index);
            if (fi.isDir() && m_dirSizes && m_dirSizes->contains(fi.absoluteFilePath())) {
                qint64 sz = m_dirSizes->value(fi.absoluteFilePath());
                if (sz >= 1024*1024*1024) return QString::number(sz/1024.0/1024.0/1024.0, 'f', 1) + " GB";
                if (sz >= 1024*1024) return QString::number(sz/1024.0/1024.0, 'f', 1) + " MB";
                if (sz >= 1024) return QString::number(sz/1024.0, 'f', 1) + " KB";
                return QString::number(sz) + " B";
            }
        }
        if (index.column() == 4 && role == Qt::DisplayRole) {
            QFileInfo fi = fileInfo(index);
            return permissionsString(fi.permissions());
        }
        // Shorten Type column: just show extension or "Folder"
        if (index.column() == 2 && role == Qt::DisplayRole) {
            QFileInfo fi = fileInfo(index);
            if (fi.isDir()) return QStringLiteral("Folder");
            QString ext = fi.suffix().toLower();
            if (ext.isEmpty()) return QStringLiteral("file");
            return ext;
        }
        if (index.column() == 2 && role == Qt::TextAlignmentRole) {
            return static_cast<int>(Qt::AlignCenter);
        }
        // Date Modified: fixed-width 24h format for alignment
        if (index.column() == 3 && role == Qt::DisplayRole) {
            QFileInfo fi = fileInfo(index);
            QDateTime dt = fi.lastModified();
            if (!dt.isValid()) return {};
            return dt.toString("yyyy-MM-dd  HH:mm");
        }
        return QFileSystemModel::data(index, role);
    }
    // Pointers to the PanelWidget's dir-size state so the model can query it
    QHash<QString, qint64> *m_dirSizes;
    bool *m_showDirSizes;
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
    , m_fileOpService(new FileOperationService(this))
    , m_showHiddenFiles(false)
    , m_showDirSizes(false)
    , m_sizeThread(nullptr)
    , m_opThread(nullptr)
    , m_opWorker(nullptr)
{
    loadSizeCache();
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

PanelWidget::~PanelWidget()
{
    saveSizeCache();

    // Safely stop any running background task before its thread is destroyed.
    // Call cancel() directly — the flag is atomic. A queued invocation would
    // never be delivered: the worker's event loop only regains control after
    // run() returns, so wait() would time out and we'd end up terminating a
    // thread mid file-write.
    if (m_opThread && m_opThread->isRunning()) {
        if (auto *fop = qobject_cast<FileOpWorker *>(m_opWorker)) {
            fop->cancel();
        } else if (auto *aw = qobject_cast<ArchiveWorker *>(m_opWorker)) {
            aw->cancel();
        }
        // Wake a pending overwrite prompt so the worker can exit its wait loop.
        if (m_opWorker)
            QMetaObject::invokeMethod(m_opWorker, "overwriteReply",
                                      Qt::DirectConnection, Q_ARG(int, 2));
        m_opThread->quit();
        if (!m_opThread->wait(3000)) {
            m_opThread->terminate(); // last resort; the panel is going away
            m_opThread->wait();
        }
    }
    if (m_sizeThread && m_sizeThread->isRunning()) {
        m_dirSizeStop.storeRelaxed(1);
        m_sizeThread->quit();
        if (!m_sizeThread->wait(3000)) {
            m_sizeThread->terminate();
            m_sizeThread->wait();
        }
    }
}

void PanelWidget::setupUI()
{
    m_fileModel = new ColoredFSModel(this);
    m_fileModel->setRootPath(QDir::rootPath());
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_fileModel->setResolveSymlinks(true);
    ColoredFSModel *cfm = static_cast<ColoredFSModel*>(m_fileModel);
    cfm->m_dirSizes = &m_dirSizes;
    cfm->m_showDirSizes = &m_showDirSizes;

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
    m_fileView->setColumnWidth(1, 80);
    m_fileView->setColumnWidth(2, 70);
    m_fileView->setColumnWidth(3, 140);
    m_fileView->setColumnWidth(4, 80);

    m_fileView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_fileView->header()->setMinimumSectionSize(0);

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
    header->setStretchLastSection(false);
    header->setStyleSheet(
        "QHeaderView::section {"
        "  background:#f0f0f0; color:#555; padding:4px 8px;"
        "  border:none; border-bottom:1px solid #d0d0d0;"
        "  font-weight:normal; font-size:12px;"
        "}"
    );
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
            // Alt+Shift+Enter: compute and show all directory sizes
            if (keyEvent->modifiers().testFlag(Qt::AltModifier)
                    && keyEvent->modifiers().testFlag(Qt::ShiftModifier)) {
                computeDirSizes();
                return true;
            }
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

    // Run archiving in the background; progress shows on the status bar
    startZipWorker(zipFileName, filePaths);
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

    // Ask the user where to extract and with what options
    ExtractDialog extractDlg(filePath, currentDirectory(), this);
    if (extractDlg.exec() != QDialog::Accepted)
        return;

    QString targetDir = extractDlg.destinationDir();
    bool overwrite = extractDlg.overwrite();

    // Run extraction in the background; progress shows on the status bar
    startExtractWorker(filePath, targetDir, overwrite, ext, compoundExt);
}

void PanelWidget::openTrash()
{
    QString trash = trashPath();
    QDir().mkpath(trash);               // ensure it exists
    addNavigationHistory(trash);
    m_fileModel->setRootPath(trash);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(trash)));
    m_pathEdit->setText(trash);
    emit directoryChanged(trash);
    updateNavButtonState();
}

void PanelWidget::restoreFromTrash()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    int restored = 0;
    int failed = 0;

    for (const QModelIndex &idx : selected) {
        QString trashItemPath = m_fileModel->filePath(mapToSource(idx));
        QString originalPath = originalPathFromTrashInfo(trashItemPath);

        if (originalPath.isEmpty()) {
            failed++;
            continue;
        }

        // Ensure the original parent directory exists
        QDir().mkpath(QFileInfo(originalPath).absolutePath());

        if (QFile::rename(trashItemPath, originalPath)) {
            // Remove the .trashinfo metadata file
            QString infoFile = trashInfoPath() + "/"
                               + QFileInfo(trashItemPath).fileName() + ".trashinfo";
            QFile::remove(infoFile);
            restored++;
        } else {
            failed++;
        }
    }

    refreshDirectory();

    if (failed > 0)
        QMessageBox::warning(this, tr("Restore"),
            tr("Restored %1 file(s), %2 failed.").arg(restored).arg(failed));
    else if (restored > 0)
        QMessageBox::information(this, tr("Restore"),
            tr("%1 file(s) restored to original location.").arg(restored));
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
    m_restoreAction = m_contextMenu->addAction(tr("Restore to Original Location"));
    m_restoreAction->setVisible(false);           // shown only inside trash
    m_contextMenu->addSeparator();
    m_createDirAction = m_contextMenu->addAction(tr("New Directory"));
    m_createFileAction = m_contextMenu->addAction(tr("New File"));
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
    connect(m_restoreAction, &QAction::triggered, this, &PanelWidget::restoreFromTrash);
    connect(m_createDirAction, &QAction::triggered, this, &PanelWidget::createDirectory);
    connect(m_createFileAction, &QAction::triggered, this, &PanelWidget::createFile);
    connect(m_refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
    connect(m_toggleHiddenAction, &QAction::triggered, this, &PanelWidget::toggleHiddenFiles);
}

void PanelWidget::setupToolBar()
{
    m_toolBar = new QToolBar(this);
    m_toolBar->setWindowTitle(tr("Panel Toolbar"));
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize(QSize(26, 26));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setStyleSheet(
        "QToolBar { background:#f5f5f5; border-bottom:1px solid #ddd; padding:1px; spacing:1px; }"
        "QToolButton { border:1px solid transparent; border-radius:3px; padding:3px; }"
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
    m_toolBar->addSeparator();
    m_trashAction = m_toolBar->addAction(QIcon(":/icons/trash.png"), QString());
    m_trashAction->setToolTip(tr("Trash"));

    connect(m_backAction, &QAction::triggered, this, &PanelWidget::navigateBack);
    connect(m_forwardAction, &QAction::triggered, this, &PanelWidget::navigateForward);
    connect(copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
    connect(deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
    connect(m_trashAction, &QAction::triggered, this, &PanelWidget::openTrash);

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
        openFile(path);
    }
}

static bool isScriptFile(const QString &path)
{
    QString lower = path.toLower();
    return lower.endsWith(".sh") || lower.endsWith(".bash") ||
           lower.endsWith(".py") || lower.endsWith(".pl") ||
           lower.endsWith(".rb") || lower.endsWith(".js") ||
           lower.endsWith(".lua") || lower.endsWith(".php") ||
           lower.endsWith(".awk") || lower.endsWith(".fish");
}

void PanelWidget::openFile(const QString &path)
{
    QFileInfo fi(path);
    if (!fi.isFile()) return;

    if (isScriptFile(path)) {
        // Run script in terminal
        if (QProcess::startDetached("gnome-terminal", {"--", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
        if (QProcess::startDetached("konsole", {"--hold", "-e", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
        if (QProcess::startDetached("xterm", {"-hold", "-e", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
    } else if (fi.isExecutable()) {
        QProcess::startDetached(path);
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

    // Restore action: only visible when inside trash and items are selected
    bool inTrash = isInTrash();
    m_restoreAction->setVisible(inTrash);
    m_restoreAction->setEnabled(inTrash && !selected.isEmpty());

    // Selection-dependent actions
    bool hasSelection = !selected.isEmpty();
    m_copyAction->setEnabled(hasSelection);
    m_moveAction->setEnabled(hasSelection);
    m_deleteAction->setEnabled(hasSelection);

    // Paste: enabled if clipboard has paths
    m_pasteAction->setEnabled(!s_clipboardPaths.isEmpty());

    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

void PanelWidget::openSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString path = m_fileModel->filePath(mapToSource(selected.first()));
    openFile(path);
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
    s_clipboardPaths.clear();
    s_cutMode = false;
    for (const QModelIndex &idx : selected)
        s_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : s_clipboardPaths)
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
    s_clipboardPaths.clear();
    s_cutMode = true;
    for (const QModelIndex &idx : selected)
        s_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QClipboard *clipboard = QApplication::clipboard();
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : s_clipboardPaths)
        urls.append(QUrl::fromLocalFile(path));
    mimeData->setUrls(urls);
    // Store cut-mode flag — "1" so the other panel knows this is a cut operation
    mimeData->setData("application/x-totalcommander-cut", "1");
    clipboard->setMimeData(mimeData);
}

void PanelWidget::pasteClipboard()
{
    if (s_clipboardPaths.isEmpty()) return;

    QString destDir = currentDirectory();
    if (s_cutMode) {
        startFileOp(FileOpWorker::Move, s_clipboardPaths, destDir);
    } else {
        startFileOp(FileOpWorker::Copy, s_clipboardPaths, destDir);
    }
    if (s_cutMode) { s_clipboardPaths.clear(); s_cutMode = false; }
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    // Shift+Delete → permanent delete, bypass the trash.
    // Inside trash → always permanent (items are already trashed).
    bool permanent = isInTrash()
        || (QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0;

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
        if (permanent)
            msg = tr("Are you sure you want to permanently delete \"%1\"?\nThis cannot be undone.")
                      .arg(fi.fileName());
        else
            msg = tr("Are you sure you want to move \"%1\" to trash?").arg(fi.fileName());
        if (fi.isDir())
            msg += permanent
                ? tr("\n\nThis will permanently delete this folder and all its contents.")
                : tr("\n\nThis will move this folder and all its contents to trash.");
    } else {
        if (permanent)
            msg = tr("Are you sure you want to permanently delete %1 item(s)?\nThis cannot be undone.")
                      .arg(paths.size());
        else
            msg = tr("Are you sure you want to move %1 item(s) to trash?").arg(paths.size());
        if (dirCount > 0) msg += tr("\n%1 folder(s)").arg(dirCount);
        if (fileCount > 0) msg += tr("\n%1 file(s)").arg(fileCount);
    }

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(permanent ? tr("Permanent Delete") : tr("Move to Trash"));
    msgBox.setText(msg);
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(permanent ? tr("Delete Permanently")
                                                       : tr("Move to Trash"));
    if (msgBox.exec() != QMessageBox::Yes) return;
    startFileOp(FileOpWorker::Delete, paths, QString(), permanent);
}

void PanelWidget::renameSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString oldPath = m_fileModel->filePath(mapToSource(selected.first()));
    QFileInfo fi(oldPath);

    RenameDialog dlg(oldPath, this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString newName = dlg.newName();
    if (newName.isEmpty() || newName == fi.fileName()) return;
    QString newPath = fi.absolutePath() + "/" + newName;
    QFile f(oldPath);
    if (f.rename(newPath)) {
        refreshDirectory();
    } else {
        QString reason = f.errorString();
        if (reason.isEmpty())
            reason = tr("The name may already be in use or you lack permission.");
        QMessageBox::warning(this, tr("Error"),
            tr("Failed to rename \"%1\".\n%2").arg(fi.fileName()).arg(reason));
    }
}

void PanelWidget::onFilesDropped(const QStringList &paths, const QString &targetDir, Qt::DropAction action)
{
    bool isMove = (action == Qt::MoveAction);
    startFileOp(isMove ? FileOpWorker::Move : FileOpWorker::Copy, paths, targetDir);
}

void PanelWidget::createDirectory()
{
    CreateDirDialog dlg(currentDirectory(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString name = dlg.dirName();
    if (!name.isEmpty()) {
        QString fullPath = QDir(currentDirectory()).absoluteFilePath(name);
        if (m_fileOpService->createDirectory(fullPath, this)) {
            refreshDirectory();
        }
    }
}

void PanelWidget::createFile()
{
    bool ok = false;
    QString name = InputDialog::getText(tr("New File"), tr("File name:"),
                                        QString(), &ok, this);
    if (!ok || name.trimmed().isEmpty()) return;
    QString fullPath = QDir(currentDirectory()).absoluteFilePath(name.trimmed());
    if (m_fileOpService->createFile(fullPath, this)) {
        refreshDirectory();
    }
}

void PanelWidget::startFileOp(int mode, const QStringList &sources, const QString &destDir,
                              bool permanent)
{
    if (sources.isEmpty()) return;
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    QString verb = (mode == FileOpWorker::Copy) ? tr("Copying")
                 : (mode == FileOpWorker::Move) ? tr("Moving")
                 : tr("Deleting");

    m_opFailures.clear();
    m_opThread = new QThread(this);
    auto *worker = new FileOpWorker;
    worker->setRequest(static_cast<FileOpWorker::Mode>(mode), sources, destDir, permanent);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &FileOpWorker::run);
    connect(worker, &FileOpWorker::progress, this,
            [this, verb](int done, int total, const QString &cur) {
                emit statusProgress(tr("%1: %2 (%3/%4)").arg(verb, cur).arg(done).arg(total),
                                    done, total);
            });
    connect(worker, &FileOpWorker::overwriteRequested, this, &PanelWidget::askOverwrite);
    connect(worker, &FileOpWorker::failure, this,
            [this](const QString &path, const QString &reason) {
                m_opFailures.append({path, reason});
            });
    connect(worker, &FileOpWorker::finished, this, &PanelWidget::onFileOpFinished);
    connect(worker, &FileOpWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &FileOpWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("%1...").arg(verb), 0, 0);
    m_opThread->start();
}

void PanelWidget::askOverwrite(const QString &destPath)
{
    auto *worker = qobject_cast<FileOpWorker *>(sender());
    if (!worker) return;
    QFileInfo fi(destPath);
    QMessageBox::StandardButton ans = QMessageBox::question(
        this, tr("Overwrite"),
        tr("\"%1\" already exists. Overwrite?").arg(fi.fileName()),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
    int reply = (ans == QMessageBox::Yes) ? 0 : (ans == QMessageBox::No) ? 1 : 2;
    QMetaObject::invokeMethod(worker, "overwriteReply", Qt::QueuedConnection,
                              Q_ARG(int, reply));
}

void PanelWidget::onFileOpFinished(int success, int failed, bool cancelled)
{
    Q_UNUSED(success);
    emit statusProgressFinished();
    m_opWorker = nullptr;
    if (cancelled && m_opFailures.isEmpty()) {
        // The user cancelled a still-clean operation — no failure report.
        refreshDirectory();
        return;
    }
    if (!m_opFailures.isEmpty()) {
        Q_UNUSED(failed);
        int n = m_opFailures.size();
        QString detail;
        for (const FileOpFailure &fr : m_opFailures)
            detail += tr("- %1: %2\n").arg(fr.path).arg(fr.reason);
        QMessageBox::warning(this, tr("Operation incomplete"),
            tr("%n item(s) could not be processed:\n", "", n) + detail.left(3000));
        m_opFailures.clear();
    }
    refreshDirectory();
}

void PanelWidget::startZipWorker(const QString &zipFileName, const QStringList &filePaths)
{
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    m_opThread = new QThread(this);
    auto *worker = new ArchiveWorker;
    worker->setRequestZip(zipFileName, filePaths);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &ArchiveWorker::run);
    connect(worker, &ArchiveWorker::progress, this,
            [this](int done, int total, const QString &cur) {
                emit statusProgress(tr("Creating ZIP: %1 (%2/%3)").arg(cur).arg(done).arg(total),
                                    done, total);
            });
    connect(worker, &ArchiveWorker::finished, this,
            [this](bool success, bool cancelled, const QString &errorDetail) {
                emit statusProgressFinished();
                m_opWorker = nullptr;
                if (cancelled) {
                    QMessageBox::information(this, tr("Cancelled"), tr("ZIP creation cancelled."));
                } else if (success) {
                    QMessageBox::information(this, tr("Success"), tr("ZIP file created successfully!"));
                } else {
                    QMessageBox::critical(this, tr("Error"),
                        errorDetail.isEmpty() ? tr("Failed to create ZIP file.") : errorDetail);
                }
                refreshDirectory();
            });
    connect(worker, &ArchiveWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &ArchiveWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("Creating ZIP archive..."), 0, 0);
    m_opThread->start();
}

void PanelWidget::startExtractWorker(const QString &filePath, const QString &targetDir,
                                     bool overwrite, const QString &ext, const QString &compoundExt)
{
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    m_opThread = new QThread(this);
    auto *worker = new ArchiveWorker;
    worker->setRequestExtract(filePath, targetDir, overwrite, ext, compoundExt);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &ArchiveWorker::run);
    connect(worker, &ArchiveWorker::progress, this,
            [this](int done, int total, const QString &cur) {
                Q_UNUSED(done); Q_UNUSED(total);
                emit statusProgress(cur, 0, 0);
            });
    connect(worker, &ArchiveWorker::finished, this,
            [this](bool success, bool cancelled, const QString &errorDetail) {
                emit statusProgressFinished();
                m_opWorker = nullptr;
                if (cancelled) {
                    QMessageBox::information(this, tr("Cancelled"), tr("Extraction cancelled."));
                } else if (success) {
                    QMessageBox::information(this, tr("Success"), tr("Archive extracted successfully!"));
                } else {
                    QMessageBox::warning(this, tr("Error"),
                        tr("Failed to extract archive.\n%1").arg(errorDetail));
                }
                refreshDirectory();
            });
    connect(worker, &ArchiveWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &ArchiveWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("Extracting archive..."), 0, 0);
    m_opThread->start();
}

void PanelWidget::refreshDirectory()
{
    QString currentPath = currentDirectory();

    // QFileSystemModel watches the filesystem and re-reads changed
    // directories on its own, so the old forced re-population
    // (setRootPath("") round-trip) — a full re-scan after every operation —
    // is unnecessary. Only the size caches need attention: evict entries
    // whose directory changed since they were computed.
    const QFileInfoList subdirs = QDir(currentPath)
        .entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : subdirs) {
        const QString path = fi.absoluteFilePath();
        auto mt = m_mtimeCache.constFind(path);
        if (mt != m_mtimeCache.constEnd()
            && fi.lastModified().toMSecsSinceEpoch() != *mt) {
            m_sizeCache.remove(path);
            m_mtimeCache.erase(mt);
            m_sizeCacheOrder.removeAll(path);
            m_dirSizes.remove(path);
        }
    }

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

// Directly sets the workers' atomic cancel flags — safe to call from the
// GUI thread while the workers are running.
void PanelWidget::cancelCurrentOperation()
{
    if (auto *fop = qobject_cast<FileOpWorker *>(m_opWorker))
        fop->cancel();
    else if (auto *aw = qobject_cast<ArchiveWorker *>(m_opWorker))
        aw->cancel();
    m_dirSizeStop.storeRelaxed(1);
}

void PanelWidget::computeDirSizes()
{
    // Real toggle: the second invocation hides the sizes column again.
    if (m_showDirSizes) {
        m_showDirSizes = false;
        m_dirSizes.clear();
        m_fileView->viewport()->update();
        emit statusProgressFinished();
        return;
    }

    // If already running, just refresh the view to show current sizes
    if (m_sizeThread && m_sizeThread->isRunning()) {
        m_fileView->viewport()->update();
        return;
    }

    m_showDirSizes = true;

    // Collect immediate subdirectories of the current directory
    QStringList dirs;
    QDir cur(currentDirectory());
    for (const QFileInfo &fi : cur.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        dirs.append(fi.absoluteFilePath());
    }
    if (dirs.isEmpty()) {
        m_fileView->viewport()->update();
        return;
    }

    // Check cache first — only compute uncached dirs
    QStringList dirsToCompute;
    for (const QString &dir : dirs) {
        if (m_sizeCache.contains(dir)) {
            m_dirSizes[dir] = m_sizeCache.value(dir);
        } else {
            dirsToCompute.append(dir);
        }
    }
    if (!dirsToCompute.isEmpty()) {
        m_fileView->viewport()->update();
    }

    if (dirsToCompute.isEmpty()) {
        // All cached — just refresh
        m_fileView->viewport()->update();
        return;
    }

    m_sizeThread = new QThread(this);
    DirSizeWorker *worker = new DirSizeWorker;
    worker->dirs = dirsToCompute;
    m_dirSizeStop.storeRelaxed(0);
    worker->stopFlag = &m_dirSizeStop;
    worker->moveToThread(m_sizeThread);

    connect(m_sizeThread, &QThread::started, worker, &DirSizeWorker::run);
    connect(worker, &DirSizeWorker::dirDone, this, [this](const QString &dir, qint64 size){
        m_dirSizes[dir] = size;
        rememberSize(dir, size);
        m_fileView->viewport()->update();
    });
    connect(worker, &DirSizeWorker::dirProgress, this,
        [this](int done, int total) {
            emit statusProgress(tr("Calculating directory sizes... (%1/%2)")
                                    .arg(done).arg(total),
                                done, total);
        });
    connect(worker, &DirSizeWorker::finished, this, [this](){
        emit statusProgressFinished();
        m_fileView->viewport()->update();
        // Signal to refresh the column
        m_fileModel->setRootPath(currentDirectory());
        m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(currentDirectory())));
    });
    connect(worker, &DirSizeWorker::finished, m_sizeThread, &QThread::quit);
    connect(worker, &DirSizeWorker::finished, worker, &QObject::deleteLater);
    connect(m_sizeThread, &QThread::finished, m_sizeThread, &QObject::deleteLater);
    connect(m_sizeThread, &QThread::finished, this, [this]() {
        m_sizeThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
    });

    emit statusProgress(tr("Calculating directory sizes..."), 0, 0);
    m_sizeThread->start();
}

void PanelWidget::loadSizeCache()
{
    QSettings settings("TotalCommander", "DirSizeCache");
    int count = settings.beginReadArray("sizes");
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        QString path = settings.value("path").toString();
        qint64 sz = settings.value("size").toLongLong();
        qint64 mtime = settings.value("mtime").toLongLong();
        if (path.isEmpty()) continue;

        QFileInfo fi(path);
        // Reject stale entries: directory gone or modified since cached.
        if (!fi.exists() || fi.lastModified().toMSecsSinceEpoch() != mtime)
            continue;

        m_sizeCache.insert(path, sz);
        m_mtimeCache.insert(path, mtime);
        m_sizeCacheOrder.append(path);
    }
    settings.endArray();
}

void PanelWidget::rememberSize(const QString &dir, qint64 size)
{
    if (!m_sizeCache.contains(dir)) {
        m_sizeCacheOrder.append(dir);
    }
    m_sizeCache.insert(dir, size);
    qint64 mt = QFileInfo(dir).lastModified().toMSecsSinceEpoch();
    m_mtimeCache.insert(dir, mt);

    // Bounded: drop oldest entries when the cache exceeds 500.
    while (m_sizeCache.size() > 500 && !m_sizeCacheOrder.isEmpty()) {
        QString oldest = m_sizeCacheOrder.takeFirst();
        m_sizeCache.remove(oldest);
        m_mtimeCache.remove(oldest);
    }
}

void PanelWidget::saveSizeCache()
{
    QSettings settings("TotalCommander", "DirSizeCache");
    settings.remove("sizes");
    settings.beginWriteArray("sizes");
    int idx = 0;
    for (const QString &path : m_sizeCacheOrder) {
        if (!m_sizeCache.contains(path)) continue;
        settings.setArrayIndex(idx++);
        settings.setValue("path", path);
        settings.setValue("size", m_sizeCache.value(path));
        settings.setValue("mtime", m_mtimeCache.value(path));
    }
    settings.endArray();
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
QStringList PanelWidget::getClipboardPaths() const { return s_clipboardPaths; }
bool PanelWidget::isCutMode() const { return s_cutMode; }
void PanelWidget::clearClipboard() { s_clipboardPaths.clear(); s_cutMode = false; }

QIcon PanelWidget::getFileIcon(const QString &filePath)
{
    return iconForCategory(categoryFor(QFileInfo(filePath)));
}

void PanelWidget::reloadFileColors(const QMap<QString, QColor> &colors)
{
    m_userColors = colors;
    m_fileView->viewport()->update();
}

void PanelWidget::reloadFonts(int menuSize, bool menuBold, int toolbarSize, bool toolbarBold,
                               int fileListSize, bool fileListBold)
{
    Q_UNUSED(menuSize);
    Q_UNUSED(menuBold);
    Q_UNUSED(toolbarSize);
    Q_UNUSED(toolbarBold);
    Q_UNUSED(fileListSize);
    Q_UNUSED(fileListBold);

    // Update file list font via the main window's stylesheet mechanism
    // The actual application happens in MainWindow::applySettingsToUI()
    // Here we just trigger a viewport refresh
    m_fileView->viewport()->update();
}

QColor PanelWidget::getFileColor(const QString &filePath)
{
    QFileInfo fi(filePath);
    // User override takes precedence, keyed by the category label.
    QString key = getFileType(filePath).toLower();
    auto it = m_userColors.find(key);
    if (it != m_userColors.end()) return *it;
    return colorForCategory(categoryFor(fi));
}

QString PanelWidget::getFileType(const QString &filePath)
{
    switch (categoryFor(QFileInfo(filePath))) {
    case CatDir:     return tr("Directory");
    case CatImage:   return tr("Image");
    case CatPdf:     return tr("PDF");
    case CatDoc:     return tr("Document");
    case CatArchive: return tr("Archive");
    case CatExe:     return tr("Executable");
    case CatAudio:   return tr("Audio");
    case CatVideo:   return tr("Video");
    case CatCode:    return tr("Code");
    default:         return tr("File");
    }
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
#include "panelwidget.moc"
