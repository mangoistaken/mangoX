cmake_minimum_required(VERSION 3.21)

project(mangoX LANGUAGES CXX)

# mangoX targets Windows + MSVC only (see CLAUDE.md, Stack). Fail early and clearly
# rather than half-working with an untested toolchain.
if(NOT MSVC)
    message(FATAL_ERROR "mangoX builds with MSVC only. Configure from a Developer PowerShell for VS.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MANGOX_BUILD_TESTS "Build the unit test executable" ON)
option(MANGOX_ASSERTS_IN_RELEASE "Keep MX_ASSERT enabled in Release builds" OFF)

include(cmake/CompilerWarnings.cmake)

add_subdirectory(third_party)
add_subdirectory(src)

if(MANGOX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
