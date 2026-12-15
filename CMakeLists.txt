cmake_minimum_required(VERSION 3.14)
project(wavedebug CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(USE_SANITIZERS "Build with address and undefined behaviour sanitizers" OFF)
option(BUILD_GUI "Build the Qt viewer if Qt6 is found" ON)

add_compile_options(-Wall -Wextra)
if(USE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
endif()

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)

add_library(wavedebug STATIC
    src/waveform.cpp
    src/vcd_parser.cpp
    src/viewport.cpp
)
target_include_directories(wavedebug PUBLIC include)

add_executable(wavedebug_cli
    src/main.cpp
)
target_link_libraries(wavedebug_cli PRIVATE wavedebug)

add_executable(wavedebug_bench
    bench/bench.cpp
)
target_link_libraries(wavedebug_bench PRIVATE wavedebug)

enable_testing()

add_executable(wavedebug_tests
    tests/test_setup.cpp
    tests/test_header.cpp
    tests/test_values.cpp
    tests/test_queries.cpp
    tests/test_sample.cpp
    tests/test_edge_cases.cpp
    tests/test_viewport.cpp
)
target_link_libraries(wavedebug_tests PRIVATE wavedebug GTest::gtest_main)
target_compile_definitions(wavedebug_tests PRIVATE SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME wavedebug_tests COMMAND wavedebug_tests)

if(BUILD_GUI)
    find_package(Qt6 COMPONENTS Widgets QUIET)
    if(Qt6_FOUND)
        add_executable(wavedebug_gui
            gui/main.cpp
            gui/main_window.hpp
            gui/main_window.cpp
            gui/timeline_widget.hpp
            gui/timeline_widget.cpp
        )
        set_target_properties(wavedebug_gui PROPERTIES AUTOMOC ON)
        target_link_libraries(wavedebug_gui PRIVATE wavedebug Qt6::Widgets)
        # the engine has members named signals, which clash with the qt keyword macros
        target_compile_definitions(wavedebug_gui PRIVATE QT_NO_KEYWORDS)
    else()
        message(STATUS "Qt6 not found, skipping wavedebug_gui")
    endif()
endif()
