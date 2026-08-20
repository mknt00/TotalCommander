cmake_minimum_required(VERSION 3.16)
project(TotalCommander)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network LinguistTools)
find_package(QuaZip-Qt6 REQUIRED)

qt6_standard_project_setup()

qt6_add_executable(TotalCommander
    src/main.cpp
    src/mainwindow.cpp
    src/panelwidget.cpp
    src/filesystemmanager.cpp
    src/networkmanager.cpp
    src/pluginmanager.cpp
    src/localizationmanager.cpp
    src/settingsmanager.cpp
    src/settingsdialog.cpp
    src/texteditorwindow.cpp
    src/largefileviewer.cpp
    src/markdownrenderer.cpp
    src/networkadmindialog.cpp
    src/filesearchdialog.cpp
    src/syncdialog.cpp
    src/batchrenamedialog.cpp
    src/diffdialog.cpp
    src/checksumdialog.cpp
    src/processdialog.cpp
    src/terminalwidget.cpp
    src/splitmergedialog.cpp
    src/permissiondialog.cpp
    src/systeminfodialog.cpp
    src/bookmarkmanager.cpp
    src/thememanager.cpp
    src/fileoperationservice.cpp
    src/paneltabwidget.cpp
    resources/icons/icons.qrc
)

qt6_add_translations(TotalCommander
    SOURCES
        src/main.cpp
        src/mainwindow.cpp
        src/panelwidget.cpp
        src/filesystemmanager.cpp
        src/networkmanager.cpp
        src/pluginmanager.cpp
        src/localizationmanager.cpp
        src/settingsmanager.cpp
    TS_FILES
        resources/translations/totalcommander_en.ts
        resources/translations/totalcommander_zh.ts
)

target_link_libraries(TotalCommander PRIVATE Qt6::Core Qt6::Widgets Qt6::Network QuaZip::QuaZip)
