# applet-simple3d — a minimal 3D viewer built on applet-framework.
cmake_minimum_required(VERSION 3.24)
project(applet-simple3d VERSION 0.1.0 LANGUAGES C CXX)

# The framework is a git submodule; point AF_FRAMEWORK_DIR elsewhere to build
# against a local checkout while developing both together.
set(AF_FRAMEWORK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/applet-framework" CACHE PATH
    "applet-framework source directory")
if(NOT EXISTS "${AF_FRAMEWORK_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "applet-framework not found; run: git submodule update --init")
endif()
set(AF_BUILD_TESTS OFF CACHE BOOL "" FORCE)      # the framework tests itself in its own CI
set(AF_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${AF_FRAMEWORK_DIR}" applet-framework)

af_add_applet(applet-simple3d
  TITLE "Simple 3D viewer"
  SOURCES src/main.cc
  DATA data)
