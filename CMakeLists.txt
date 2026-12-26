cmake_minimum_required(VERSION 3.20)
project(age_histogram LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LAB_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(LAB_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
        add_link_options(-fsanitize=address,undefined)
    endif()
elseif(LAB_SANITIZERS)
    message(FATAL_ERROR "LAB_SANITIZERS requires Clang or GCC")
endif()

add_library(lab1_tree INTERFACE)
target_include_directories(lab1_tree INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/lab1/include")
target_compile_features(lab1_tree INTERFACE cxx_std_20)

add_library(lab_core src/settings.cpp src/histogram.cpp src/verification.cpp src/benchmark.cpp src/chart.cpp)
target_include_directories(lab_core PUBLIC include)
target_link_libraries(lab_core PUBLIC lab1_tree)

add_executable(lab2 src/main.cpp)
target_link_libraries(lab2 PRIVATE lab_core)

# Второе имя цели для запуска той же консоли в CLion по командной памятке.
add_executable(sem3_laba_2 EXCLUDE_FROM_ALL src/main.cpp)
target_link_libraries(sem3_laba_2 PRIVATE lab_core)

# Графическое окно использует тот же C++ код, что и консоль.
# Консоль и тесты ядра можно собрать и без Qt.
find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Widgets
    HINTS /opt/homebrew/opt/qt@5/lib/cmake/Qt5 /usr/local/opt/qt@5/lib/cmake/Qt5)
if(QT_FOUND)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets PATHS "${QT_DIR}" NO_DEFAULT_PATH)
    add_executable(lab2_ui src/ui.cpp)
    target_link_libraries(lab2_ui PRIVATE lab_core Qt${QT_VERSION_MAJOR}::Widgets)
else()
    message(STATUS "Для графического окна lab2_ui установите Qt Widgets 5 или 6")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(GTest 1.14 CONFIG QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()
        set(BUILD_GMOCK OFF)
        FetchContent_Declare(googletest
            URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
            URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
        )
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(lab_tests tests/lab_tests.cpp)
    target_link_libraries(lab_tests PRIVATE lab_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(lab_tests DISCOVERY_MODE PRE_TEST)

    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-report")
    add_test(NAME Benchmark.Export
        COMMAND "${CMAKE_COMMAND}" -DPROGRAM=$<TARGET_FILE:lab2>
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/benchmark_test.cmake"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-report")
endif()
