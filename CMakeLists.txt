# onechanz - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(onechanz LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.13.1 REQUIRED CONFIG)
endif ()
rexglue_project(onechanz OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(ONECHANZ_HOST_SOURCES src/onechanz_hooks.cpp src/launcher.cpp src/english.cpp src/save_backup.cpp src/shader_list.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(onechanz_common OBJECT ${ONECHANZ_HOST_SOURCES})
rexglue_setup_host_library(onechanz_common)

# The LZX decoder for the game's compressed files (src/english.cpp): libmspack, from the SDK's source.
set(MSPACK_DIR "${CMAKE_SOURCE_DIR}/../tools/rexglue-src/thirdparty/libmspack/libmspack/mspack")
add_library(onechanz_mspack OBJECT "${MSPACK_DIR}/lzxd.c")
target_compile_options(onechanz_mspack PRIVATE -w)
target_include_directories(onechanz_mspack PUBLIC "${MSPACK_DIR}")
target_include_directories(onechanz_common PRIVATE "${MSPACK_DIR}")

if (WIN32)
  add_executable(onechanz WIN32 src/main.cpp src/onechanz.rc)
else ()
  add_executable(onechanz src/main.cpp)
endif ()

rexglue_setup_target(onechanz)
target_link_libraries(onechanz PRIVATE onechanz_common onechanz_mspack)
# Recomp Achievements: passes the game's unlocks on to RecompLauncher (does nothing outside it).
include(FetchContent)
FetchContent_Declare(rl_achievements
  URL https://github.com/elripalda/RecompAchievements/archive/refs/tags/v1.2.0.tar.gz
  URL_HASH SHA256=4cfa9d23af83acf442c77f8a5f0cde09d04fbdc989f45003606d70a93d7d415a
  SOURCE_SUBDIR sdk)
FetchContent_MakeAvailable(rl_achievements)
target_link_libraries(onechanz PRIVATE rl_achievements)
# The translation, next to the exe. The link depends on it, so an update that only changes it is copied too.
set_property(TARGET onechanz APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/translation/english.bin")
add_custom_command(TARGET onechanz POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
                   "${CMAKE_SOURCE_DIR}/translation/english.bin" "$<TARGET_FILE_DIR:onechanz>/english.bin")
if (WIN32)
  target_link_libraries(onechanz PRIVATE bcrypt)  # launcher: SHA-1 of default.xex
endif ()
