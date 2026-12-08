cmake_minimum_required(VERSION 3.10)
project(Aether VERSION 1.0 LANGUAGES CXX)

# Qt 5.9.9 on this machine was built with MinGW 5.3.0 (32-bit).
# build.bat selects that compiler. A newer 64-bit g++ cannot link these libraries.

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt5 REQUIRED COMPONENTS Widgets Charts)
message(STATUS "Aether using Qt ${Qt5Widgets_VERSION}")

set(AETHER_WARNINGS -Wall -Wno-unused-parameter -finput-charset=UTF-8 -fexec-charset=UTF-8)
set(AETHER_ARCH -msse2 -mfpmath=sse)

add_library(aether_core STATIC
    src/BarnesHut.cpp
    src/Simulation.cpp
    src/Presets.cpp
    src/Diagnostics.cpp
)
target_include_directories(aether_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(aether_core PRIVATE ${AETHER_WARNINGS} ${AETHER_ARCH})

add_executable(aether_tests
    src/test_main.cpp
)
target_link_libraries(aether_tests PRIVATE aether_core)
target_compile_options(aether_tests PRIVATE ${AETHER_WARNINGS} ${AETHER_ARCH})

add_executable(aether WIN32
    src/main.cpp
    src/Theme.cpp
    src/Viewport.cpp
    src/MainWindow.cpp
    src/Viewport.h
    src/MainWindow.h
    src/Theme.h
)
target_include_directories(aether PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(aether PRIVATE aether_core Qt5::Widgets Qt5::Charts dwmapi)
target_compile_options(aether PRIVATE ${AETHER_WARNINGS} ${AETHER_ARCH})
