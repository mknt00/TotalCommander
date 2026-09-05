#ifndef FILELISTMODELS_H
#define FILELISTMODELS_H

#include <QTreeView>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QAbstractFileIconProvider>
#include <QHash>
#include <QIcon>
#include <QColor>

// ---------------------------------------------------------------------------
// File-type categorization shared by the models, the delegate, and PanelWidget
// ---------------------------------------------------------------------------

enum FileCategory { CatDir, CatImage, CatPdf, CatDoc, CatArchive,
                    CatExe, CatAudio, CatVideo, CatCode, CatOther, CatCount };

FileCategory categoryFor(const QFileInfo &fi);
const QIcon &iconForCategory(FileCategory cat);
const QColor &colorForCategory(FileCategory cat);

// ---------------------------------------------------------------------------
// DragDropTreeView — supports internal and cross-panel drag-drop
// ---------------------------------------------------------------------------

class DragDropTreeView : public QTreeView
{
    Q_OBJECT
public:
    explicit DragDropTreeView(QWidget *parent = nullptr);

signals:
    void filesDropped(const QStringList &paths, const QString &targetDir, Qt::DropAction action);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
};

// Icon provider — one lookup call instead of chained if-else
class AppIconProvider : public QAbstractFileIconProvider
{
public:
    QIcon icon(IconType type) const override;
    QIcon icon(const QFileInfo &info) const override;
};

// Delegate that applies file-type colors but forces black when selected
class FileViewDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
};

// Proxy model that always sorts directories first, then files. Also carries
// the type-to-filter text for the panel (directories stay visible so the
// folder tree remains navigable).
class DirFirstProxyModel : public QSortFilterProxyModel
{
public:
    explicit DirFirstProxyModel(QObject *parent = nullptr)
        : QSortFilterProxyModel(parent) {}

    void setFilterText(const QString &text);
    QString filterText() const { return m_filter; }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    QString m_filter;
};

// Model with icon provider + foreground colors + permissions column
class ColoredFSModel : public QFileSystemModel
{
public:
    explicit ColoredFSModel(QObject *parent = nullptr);

    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    QVariant data(const QModelIndex &index, int role) const override;

    // Pointers to the PanelWidget's dir-size state so the model can query it
    void setDirSizeSource(QHash<QString, qint64> *sizes, const bool *showFlag);

private:
    QHash<QString, qint64> *m_dirSizes;
    const bool *m_showDirSizes;
};

#endif // FILELISTMODELS_H
