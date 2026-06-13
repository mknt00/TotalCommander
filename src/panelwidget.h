#ifndef PANELWIDGET_H
#define PANELWIDGET_H

#include <QWidget>
#include <QFileSystemModel>
#include <QTreeView>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QToolBar>
#include <QHeaderView>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>

class FileSystemManager;

class PanelWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PanelWidget(QWidget *parent = nullptr);
    ~PanelWidget();

    void setDirectory(const QString &path);
    QString currentDirectory() const;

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
    void deleteSelected();
    void createDirectory();
    void refreshDirectory();

private:
    void setupUI();
    void setupConnections();
    void setupContextMenu();
    void setupToolBar();
    void updatePathEdit();

    QTreeView *m_fileView;
    QFileSystemModel *m_fileModel;
    QLineEdit *m_pathEdit;
    QToolBar *m_toolBar;
    QMenu *m_contextMenu;
    QAction *m_copyAction;
    QAction *m_moveAction;
    QAction *m_deleteAction;
    QAction *m_createDirAction;
    QAction *m_refreshAction;
    QVBoxLayout *m_layout;
    FileSystemManager *m_fileSystemManager;
};

#endif // PANELWIDGET_H