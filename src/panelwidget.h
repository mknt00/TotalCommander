#ifndef PANELWIDGET_H
#define PANELWIDGET_H

#include <QWidget>
#include <QFileSystemModel>
#include <QTreeView>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QHeaderView>
#include <QToolBar>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QIcon>
#include <QColor>
#include <QVariant>
#include <QStack>
#include <QFileInfo>
#include <QStringList>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QPoint>
#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>
#include <JlCompress.h>
#include <QFileDialog>
#include <QMessageBox>

class FileSystemManager;
class FileOperationService;

// Custom tree view with drag-and-drop support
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

class PanelWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PanelWidget(QWidget *parent = nullptr);
    ~PanelWidget();

    void setDirectory(const QString &path);
    QString currentDirectory() const;
    QStringList getClipboardPaths() const;
    bool isCutMode() const;
    void clearClipboard();
    QFileInfo getFileInfoForIndex(const QModelIndex &index) const;
    QColor getFileColor(const QString &filePath);
    QIcon getFileIcon(const QString &filePath);
    QByteArray headerState() const;
    void restoreHeaderState(const QByteArray &state);
    void reloadFileColors(const QMap<QString, QColor> &colors);
    void reloadFonts(int menuSize, bool menuBold, int toolbarSize, bool toolbarBold,
                     int fileListSize, bool fileListBold);
    QHeaderView *headerView() const { return m_fileView->header(); }
    void setColumnWidth(int section, int size);
    QTreeView *getTreeView() const { return m_fileView; }
    void selectAllFiles() { m_fileView->selectAll(); }
    QStringList selectedFilePaths() const;

signals:
    void directoryChanged(const QString &path);
    void fileActivated(const QString &path);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onDirectoryChanged(const QString &path);
    void onItemActivated(const QModelIndex &index);
    void onItemDoubleClicked(const QModelIndex &index);
    void onContextMenuRequested(const QPoint &point);
    void deleteSelected();
    void renameSelected();
    void createDirectory();
    void sortByName();
    void sortBySize();
    void sortByType();
    void sortByDate();
    void navigateBack();
    void navigateForward();
    void openSelected();
    void openSelectedWith();
    void openInEditor();
    void zipSelected();
    void unzipSelected();
    void onFilesDropped(const QStringList &paths, const QString &targetDir, Qt::DropAction action);

public slots:
    void toggleHiddenFiles();
    void copySelected();
    void moveSelected();
    void pasteClipboard();
    void refreshDirectory();
    void computeDirSizes();

private:
    void setupUI();
    void setupConnections();
    void setupContextMenu();
    void setupToolBar();
    void setupColumnHeaders();
    void setupFileIcons();
    void setupFileColorCoding();
    void updatePathEdit();
    QString getFileType(const QString &filePath);
    QString getFormattedFileSize(qint64 size);
    QString getFormattedDateTime(const QDateTime &dateTime);
    void setupFilePreview();
    void setupSorting();
    void setupVisualIndicators();
    void addNavigationHistory(const QString &path);
    bool canNavigateBack();
    bool canNavigateForward();
    void updateNavButtonState();
    bool extractZipArchive(const QString &archivePath, const QString &targetDir);
    void addDirectoryToZip(class QuaZip &zip, const QString &dirPath, const QString &basePath);
    QModelIndex mapToSource(const QModelIndex &proxyIndex) const;

    DragDropTreeView *m_fileView;
    QFileSystemModel *m_fileModel;
    class QSortFilterProxyModel *m_proxyModel;
    QLineEdit *m_pathEdit;
    QToolBar *m_toolBar;
    QMenu *m_contextMenu;
    QAction *m_copyAction;
    QAction *m_moveAction;
    QAction *m_pasteAction;
    QAction *m_deleteAction;
    QAction *m_renameAction;
    QAction *m_createDirAction;
    QAction *m_refreshAction;
    QAction *m_sortByNameAction;
    QAction *m_sortBySizeAction;
    QAction *m_sortByTypeAction;
    QAction *m_sortByDateAction;
    QAction *m_toggleHiddenAction;
    QAction *m_backAction;
    QAction *m_forwardAction;
    QAction *m_openAction;
    QAction *m_openWithAction;
     QAction *m_openInEditorAction;
     QAction *m_zipAction;
     QAction *m_unzipAction;
     QVBoxLayout *m_layout;
     FileSystemManager *m_fileSystemManager;
     FileOperationService *m_fileOpService;
     QMap<QString, QIcon> m_fileIcons;
     QMap<QString, QColor> m_fileTypeColors;
     bool m_showHiddenFiles;
     bool m_cutMode;
     QStringList m_clipboardPaths;
     QString m_statusMessage;
     QStack<QString> m_navigationBackHistory;
     QStack<QString> m_navigationForwardHistory;
     QHash<QString, qint64> m_dirSizes;
     QHash<QString, qint64> m_sizeCache;
     bool m_showDirSizes;
     class QThread *m_sizeThread;
     class QProgressDialog *m_sizeProgress;
     void loadSizeCache();
     void saveSizeCache();
};

#endif // PANELWIDGET_H