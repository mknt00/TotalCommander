#include "mainwindow.h"
#include "panelwidget.h"
#include "localizationmanager.h"
#include "settingsmanager.h"
#include "settingsdialog.h"
#include "networkadmindialog.h"
#include "filesearchdialog.h"
#include "syncdialog.h"
#include "batchrenamedialog.h"
#include "diffdialog.h"
#include "checksumdialog.h"
#include "processdialog.h"
#include "terminalwidget.h"
#include "splitmergedialog.h"
#include "permissiondialog.h"
#include "systeminfodialog.h"
#include "bookmarkmanager.h"
#include "quickviewwidget.h"
#include "thememanager.h"
#include "paneltabwidget.h"
#include <QSplitter>
#include <QMenuBar>
#include <QStatusBar>
#include <QProgressBar>
#include <QLabel>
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
#include <QPainter>
#include <QResizeEvent>
#include <QShowEvent>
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
    m_splitter->setHandleWidth(6);
    m_splitter->setChildrenCollapsible(false);

    m_leftPanel = new PanelTabWidget(m_splitter);
    m_rightPanel = new PanelTabWidget(m_splitter);

    m_splitter->addWidget(m_leftPanel);
    m_splitter->addWidget(m_rightPanel);

    // Custom paint for the center handle: gray-blue and starting at the
    // file-list header row instead of running to the very top.
    if (QWidget *handle = m_splitter->handle(1))
        handle->installEventFilter(this);

    // Equal stretch — keep panels symmetric on resize
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);

    // Column-width sync is wired per panel in setupConnections()/connectPanel()

    centralLayout->addWidget(m_splitter, 1); // stretch factor 1

    // Command line will be inserted after splitter
    setupCommandLine(centralLayout);

    setCentralWidget(centralWidget);

    // Set initial directories from settings or default
    QString leftPath = m_settingsManager->getLeftPanelPath();
    QString rightPath = m_settingsManager->getRightPanelPath();

    m_leftPanel->currentPanel()->setDirectory(leftPath);
    m_rightPanel->currentPanel()->setDirectory(rightPath);
    m_leftPanel->restorePaths(QStringLiteral("leftPanelTabs"));
    m_rightPanel->restorePaths(QStringLiteral("rightPanelTabs"));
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

    // Edit menu actions — connect to active panel's operations
    QAction *copyAction = editMenu->addAction(tr("&Copy"));
    copyAction->setShortcut(QKeySequence::Copy);
    connect(copyAction, &QAction::triggered, this, [this](){ activePanel()->copySelected(); });

    QAction *cutAction = editMenu->addAction(tr("&Cut"));
    cutAction->setShortcut(QKeySequence::Cut);
    connect(cutAction, &QAction::triggered, this, [this](){ activePanel()->moveSelected(); });

    QAction *pasteAction = editMenu->addAction(tr("&Paste"));
    pasteAction->setShortcut(QKeySequence::Paste);
    connect(pasteAction, &QAction::triggered, this, [this](){ activePanel()->pasteClipboard(); });

    QAction *selectAllAction = editMenu->addAction(tr("Select &All"));
    selectAllAction->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction, &QAction::triggered, this, [this](){ activePanel()->selectAllFiles(); });

    // View menu actions
    QAction *refreshAction = viewMenu->addAction(tr("&Refresh"));
    // Ctrl+R (Total Commander convention). F5 stays file-copy in the panels,
    // so the default QKeySequence::Refresh (F5 on Linux) would conflict.
    refreshAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    connect(refreshAction, &QAction::triggered, this, [this](){ activePanel()->refreshDirectory(); });

    // Switch panel action — plain Tab is handled by MainWindow::eventFilter
    // so text-entry widgets keep using Tab for focus travel/completion.
    QAction *switchPanelAction = viewMenu->addAction(tr("Switch &Panel\tTab"));
    connect(switchPanelAction, &QAction::triggered, this, &MainWindow::activateNextPanel);

    QAction *quickViewAction = viewMenu->addAction(tr("&Quick View\tF3"));
    quickViewAction->setStatusTip(tr("Show the focused file in the opposite panel (Esc to close)"));
    connect(quickViewAction, &QAction::triggered, this, &MainWindow::toggleQuickView);
    viewMenu->addSeparator();
    QAction *darkModeAction = viewMenu->addAction(tr("&Dark Mode"));
    darkModeAction->setCheckable(true);
    darkModeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    darkModeAction->setChecked(ThemeManager::instance()->isDark());
    connect(darkModeAction, &QAction::triggered, this, [](bool checked){
        ThemeManager::instance()->setTheme(checked ? ThemeManager::WindowsDark : ThemeManager::WindowsLight);
    });

    // Tools menu actions
    QAction *emptyTrashAction = toolsMenu->addAction(tr("&Empty Trash"));
    connect(emptyTrashAction, &QAction::triggered, this, &MainWindow::emptyTrash);
    toolsMenu->addSeparator();
    QAction *settingsAction = toolsMenu->addAction(tr("&Settings"));
    connect(settingsAction, &QAction::triggered, this, [this](){
        SettingsDialog *dialog = new SettingsDialog(m_settingsManager, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &SettingsDialog::settingsApplied, this, &MainWindow::applySettingsToUI);
        dialog->open();
    });

    toolsMenu->addSeparator();

    QAction *searchAction = toolsMenu->addAction(tr("&Search Files..."));
    searchAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    connect(searchAction, &QAction::triggered, this, [this](){
        FileSearchDialog *dlg = new FileSearchDialog(
            m_leftPanel->currentPanel()->currentDirectory(), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *syncAction = toolsMenu->addAction(tr("&Sync Directories..."));
    connect(syncAction, &QAction::triggered, this, [this](){
        SyncDialog *dlg = new SyncDialog(
            m_leftPanel->currentPanel()->currentDirectory(),
            m_rightPanel->currentPanel()->currentDirectory(), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *diffAction = toolsMenu->addAction(tr("&Compare Files..."));
    connect(diffAction, &QAction::triggered, this, [this](){
        QStringList leftSel = activePanel()->selectedFilePaths();
        QStringList rightSel = (m_activePanel == m_leftPanel->currentPanel())
            ? m_rightPanel->currentPanel()->selectedFilePaths() : m_leftPanel->currentPanel()->selectedFilePaths();
        QString left = leftSel.isEmpty() ? m_leftPanel->currentPanel()->currentDirectory() : leftSel.first();
        QString right = rightSel.isEmpty() ? m_rightPanel->currentPanel()->currentDirectory() : rightSel.first();
        DiffDialog *dlg = new DiffDialog(left, right, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *checksumAction = toolsMenu->addAction(tr("&Checksum..."));
    connect(checksumAction, &QAction::triggered, this, [this](){
        QStringList files = activePanel()->selectedFilePaths();
        if (files.isEmpty()) {
            QMessageBox::information(this, tr("Checksum"), tr("No files selected."));
            return;
        }
        ChecksumDialog *dlg = new ChecksumDialog(files, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    toolsMenu->addSeparator();

    QAction *batchRenameAction = toolsMenu->addAction(tr("&Batch Rename..."));
    // Ctrl+M matches the Total Commander multi-rename tool; Ctrl+R is Refresh.
    batchRenameAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    connect(batchRenameAction, &QAction::triggered, this, [this](){
        QStringList files = activePanel()->selectedFilePaths();
        if (files.isEmpty()) {
            QMessageBox::information(this, tr("Batch Rename"), tr("No files selected."));
            return;
        }
        BatchRenameDialog *dlg = new BatchRenameDialog(files, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *splitAction = toolsMenu->addAction(tr("Split / &Merge..."));
    connect(splitAction, &QAction::triggered, this, [this](){
        QStringList files = activePanel()->selectedFilePaths();
        SplitMergeDialog *dlg = new SplitMergeDialog(this);
        if (!files.isEmpty()) dlg->setInputFile(files.first());
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *permAction = toolsMenu->addAction(tr("&Permissions..."));
    connect(permAction, &QAction::triggered, this, [this](){
        QStringList files = activePanel()->selectedFilePaths();
        if (files.isEmpty()) {
            QMessageBox::information(this, tr("Permissions"), tr("No file selected."));
            return;
        }
        PermissionDialog *dlg = new PermissionDialog(files.first(), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    toolsMenu->addSeparator();

    QAction *processAction = toolsMenu->addAction(tr("&Process Manager"));
    processAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    connect(processAction, &QAction::triggered, this, [this](){
        ProcessDialog *dlg = new ProcessDialog(this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *sysInfoAction = toolsMenu->addAction(tr("System &Info"));
    connect(sysInfoAction, &QAction::triggered, this, [this](){
        SystemInfoDialog *dlg = new SystemInfoDialog(this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    QAction *networkAction = toolsMenu->addAction(tr("&Network Tools"));
    networkAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    connect(networkAction, &QAction::triggered, this, [this](){
        NetworkAdminDialog *dlg = new NetworkAdminDialog(this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    toolsMenu->addSeparator();
    QAction *terminalAction = toolsMenu->addAction(tr("&Terminal"));
    terminalAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    connect(terminalAction, &QAction::triggered, this, [this](){
        QDialog *dlg = new QDialog(this);
        dlg->setWindowTitle(tr("Terminal"));
        dlg->setMinimumSize(720, 460);
        dlg->resize(800, 500);
        dlg->setStyleSheet("QDialog { background-color: #0d1117; }");
        QVBoxLayout *layout = new QVBoxLayout(dlg);
        layout->setContentsMargins(0, 0, 0, 0);
        TerminalWidget *term = new TerminalWidget(dlg);
        term->setWorkingDirectory(m_leftPanel->currentPanel()->currentDirectory());
        layout->addWidget(term);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    // Bookmarks menu — wired to BookmarkManager so it is actually functional
    QMenu *bookmarkMenu = m_menuBar->addMenu(tr("&Bookmarks"));
    m_bookmarkManager = new BookmarkManager(bookmarkMenu, this);
    m_bookmarkManager->loadBookmarks();

    // Help menu actions
    QAction *aboutAction = helpMenu->addAction(tr("&About"));
    connect(aboutAction, &QAction::triggered, this, [](){
        QMessageBox::about(nullptr, tr("About Total Commander"),
            tr("Total Commander for Linux\nVersion 1.0.0\n\nA dual-panel file manager."));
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
        QString workDir = m_leftPanel->currentPanel()->currentDirectory();

        // Execute the command
        QProcess::startDetached("/bin/sh", QStringList() << "-c" << cmd, workDir);

        m_commandLineLeft->deselect();
    });

    connect(m_commandLine, &QLineEdit::returnPressed, this, [this]() {
        QString cmd = m_commandLine->text().trimmed();
        if (cmd.isEmpty()) return;

        // Execute command on right panel's current directory
        QString workDir = m_rightPanel->currentPanel()->currentDirectory();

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

    m_statusProgressLabel = new QLabel(this);
    m_statusProgressLabel->setVisible(false);
    m_statusProgressBar = new QProgressBar(this);
    m_statusProgressBar->setFixedWidth(180);
    m_statusProgressBar->setTextVisible(true);
    m_statusProgressBar->setRange(0, 0); // indeterminate until first progress
    m_statusProgressBar->setVisible(false);

    m_statusCancelButton = new QPushButton(tr("Cancel"), this);
    m_statusCancelButton->setFlat(true);
    m_statusCancelButton->setVisible(false);
    connect(m_statusCancelButton, &QPushButton::clicked, this, [this]() {
        if (m_progressSource)
            m_progressSource->currentPanel()->cancelCurrentOperation();
    });

    m_statusBar->addPermanentWidget(m_statusProgressLabel);
    m_statusBar->addPermanentWidget(m_statusProgressBar);
    m_statusBar->addPermanentWidget(m_statusCancelButton);
    m_statusBar->showMessage(tr("Total Commander ready"));
}

void MainWindow::onStatusProgress(const QString &text, int done, int total)
{
    // Remember which side's panel is busy so the Cancel button reaches it
    if (auto *tab = qobject_cast<PanelTabWidget *>(sender()))
        m_progressSource = tab;

    m_statusProgressLabel->setText(text);
    if (total > 0) {
        m_statusProgressBar->setRange(0, total);
        m_statusProgressBar->setValue(qBound(0, done, total));
    } else {
        // Indeterminate (busy) mode for tasks without a known total
        m_statusProgressBar->setRange(0, 0);
    }
    m_statusProgressBar->setVisible(true);
    m_statusProgressLabel->setVisible(true);
    m_statusCancelButton->setVisible(true);
}

void MainWindow::onStatusProgressFinished()
{
    m_statusProgressBar->setVisible(false);
    m_statusProgressLabel->setVisible(false);
    m_statusCancelButton->setVisible(false);
    m_progressSource = nullptr;
    m_statusBar->showMessage(tr("Total Commander ready"));
}

void MainWindow::setupConnections()
{
    // Status-bar progress from either panel's background tasks
    connect(m_leftPanel, &PanelTabWidget::statusProgress,
            this, &MainWindow::onStatusProgress);
    connect(m_leftPanel, &PanelTabWidget::statusProgressFinished,
            this, &MainWindow::onStatusProgressFinished);
    connect(m_rightPanel, &PanelTabWidget::statusProgress,
            this, &MainWindow::onStatusProgress);
    connect(m_rightPanel, &PanelTabWidget::statusProgressFinished,
            this, &MainWindow::onStatusProgressFinished);

    // Wire every panel — the initial ones and every tab opened or restored
    // later. Connecting only currentPanel() at startup left new tabs without
    // settings persistence or column-width sync.
    auto wireSide = [this](PanelTabWidget *side, bool isLeft) {
        connect(side, &PanelTabWidget::panelCreated, this, [this, isLeft](PanelWidget *panel) {
            connectPanel(panel, isLeft);
        });
        for (int i = 0; i < side->count(); ++i) {
            if (auto *p = qobject_cast<PanelWidget *>(side->widget(i)))
                connectPanel(p, isLeft);
        }
    };
    wireSide(m_leftPanel, true);
    wireSide(m_rightPanel, false);

    // A chosen bookmark opens in the active panel
    if (m_bookmarkManager) {
        connect(m_bookmarkManager, &BookmarkManager::bookmarkSelected, this,
                [this](const QString &path) {
                    if (QFileInfo(path).isDir())
                        activePanel()->setDirectory(path);
                });
    }

    // Track active panel via global focus changes
    m_activePanel = m_leftPanel->currentPanel();
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *old, QWidget *now){
        Q_UNUSED(old);
        if (!now) return;
        // Walk up to find which panel owns the focused widget
        QWidget *w = now;
        while (w) {
            if (w == m_leftPanel->currentPanel()) {
                m_activePanel = m_leftPanel->currentPanel(); return;
            }
            if (w == m_rightPanel->currentPanel()) {
                m_activePanel = m_rightPanel->currentPanel(); return;
            }
            w = w->parentWidget();
        }
    });

    // Tab switches panels, but only when the focus is on the file lists —
    // text-entry widgets keep Tab for themselves (completion/focus travel).
    qApp->installEventFilter(this);
}

void MainWindow::connectPanel(PanelWidget *panel, bool isLeft)
{
    connect(panel, &PanelWidget::directoryChanged, this, [this, isLeft](const QString &path) {
        if (isLeft) m_settingsManager->setLeftPanelPath(path);
        else        m_settingsManager->setRightPanelPath(path);
    });

    // Column-width sync between the two visible panels
    connect(panel->headerView(), &QHeaderView::sectionResized, this,
            [this, isLeft](int section, int oldSize, int newSize) {
        Q_UNUSED(oldSize);
        if (m_syncingColumnWidth) return;
        m_syncingColumnWidth = true;
        PanelWidget *other = isLeft ? m_rightPanel->currentPanel()
                                    : m_leftPanel->currentPanel();
        if (other) other->setColumnWidth(section, newSize);
        m_syncingColumnWidth = false;
    });
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_splitter->handle(1) && event->type() == QEvent::Paint) {
        QWidget *handle = m_splitter->handle(1);
        QPainter p(handle);
        // Bottom-anchored bar: the bottom edge stays fixed at the handle
        // bottom, so adjusting m_splitterBarHeight only changes its height
        // (and therefore where the top sits). Never paint above the header.
        const int maxH = qMax(1, handle->height() - m_splitterTopInset);
        const int barHeight = qBound(1, m_splitterBarHeight, maxH);
        const int barTop = handle->height() - barHeight;
        p.fillRect(QRect(0, barTop, handle->width(), barHeight),
                   QColor(0x60, 0x7d, 0x8b));  // muted gray-blue
        return true;  // fully custom paint
    }
    if (event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        // Plain Tab (no modifiers) in a file panel switches panels; widgets
        // that need Tab themselves (line edits, editors, dialogs) keep it.
        if (ke->key() == Qt::Key_Tab && ke->modifiers() == Qt::NoModifier) {
            QWidget *w = QApplication::focusWidget();
            if (w && w->window() == this
                && !qobject_cast<QLineEdit *>(w)
                && !qobject_cast<QTextEdit *>(w)
                && !qobject_cast<QPlainTextEdit *>(w)) {
                QWidget *p = w;
                while (p) {
                    if (p == m_leftPanel->currentPanel()
                        || p == m_rightPanel->currentPanel()) {
                        activateNextPanel();
                        return true; // consume the Tab
                    }
                    p = p->parentWidget();
                }
            }
        }
        if (ke->key() == Qt::Key_F3 && !ke->modifiers()) {
            // F3: quick view of the focused file in the opposite panel
            QWidget *w = QApplication::focusWidget();
            while (w && w->window() == this) {
                if (w == m_leftPanel->currentPanel()
                    || w == m_rightPanel->currentPanel()) {
                    toggleQuickView();
                    return true;
                }
                w = w->parentWidget();
            }
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

PanelWidget* MainWindow::activePanel()
{
    // Dynamically detect which panel has focus by walking up from the focused widget
    QWidget *w = QApplication::focusWidget();
    while (w) {
        PanelWidget *left = m_leftPanel->currentPanel();
        PanelWidget *right = m_rightPanel->currentPanel();
        if (left && w == left) { m_activePanel = left; return m_activePanel; }
        if (right && w == right) { m_activePanel = right; return m_activePanel; }
        w = w->parentWidget();
    }
    // Fallback: return last known active panel, or left panel
    if (!m_activePanel) m_activePanel = m_leftPanel->currentPanel();
    return m_activePanel;
}

void MainWindow::activateNextPanel()
{
    m_activePanel = (m_activePanel == m_leftPanel->currentPanel())
        ? m_rightPanel->currentPanel() : m_leftPanel->currentPanel();
    if (m_activePanel) m_activePanel->getTreeView()->setFocus();
}

// F3: show the focused file in the opposite panel (as an extra tab) or, if
// that side already shows a quick view, close it again.
void MainWindow::toggleQuickView()
{
    PanelWidget *src = activePanel();
    if (!src) return;
    const int targetSide = (src == m_leftPanel->currentPanel()) ? 1 : 0;
    PanelTabWidget *target = targetSide ? m_rightPanel : m_leftPanel;

    if (m_quickView[targetSide]) {
        closeQuickView(targetSide);
        return;
    }

    const QString path = src->currentFilePath();
    if (path.isEmpty()) {
        statusBar()->showMessage(tr("No file to preview"), 3000);
        return;
    }

    auto *view = new QuickViewWidget(path);
    m_tabBeforeQuickView[targetSide] = target->currentWidget();
    m_quickView[targetSide] = view;
    const int idx = target->addTab(view, tr("Quick View"));
    target->setCurrentIndex(idx);
    connect(view, &QuickViewWidget::closeRequested, this,
            [this, targetSide]() { closeQuickView(targetSide); });
    view->setFocus();
}

void MainWindow::closeQuickView(int side)
{
    PanelTabWidget *target = side ? m_rightPanel : m_leftPanel;
    if (m_quickView[side]) {
        if (m_tabBeforeQuickView[side])
            target->setCurrentWidget(m_tabBeforeQuickView[side]);
        target->closeTabWidget(m_quickView[side]);
        m_quickView[side] = nullptr;
        m_tabBeforeQuickView[side] = nullptr;
    }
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

    // Font/spacing styling only — colors come from ThemeManager so dark
    // mode isn't overridden by hardcoded light values.
    setStyleSheet(
        "QMenuBar {"
        "  padding: 2px 0;"
        "  font-size: " + QString::number(menuSize) + "px;"
        "  font-weight: " + QString(menuBold ? "bold" : "normal") + ";"
        "}"
        "QMenuBar::item {"
        "  padding: 4px 12px;"
        "  background: transparent;"
        "}"
        "QMenuBar::item:selected {"
        "  border-radius: 4px;"
        "}"
        "QMenu {"
        "  padding: 4px;"
        "  font-size: " + QString::number(menuSize) + "px;"
        "  font-weight: " + QString(menuBold ? "bold" : "normal") + ";"
        "}"
        "QMenu::item {"
        "  padding: 6px 30px 6px 20px;"
        "  border-radius: 4px;"
        "}"
        "QMenu::separator {"
        "  height: 1px;"
        "  margin: 4px 10px;"
        "}"
        "QStatusBar {"
        "  font-size: 12px;"
        "}"
        "QSplitter::handle {"
        "  width: 6px;"
        "}"
        "QTreeView {"
        "  font-size: " + QString::number(fileListSize) + "px;"
        "  font-weight: " + QString(fileListBold ? "bold" : "normal") + ";"
        "  outline: none;"
        "}"
        "QTreeView::item {"
        "  padding: 3px 0;"
        "  border-radius: 4px;"
        "}"
        "QHeaderView::section {"
        "  padding: 4px 8px;"
        "  border: none;"
        "  font-weight: normal;"
        "  font-size: 12px;"
        "}"
    );

    // Command line: layout and font only; the theme palette colors it.
    m_commandLine->setStyleSheet(
        "QLineEdit {"
        "  border: 1px solid;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );
    m_commandLineLeft->setStyleSheet(
        "QLineEdit {"
        "  border: 1px solid;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );

    // Apply toolbar font via the toolbar stylesheet — apply to ALL tabs
    for (int i = 0; i < m_leftPanel->count(); ++i) {
        if (auto *p = qobject_cast<PanelWidget*>(m_leftPanel->widget(i)))
            p->reloadFonts(menuSize, menuBold, toolbarSize, toolbarBold, fileListSize, fileListBold);
    }
    for (int i = 0; i < m_rightPanel->count(); ++i) {
        if (auto *p = qobject_cast<PanelWidget*>(m_rightPanel->widget(i)))
            p->reloadFonts(menuSize, menuBold, toolbarSize, toolbarBold, fileListSize, fileListBold);
    }

    // Reload colors
    QMap<QString, QColor> colors;
    for (const QString &key : m_settingsManager->getFileTypeKeys())
        colors[key] = m_settingsManager->getFileTypeColor(key);
    for (int i = 0; i < m_leftPanel->count(); ++i) {
        if (auto *p = qobject_cast<PanelWidget*>(m_leftPanel->widget(i)))
            p->reloadFileColors(colors);
    }
    for (int i = 0; i < m_rightPanel->count(); ++i) {
        if (auto *p = qobject_cast<PanelWidget*>(m_rightPanel->widget(i)))
            p->reloadFileColors(colors);
    }
}

void MainWindow::saveWindowState()
{
    m_settingsManager->setSetting("window/geometry", saveGeometry());
    m_settingsManager->setSetting("window/state", saveState());
    m_settingsManager->setSetting("leftPanel/header", m_leftPanel->currentPanel()->headerState());
    m_settingsManager->setSetting("rightPanel/header", m_rightPanel->currentPanel()->headerState());
    // Persist every open tab's directory — each side under its own key
    m_leftPanel->saveAllPaths(QStringLiteral("leftPanelTabs"));
    m_rightPanel->saveAllPaths(QStringLiteral("rightPanelTabs"));
}

void MainWindow::restoreWindowState()
{
    QVariant geom = m_settingsManager->getSetting("window/geometry");
    if (geom.isValid()) restoreGeometry(geom.toByteArray());
    else resize(900, 600);

    QVariant state = m_settingsManager->getSetting("window/state");
    if (state.isValid()) restoreState(state.toByteArray());

    QVariant leftHeader = m_settingsManager->getSetting("leftPanel/header");
    if (leftHeader.isValid()) m_leftPanel->currentPanel()->restoreHeaderState(leftHeader.toByteArray());

    QVariant rightHeader = m_settingsManager->getSetting("rightPanel/header");
    if (rightHeader.isValid()) m_rightPanel->currentPanel()->restoreHeaderState(rightHeader.toByteArray());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveWindowState();
    QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    // Center the splitter exactly once, on the first resize after show, so
    // both panels start out strictly symmetric (50/50).
    if (m_splitter && !m_initialCenteringDone) {
        m_initialCenteringDone = true;
        int total = m_splitter->width();
        int handle = m_splitter->handleWidth();
        int half = (total - handle) / 2;
        m_splitter->setSizes({half, total - handle - half});
    }
    updateSplitterInset();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // The handle's first paint can run before the layout settles, so
    // handle->height() and the header inset are momentarily stale — the
    // bar then looks too tall until the next resize. Defer a recompute +
    // repaint to the next event-loop turn, once everything is laid out.
    QTimer::singleShot(0, this, [this] {
        if (!m_splitter) return;
        updateSplitterInset();
        if (QWidget *handle = m_splitter->handle(1))
            handle->update();
    });
}

// Vertical distance from the splitter top down to the file-list header row
// (tab bar + path edit of the panels); the handle paint starts there.
void MainWindow::updateSplitterInset()
{
    if (!m_splitter || !m_leftPanel || !m_leftPanel->currentPanel()) return;
    QHeaderView *header = m_leftPanel->currentPanel()->getTreeView()->header();
    if (!header) return;
    m_splitterTopInset = header->mapTo(m_splitter, QPoint(0, 0)).y();
    if (QWidget *handle = m_splitter->handle(1))
        handle->update();
}

void MainWindow::emptyTrash()
{
    QString trash = PanelWidget::trashPath();
    QString trashInfo = PanelWidget::trashInfoPath();

    QDir filesDir(trash);
    QDir infoDir(trashInfo);
    if (!filesDir.exists() || filesDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()) {
        QMessageBox::information(this, tr("Trash"), tr("Trash is already empty."));
        return;
    }

    int fileCount = filesDir.entryList(QDir::Files | QDir::NoDotAndDotDot).size();
    int dirCount = filesDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot).size();

    QMessageBox box(this);
    box.setWindowTitle(tr("Empty Trash"));
    box.setText(tr("Permanently delete %1 file(s) and %2 folder(s) from trash?")
                   .arg(fileCount).arg(dirCount));
    box.setInformativeText(tr("This cannot be undone."));
    box.setIcon(QMessageBox::Warning);
    box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    box.setDefaultButton(QMessageBox::No);
    if (box.exec() != QMessageBox::Yes) return;

    // Remove contents
    filesDir.removeRecursively();
    infoDir.removeRecursively();

    // Recreate empty directories
    QDir().mkpath(trash);
    QDir().mkpath(trashInfo);

    // Refresh both panels if they are currently viewing the trash
    auto refreshIfInTrash = [](PanelTabWidget *tab) {
        for (int i = 0; i < tab->count(); ++i) {
            auto *p = qobject_cast<PanelWidget *>(tab->widget(i));
            if (p && p->isInTrash())
                p->refreshDirectory();
        }
    };
    refreshIfInTrash(m_leftPanel);
    refreshIfInTrash(m_rightPanel);

    QMessageBox::information(this, tr("Trash"), tr("Trash has been emptied."));
}