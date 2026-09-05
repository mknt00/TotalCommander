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
