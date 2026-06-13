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

    // macOS-inspired global stylesheet
    setStyleSheet(
        "QMainWindow {"
        "  background: #ececec;"
        "}"
        "QMenuBar {"
        "  background: #f5f5f5;"
        "  border-bottom: 1px solid #ddd;"
        "  padding: 2px 0;"
        "  font-size: 13px;"
        "}"
        "QMenuBar::item {"
        "  padding: 4px 12px;"
        "  background: transparent;"
        "}"
        "QMenuBar::item:selected {"
        "  background: #e0e0e0;"
        "  border-radius: 4px;"
        "}"
        "QMenu {"
        "  background: white;"
        "  border: 1px solid #d0d0d0;"
        "  border-radius: 6px;"
        "  padding: 4px;"
        "  font-size: 13px;"
        "}"
        "QMenu::item {"
        "  padding: 6px 30px 6px 20px;"
        "  border-radius: 4px;"
        "}"
        "QMenu::item:selected {"
        "  background: #0078d7;"
        "  color: white;"
        "}"
        "QMenu::separator {"
        "  height: 1px;"
        "  background: #e0e0e0;"
        "  margin: 4px 10px;"
        "}"
        "QStatusBar {"
        "  background: #f5f5f5;"
        "  border-top: 1px solid #ddd;"
        "  font-size: 12px;"
        "  color: #666;"
        "}"
        "QSplitter::handle {"
        "  background: #d0d0d0;"
        "  width: 2px;"
        "}"
        "QTreeView {"
        "  background: white;"
        "  border: none;"
        "  font-size: 13px;"
        "  outline: none;"
        "}"
        "QTreeView::item {"
        "  padding: 3px 0;"
        "  border-radius: 4px;"
        "}"
        "QTreeView::item:hover {"
        "  background: #e8f0fe;"
        "}"
        "QHeaderView::section {"
        "  background: #f0f0f0;"
        "  color: #555;"
        "  padding: 4px 8px;"
        "  border: none;"
        "  border-bottom: 1px solid #d0d0d0;"
        "  border-right: 1px solid #e0e0e0;"
        "  font-weight: normal;"
        "  font-size: 12px;"
        "}"
    );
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
    // No toolbar - removed as requested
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
    m_settingsManager->loadSettings();
    restoreWindowState();
}

void MainWindow::saveWindowState()
{
    m_settingsManager->setSetting("window/geometry", saveGeometry());
    m_settingsManager->setSetting("window/state", saveState());
    m_settingsManager->setSetting("window/splitter", m_splitter->saveState());
}

void MainWindow::restoreWindowState()
{
    QVariant geom = m_settingsManager->getSetting("window/geometry");
    if (geom.isValid()) restoreGeometry(geom.toByteArray());
    else resize(900, 600);

    QVariant state = m_settingsManager->getSetting("window/state");
    if (state.isValid()) restoreState(state.toByteArray());

    QVariant splitter = m_settingsManager->getSetting("window/splitter");
    if (splitter.isValid()) m_splitter->restoreState(splitter.toByteArray());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveWindowState();
    QMainWindow::closeEvent(event);
}