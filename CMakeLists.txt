cmake_minimum_required(VERSION 3.24)

project(TowelOffice
  VERSION 0.1.0
  DESCRIPTION "TowelOffice - free, open source, offline desktop office suite"
  HOMEPAGE_URL "https://github.com/toweloffice/toweloffice"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TOWELOFFICE_BUILD_TESTS "Build C++ tests" ON)
option(TOWELOFFICE_BUILD_INSTALLER "Build the installer" ON)
option(TOWELOFFICE_PREBUILT_FFI "Link a prebuilt toweloffice_ffi library instead of building it with Corrosion" OFF)
set(TOWELOFFICE_PREBUILT_FFI_DIR "" CACHE PATH "Directory containing prebuilt toweloffice_ffi.dll/.so and its import library")

if(MSVC)
  add_compile_options(/W4 /permissive- /Zc:__cplusplus /utf-8)
  # Warnings-as-errors in CI; allow local override.
  if(DEFINED ENV{TOWELOFFICE_WERROR} OR CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_options(/WX)
  endif()
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wconversion)
  if(DEFINED ENV{TOWELOFFICE_WERROR})
    add_compile_options(-Werror)
  endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(TowelOfficeHelpers)

if(TOWELOFFICE_PREBUILT_FFI)
  if(NOT TOWELOFFICE_PREBUILT_FFI_DIR OR NOT IS_DIRECTORY "${TOWELOFFICE_PREBUILT_FFI_DIR}")
    message(FATAL_ERROR "TOWELOFFICE_PREBUILT_FFI is ON but TOWELOFFICE_PREBUILT_FFI_DIR is not a directory")
  endif()

  if(WIN32)
    file(GLOB _towel_ffi_runtime "${TOWELOFFICE_PREBUILT_FFI_DIR}/toweloffice_ffi.dll")
    file(GLOB _towel_ffi_implib
      "${TOWELOFFICE_PREBUILT_FFI_DIR}/toweloffice_ffi.dll.lib"
      "${TOWELOFFICE_PREBUILT_FFI_DIR}/toweloffice_ffi.lib"
      "${TOWELOFFICE_PREBUILT_FFI_DIR}/libtoweloffice_ffi.dll.a"
    )
  else()
    file(GLOB _towel_ffi_runtime "${TOWELOFFICE_PREBUILT_FFI_DIR}/libtoweloffice_ffi.so")
    set(_towel_ffi_implib "${_towel_ffi_runtime}")
  endif()

  list(LENGTH _towel_ffi_runtime _towel_ffi_runtime_len)
  if(_towel_ffi_runtime_len EQUAL 0)
    message(FATAL_ERROR "No toweloffice_ffi runtime library found in ${TOWELOFFICE_PREBUILT_FFI_DIR}")
  endif()
  list(GET _towel_ffi_runtime 0 _towel_ffi_runtime)
  list(LENGTH _towel_ffi_implib _towel_ffi_implib_len)
  if(_towel_ffi_implib_len GREATER 0)
    list(GET _towel_ffi_implib 0 _towel_ffi_implib)
  else()
    set(_towel_ffi_implib "${_towel_ffi_runtime}")
  endif()

  add_library(toweloffice_ffi SHARED IMPORTED)
  set_target_properties(toweloffice_ffi PROPERTIES
    IMPORTED_LOCATION "${_towel_ffi_runtime}"
    IMPORTED_IMPLIB "${_towel_ffi_implib}"
  )
  message(STATUS "Using prebuilt TowelOffice FFI: ${_towel_ffi_runtime}")
else()
  include(FetchContent)

  # Corrosion: integrate Cargo/Rust into CMake.
  FetchContent_Declare(
    Corrosion
    GIT_REPOSITORY https://github.com/corrosion-rs/corrosion.git
    GIT_TAG v0.5.1
  )
  FetchContent_MakeAvailable(Corrosion)

  # Import the Rust workspace. The FFI crate produces a cdylib/staticlib we link to.
  corrosion_import_crate(
    MANIFEST_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Cargo.toml"
    CRATES toweloffice-ffi
  )
endif()

# Generated/bundled C header for the FFI.
set(TOWELOFFICE_FFI_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/crates/ffi/include")

if(TOWELOFFICE_PREBUILT_FFI)
  install(FILES "${_towel_ffi_runtime}" DESTINATION bin)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets PrintSupport Svg SvgWidgets)
# LinguistTools is only needed to regenerate .qm translations and is not
# required to build the apps; some distributions package it separately.
find_package(Qt6 6.5 QUIET COMPONENTS LinguistTools)
# The installer is the only component allowed to use the network, so the
# Network module is optional for the editor apps.
find_package(Qt6 6.5 QUIET COMPONENTS Network)

qt_standard_project_setup()

add_subdirectory(apps/common-ui)
add_subdirectory(apps/launcher)
add_subdirectory(apps/database)
add_subdirectory(apps/writer)
add_subdirectory(apps/spreadsheet)
add_subdirectory(apps/slideshow)
add_subdirectory(apps/desktop-publishing)
add_subdirectory(apps/vector)

if(TOWELOFFICE_BUILD_INSTALLER)
  if(TARGET Qt6::Network)
    add_subdirectory(installer)
  else()
    message(WARNING "Qt6 Network module not found; the installer UI will not be built.")
  endif()
endif()

if(TOWELOFFICE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests/cpp)
endif()

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/installer/resources/" DESTINATION share/toweloffice/resources)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NOTICES.md" DESTINATION share/toweloffice)

