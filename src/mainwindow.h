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
#include <QPointer>

class PanelWidget;
class PanelTabWidget;
class BookmarkManager;
class LocalizationManager;
class SettingsManager;
class QProgressBar;
class QKeyEvent;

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
    void connectPanel(PanelWidget *panel, bool isLeft);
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
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void syncColumnWidth(int section, int oldSize, int newSize);

    QSplitter *m_splitter;
    class PanelTabWidget *m_leftPanel;
    class PanelTabWidget *m_rightPanel;
    QPointer<PanelWidget> m_activePanel;
    QStatusBar *m_statusBar;
    QProgressBar *m_statusProgressBar;
    QLabel *m_statusProgressLabel;
    class QPushButton *m_statusCancelButton = nullptr;
    QPointer<class PanelTabWidget> m_progressSource;
    QMenuBar *m_menuBar;
    QToolBar *m_toolBar;
    QLineEdit *m_commandLine;
    QLineEdit *m_commandLineLeft;
    bool m_syncingColumnWidth;
    bool m_splitterRestored = false;      // a saved splitter state was applied
    bool m_initialCenteringDone = false;  // first-show 50/50 centering finished

    // Core components
    LocalizationManager *m_localizationManager;
    SettingsManager *m_settingsManager;
    BookmarkManager *m_bookmarkManager = nullptr;
};

#endif // MAINWINDOW_H