cmake_minimum_required(VERSION 3.16)
project(TotalCommander VERSION 1.0.0 LANGUAGES CXX)

# Default to an optimized build when no type is given
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network LinguistTools)
find_package(QuaZip-Qt6 REQUIRED)

qt6_standard_project_setup()

include(GNUInstallDirs)

option(TOTALCOMMANDER_BUILD_TESTS "Build the test suite" ON)
option(TOTALCOMMANDER_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

qt6_add_executable(TotalCommander
    src/main.cpp
    src/mainwindow.cpp
    src/panelwidget.cpp
    src/filelistmodels.cpp
    src/dirsizeworker.cpp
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
    src/inputdialog.cpp
    src/renamedialog.cpp
    src/createdirdialog.cpp
    src/extractdialog.cpp
    src/progressdialog.cpp
    src/fileopworker.cpp
    src/archiveworker.cpp
    src/archivecontent.cpp
    src/archivebrowserdialog.cpp
    src/quickviewwidget.cpp
    src/thememanager.cpp
    src/fontmanager.cpp
    src/fileoperationservice.cpp
    src/paneltabwidget.cpp
    # qtermwidget library
    src/lib/qtermwidget.cpp
    src/lib/BlockArray.cpp
    src/lib/ColorScheme.cpp
    src/lib/Emulation.cpp
    src/lib/Filter.cpp
    src/lib/History.cpp
    src/lib/HistorySearch.cpp
    src/lib/KeyboardTranslator.cpp
    src/lib/Pty.cpp
    src/lib/Screen.cpp
    src/lib/ScreenWindow.cpp
    src/lib/SearchBar.cpp
    src/lib/Session.cpp
    src/lib/ShellCommand.cpp
    src/lib/TerminalDisplay.cpp
    src/lib/TerminalCharacterDecoder.cpp
    src/lib/Vt102Emulation.cpp
    src/lib/konsole_wcwidth.cpp
    src/lib/kprocess.cpp
    src/lib/kpty.cpp
    src/lib/kptydevice.cpp
    src/lib/kptyprocess.cpp
    src/lib/tools.cpp
    resources/icons/icons.qrc
)

qt6_add_translations(TotalCommander
    SOURCES
        src/main.cpp
        src/mainwindow.cpp
        src/panelwidget.cpp
        src/filelistmodels.cpp
        src/dirsizeworker.cpp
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
        src/fontmanager.cpp
        src/fileoperationservice.cpp
        src/paneltabwidget.cpp
        src/inputdialog.cpp
        src/renamedialog.cpp
        src/createdirdialog.cpp
        src/extractdialog.cpp
        src/progressdialog.cpp
        src/fileopworker.cpp
        src/archiveworker.cpp
        src/archivecontent.cpp
        src/archivebrowserdialog.cpp
        src/quickviewwidget.cpp
    TS_FILES
        resources/translations/totalcommander_en.ts
        resources/translations/totalcommander_zh.ts
)

target_link_libraries(TotalCommander PRIVATE Qt6::Core Qt6::Widgets Qt6::Network QuaZip::QuaZip)
target_include_directories(TotalCommander PRIVATE src/lib)
set_target_properties(TotalCommander PROPERTIES AUTOUIC_SEARCH_PATHS "src/lib")

# qtermwidget data files: relative-to-install paths so a system install works,
# with a fallback to the source tree for in-place builds.
if(UNIX AND NOT APPLE)
    set(QTERMWIDGET_INSTALL_DATADIR "${CMAKE_INSTALL_DATADIR}/totalcommander/qtermwidget")
else()
    set(QTERMWIDGET_INSTALL_DATADIR "qtermwidget")
endif()

target_compile_definitions(TotalCommander PRIVATE
    KB_LAYOUT_DIR="${CMAKE_INSTALL_FULL_DATADIR}/totalcommander/qtermwidget/kb-layouts"
    COLORSCHEMES_DIR="${CMAKE_INSTALL_FULL_DATADIR}/totalcommander/qtermwidget/color-schemes"
    HAVE_POSIX_OPENPT
    HAVE_PTSNAME
    APP_VERSION="${PROJECT_VERSION}"
)

# Warnings for our code only — the vendored qtermwidget is third-party.
set(TC_WARNING_FLAGS)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(TC_WARNING_FLAGS -Wall -Wextra -Wpedantic)
elseif(MSVC)
    set(TC_WARNING_FLAGS /W3)
endif()

set(TC_APP_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/panelwidget.cpp
    src/filelistmodels.cpp
    src/dirsizeworker.cpp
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
    src/inputdialog.cpp
    src/renamedialog.cpp
    src/createdirdialog.cpp
    src/extractdialog.cpp
    src/progressdialog.cpp
    src/fileopworker.cpp
    src/archiveworker.cpp
    src/archivecontent.cpp
    src/archivebrowserdialog.cpp
    src/quickviewwidget.cpp
    src/thememanager.cpp
    src/fontmanager.cpp
    src/fileoperationservice.cpp
    src/paneltabwidget.cpp
)
set_source_files_properties(${TC_APP_SOURCES} PROPERTIES COMPILE_OPTIONS "${TC_WARNING_FLAGS}")

# --- Install rules ---
install(TARGETS TotalCommander
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE  DESTINATION .
)
install(FILES resources/totalcommander.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES resources/icons/falcon.png
    RENAME totalcommander.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps
)
install(DIRECTORY src/lib/kb-layouts src/lib/color-schemes
    DESTINATION ${QTERMWIDGET_INSTALL_DATADIR}
)

# --- Tests ---
if(TOTALCOMMANDER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
