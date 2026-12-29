cmake_minimum_required(VERSION 3.22)

project(civ-tester4icom
    VERSION 0.2.0
    DESCRIPTION "Measurement and test program for Icom CI-V buses"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "civ-tester4icom supports 64-bit targets only.")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(CTest) # defines BUILD_TESTING

# 6.4 is the version shipped with Ubuntu 24.04 and Raspberry Pi OS Bookworm.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core SerialPort Widgets)
qt_standard_project_setup()

# Warning level for our own targets.
add_library(civ_warnings INTERFACE)
if(MSVC)
    target_compile_options(civ_warnings INTERFACE /W4 /permissive- /utf-8)
else()
    target_compile_options(civ_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

add_subdirectory(src/core)
add_subdirectory(src/app)
add_subdirectory(src/cli)

if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
