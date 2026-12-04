cmake_minimum_required(VERSION 3.24)

project(GameTime
    VERSION 0.1.0
    DESCRIPTION "Standalone retro game emulator frontend"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Put every executable and DLL in one folder so they find each other at runtime.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(GAMETIME_BUILD_TESTS "Build unit tests" ON)

# --- Qt -----------------------------------------------------------------------
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Quick QuickControls2 Sql ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)

# --- SDL3 (audio, gamepads) — built from source, linked statically ----------
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.22
    GIT_SHALLOW    TRUE
    SYSTEM)
FetchContent_MakeAvailable(SDL3)

# Strict warnings for our own code only (set after third-party deps are added).
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
endif()

# --- Third-party headers ------------------------------------------------------
add_library(libretro_api INTERFACE)
target_include_directories(libretro_api SYSTEM INTERFACE ${CMAKE_SOURCE_DIR}/third_party/libretro)

# --- Project ------------------------------------------------------------------
add_subdirectory(src)
add_subdirectory(tools)

if(GAMETIME_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
