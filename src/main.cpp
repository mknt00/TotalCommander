#include "mainwindow.h"
#include "thememanager.h"
#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Set application properties
    app.setApplicationName("Total Commander");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("TotalCommander");
    app.setOrganizationDomain("totalcommander.org");

    // Set application icon
    app.setWindowIcon(QIcon(":/icons/app_icon.png"));

    // Initialize theme
    ThemeManager::instance()->loadSettings();

    MainWindow window;
    window.show();

    return app.exec();
}