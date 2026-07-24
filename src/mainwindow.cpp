#include "mainwindow.h"
#include "panelwidget.h"
#include "filesystemmanager.h"
#include "networkmanager.h"
#include "pluginmanager.h"
#include "localizationmanager.h"
#include "settingsmanager.h"
#include "settingsdialog.h"
#include "networkadmindialog.h"
#include <QSplitter>
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QMenu>
#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QSettings>
#include <QFont>
#include <QVBoxLayout>
#include <QProcess>
#include <QHeaderView>
#include <QResizeEvent>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_syncingColumnWidth(false)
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

    // Apply persisted font/color settings
    applySettingsToUI();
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
    // Central widget with vertical layout: splitter on top, command line below
    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *centralLayout = new QVBoxLayout(centralWidget);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_splitter = new QSplitter(Qt::Horizontal, centralWidget);
    m_splitter->setHandleWidth(20);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setStyleSheet(
        "QSplitter::handle {"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
        "    stop:0 #c0c0c0, stop:0.5 #e8e8e8, stop:1 #c0c0c0);"
        "  width: 20px;"
        "  border-left: 1px solid #a0a0a0;"
        "  border-right: 1px solid #a0a0a0;"
        "}"
    );

    m_leftPanel = new PanelWidget(m_splitter);
    m_rightPanel = new PanelWidget(m_splitter);

    m_splitter->addWidget(m_leftPanel);
    m_splitter->addWidget(m_rightPanel);

    // Equal stretch — keep panels symmetric on resize
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);

    // Sync column widths between panels
    connect(m_leftPanel->headerView(), &QHeaderView::sectionResized,
            this, [this](int section, int oldSize, int newSize) {
        if (!m_syncingColumnWidth) {
            m_syncingColumnWidth = true;
            m_rightPanel->setColumnWidth(section, newSize);
            m_syncingColumnWidth = false;
        }
    });
    connect(m_rightPanel->headerView(), &QHeaderView::sectionResized,
            this, [this](int section, int oldSize, int newSize) {
        if (!m_syncingColumnWidth) {
            m_syncingColumnWidth = true;
            m_leftPanel->setColumnWidth(section, newSize);
            m_syncingColumnWidth = false;
        }
    });

    centralLayout->addWidget(m_splitter, 1); // stretch factor 1

    // Command line will be inserted after splitter
    setupCommandLine(centralLayout);

    setCentralWidget(centralWidget);

    // Force center the splitter once the window is shown
    QTimer::singleShot(0, this, [this]() {
        int total = m_splitter->width();
        int handle = m_splitter->handleWidth(); // 20px
        int half = (total - handle) / 2;
        m_splitter->setSizes({half, total - handle - half});
    });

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
    connect(settingsAction, &QAction::triggered, this, [this](){
        SettingsDialog *dialog = new SettingsDialog(m_settingsManager, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &SettingsDialog::settingsApplied, this, &MainWindow::applySettingsToUI);
        dialog->open();
    });

    QAction *networkAction = toolsMenu->addAction(tr("&Network Tools"));
    networkAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    connect(networkAction, &QAction::triggered, this, [this](){
        NetworkAdminDialog *dialog = new NetworkAdminDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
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
    // No main toolbar - panel toolbars handle this
}

void MainWindow::setupCommandLine(QVBoxLayout *layout)
{
    // Create a horizontal layout for the command line bar with two sections
    QWidget *commandLineWidget = new QWidget(this);
    QHBoxLayout *commandLineLayout = new QHBoxLayout(commandLineWidget);
    commandLineLayout->setContentsMargins(0, 0, 0, 0);
    commandLineLayout->setSpacing(0);

    // Create command line widgets with unified style
    m_commandLineLeft = createCommandLineWidget(tr("Left panel command..."));
    m_commandLine = createCommandLineWidget(tr("Right panel command..."));

    connect(m_commandLineLeft, &QLineEdit::returnPressed, this, [this]() {
        QString cmd = m_commandLineLeft->text().trimmed();
        if (cmd.isEmpty()) return;

        // Execute command on left panel's current directory
        QString workDir = m_leftPanel->currentDirectory();

        // Execute the command
        QProcess::startDetached("/bin/sh", QStringList() << "-c" << cmd, workDir);

        m_commandLineLeft->deselect();
    });

    connect(m_commandLine, &QLineEdit::returnPressed, this, [this]() {
        QString cmd = m_commandLine->text().trimmed();
        if (cmd.isEmpty()) return;

        // Execute command on right panel's current directory
        QString workDir = m_rightPanel->currentDirectory();

        // Execute the command
        QProcess::startDetached("/bin/sh", QStringList() << "-c" << cmd, workDir);

        m_commandLine->deselect();
    });

    commandLineLayout->addWidget(m_commandLineLeft);
    commandLineLayout->addWidget(m_commandLine);

    layout->addWidget(commandLineWidget);
}

QLineEdit* MainWindow::createCommandLineWidget(const QString &placeholderText)
{
    QLineEdit *lineEdit = new QLineEdit(this);
    lineEdit->setPlaceholderText(placeholderText);
    lineEdit->setStyleSheet(
        "QLineEdit {"
        "  background: white;"
        "  color: blue;"
        "  border: 1px solid #d0d0d0;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );
    return lineEdit;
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
        // No need to update command line text since they're command inputs
    });

    connect(m_rightPanel, &PanelWidget::directoryChanged, this, [this](const QString &path) {
        m_settingsManager->setRightPanelPath(path);
        // No need to update command line text since they're command inputs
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

void MainWindow::applySettingsToUI()
{
    int menuSize = m_settingsManager->getMenuFontSize();
    bool menuBold = m_settingsManager->getMenuFontBold();
    int toolbarSize = m_settingsManager->getToolbarFontSize();
    bool toolbarBold = m_settingsManager->getToolbarFontBold();
    int fileListSize = m_settingsManager->getFileListFontSize();
    bool fileListBold = m_settingsManager->getFileListFontBold();

    // Build stylesheet with current font settings
    setStyleSheet(
        "QMainWindow {"
        "  background: #ececec;"
        "}"
        "QMenuBar {"
        "  background: #f5f5f5;"
        "  border-bottom: 1px solid #ddd;"
        "  padding: 2px 0;"
        "  font-size: " + QString::number(menuSize) + "px;"
        "  font-weight: " + QString(menuBold ? "bold" : "normal") + ";"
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
        "  font-size: " + QString::number(menuSize) + "px;"
        "  font-weight: " + QString(menuBold ? "bold" : "normal") + ";"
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
        "  width: 20px;"
        "}"
        "QTreeView {"
        "  background: white;"
        "  border: none;"
        "  font-size: " + QString::number(fileListSize) + "px;"
        "  font-weight: " + QString(fileListBold ? "bold" : "normal") + ";"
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

    // Update command line font and styling - use same font size as defined in original code
    m_commandLine->setStyleSheet(
        "QLineEdit {"
        "  background: white;"
        "  color: blue;"
        "  border: 1px solid #d0d0d0;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );

    // Update left command line styling - use same font size as defined in original code
    m_commandLineLeft->setStyleSheet(
        "QLineEdit {"
        "  background: white;"
        "  color: blue;"
        "  border: 1px solid #d0d0d0;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );

    // Apply toolbar font via the toolbar stylesheet
    m_leftPanel->reloadFonts(menuSize, menuBold, toolbarSize, toolbarBold, fileListSize, fileListBold);
    m_rightPanel->reloadFonts(menuSize, menuBold, toolbarSize, toolbarBold, fileListSize, fileListBold);

    // Reload colors
    QMap<QString, QColor> colors;
    for (const QString &key : m_settingsManager->getFileTypeKeys())
        colors[key] = m_settingsManager->getFileTypeColor(key);
    m_leftPanel->reloadFileColors(colors);
    m_rightPanel->reloadFileColors(colors);
}

void MainWindow::saveWindowState()
{
    m_settingsManager->setSetting("window/geometry", saveGeometry());
    m_settingsManager->setSetting("window/state", saveState());
    m_settingsManager->setSetting("window/splitter", m_splitter->saveState());
    m_settingsManager->setSetting("leftPanel/header", m_leftPanel->headerState());
    m_settingsManager->setSetting("rightPanel/header", m_rightPanel->headerState());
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

    QVariant leftHeader = m_settingsManager->getSetting("leftPanel/header");
    if (leftHeader.isValid()) m_leftPanel->restoreHeaderState(leftHeader.toByteArray());

    QVariant rightHeader = m_settingsManager->getSetting("rightPanel/header");
    if (rightHeader.isValid()) m_rightPanel->restoreHeaderState(rightHeader.toByteArray());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveWindowState();
    QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    // Keep splitter handle centered
    if (m_splitter) {
        int total = m_splitter->width();
        int handle = m_splitter->handleWidth();
        int half = (total - handle) / 2;
        m_splitter->setSizes({half, total - handle - half});
    }
}