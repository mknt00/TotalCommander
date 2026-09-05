#include "paneltabwidget.h"
#include "panelwidget.h"
#include <QDir>
#include <QFileInfo>
#include <QTabBar>
#include <QSettings>
#include <QInputDialog>
#include <QMenu>

PanelTabWidget::PanelTabWidget(QWidget *parent)
    : QTabWidget(parent), m_tabCounter(0)
{
    setupUI();
    // Start with one tab
    addPanel(QDir::homePath());
}

void PanelTabWidget::setupUI()
{
    setTabsClosable(true);
    setMovable(true);
    setDocumentMode(true);
    tabBar()->setExpanding(false);

    connect(this, &QTabWidget::tabCloseRequested, this, &PanelTabWidget::onTabCloseRequested);
    connect(tabBar(), &QTabBar::tabBarDoubleClicked, this, &PanelTabWidget::onTabBarDoubleClicked);
}

void PanelTabWidget::addPanel(const QString &path)
{
    PanelWidget *panel = new PanelWidget(this);
    panel->setDirectory(path.isEmpty() ? QDir::homePath() : path);

    // Relay status-bar progress from every panel, including newly created tabs
    connect(panel, &PanelWidget::statusProgress,
            this, &PanelTabWidget::statusProgress);
    connect(panel, &PanelWidget::statusProgressFinished,
            this, &PanelTabWidget::statusProgressFinished);

    QString tabName = QFileInfo(panel->currentDirectory()).fileName();
    if (tabName.isEmpty()) tabName = "/";
    // Ensure unique tab name
    QString baseName = tabName;
    int suffix = 1;
    for (int i = 0; i < count(); ++i) {
        if (tabText(i) == tabName) {
            tabName = baseName + QString(" (%1)").arg(++suffix);
            i = -1; // restart check
        }
    }

    addTab(panel, tabName);
    setCurrentWidget(panel);

    // Keep the tab label in sync with the panel's current directory
    connect(panel, &PanelWidget::directoryChanged, this, [this, panel](const QString &path) {
        int idx = indexOf(panel);
        if (idx < 0) return;
        QString name = QFileInfo(path).fileName();
        if (name.isEmpty()) name = "/";
        setTabText(idx, name);
    });

    emit panelCreated(panel);
}

void PanelTabWidget::closeCurrentTab()
{
    if (count() <= 1) return; // always keep at least one tab
    QWidget *w = currentWidget();
    removeTab(currentIndex());
    w->deleteLater();
}

void PanelTabWidget::closeTabWidget(QWidget *w)
{
    const int idx = indexOf(w);
    if (idx < 0) return;
    removeTab(idx);
    w->deleteLater();
}

PanelWidget *PanelTabWidget::currentPanel() const
{
    return qobject_cast<PanelWidget *>(currentWidget());
}

void PanelTabWidget::onTabCloseRequested(int index)
{
    if (count() <= 1) return; // always keep at least one tab
    QWidget *w = widget(index);
    removeTab(index);
    w->deleteLater();
}

void PanelTabWidget::onTabBarDoubleClicked(int index)
{
    Q_UNUSED(index);
    // Double-click on empty area or tab bar to open a new tab
    addPanel(QDir::homePath());
}

void PanelTabWidget::saveAllPaths(const QString &arrayName)
{
    QSettings settings("TotalCommander", "TotalCommander");
    settings.remove(arrayName);
    settings.beginWriteArray(arrayName);
    for (int i = 0; i < count(); ++i) {
        PanelWidget *panel = qobject_cast<PanelWidget *>(widget(i));
        if (panel) {
            settings.setArrayIndex(i);
            settings.setValue("path", panel->currentDirectory());
        }
    }
    settings.endArray();
}

void PanelTabWidget::restorePaths(const QString &arrayName)
{
    QSettings settings("TotalCommander", "TotalCommander");
    int size = settings.beginReadArray(arrayName);
    if (size == 0) { settings.endArray(); return; }

    // Remove default tab
    while (count() > 0) {
        QWidget *w = widget(0);
        removeTab(0);
        w->deleteLater();
    }

    for (int i = 0; i < size; ++i) {
        settings.setArrayIndex(i);
        QString path = settings.value("path", QDir::homePath()).toString();
        if (!QDir(path).exists()) path = QDir::homePath();
        addPanel(path);
    }
    settings.endArray();
}
