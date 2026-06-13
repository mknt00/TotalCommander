#include "mainwindow.h"
#include "panelwidget.h"
#include "filesystemmanager.h"
#include "networkmanager.h"
#include "pluginmanager.h"
#include "localizationmanager.h"
#include "settingsmanager.h"
#include <QSplitter>
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QMenu>
#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QSettings>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupComponents();
    setupUI();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    setupConnections();
    setupLocalization();
    setupSettings();

    // Set window title to "Total Commander"
    setWindowTitle(tr("Total Commander"));
}

MainWindow::~MainWindow()
{
}

void MainWindow::setupComponents()
{
    m_fileSystemManager = new FileSystemManager(this);
    m_networkManager = new NetworkManager(this);
    m_pluginManager = new PluginManager(this);
    m_localizationManager = new LocalizationManager(this);
    m_settingsManager = new SettingsManager(this);
}

void MainWindow::setupUI()
{
    m_splitter = new QSplitter(this);
    m_leftPanel = new PanelWidget(this);
    m_rightPanel = new PanelWidget(this);

    m_splitter->addWidget(m_leftPanel);
    m_splitter->addWidget(m_rightPanel);

    setCentralWidget(m_splitter);

    // Set initial splitter sizes
    m_splitter->setSizes(QList<int>() << 300 << 300);

    // Set initial directories from settings or default
    QString leftPath = m_settingsManager->getLeftPanelPath();
    QString rightPath = m_settingsManager->getRightPanelPath();

    m_leftPanel->setDirectory(leftPath);
    m_rightPanel->setDirectory(rightPath);
}

void MainWindow::setupMenuBar()
{
    m_menuBar = new QMenuBar(this);
    QMenu *fileMenu = m_menuBar->addMenu(tr("&File"));
    QMenu *editMenu = m_menuBar->addMenu(tr("&Edit"));
    QMenu *viewMenu = m_menuBar->addMenu(tr("&View"));
    QMenu *toolsMenu = m_menuBar->addMenu(tr("&Tools"));
    QMenu *helpMenu = m_menuBar->addMenu(tr("&Help"));

    // File menu actions
    QAction *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, qApp, &QApplication::quit);

    // Edit menu actions
    QAction *copyAction = editMenu->addAction(tr("&Copy"));
    QAction *cutAction = editMenu->addAction(tr("&Cut"));
    QAction *pasteAction = editMenu->addAction(tr("&Paste"));

    // View menu actions
    QAction *refreshAction = viewMenu->addAction(tr("&Refresh"));

    // Tools menu actions
    QAction *settingsAction = toolsMenu->addAction(tr("&Settings"));
    connect(settingsAction, &QAction::triggered, this, [](){
        // Show settings dialog
    });

    // Help menu actions
    QAction *aboutAction = helpMenu->addAction(tr("&About"));
    connect(aboutAction, &QAction::triggered, this, [](){
        // Show about dialog
    });

    setMenuBar(m_menuBar);
}

void MainWindow::setupToolBar()
{
    m_toolBar = new QToolBar(this);
    m_toolBar->setWindowTitle(tr("Main Toolbar"));

    // Add toolbar actions
    QAction *refreshAction = m_toolBar->addAction(tr("Refresh"));
    QAction *copyAction = m_toolBar->addAction(tr("Copy"));
    QAction *cutAction = m_toolBar->addAction(tr("Cut"));
    QAction *pasteAction = m_toolBar->addAction(tr("Paste"));

    addToolBar(m_toolBar);
}

void MainWindow::setupStatusBar()
{
    m_statusBar = new QStatusBar(this);
    setStatusBar(m_statusBar);
    m_statusBar->showMessage(tr("Total Commander ready"));
}

void MainWindow::setupConnections()
{
    // Connect panel navigation
    connect(m_leftPanel, &PanelWidget::directoryChanged, this, [this](const QString &path) {
        m_settingsManager->setLeftPanelPath(path);
    });

    connect(m_rightPanel, &PanelWidget::directoryChanged, this, [this](const QString &path) {
        m_settingsManager->setRightPanelPath(path);
    });

    // Connect file operations
    connect(m_leftPanel, &PanelWidget::fileActivated, this, [](const QString &path) {
        // Handle file activation in left panel
    });

    connect(m_rightPanel, &PanelWidget::fileActivated, this, [](const QString &path) {
        // Handle file activation in right panel
    });
}

void MainWindow::setupLocalization()
{
    // Switch to language from settings or default
    QString language = m_settingsManager->getCurrentLanguage();
    m_localizationManager->switchLanguage(language);
}

void MainWindow::setupSettings()
{
    // Load settings if any
    m_settingsManager->loadSettings();
}