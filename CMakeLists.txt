cmake_minimum_required(VERSION 3.22)

project(melstars-plymouth-theme
  VERSION 0.1.0
  LANGUAGES C)

include(GNUInstallDirs)
include(CTest)
find_package(PkgConfig REQUIRED)

option(MELSTARS_BUILD_SDL_VIEWER "Build the SDL3 Melstars viewer" ON)

pkg_check_modules(PLY_SPLASH_CORE REQUIRED IMPORTED_TARGET ply-splash-core)

add_library(melstars-effect STATIC
  src/melstars-crash.c
  src/melstars-effect.c)
target_include_directories(melstars-effect
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(melstars-effect
  PRIVATE
    m)
set_target_properties(melstars-effect PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  C_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)

add_library(melstars MODULE
  src/melstars-plugin.c)
target_include_directories(melstars
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(melstars
  PRIVATE
    melstars-effect
    PkgConfig::PLY_SPLASH_CORE)
set_target_properties(melstars PROPERTIES
  PREFIX ""
  C_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)

if(MELSTARS_BUILD_SDL_VIEWER)
  pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)

  add_executable(melstars-sdl
    src/melstars-sdl.c)
  target_include_directories(melstars-sdl
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(melstars-sdl
    PRIVATE
      melstars-effect
      PkgConfig::SDL3)
endif()

if(BUILD_TESTING)
  add_executable(asan-render-harness
    tests/asan-render-harness.c)
  target_include_directories(asan-render-harness
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(asan-render-harness
    PRIVATE
      melstars-effect
      m)

  add_executable(plymouth-plugin-harness
    tests/plymouth-plugin-harness.c)
  target_include_directories(plymouth-plugin-harness
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(plymouth-plugin-harness
    PRIVATE
      melstars-effect
      PkgConfig::PLY_SPLASH_CORE)

  add_executable(crash-dump-harness
    tests/crash-dump-harness.c)
  target_include_directories(crash-dump-harness
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(crash-dump-harness
    PRIVATE
      melstars-effect)

  add_test(NAME asan-render-harness-320x200
    COMMAND asan-render-harness 320 200)
  add_test(NAME asan-render-harness-1920x1080
    COMMAND asan-render-harness 1920 1080)
  add_test(NAME plymouth-plugin-harness
    COMMAND plymouth-plugin-harness)
  add_test(NAME crash-dump-harness
    COMMAND crash-dump-harness)
endif()

install(TARGETS melstars
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/plymouth)

if(TARGET melstars-sdl)
  install(TARGETS melstars-sdl
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
