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

PanelWidget::PanelWidget(QWidget *parent)
    : QWidget(parent)
    , m_fileSystemManager(new FileSystemManager(this))
{
    setupUI();
    setupConnections();
    setupContextMenu();
    setupToolBar();

    // Set initial directory to home
    setDirectory(QDir::homePath());
}

PanelWidget::~PanelWidget()
{
}

void PanelWidget::setupUI()
{
    m_fileModel = new QFileSystemModel(this);
    m_fileModel->setRootPath(QDir::rootPath());

    m_fileView = new QTreeView(this);
    m_fileView->setModel(m_fileModel);
    m_fileView->setRootIndex(m_fileModel->index(QDir::homePath()));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);

    // Hide columns we don't need
    m_fileView->setHeaderHidden(true);
    m_fileView->setColumnHidden(1, true); // Size column
    m_fileView->setColumnHidden(2, true); // Type column
    m_fileView->setColumnHidden(3, true); // Date column

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());

    m_layout = new QVBoxLayout(this);
    m_layout->addWidget(m_pathEdit);
    m_layout->addWidget(m_fileView);

    setLayout(m_layout);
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
    m_moveAction = m_contextMenu->addAction(tr("Move"));
    m_deleteAction = m_contextMenu->addAction(tr("Delete"));
    m_contextMenu->addSeparator();
    m_createDirAction = m_contextMenu->addAction(tr("New Directory"));
    m_refreshAction = m_contextMenu->addAction(tr("Refresh"));

    connect(m_copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(m_moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(m_deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(m_createDirAction, &QAction::triggered, this, &PanelWidget::createDirectory);
    connect(m_refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
}

void PanelWidget::setupToolBar()
{
    m_toolBar = new QToolBar(this);
    m_toolBar->setWindowTitle(tr("Panel Toolbar"));

    QAction *copyAction = m_toolBar->addAction(tr("Copy"));
    QAction *moveAction = m_toolBar->addAction(tr("Move"));
    QAction *deleteAction = m_toolBar->addAction(tr("Delete"));
    QAction *refreshAction = m_toolBar->addAction(tr("Refresh"));

    connect(copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);

    m_layout->insertWidget(0, m_toolBar);
}

void PanelWidget::onDirectoryChanged(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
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
    // This function is called when an item is activated (single-clicked)
    // but we don't need specific implementation for now
}

void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

void PanelWidget::copySelected()
{
    // Implementation for copy operation
    // This would get the selected files and copy them
    QMessageBox::information(this, tr("Copy"), tr("Copy functionality not implemented yet"));
}

void PanelWidget::moveSelected()
{
    // Implementation for move operation
    // This would get the selected files and move them
    QMessageBox::information(this, tr("Move"), tr("Move functionality not implemented yet"));
}

void PanelWidget::deleteSelected()
{
    // Implementation for delete operation
    // This would get the selected files and delete them
    QMessageBox::information(this, tr("Delete"), tr("Delete functionality not implemented yet"));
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
            QMessageBox::information(this, tr("Create Directory"), tr("Directory created successfully"));
        } else {
            QMessageBox::warning(this, tr("Create Directory"), tr("Failed to create directory"));
        }
    }
}

void PanelWidget::refreshDirectory()
{
    QString currentPath = currentDirectory();
    setDirectory(currentPath);
}

void PanelWidget::setDirectory(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        m_fileModel->setRootPath(path);
        m_fileView->setRootIndex(m_fileModel->index(path));
        m_pathEdit->setText(path);
        emit directoryChanged(path);
    }
}

QString PanelWidget::currentDirectory() const
{
    return m_pathEdit->text();
}