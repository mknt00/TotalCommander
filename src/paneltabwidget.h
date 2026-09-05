#ifndef PANELTABWIDGET_H
#define PANELTABWIDGET_H

#include <QTabWidget>
#include <QTabBar>
#include <QString>

class PanelWidget;

class PanelTabWidget : public QTabWidget
{
    Q_OBJECT

public:
    explicit PanelTabWidget(QWidget *parent = nullptr);

    void addPanel(const QString &path = QString());
    void closeCurrentTab();
    void closeTabWidget(QWidget *w);   // remove and delete an arbitrary tab (e.g. quick view)
    PanelWidget *currentPanel() const;

    // The array name distinguishes the left side from the right side in the
    // shared settings file, so each side restores its own tabs.
    void saveAllPaths(const QString &arrayName);
    void restorePaths(const QString &arrayName);

signals:
    // Relayed from each PanelWidget so MainWindow can drive the status bar
    void statusProgress(const QString &text, int done, int total);
    void statusProgressFinished();
    // Emitted for every panel, including the initial one and tabs restored
    // from settings, so MainWindow can wire up per-panel behavior.
    void panelCreated(PanelWidget *panel);

private slots:
    void onTabCloseRequested(int index);
    void onTabBarDoubleClicked(int index);

private:
    void setupUI();
    int m_tabCounter;
};

#endif // PANELTABWIDGET_H
