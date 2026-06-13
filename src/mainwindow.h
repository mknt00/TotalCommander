#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSplitter>
#include <QStatusBar>
#include <QMenuBar>
#include <QToolBar>
#include <QAction>
#include <QMenu>
#include <QApplication>
#include <QCloseEvent>

class PanelWidget;
class FileSystemManager;
class NetworkManager;
class PluginManager;
class LocalizationManager;
class SettingsManager;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void setupConnections();
    void setupLocalization();
    void setupComponents();
    void setupSettings();
    void saveWindowState();
    void restoreWindowState();

protected:
    void closeEvent(QCloseEvent *event) override;

private:

    QSplitter *m_splitter;
    PanelWidget *m_leftPanel;
    PanelWidget *m_rightPanel;
    QStatusBar *m_statusBar;
    QMenuBar *m_menuBar;
    QToolBar *m_toolBar;

    // Core components
    FileSystemManager *m_fileSystemManager;
    NetworkManager *m_networkManager;
    PluginManager *m_pluginManager;
    LocalizationManager *m_localizationManager;
    SettingsManager *m_settingsManager;
};

#endif // MAINWINDOW_H