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
#include <QLineEdit>
#include <QVBoxLayout>
#include <QLabel>

class PanelWidget;
class PanelTabWidget;
class FileSystemManager;
class NetworkManager;
class PluginManager;
class LocalizationManager;
class SettingsManager;
class QProgressBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

public slots:
    void onStatusProgress(const QString &text, int done, int total);
    void onStatusProgressFinished();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void setupCommandLine(QVBoxLayout *layout);
    void setupConnections();
    QLineEdit* createCommandLineWidget(const QString &placeholderText);
    void setupLocalization();
    void setupComponents();
    void setupSettings();
    void saveWindowState();
    void restoreWindowState();
    void applySettingsToUI();
    PanelWidget *activePanel();
    void activateNextPanel();
    void emptyTrash();

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void syncColumnWidth(int section, int oldSize, int newSize);

    QSplitter *m_splitter;
    class PanelTabWidget *m_leftPanel;
    class PanelTabWidget *m_rightPanel;
    PanelWidget *m_activePanel;
    QStatusBar *m_statusBar;
    QProgressBar *m_statusProgressBar;
    QLabel *m_statusProgressLabel;
    QMenuBar *m_menuBar;
    QToolBar *m_toolBar;
    QLineEdit *m_commandLine;
    QLineEdit *m_commandLineLeft;
    bool m_syncingColumnWidth;

    // Core components
    FileSystemManager *m_fileSystemManager;
    NetworkManager *m_networkManager;
    PluginManager *m_pluginManager;
    LocalizationManager *m_localizationManager;
    SettingsManager *m_settingsManager;
};

#endif // MAINWINDOW_H