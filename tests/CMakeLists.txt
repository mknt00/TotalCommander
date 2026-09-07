find_package(Qt6 REQUIRED COMPONENTS Core Test Widgets)

set(TC_TEST_SOURCES
    fileopworker_test.cpp
    ../src/fileopworker.cpp
    ../src/fileoperationservice.cpp
)

add_executable(fileopworker_test ${TC_TEST_SOURCES})
target_include_directories(fileopworker_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(fileopworker_test PRIVATE Qt6::Core Qt6::Test Qt6::Widgets)
add_test(NAME fileopworker_test COMMAND fileopworker_test)

set(TC_ARCHIVE_TEST_SOURCES
    archivecontent_test.cpp
    ../src/archivecontent.cpp
)

add_executable(archivecontent_test ${TC_ARCHIVE_TEST_SOURCES})
target_include_directories(archivecontent_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(archivecontent_test PRIVATE Qt6::Core Qt6::Test QuaZip::QuaZip)
add_test(NAME archivecontent_test COMMAND archivecontent_test)

add_executable(quickview_test quickview_test.cpp ../src/quickviewwidget.cpp
    ../src/largefileviewer.cpp ../src/markdownrenderer.cpp ../src/fontmanager.cpp)
target_include_directories(quickview_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(quickview_test PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
add_test(NAME quickview_test COMMAND quickview_test)
set_tests_properties(quickview_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(processdialog_test processdialog_test.cpp ../src/processdialog.cpp)
target_include_directories(processdialog_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(processdialog_test PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
add_test(NAME processdialog_test COMMAND processdialog_test)
set_tests_properties(processdialog_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(texteditor_test texteditor_test.cpp ../src/texteditorwindow.cpp
    ../src/largefileviewer.cpp ../src/markdownrenderer.cpp ../src/fontmanager.cpp
    ../src/inputdialog.cpp)
target_include_directories(texteditor_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(texteditor_test PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
add_test(NAME texteditor_test COMMAND texteditor_test)
set_tests_properties(texteditor_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
