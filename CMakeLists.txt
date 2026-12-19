# onechanz - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(onechanz LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.13.1 REQUIRED CONFIG)
endif ()
rexglue_project(onechanz OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(ONECHANZ_HOST_SOURCES src/onechanz_hooks.cpp src/launcher.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(onechanz_common OBJECT ${ONECHANZ_HOST_SOURCES})
rexglue_setup_host_library(onechanz_common)

if (WIN32)
  add_executable(onechanz WIN32 src/main.cpp src/onechanz.rc)
else ()
  add_executable(onechanz src/main.cpp)
endif ()

rexglue_setup_target(onechanz)
target_link_libraries(onechanz PRIVATE onechanz_common)
if (WIN32)
  target_link_libraries(onechanz PRIVATE bcrypt)  # launcher: SHA-1 of default.xex
endif ()
