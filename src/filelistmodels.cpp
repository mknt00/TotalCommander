#include "filelistmodels.h"

#include <QApplication>
#include <QPainter>
#include <QStyle>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QUrl>
#include <QMimeData>

// ============================================================
// Single source of truth for extension → category mapping.
// ============================================================

FileCategory categoryFor(const QFileInfo &fi)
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

const QIcon &iconForCategory(FileCategory cat)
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

const QColor &colorForCategory(FileCategory cat)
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
// DragDropTreeView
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
// AppIconProvider / FileViewDelegate
// ============================================================

QIcon AppIconProvider::icon(IconType type) const
{
    if (type == Folder) return iconForCategory(CatDir);
    return iconForCategory(CatOther);
}

QIcon AppIconProvider::icon(const QFileInfo &info) const
{
    return iconForCategory(categoryFor(info));
}

void FileViewDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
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

// ============================================================
// DirFirstProxyModel
// ============================================================

void DirFirstProxyModel::setFilterText(const QString &text)
{
    if (m_filter == text) return;
    m_filter = text;
    invalidateFilter();
}

bool DirFirstProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_filter.isEmpty())
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);

    QFileSystemModel *fsModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (!fsModel)
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);

    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    // Directories always stay visible so the tree remains navigable.
    if (fsModel->isDir(idx))
        return true;

    const QString name = fsModel->fileName(idx);
    if (m_filter.contains('*') || m_filter.contains('?'))
        return QRegularExpression::fromWildcard(m_filter, Qt::CaseInsensitive)
            .match(name).hasMatch();
    return name.contains(m_filter, Qt::CaseInsensitive);
}

bool DirFirstProxyModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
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

// ============================================================
// ColoredFSModel
// ============================================================

ColoredFSModel::ColoredFSModel(QObject *parent)
    : QFileSystemModel(parent)
{
    setIconProvider(new AppIconProvider());
    m_dirSizes = nullptr;
    m_showDirSizes = nullptr;
}

void ColoredFSModel::setDirSizeSource(QHash<QString, qint64> *sizes, const bool *showFlag)
{
    m_dirSizes = sizes;
    m_showDirSizes = showFlag;
}

int ColoredFSModel::columnCount(const QModelIndex &parent) const
{
    return QFileSystemModel::columnCount(parent) + 1;
}

QVariant ColoredFSModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == 3)
        return QObject::tr("Date");
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == 4)
        return QObject::tr("Attributes");
    return QFileSystemModel::headerData(section, orientation, role);
}

QVariant ColoredFSModel::data(const QModelIndex &index, int role) const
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
        QFileDevice::Permissions p = fi.permissions();
        QString s;
        s += (p & QFileDevice::ReadOwner)  ? 'r' : '-';
        s += (p & QFileDevice::WriteOwner) ? 'w' : '-';
        s += (p & QFileDevice::ExeOwner)   ? 'x' : '-';
        s += (p & QFileDevice::ReadGroup)  ? 'r' : '-';
        s += (p & QFileDevice::WriteGroup) ? 'w' : '-';
        s += (p & QFileDevice::ExeGroup)   ? 'x' : '-';
        s += (p & QFileDevice::ReadOther)  ? 'r' : '-';
        s += (p & QFileDevice::WriteOther) ? 'w' : '-';
        s += (p & QFileDevice::ExeOther)   ? 'x' : '-';
        return s;
    }
    // Shorten Type column: just show extension or "Folder"
    if (index.column() == 2 && role == Qt::DisplayRole) {
        QFileInfo fi = fileInfo(index);
        if (fi.isDir()) return QObject::tr("Folder");
        QString ext = fi.suffix().toLower();
        if (ext.isEmpty()) return QObject::tr("file");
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
