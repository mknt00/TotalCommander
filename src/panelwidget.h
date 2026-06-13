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
#include <QStyledItemDelegate>
#include <QPainter>
#include <QPixmap>
#include <QIcon>
#include <QColor>
#include <QVariant>
#include <QStack>
#include <QFileInfo>
#include <QStringList>

class FileSystemManager;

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

signals:
    void directoryChanged(const QString &path);
    void fileActivated(const QString &path);

private slots:
    void onDirectoryChanged(const QString &path);
    void onItemActivated(const QModelIndex &index);
    void onItemDoubleClicked(const QModelIndex &index);
    void onContextMenuRequested(const QPoint &point);
    void copySelected();
    void moveSelected();
    void pasteClipboard();
    void deleteSelected();
    void createDirectory();
    void refreshDirectory();
    void sortByName();
    void sortBySize();
    void sortByType();
    void sortByDate();
    void toggleHiddenFiles();
    void navigateBack();
    void navigateForward();

private:
    void setupUI();
    void setupConnections();
    void setupContextMenu();
    void setupToolBar();
    void setupColumnHeaders();
    void setupFileIcons();
    void setupFileColorCoding();
    void setupItemDelegate();
    void updatePathEdit();
    QIcon getFileIcon(const QString &filePath);
    QString getFileType(const QString &filePath);
    QString getFormattedFileSize(qint64 size);
    QString getFormattedDateTime(const QDateTime &dateTime);
    void setupFilePreview();
    void setupSorting();
    void setupVisualIndicators();
    void addNavigationHistory(const QString &path);
    bool canNavigateBack();
    bool canNavigateForward();
    void copyDirRecursive(const QString &src, const QString &dst);
    void updateNavButtonState();

    QTreeView *m_fileView;
    QFileSystemModel *m_fileModel;
    QLineEdit *m_pathEdit;
    QToolBar *m_toolBar;
    QMenu *m_contextMenu;
    QAction *m_copyAction;
    QAction *m_moveAction;
    QAction *m_pasteAction;
    QAction *m_deleteAction;
    QAction *m_createDirAction;
    QAction *m_refreshAction;
    QAction *m_sortByNameAction;
    QAction *m_sortBySizeAction;
    QAction *m_sortByTypeAction;
    QAction *m_sortByDateAction;
    QAction *m_toggleHiddenAction;
    QAction *m_backAction;
    QAction *m_forwardAction;
    QVBoxLayout *m_layout;
    FileSystemManager *m_fileSystemManager;
    QMap<QString, QIcon> m_fileIcons;
    QMap<QString, QColor> m_fileTypeColors;
    bool m_showHiddenFiles;
    bool m_cutMode;
    QStringList m_clipboardPaths;
    QString m_statusMessage;
    QStack<QString> m_navigationBackHistory;
    QStack<QString> m_navigationForwardHistory;
};

#endif // PANELWIDGET_H