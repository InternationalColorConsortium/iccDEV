#################################################################################
# Cmake Project Configuration| iccDEV Project
# Copyright (c) 2024-2026 The International Color Consortium.
#                                        All rights reserved.
#
#  Last Updated: 2026-04-02 02:20:35 UTC by David Hoyt
#
# CMake Configuration:
# - Fix: Change IccApplyNamedCmm to iccApplyNamedCmm
#
#
#################################################################################

# ----------------------------------------------------------------------
# Noise Level / Warning Suppression
# ----------------------------------------------------------------------

# Note: prefer `target_compile_options()` for scoped suppression
# Uncomment this only for global suppression (not recommended):
# add_compile_options(/w)

# Recommended: suppress known-safe MSVC warnings globally
if(MSVC)
  add_compile_options(/wd5045)         # Suppress Spectre mitigation warnings
  add_link_options("/IGNORE:4044")     # Ignore unrecognized MSVC linker flags
  add_link_options("/IGNORE:4300")     # Suppress ASAN + /INCREMENTAL warnings
endif()

# ----------------------------------------------------------------------
# Global CMake Project Setup
# ----------------------------------------------------------------------

cmake_minimum_required(VERSION 3.18...3.29)
# VERSION 3.18: minimum for Raspberry Pi OS Bullseye and other embedded Linux
# distributions shipping cmake 3.18.4.  The ...3.29 upper bound activates all
# modern policies automatically when a newer cmake is available, so CI and
# developer machines with cmake 3.21+ continue to get full policy enforcement
# without any source change.  FATAL_ERROR is not needed with range syntax.

# Adopt modern behavior for scoped scripts and alias linking
# cmake_policy(SET CMP0112 NEW)  # Respect parent scope in script mode
# cmake_policy(SET CMP0156 NEW)  # Allow ALIAS targets for link dependencies

# CMake 4.4+ manages deprecation messages through diagnostic categories.
if(POLICY CMP0218 AND COMMAND cmake_diagnostic)
  cmake_policy(SET CMP0218 NEW)
  cmake_diagnostic(SET CMD_DEPRECATED WARN)
else()
  set(CMAKE_WARN_DEPRECATED TRUE)
endif()

# Optional: clean up obsolete warnings (only enable if really needed)
# set(CMAKE_POLICY_WARNING_CMP0012 TRUE)

# Suppress redundant regeneration messages (less CLI noise)
# set(CMAKE_SUPPRESS_REGENERATION ON)

# CMP0135: controls FetchContent/ExternalProject URL download timestamps.
# Introduced in cmake 3.24 -- guard so cmake 3.18/3.19/3.20/3.21/3.22/3.23
# do not fatal-error on an unknown policy name.
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.24")
  cmake_policy(SET CMP0135 NEW)
endif()
# set(CMAKE_SUPPRESS_DEVELOPER_ERRORS TRUE)
# set(CMAKE_WARN_DEPRECATED TRUE)

# ----------------------------------------------------------------------
# Timestamped Configuration Header
# ----------------------------------------------------------------------

string(TIMESTAMP CURRENT_DATETIME "%Y-%m-%d %H:%M:%S")
message(STATUS "")
message(STATUS "############################################################")
message(STATUS "## Developer tools for ICC color profiles ##")
message(STATUS "############################################################")
message(STATUS "## Configuration and Build started at ${CURRENT_DATETIME} ##")
message(STATUS "")

# ----------------------------------------------------------------------
# Verbose Makefile Output (for Make/Ninja generators)
# ----------------------------------------------------------------------

set(CMAKE_VERBOSE_MAKEFILE OFF)

# ----------------------------------------------------------------------
# Define default configurations before project() initializes the compiler.
# ----------------------------------------------------------------------
# CMAKE_CONFIGURATION_TYPES is only meaningful for multi-config generators.
# Setting it on single-config generators (Make, Ninja) causes downstream
# logic to misidentify the generator as multi-config, leading to incorrect
# LTO configuration and static libraries containing LLVM bitcode instead
# of native object code.  (See GitHub issue #814.)

get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_is_multi_config)
  if(NOT CMAKE_CONFIGURATION_TYPES AND "$ENV{CMAKE_CONFIGURATION_TYPES}" STREQUAL "")
    set(CMAKE_CONFIGURATION_TYPES "Debug;Release;RelWithDebInfo;MinSizeRel" CACHE STRING "Available configurations" FORCE)
    set_property(GLOBAL PROPERTY DEBUG_CONFIGURATIONS Debug)
    set_property(GLOBAL PROPERTY RELEASE_CONFIGURATIONS Release RelWithDebInfo MinSizeRel)
  endif()
elseif("${CMAKE_BUILD_TYPE}" STREQUAL "")
  # Windows-MSVC initializes single-config builds to Debug during project().
  # Honor the environment on first configure, just as CMake 3.22+ does.
  if(NOT DEFINED CMAKE_BUILD_TYPE AND NOT "$ENV{CMAKE_BUILD_TYPE}" STREQUAL "")
    set(CMAKE_BUILD_TYPE "$ENV{CMAKE_BUILD_TYPE}" CACHE STRING "Choose the type of build.")
  else()
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
  endif()
endif()

# ----------------------------------------------------------------------
# Compiler Selection for Unix (Clang preferred, GCC fallback)
# Skip when cross-compiling with Emscripten (toolchain file sets em++/emcc)
# ----------------------------------------------------------------------

if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
    # Check if compiler was specified via environment or command line
    if(NOT DEFINED CMAKE_C_COMPILER OR NOT DEFINED CMAKE_CXX_COMPILER)
        if(NOT DEFINED ENV{CC} AND NOT DEFINED ENV{CXX})
            # No user preference - auto-detect with Clang preferred
            find_program(CLANG_C_COMPILER NAMES clang-18 clang-17 clang-16 clang-15 clang-14 clang)
            find_program(CLANG_CXX_COMPILER NAMES clang++-18 clang++-17 clang++-16 clang++-15 clang++-14 clang++)
            if(CLANG_C_COMPILER AND CLANG_CXX_COMPILER)
                set(CMAKE_C_COMPILER "${CLANG_C_COMPILER}" CACHE FILEPATH "C compiler" FORCE)
                set(CMAKE_CXX_COMPILER "${CLANG_CXX_COMPILER}" CACHE FILEPATH "C++ compiler" FORCE)
                message(STATUS "Compiler auto-selection: Clang (${CLANG_CXX_COMPILER})")
            else()
                # Fallback to GCC
                find_program(GCC_C_COMPILER NAMES gcc-15 gcc-14 gcc-13 gcc-12 gcc-11 gcc-10 gcc)
                find_program(GCC_CXX_COMPILER NAMES g++-15 g++-14 g++-13 g++-12 g++-11 g++-10 g++)
                if(GCC_C_COMPILER AND GCC_CXX_COMPILER)
                    set(CMAKE_C_COMPILER "${GCC_C_COMPILER}" CACHE FILEPATH "C compiler" FORCE)
                    set(CMAKE_CXX_COMPILER "${GCC_CXX_COMPILER}" CACHE FILEPATH "C++ compiler" FORCE)
                    message(STATUS "Compiler auto-selection: GCC fallback (${GCC_CXX_COMPILER})")
                else()
                    message(STATUS "Compiler auto-selection: System default")
                endif()
            endif()
        else()
            message(STATUS "Compiler selection: User-specified via environment")
        endif()
    else()
        message(STATUS "Compiler selection: User-specified via CMake variables")
    endif()
endif()

function(iccdev_normalize_apple_architectures OUTPUT_VAR ARM64_32_ALLOWED CONTEXT)
  # CMAKE_OSX_ARCHITECTURES is already a CMake list (semicolon-separated,
  # e.g. "arm64;x86_64" for universal builds). Do NOT run separate_arguments()
  # on it: that performs UNIX-command-line whitespace splitting and corrupts
  # multi-arch lists that contain no whitespace, collapsing them into a
  # single malformed token.
  set(_iccdev_archs "${CMAKE_OSX_ARCHITECTURES}")
  set(_iccdev_normalized_archs "")
  foreach(a IN LISTS _iccdev_archs)
    string(TOLOWER "${a}" a_lc)
    if(a_lc MATCHES "^arm64e?$")
      list(APPEND _iccdev_normalized_archs "arm64")
    elseif(a_lc MATCHES "^(x86_64|amd64)$")
      list(APPEND _iccdev_normalized_archs "x86_64")
    elseif(a_lc STREQUAL "arm64_32" AND ARM64_32_ALLOWED)
      list(APPEND _iccdev_normalized_archs "arm64_32")
    else()
      message(FATAL_ERROR "Unsupported requested ${CONTEXT} architecture: '${a}'")
    endif()
  endforeach()
  list(REMOVE_DUPLICATES _iccdev_normalized_archs)
  list(JOIN _iccdev_normalized_archs ";" _iccdev_archs_final)
  set(${OUTPUT_VAR} "${_iccdev_archs_final}" PARENT_SCOPE)
endfunction()

function(iccdev_apple_sysroot_allows_arm64_32 OUTPUT_VAR)
  set(_iccdev_apple_sdk "${CMAKE_OSX_SYSROOT}")
  if(NOT _iccdev_apple_sdk)
    set(_iccdev_apple_sdk "macosx")
  endif()
  get_filename_component(_iccdev_apple_sdk "${_iccdev_apple_sdk}" NAME)
  string(TOLOWER "${_iccdev_apple_sdk}" _iccdev_apple_sdk)
  if(_iccdev_apple_sdk MATCHES "^watchos")
    set(${OUTPUT_VAR} TRUE PARENT_SCOPE)
  else()
    set(${OUTPUT_VAR} FALSE PARENT_SCOPE)
  endif()
endfunction()

function(iccdev_resolve_apple_sdk_path OUTPUT_VAR)
  set(_iccdev_apple_sdk "${CMAKE_OSX_SYSROOT}")
  if(NOT _iccdev_apple_sdk)
    set(${OUTPUT_VAR} "" PARENT_SCOPE)
    return()
  endif()
  if(IS_ABSOLUTE "${_iccdev_apple_sdk}")
    set(${OUTPUT_VAR} "${_iccdev_apple_sdk}" PARENT_SCOPE)
    return()
  endif()

  find_program(_iccdev_xcrun xcrun)
  if(_iccdev_xcrun)
    execute_process(
      COMMAND "${_iccdev_xcrun}" --sdk "${_iccdev_apple_sdk}" --show-sdk-path
      OUTPUT_VARIABLE _iccdev_apple_sdk_path
      ERROR_QUIET
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_iccdev_apple_sdk_path AND IS_DIRECTORY "${_iccdev_apple_sdk_path}")
      set(${OUTPUT_VAR} "${_iccdev_apple_sdk_path}" PARENT_SCOPE)
      return()
    endif()
  endif()

  set(${OUTPUT_VAR} "" PARENT_SCOPE)
endfunction()

# Normalize Apple architecture aliases before project() so CMake's compiler
# probe does not receive invalid -arch spellings such as ARM64 or amd64.
if(DEFINED CMAKE_OSX_ARCHITECTURES AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "")
  iccdev_apple_sysroot_allows_arm64_32(_iccdev_pre_project_arm64_32_allowed)
  iccdev_normalize_apple_architectures(_iccdev_pre_project_archs_final
    "${_iccdev_pre_project_arm64_32_allowed}" Apple)
  if(NOT _iccdev_pre_project_archs_final STREQUAL "${CMAKE_OSX_ARCHITECTURES}")
    set(CMAKE_OSX_ARCHITECTURES "${_iccdev_pre_project_archs_final}"
      CACHE STRING "Apple target architectures" FORCE)
  endif()
endif()

# ----------------------------------------------------------------------
# Project Identity and Versioning
# ----------------------------------------------------------------------

project(RefIccMAX LANGUAGES C CXX)
if(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config" AND NOT DEFINED CMAKE_DEFAULT_BUILD_TYPE)
  if("Release" IN_LIST CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_DEFAULT_BUILD_TYPE Release)
  else()
    list(GET CMAKE_CONFIGURATION_TYPES 0 CMAKE_DEFAULT_BUILD_TYPE)
  endif()
endif()
set(PROJECT_UP_NAME "REFICCMAX")
set(PROJECT_DOWN_NAME "reficcmax")

# Apple targets share CMAKE_SYSTEM_NAME=Darwin.  The selected SDK identifies
# whether that target is desktop macOS or one of the mobile Apple platforms.
set(ICCDEV_APPLE_PLATFORM "")
set(ICCDEV_IS_MACOS FALSE)
set(ICCDEV_APPLE_SDK_PATH "")
if(APPLE)
  set(_iccdev_apple_sdk "${CMAKE_OSX_SYSROOT}")
  if(NOT _iccdev_apple_sdk)
    set(_iccdev_apple_sdk "macosx")
  endif()
  get_filename_component(_iccdev_apple_sdk "${_iccdev_apple_sdk}" NAME)
  string(TOLOWER "${_iccdev_apple_sdk}" _iccdev_apple_sdk)

  if(_iccdev_apple_sdk MATCHES "^macosx")
    set(ICCDEV_APPLE_PLATFORM "macos")
    set(ICCDEV_IS_MACOS TRUE)
  elseif(_iccdev_apple_sdk MATCHES "^iphoneos")
    set(ICCDEV_APPLE_PLATFORM "ios")
  elseif(_iccdev_apple_sdk MATCHES "^iphonesimulator")
    set(ICCDEV_APPLE_PLATFORM "ios-simulator")
  elseif(_iccdev_apple_sdk MATCHES "^appletvos")
    set(ICCDEV_APPLE_PLATFORM "tvos")
  elseif(_iccdev_apple_sdk MATCHES "^appletvsimulator")
    set(ICCDEV_APPLE_PLATFORM "tvos-simulator")
  elseif(_iccdev_apple_sdk MATCHES "^watchos")
    set(ICCDEV_APPLE_PLATFORM "watchos")
  elseif(_iccdev_apple_sdk MATCHES "^watchsimulator")
    set(ICCDEV_APPLE_PLATFORM "watchos-simulator")
  elseif(_iccdev_apple_sdk MATCHES "^xros")
    set(ICCDEV_APPLE_PLATFORM "visionos")
  elseif(_iccdev_apple_sdk MATCHES "^xrsimulator")
    set(ICCDEV_APPLE_PLATFORM "visionos-simulator")
  else()
    message(FATAL_ERROR
      "Unsupported Apple SDK '${CMAKE_OSX_SYSROOT}'. Set CMAKE_OSX_SYSROOT "
      "to a supported Apple SDK.")
  endif()

  if(NOT ICCDEV_IS_MACOS)
    iccdev_resolve_apple_sdk_path(ICCDEV_APPLE_SDK_PATH)
  endif()
endif()

# Version components (4-part version: 2.4.2.6)
set(${PROJECT_UP_NAME}_MAJOR_VERSION 2)
set(${PROJECT_UP_NAME}_MINOR_VERSION 4)
set(${PROJECT_UP_NAME}_MICRO_VERSION 2)
set(${PROJECT_UP_NAME}_PATCH_VERSION 6)

# Composite versions
set(${PROJECT_UP_NAME}_VERSION
  "${${PROJECT_UP_NAME}_MAJOR_VERSION}.${${PROJECT_UP_NAME}_MINOR_VERSION}.${${PROJECT_UP_NAME}_MICRO_VERSION}.${${PROJECT_UP_NAME}_PATCH_VERSION}"
)

set(${PROJECT_UP_NAME}_VERSION_MAJORMINOR
  "${${PROJECT_UP_NAME}_MAJOR_VERSION}.${${PROJECT_UP_NAME}_MINOR_VERSION}"
)

# Mirror to ${PROJECT_NAME}
set(${PROJECT_NAME}_VERSION "${${PROJECT_UP_NAME}_VERSION}")
set(${PROJECT_NAME}_VERSION_MAJORMINOR "${${PROJECT_UP_NAME}_VERSION_MAJORMINOR}")

# Get Git commit hash for build traceability
execute_process(
    COMMAND git rev-parse --short=7 HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    RESULT_VARIABLE GIT_COMMIT_RESULT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

if(NOT GIT_COMMIT_RESULT EQUAL 0)
    set(GIT_COMMIT_HASH "")
endif()

if(NOT GIT_COMMIT_HASH)
    set(_ICCDEV_ENV_COMMIT "")
    if(DEFINED ENV{GIT_COMMIT})
        set(_ICCDEV_ENV_COMMIT "$ENV{GIT_COMMIT}")
    elseif(DEFINED ENV{GITHUB_SHA})
        set(_ICCDEV_ENV_COMMIT "$ENV{GITHUB_SHA}")
    endif()
    string(LENGTH "${_ICCDEV_ENV_COMMIT}" _ICCDEV_ENV_COMMIT_LEN)
    if(_ICCDEV_ENV_COMMIT MATCHES "^[0-9A-Fa-f]+$" AND
       _ICCDEV_ENV_COMMIT_LEN GREATER_EQUAL 7 AND
       _ICCDEV_ENV_COMMIT_LEN LESS_EQUAL 40)
        string(SUBSTRING "${_ICCDEV_ENV_COMMIT}" 0 7 GIT_COMMIT_HASH)
    endif()
endif()

# Add git commit to version string if available
if(GIT_COMMIT_HASH)
    set(${PROJECT_UP_NAME}_VERSION_FULL "${${PROJECT_UP_NAME}_VERSION}+${GIT_COMMIT_HASH}")
    if(EMSCRIPTEN)
        set(${PROJECT_UP_NAME}_VERSION_FULL "${${PROJECT_UP_NAME}_VERSION_FULL}.wasm")
    endif()
else()
    set(${PROJECT_UP_NAME}_VERSION_FULL "${${PROJECT_UP_NAME}_VERSION}")
endif()

# ----------------------------------------------------------------------
# Debug Library Postfix (disambiguate Debug vs Release install)
# ----------------------------------------------------------------------
# Appends "d" to Debug library names (e.g., libIccProfLib2d.so) so that
# Debug and Release libraries can coexist in the same install prefix.
# This is especially important for multi-config generators (Visual Studio, Xcode).

set(CMAKE_DEBUG_POSTFIX "d")

# ----------------------------------------------------------------------
# Verbose Configuration Toggle
# ----------------------------------------------------------------------

option(VERBOSE_CONFIG "Enable verbose CMake configuration output" OFF)

if(VERBOSE_CONFIG)
  message(STATUS ">>> Verbose configuration output enabled")
endif()

# Set C++ standard globally
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate compile_commands.json for IDE/LSP support (clangd, vscode)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Enable Position Independent Code globally for static library compatibility
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Descriptive metadata (for packaging, install, CI)
set(PACKAGE_NAME "${PROJECT_DOWN_NAME}")
set(PACKAGE_DESCRIPTION
  "Developer tools for ICC color profiles."
)

# ----------------------------------------------------------------------
# Define project root (relative to CMake source directory)
# This may be overridden on CLI or CI environments
set(PROJECT_ROOT_DIR "${CMAKE_SOURCE_DIR}/../..")
get_filename_component(_ICCDEV_PROJECT_ROOT_DIR "${PROJECT_ROOT_DIR}" ABSOLUTE)
get_filename_component(_ICCDEV_BINARY_DIR "${CMAKE_BINARY_DIR}" ABSOLUTE)

if(_ICCDEV_BINARY_DIR STREQUAL _ICCDEV_PROJECT_ROOT_DIR)
  message(FATAL_ERROR
    "Refusing to use the repository root as the CMake build directory. "
    "Use -B out/<name>, run legacy builds from Build/, or use a preset with "
    "an isolated binaryDir."
  )
endif()

# ----------------------------------------------------------------------
# Build Configuration Summary
# ----------------------------------------------------------------------
message(STATUS "")
message(STATUS "=== Project Configuration Summary ===")
message(STATUS "  Project Name       : ${PROJECT_NAME}")
message(STATUS "  Internal Name (UP) : ${PROJECT_UP_NAME}")
message(STATUS "  Version (Full)     : ${${PROJECT_UP_NAME}_VERSION}")
message(STATUS "  Version (Short)    : ${${PROJECT_NAME}_VERSION_MAJORMINOR}")
if(GIT_COMMIT_HASH)
message(STATUS "  Version (Build)    : ${${PROJECT_UP_NAME}_VERSION_FULL}")
message(STATUS "  Git Commit         : ${GIT_COMMIT_HASH}")
endif()
message(STATUS "  C++ Standard       : C++${CMAKE_CXX_STANDARD}")
message(STATUS "  Description        : ${PACKAGE_DESCRIPTION}")
message(STATUS "=========================================")
message(STATUS "")

# ----------------------------------------------------------------------
# Host System Diagnostics
# Print key info for reproducibility and debugging
# ----------------------------------------------------------------------
message(STATUS "")
message(STATUS "===  Build Environment Diagnostics ===")
message(STATUS "Source Directory       : ${CMAKE_SOURCE_DIR}")
message(STATUS "Project Root Directory : ${PROJECT_ROOT_DIR}")
message(STATUS "System Name            : ${CMAKE_SYSTEM_NAME}")
message(STATUS "System Version         : ${CMAKE_SYSTEM_VERSION}")
message(STATUS "Processor Architecture : ${CMAKE_SYSTEM_PROCESSOR}")
execute_process(COMMAND hostname OUTPUT_VARIABLE BUILD_HOST OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND whoami OUTPUT_VARIABLE BUILD_USER OUTPUT_STRIP_TRAILING_WHITESPACE)
message(STATUS "Build Host             : ${BUILD_HOST} (${BUILD_USER})")
message(STATUS "Build Program           : ${CMAKE_MAKE_PROGRAM}")
message(STATUS "=========================================")
message(STATUS "")

# ----------------------------------------------------------------------
# Sanitize broken MSVC linker flags (e.g., misused /LF:)
# This ensures clean linker invocation on Windows hosts
foreach(flag_var IN ITEMS
    CMAKE_EXE_LINKER_FLAGS
    CMAKE_SHARED_LINKER_FLAGS
    CMAKE_MODULE_LINKER_FLAGS)
  string(REPLACE "/LF:" "/LIBPATH:" ${flag_var} "${${flag_var}}")
endforeach()

# ----------------------------------------------------------------------
# Spectre Variant 1 Mitigation (Optional Hardening)
# ----------------------------------------------------------------------

option(ENABLE_SPECTRE_MITIGATION "Enable /Qspectre on MSVC for Spectre V1 mitigation" OFF)

if(MSVC AND ENABLE_SPECTRE_MITIGATION)
  message(STATUS "[HARDENING] Spectre mitigation enabled: /Qspectre")
  add_compile_options(/Qspectre)
endif()

# ----------------------------------------------------------------------
# Host Environment Diagnostics
# ----------------------------------------------------------------------

message(STATUS "")
message(STATUS "### Environment Diagnostics ###")

# Detect path separator
set(PATH_SEPARATOR $<IF:$<BOOL:${WIN32}>,";",":">)

# Pretty-print the PATH variable (numbered entries) only with VERBOSE_CONFIG
if(VERBOSE_CONFIG)
  string(REPLACE "${PATH_SEPARATOR}" ";" PATH_LIST "$ENV{PATH}")
  list(LENGTH PATH_LIST PATH_LENGTH)

  message(STATUS "PATH Entries:")
  foreach(INDEX RANGE 0 ${PATH_LENGTH})
    math(EXPR IDX "${INDEX} - 1")
    if(IDX GREATER_EQUAL 0)
      list(GET PATH_LIST ${IDX} PATH_ENTRY)
      message(STATUS "  [${IDX}] ${PATH_ENTRY}")
    endif()
  endforeach()

  # Core CMake Environment Variables
  message(STATUS "CMAKE_PREFIX_PATH        : ${CMAKE_PREFIX_PATH}")
  message(STATUS "CMAKE_INSTALL_PREFIX     : ${CMAKE_INSTALL_PREFIX}")
  message(STATUS "CMAKE_MODULE_PATH        : ${CMAKE_MODULE_PATH}")
endif()

# ----------------------------------------------------------------------
# Compiler and Toolchain Diagnostics
# ----------------------------------------------------------------------

message(STATUS "")
if(VERBOSE_CONFIG)
  message(STATUS "### Compiler & Toolchain Info ###")
  message(STATUS "C++ Compiler            : ${CMAKE_CXX_COMPILER}")
  message(STATUS "C++ Compiler ID         : ${CMAKE_CXX_COMPILER_ID}")
  message(STATUS "C++ Compiler Version    : ${CMAKE_CXX_COMPILER_VERSION}")
  message(STATUS "C Compiler              : ${CMAKE_C_COMPILER}")
  message(STATUS "C Compiler Version      : ${CMAKE_C_COMPILER_VERSION}")
  message(STATUS "Linker                  : ${CMAKE_LINKER}")
endif()

# ----------------------------------------------------------------------
# Platform-Specific Diagnostics
# ----------------------------------------------------------------------

if(APPLE)
  if(VERBOSE_CONFIG)
    message(STATUS "")
    message(STATUS "### macOS Specific Details ###")
    message(STATUS "macOS SDK Path         : ${CMAKE_OSX_SYSROOT}")
    message(STATUS "Deployment Target       : ${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
endif()

if(WIN32)
  if(VERBOSE_CONFIG)
    message(STATUS "")
    message(STATUS "### Windows Specific Details ###")
    message(STATUS "Windows SDK Version     : ${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
  endif()

  # ----------------------------------------------------------------------
  # MSBuild Detection for Windows
  # ----------------------------------------------------------------------
  # CMake owns the selected build program. setup-msbuild also places MSBuild
  # on PATH, so a separate MSBUILD_PATH environment contract is unnecessary.
  # MinGW and Ninja generators do not require MSBuild and must not warn about it.
  if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    unset(_iccdev_msbuild_path)
    unset(_iccdev_msbuild_path CACHE)
    get_filename_component(_iccdev_build_program_name
      "${CMAKE_MAKE_PROGRAM}" NAME)
    if(_iccdev_build_program_name MATCHES "^[Mm][Ss][Bb]uild(\\.exe)?$")
      set(_iccdev_msbuild_path "${CMAKE_MAKE_PROGRAM}")
    else()
      find_program(_iccdev_msbuild_path NAMES MSBuild.exe MSBuild msbuild)
    endif()

    if(_iccdev_msbuild_path)
      message(STATUS "MSBuild Path            : ${_iccdev_msbuild_path}")
    else()
      message(WARNING
        "Visual Studio generator selected, but MSBuild was not found by CMake or on PATH.")
    endif()
  elseif(VERBOSE_CONFIG)
    message(STATUS "MSBuild Path            : not required for ${CMAKE_GENERATOR}")
  endif()

  if(VERBOSE_CONFIG)
    message(STATUS "Linker Flags            : ${CMAKE_EXE_LINKER_FLAGS}")
  endif()
endif()

if(UNIX AND NOT APPLE)
  if(VERBOSE_CONFIG)
    message(STATUS "")
    message(STATUS "### Linux/Unix Specific Details ###")
    execute_process(
      COMMAND uname -a
      OUTPUT_VARIABLE LINUX_SYSTEM_INFO
      OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    message(STATUS "System Info            : ${LINUX_SYSTEM_INFO}")
    message(STATUS "C++ Compiler           : ${CMAKE_CXX_COMPILER}")
    message(STATUS "Linker Flags            : ${CMAKE_EXE_LINKER_FLAGS}")
  endif()
endif()

# ----------------------------------------------------------------------
# Cross-Platform Debugging Summary
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Cross-Platform Debugging ###")
  message(STATUS "Install Prefix          : ${CMAKE_INSTALL_PREFIX}")
  message(STATUS "Build Generator         : ${CMAKE_GENERATOR}")
  message(STATUS "Build Tool              : ${CMAKE_MAKE_PROGRAM}")
endif()

# ----------------------------------------------------------------------
# Build Configuration Summary
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Build Configuration ###")
  message(STATUS "C++ Standard            : C++${CMAKE_CXX_STANDARD}")
  message(STATUS "C++ Flags               : ${CMAKE_CXX_FLAGS}")
  message(STATUS "C Flags                 : ${CMAKE_C_FLAGS}")
  if(NOT _is_multi_config)
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _config_upper)
    message(STATUS "Active Config Flags     : ${CMAKE_CXX_FLAGS_${_config_upper}}")
  endif()
endif()


# ----------------------------------------------------------------------
# Build Feature Toggles
# ----------------------------------------------------------------------
# Defined before dependency discovery so optional components can avoid
# requiring packages they do not build.
option(ENABLE_TESTS               "Include the Testing CMake directory"                  ON)
option(ENABLE_TOOLS               "Build tools (command-line + GUI)"                    ON)
option(ICCDEV_ENABLE_CTEST         "Register direct command-line coverage tests"         OFF)
option(ENABLE_WXWIDGETS           "Build wxProfileDump GUI tool (requires wxWidgets)"   ON)
option(ENABLE_SHARED_LIBS         "Build dynamic link libraries"                        ON)
option(ENABLE_STATIC_LIBS         "Build static libraries"                              ON)
option(ENABLE_ICCXML              "Build IccXML library support"                        ON)
option(ENABLE_ICCJSON             "Build IccJSON library support"                       ON)
set(ICCDEV_NLOHMANN_JSON_SHA "" CACHE STRING
    "Fetch nlohmann/json at this full commit SHA instead of using an installed package")

# Maximum raw JSON input accepted by the IccJSON profile reader and by the
# IccConnect JSON config reader. Both bound the file before nlohmann expands
# it in memory, so this is a denial-of-service boundary rather than a format
# limit. It is a configure-time knob instead of a literal because the former
# fixed caps (64 MiB and 100 MiB) were set against an estimate the corpus does
# not support, and the smaller one sat below what iccToJson itself emits at its
# own documented -indent=4 - see issue #1856.
#
# 128 MiB clears every tracked fixture at -indent=4 (92.9 MiB) with headroom to
# -indent=5, which is the range the defect was about. It is deliberately not
# raised to icXmlMaxTextFileBytes' 256 MiB: a byte count is a weak proxy for the
# memory this is meant to bound, because whitespace inflates the file without
# inflating the parsed document. Measured peak RSS per input byte ranges from
# 1.4x on an indented profile to 16.3x on a dense array of small values, so the
# cap admits roughly 2 GiB on hostile input and doubling it would double that.
set(ICC_JSON_MAX_FILE_MB "128" CACHE STRING
    "Maximum JSON input size in MiB accepted by IccJSON and the JSON config readers")
if(NOT ICC_JSON_MAX_FILE_MB MATCHES "^[1-9][0-9]*$")
  message(FATAL_ERROR
    "ICC_JSON_MAX_FILE_MB must be a positive integer (got '${ICC_JSON_MAX_FILE_MB}')")
endif()
# The point of the cap is that it is finite, so refuse a value large enough to
# be equivalent to removing it.
if(ICC_JSON_MAX_FILE_MB GREATER 1024)
  message(FATAL_ERROR
    "ICC_JSON_MAX_FILE_MB must not exceed 1024 MiB (got '${ICC_JSON_MAX_FILE_MB}')")
endif()
math(EXPR ICC_JSON_MAX_FILE_BYTES "${ICC_JSON_MAX_FILE_MB} * 1024 * 1024")

option(ENABLE_IMAGE_TOOLS         "Build TIFF/PNG/JPEG image-dependent tools"           ON)
option(ENABLE_CMM_TOOLS           "Build Windows CMM DLL tool"                          ON)
option(ENABLE_IIS_TOOLS           "Build Windows IIS ISAPI tool"                        ON)
option(ICCDEV_WINDOWS_UNIFIED_RUNTIME
  "Place Windows executable and DLL runtime artifacts in one build-tree bin directory"
  ON)

if(WIN32 AND ICCDEV_WINDOWS_UNIFIED_RUNTIME)
  set(ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR
      "${CMAKE_BINARY_DIR}/bin"
      CACHE PATH "Windows build-tree directory for iccDEV executable and DLL runtime artifacts")
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}")
  set(CMAKE_PDB_OUTPUT_DIRECTORY "${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}")
  if(DEFINED VCPKG_TARGET_TRIPLET)
    # Stage dependencies once per build. Per-target applocal hooks race
    # while copying the same DLLs into the shared bin directory.
    set(VCPKG_APPLOCAL_DEPS OFF CACHE BOOL
        "Let iccDEV stage vcpkg runtime dependencies into its unified bin directory" FORCE)
  endif()
  message(STATUS "Windows runtime output directory: ${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}")
endif()

include(CheckCXXSourceCompiles)
set(_ICC_JSON_ORDERED_DEFAULT OFF)

set(_ICC_CHECK_GLIBCXX_SOURCE "
#if defined(__has_include)
#  if __has_include(<bits/c++config.h>)
#    include <bits/c++config.h>
#  endif
#endif
#if defined(_GLIBCXX_RELEASE) && _GLIBCXX_RELEASE < 11
#  error libstdc++ before 11 cannot instantiate unordered basic_json here
#endif
int main() { return 0; }
")
check_cxx_source_compiles("${_ICC_CHECK_GLIBCXX_SOURCE}" _ICC_JSON_UNORDERED_STDLIB_OK)
if(NOT _ICC_JSON_UNORDERED_STDLIB_OK)
  set(_ICC_JSON_ORDERED_DEFAULT ON)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 11)
  set(_ICC_JSON_ORDERED_DEFAULT ON)
endif()

option(ICC_JSON_ORDERED           "Use ordered_json for deterministic key order (auto-ON on libstdc++<11)" ${_ICC_JSON_ORDERED_DEFAULT})
if(ICC_JSON_ORDERED AND _ICC_JSON_ORDERED_DEFAULT)
  message(STATUS "ICC_JSON_ORDERED auto-enabled: libstdc++<11 cannot build unordered basic_json")
endif()
option(ICC_TRACE_NAN_ENABLED      "Enable tracing NaN inputs in debug builds"           OFF)
option(ICCDEV_ENABLE_TAINT_TRACE  "Enable runtime-gated tainted read/write diagnostics" OFF)
set(_ICCDEV_TAINT_TRACE_ACTIVE "${ICCDEV_ENABLE_TAINT_TRACE}")
set(_ICCDEV_RELEASE_BUILD_TYPES RELEASE RELWITHDEBINFO MINSIZEREL)
string(TOUPPER "${CMAKE_BUILD_TYPE}" _ICCDEV_BUILD_TYPE_UPPER)
if(ICCDEV_ENABLE_TAINT_TRACE AND NOT _is_multi_config AND
   _ICCDEV_BUILD_TYPE_UPPER IN_LIST _ICCDEV_RELEASE_BUILD_TYPES)
  message(STATUS
    "ICCDEV_ENABLE_TAINT_TRACE inactive: diagnostics are compiled out of ${CMAKE_BUILD_TYPE} builds")
  set(_ICCDEV_TAINT_TRACE_ACTIVE OFF)
endif()
option(ICC_CLUT_DEBUG             "Enable CLUT debugging support"                       OFF)
option(ICC_AVX2_CLUT_DEBUG        "Enable AVX2 CLUT dispatch and timing diagnostics"    OFF)
option(ICC_ENABLE_ASSERTS         "Enable ICC_ASSERT traps and debug assertions"        OFF)
option(ICC_LOG_SAFE               "Enable ICC_LOG_SAFE_VAL bounds-checked logging"      OFF)
option(ICC_VERBOSE_CALC_APPLY     "Enable verbose CIccMpeCalculator Apply debugging"    OFF)
option(ICC_USE_ZLIB               "Enable zlib-backed compressed ICC text tags"         ON)
option(ICCDEV_ENABLE_QA_FLAGS     "Enable opt-in maintainer QA evidence options"        OFF)
option(ICCDEV_ENABLE_STRICT_WARNINGS
  "Enable the compiler-specific strict warning tier on supported toolchains"
  ON)
option(ICCDEV_SUPPRESS_LEGACY_CRT_WARNINGS
  "Suppress Microsoft CRT compatibility warnings in scoped comparison builds"
  OFF)
option(ICCDEV_ENABLE_AVX2
  "Build runtime-dispatched AVX2 CLUT interpolation on supported x86-64 toolchains"
  OFF)
option(ICCDEV_ENABLE_AVX512
  "Build runtime-dispatched AVX-512 CLUT interpolation on supported x86-64 toolchains"
  OFF)
option(ICCDEV_ENABLE_APPLE_NEON
  "Build experimental eight-output trilinear NEON interpolation for arm64 macOS and iOS (device or simulator)"
  OFF)
option(ICCDEV_LOCAL_PACKED_CPU "Build the local packed CPU TIFF worker experiment" OFF)
option(ICCDEV_LOCAL_PACKED_GPU "Build local GPU experiments (Windows/macOS OpenCL or Linux CUDA)" OFF)
if(ICCDEV_LOCAL_PACKED_GPU AND NOT WIN32 AND
    NOT (ICCDEV_IS_MACOS AND CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin") AND
    NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux"))
  message(FATAL_ERROR "ICCDEV_LOCAL_PACKED_GPU requires Windows, native desktop macOS, or Linux")
endif()
option(ICCDEV_ENABLE_PERF_MONITORING
  "Deprecated alias for ICCDEV_ENABLE_TELEMETRY"
  OFF)
if(ICCDEV_ENABLE_PERF_MONITORING AND NOT ICCDEV_ENABLE_TELEMETRY)
  set(ICCDEV_ENABLE_TELEMETRY ON CACHE BOOL
    "Build tool receipts and aggregate CLUT/threaded-CMM telemetry" FORCE)
endif()
option(ICCDEV_ENABLE_TELEMETRY
  "Build tool receipts and aggregate CLUT/threaded-CMM telemetry"
  OFF)
if(ICCDEV_ENABLE_PERF_MONITORING)
  message(DEPRECATION
    "ICCDEV_ENABLE_PERF_MONITORING is deprecated and takes precedence when ON; "
    "set it to OFF before disabling ICCDEV_ENABLE_TELEMETRY")
endif()
option(ICCDEV_ENABLE_APPLY_BATCH_TIMING
  "Build opt-in iccApplyProfiles per-batch debug timing"
  OFF)
if(ICCDEV_ENABLE_APPLY_BATCH_TIMING AND NOT ICCDEV_ENABLE_TELEMETRY)
  message(FATAL_ERROR
    "ICCDEV_ENABLE_APPLY_BATCH_TIMING requires ICCDEV_ENABLE_TELEMETRY=ON")
endif()
set(ICCDEV_LIBCPP_HARDENING_MODE "none" CACHE STRING
  "Apple libc++ hardening mode: none, fast, extensive, or debug")
set_property(CACHE ICCDEV_LIBCPP_HARDENING_MODE PROPERTY STRINGS
  none fast extensive debug)
option(ENABLE_SANITIZERS          "Enable supported ASan, UBSan, integer and float runtime sanitizers" OFF)
option(ENABLE_ASAN                "Enable AddressSanitizer only"                        OFF)
option(ICCDEV_CLANGCL_USE_MSVC_ASAN "Use the x64 Visual C++ ASan libraries and DLL with clang-cl" OFF)
option(ENABLE_FUZZING             "Enable libFuzzer harnesses (Clang only)"             OFF)
option(ENABLE_UBSAN               "Enable UndefinedBehaviorSanitizer only"              OFF)
option(ENABLE_INTEGER_SANITIZER   "Enable IntegerSanitizer (unsigned overflow, etc.)"   OFF)
option(ENABLE_FLOAT_SANITIZER     "Enable float-divide-by-zero + float-cast-overflow"   OFF)
option(ENABLE_MACOS_GUARD_MALLOC  "Configure a macOS GuardMalloc/libgmalloc debug build" OFF)

IF(ICC_JSON_ORDERED)
  add_definitions(-DICC_JSON_ORDERED=1)
ENDIF()
option(ENABLE_TSAN                "Enable ThreadSanitizer (conflicts with ASan)"        OFF)
option(ENABLE_MSAN                "Enable MemorySanitizer for iccDEV targets (instrumented external runtime required)" OFF)
option(ENABLE_LSAN                "Enable LeakSanitizer standalone"                     OFF)
option(ENABLE_COVERAGE            "Enable code coverage instrumentation"                OFF)
option(ENABLE_PROFILING           "Enable gprof/perf profiling instrumentation"         OFF)
option(ENABLE_SPECTRE_MITIGATION  "Enable /Qspectre on MSVC for Spectre V1 mitigation"  OFF)
option(SANITIZER_RECOVER          "Allow sanitizer violations to continue (runtime control)" OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  get_filename_component(_default_ubsan_ignorelist
                         "${CMAKE_CURRENT_LIST_DIR}/../../.github/ci/ubsan-ignorelist.txt"
                         ABSOLUTE)
  set(UBSAN_IGNORELIST "${_default_ubsan_ignorelist}" CACHE STRING
      "Path to UBSAN ignorelist file for compile-time suppression (empty disables)")
else()
  set(UBSAN_IGNORELIST "" CACHE STRING
      "Path to UBSAN ignorelist file for compile-time suppression (empty disables)")
endif()
option(ENABLE_USEICCDEVNAMESPACE  "Use iccDEV namespace wrapping"                       OFF)
option(ENABLE_LTO                 "Enable Link-Time Optimization for Release builds"     ON)
# Pass -DENABLE_LTO=OFF to disable without needing to know the internal
# CMAKE_INTERPROCEDURAL_OPTIMIZATION variable.  Useful on Raspberry Pi,
# constrained build environments, or when linking against third-party
# archives that do not carry LTO bitcode.

# libc++ hardening changes inline standard-library operations, so apply one
# mode consistently to every C++ translation unit in the build. The default
# leaves the SDK's configured mode untouched; the macOS sanitizer preset opts
# into EXTENSIVE for QA. Probe the selected spelling so unsupported or
# non-libc++ toolchains fail at configure time instead of silently dropping the
# requested checks. _LIBCPP_ENABLE_ASSERTIONS is intentionally not used: it was
# removed by the libc++ shipped with Xcode 26.
# A libc++ that predates hardening modes defines none of the
# _LIBCPP_HARDENING_MODE_* macros. The preprocessor reads both sides of the mode comparison as 0 there,
# so they match and the probe passes with hardening off. Require the selected
# macro to exist before comparing against it.
string(TOLOWER "${ICCDEV_LIBCPP_HARDENING_MODE}"
  _iccdev_libcpp_hardening_mode)
set(_iccdev_libcpp_hardening_modes none fast extensive debug)
list(FIND _iccdev_libcpp_hardening_modes
  "${_iccdev_libcpp_hardening_mode}" _iccdev_libcpp_hardening_index)
if(_iccdev_libcpp_hardening_index EQUAL -1)
  message(FATAL_ERROR
    "ICCDEV_LIBCPP_HARDENING_MODE must be none, fast, extensive, or debug "
    "(got '${ICCDEV_LIBCPP_HARDENING_MODE}')")
endif()
set(ICCDEV_LIBCPP_HARDENING_MODE "${_iccdev_libcpp_hardening_mode}"
  CACHE STRING "Apple libc++ hardening mode: none, fast, extensive, or debug" FORCE)
set_property(CACHE ICCDEV_LIBCPP_HARDENING_MODE PROPERTY STRINGS
  none fast extensive debug)

if(NOT _iccdev_libcpp_hardening_mode STREQUAL "none")
  if(NOT APPLE OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR
      "ICCDEV_LIBCPP_HARDENING_MODE=${_iccdev_libcpp_hardening_mode} requires "
      "an Apple Clang/libc++ target")
  endif()

  string(TOUPPER "${_iccdev_libcpp_hardening_mode}"
    _iccdev_libcpp_hardening_mode_upper)
  set(_iccdev_libcpp_hardening_macro
    "_LIBCPP_HARDENING_MODE_${_iccdev_libcpp_hardening_mode_upper}")
  set(_iccdev_saved_required_definitions "${CMAKE_REQUIRED_DEFINITIONS}")
  list(APPEND CMAKE_REQUIRED_DEFINITIONS
    "-D_LIBCPP_HARDENING_MODE=${_iccdev_libcpp_hardening_macro}")
  # check_cxx_source_compiles() caches its result under this name and does not
  # re-run when the probe source changes. The name changed when the probe gained
  # its hardening-macro check, so a tree that cached the old false pass probes
  # again.
  set(_iccdev_libcpp_probe_var
    "_ICCDEV_LIBCPP_HARDENING_${_iccdev_libcpp_hardening_mode_upper}_MODE_DEFINED")
  check_cxx_source_compiles("#include <vector>
#ifndef _LIBCPP_VERSION
#error The selected C++ standard library is not libc++
#endif
#ifndef ${_iccdev_libcpp_hardening_macro}
#error The selected libc++ does not define hardening modes
#endif
#if _LIBCPP_HARDENING_MODE != ${_iccdev_libcpp_hardening_macro}
#error The requested libc++ hardening mode was not selected
#endif
int main() { return 0; }
" ${_iccdev_libcpp_probe_var})
  set(CMAKE_REQUIRED_DEFINITIONS "${_iccdev_saved_required_definitions}")
  if(NOT ${_iccdev_libcpp_probe_var})
    message(FATAL_ERROR
      "The selected Apple libc++ does not support "
      "ICCDEV_LIBCPP_HARDENING_MODE=${_iccdev_libcpp_hardening_mode}")
  endif()

  add_compile_definitions(
    $<$<COMPILE_LANGUAGE:CXX>:_LIBCPP_HARDENING_MODE=${_iccdev_libcpp_hardening_macro}>)
  message(STATUS
    "Apple libc++ hardening mode: ${_iccdev_libcpp_hardening_mode}")
endif()

# ----------------------------------------------------------------------
# Third-Party Dependencies
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Dependency Summary ###")
endif()

# --- LibXml2 ---
if(ENABLE_ICCXML)
  if(APPLE AND NOT ICCDEV_IS_MACOS)
    if(NOT ICCDEV_APPLE_SDK_PATH)
      message(FATAL_ERROR
        "Unable to resolve selected Apple SDK path for LibXml2 discovery.")
    endif()

    set(_iccdev_libxml2_include_dir "${ICCDEV_APPLE_SDK_PATH}/usr/include/libxml2")
    if(NOT IS_DIRECTORY "${_iccdev_libxml2_include_dir}")
      message(FATAL_ERROR
        "Selected Apple SDK does not provide LibXml2 headers: "
        "${_iccdev_libxml2_include_dir}")
    endif()
    set(LIBXML2_INCLUDE_DIR "${_iccdev_libxml2_include_dir}"
      CACHE PATH "LibXml2 include directory for selected Apple SDK" FORCE)

    if(EXISTS "${ICCDEV_APPLE_SDK_PATH}/usr/lib/libxml2.tbd")
      set(_iccdev_libxml2_library "${ICCDEV_APPLE_SDK_PATH}/usr/lib/libxml2.tbd")
    elseif(EXISTS "${ICCDEV_APPLE_SDK_PATH}/usr/lib/libxml2.dylib")
      set(_iccdev_libxml2_library "${ICCDEV_APPLE_SDK_PATH}/usr/lib/libxml2.dylib")
    else()
      message(FATAL_ERROR
        "Selected Apple SDK does not provide a LibXml2 library under "
        "${ICCDEV_APPLE_SDK_PATH}/usr/lib.")
    endif()
    set(LIBXML2_LIBRARY "${_iccdev_libxml2_library}"
      CACHE FILEPATH "LibXml2 library for selected Apple SDK" FORCE)
    set(LIBXML2_LIBRARIES "${_iccdev_libxml2_library}"
      CACHE STRING "LibXml2 libraries for selected Apple SDK" FORCE)
  endif()
  find_package(LibXml2 REQUIRED)
  if(VERBOSE_CONFIG)
    message(STATUS "LibXml2                : ${LIBXML2_LIBRARIES} (version: ${LIBXML2_VERSION})")
  endif()
endif()

# Resolve installation before dependencies register their install rules.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  option(ENABLE_INSTALL_RIM "Enable install target for RefIccMAX." ON)
else()
  set(ENABLE_INSTALL_RIM OFF CACHE BOOL "Install disabled in subproject mode" FORCE)
endif()

# --- nlohmann_json ---
set(_iccdev_json_build_dir "")
if(ENABLE_ICCJSON OR (WIN32 AND ENABLE_TOOLS AND ENABLE_IIS_TOOLS))
  if(ICCDEV_NLOHMANN_JSON_SHA)
    string(LENGTH "${ICCDEV_NLOHMANN_JSON_SHA}" _iccdev_json_sha_length)
    if(NOT _iccdev_json_sha_length EQUAL 40 OR
       NOT ICCDEV_NLOHMANN_JSON_SHA MATCHES "^[0-9a-fA-F]+$")
      message(FATAL_ERROR "ICCDEV_NLOHMANN_JSON_SHA must be a full 40-character commit SHA")
    endif()
    include(FetchContent)
    # The archive avoids cloning the upstream repository's large history.
    # Install the public dependency alongside the exported iccDEV targets.
    set(JSON_BuildTests OFF)
    set(JSON_Install "${ENABLE_INSTALL_RIM}")
    FetchContent_Declare(nlohmann_json
      URL "https://github.com/nlohmann/json/archive/${ICCDEV_NLOHMANN_JSON_SHA}.tar.gz"
      TLS_VERIFY TRUE)
    FetchContent_MakeAvailable(nlohmann_json)
    if(NOT ENABLE_INSTALL_RIM)
      # Keep the fetched package usable from the build tree without installing it.
      export(TARGETS nlohmann_json
        NAMESPACE nlohmann_json::
        FILE "${nlohmann_json_BINARY_DIR}/nlohmann_jsonTargets.cmake")
      set(_iccdev_json_build_dir "${nlohmann_json_BINARY_DIR}")
    endif()
  else()
    find_package(nlohmann_json REQUIRED)
  endif()
endif()

# --- zlib ---
if(ICC_USE_ZLIB)
  find_package(ZLIB REQUIRED)
  if(VERBOSE_CONFIG)
    message(STATUS "ZLIB                   : ${ZLIB_LIBRARIES} (version: ${ZLIB_VERSION})")
  endif()
endif()

# --- TIFF ---
if(ENABLE_TOOLS AND ENABLE_IMAGE_TOOLS)
  find_package(TIFF REQUIRED)
  if(VERBOSE_CONFIG)
    message(STATUS "TIFF                   : ${TIFF_LIBRARIES} (version: ${TIFF_VERSION})")
    message(STATUS "TIFF Include Directory : ${TIFF_INCLUDE_DIR}")
  endif()

  # --- PNG ---
  if(VERBOSE_CONFIG)
    message(STATUS "Checking for PNG...")
  endif()
  find_package(PNG REQUIRED)

  if(VERBOSE_CONFIG)
    message(STATUS "PNG Library            : ${PNG_LIBRARIES}")
    message(STATUS "PNG Include Directory  : ${PNG_INCLUDE_DIRS}")
    message(STATUS "PNG Version            : ${PNG_VERSION}")
  endif()

endif()

# ----------------------------------------------------------------------
# Include Directories
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Include Paths ###")
  message(STATUS "IccProfLib             : ${PROJECT_ROOT_DIR}/IccProfLib")
  message(STATUS "IccXML                 : ${PROJECT_ROOT_DIR}/IccXML")
endif()

# ----------------------------------------------------------------------
# Link Directories
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Link Paths ###")
  message(STATUS "IccProfLib             : ${CMAKE_BINARY_DIR}/IccProfLib")
  message(STATUS "IccXML                 : ${CMAKE_BINARY_DIR}/IccXML")
  message(STATUS "Fallback               : /usr/local/lib")
endif()

# ----------------------------------------------------------------------
# Debug Library Paths
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Debug Library Paths ###")
  message(STATUS "IccProfLib Debug Path : ${PROJECT_ROOT_DIR}/Build/IccProfLib")
  message(STATUS "IccXML Debug Path     : ${PROJECT_ROOT_DIR}/Build/IccXML")
endif()

# ----------------------------------------------------------------------
# CI/CD Environment Detection
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### CI/CD Integration ###")

  if(DEFINED ENV{CI})
    message(STATUS "CI/CD Detected")
    message(STATUS "Build Number           : $ENV{BUILD_NUMBER}")
    message(STATUS "Branch Name            : $ENV{BRANCH_NAME}")
    message(STATUS "Commit Hash            : $ENV{GIT_COMMIT}")
    message(STATUS "Pipeline URL           : $ENV{CI_PIPELINE_URL}")
  else()
    message(STATUS " CI/CD Integration      : Not Detected")
  endif()
endif()

# ----------------------------------------------------------------------
# System Install Paths via GNUInstallDirs
# ----------------------------------------------------------------------

message(STATUS "")
message(STATUS "Initializing Install Paths with GNUInstallDirs...")
include(GNUInstallDirs)
message(STATUS "GNU Install Include Dir: ${CMAKE_INSTALL_INCLUDEDIR}")
message(STATUS "GNU Install Library Dir: ${CMAKE_INSTALL_LIBDIR}")
message(STATUS "GNU Install CMake Dir  : ${CMAKE_INSTALL_DATAROOTDIR}/cmake")

set(CMAKE_INSTALL_DOCDIR "${CMAKE_INSTALL_DATAROOTDIR}/doc/${PACKAGE_NAME}" CACHE PATH "Documentation install directory")
set(ICCDEV_RUNTIME_COMPONENT runtime)
set(ICCDEV_DEVELOPMENT_COMPONENT dev)
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "${ICCDEV_RUNTIME_COMPONENT}")

if(ENABLE_INSTALL_RIM AND TARGET nlohmann_json::nlohmann_json)
  # Header-only JSON code is compiled into the runtime. Preserve its license
  # and embedded third-party notices for every dependency provider.
  get_target_property(_iccdev_json_include_dirs nlohmann_json::nlohmann_json
    INTERFACE_INCLUDE_DIRECTORIES)
  set(_iccdev_json_headers "")
  foreach(_iccdev_json_include_dir IN LISTS _iccdev_json_include_dirs)
    if(_iccdev_json_include_dir MATCHES "^\\$<BUILD_INTERFACE:(.*)>$")
      set(_iccdev_json_include_dir "${CMAKE_MATCH_1}")
    endif()
    if(EXISTS "${_iccdev_json_include_dir}/nlohmann/json.hpp")
      # Homebrew links include/nlohmann into a shared prefix; the license stays in the keg.
      get_filename_component(_iccdev_json_headers "${_iccdev_json_include_dir}/nlohmann" REALPATH)
      break()
    endif()
  endforeach()
  if(NOT _iccdev_json_headers)
    message(FATAL_ERROR "Cannot locate nlohmann-json runtime headers")
  endif()
  get_filename_component(_iccdev_json_prefix "${_iccdev_json_headers}/../.." ABSOLUTE)
  set(ICCDEV_NLOHMANN_JSON_LICENSE_FILE "" CACHE FILEPATH
    "Path to the nlohmann-json license/copyright when omitted by its package")
  set(_iccdev_json_license "")
  if(ICCDEV_NLOHMANN_JSON_LICENSE_FILE)
    set(_iccdev_json_license_candidates "${ICCDEV_NLOHMANN_JSON_LICENSE_FILE}")
  else()
    set(_iccdev_json_license_candidates
      "${_iccdev_json_prefix}/LICENSE.MIT"
      "${_iccdev_json_prefix}/share/licenses/nlohmann_json/LICENSE.MIT"
      "${_iccdev_json_prefix}/share/licenses/json/LICENSE.MIT"
      "${_iccdev_json_prefix}/share/doc/nlohmann_json/LICENSE.MIT"
      "${_iccdev_json_prefix}/share/nlohmann-json/copyright"
      "${_iccdev_json_prefix}/share/doc/nlohmann-json3-dev/copyright")
  endif()
  foreach(_iccdev_json_candidate IN LISTS _iccdev_json_license_candidates)
    if(NOT EXISTS "${_iccdev_json_candidate}" OR IS_DIRECTORY "${_iccdev_json_candidate}")
      continue()
    endif()
    file(SIZE "${_iccdev_json_candidate}" _iccdev_json_license_size)
    if(_iccdev_json_license_size GREATER 0)
      set(_iccdev_json_license "${_iccdev_json_candidate}")
      break()
    endif()
  endforeach()
  if(NOT _iccdev_json_license)
    message(FATAL_ERROR
      "Cannot locate nonempty nlohmann-json license/copyright; "
      "set ICCDEV_NLOHMANN_JSON_LICENSE_FILE to its path")
  endif()
  set(_iccdev_json_notice_dest "${CMAKE_INSTALL_DOCDIR}/third-party-licenses/nlohmann-json")
  install(FILES "${_iccdev_json_license}"
    DESTINATION "${_iccdev_json_notice_dest}"
    COMPONENT "${ICCDEV_RUNTIME_COMPONENT}")
  install(DIRECTORY "${_iccdev_json_headers}"
    DESTINATION "${_iccdev_json_notice_dest}/runtime-attributions"
    COMPONENT "${ICCDEV_RUNTIME_COMPONENT}"
    FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
endif()

# Installed Linux tools and shared libraries must find the iccDEV libraries
# within the same prefix, including when the prefix is relocated.
if(UNIX AND NOT APPLE AND ENABLE_SHARED_LIBS)
  if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
    list(PREPEND CMAKE_INSTALL_RPATH "$ORIGIN" "${CMAKE_INSTALL_LIBDIR}")
  else()
    list(PREPEND CMAKE_INSTALL_RPATH "$ORIGIN" "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
  endif()
  list(REMOVE_DUPLICATES CMAKE_INSTALL_RPATH)
endif()

# ----------------------------------------------------------------------
# Build Feature Toggles
# ----------------------------------------------------------------------
message(STATUS "")
message(STATUS "### Build Options ###")

if(ENABLE_USEICCDEVNAMESPACE)
  message(STATUS ">>> Namespace wrapping enabled (iccDEV)")
  add_compile_definitions(USEICCDEVNAMESPACE=1)
endif()

# Apply compile definitions for feature toggles
if(ICC_TRACE_NAN_ENABLED)
  add_compile_definitions(ICC_TRACE_NAN_ENABLED=1)
endif()

if(_ICCDEV_TAINT_TRACE_ACTIVE)
  if(_is_multi_config)
    add_compile_definitions(
      "$<$<NOT:$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>>:ICC_TAINT_TRACE_ENABLED=1>")
    message(STATUS
      "ICCDEV_ENABLE_TAINT_TRACE enabled for non-Release configurations only")
  else()
    add_compile_definitions(ICC_TAINT_TRACE_ENABLED=1)
  endif()
endif()

if(ICC_CLUT_DEBUG)
  add_compile_definitions(ICC_CLUT_DEBUG=1)
endif()

if(ICC_ENABLE_ASSERTS)
  add_compile_definitions(ICC_ENABLE_ASSERTS=1)
endif()

if(ICC_LOG_SAFE)
  add_compile_definitions(ICC_LOG_SAFE=1)
endif()

if(ICC_VERBOSE_CALC_APPLY)
  add_compile_definitions(ICC_VERBOSE_CALC_APPLY=1)
endif()

if(ICCDEV_ENABLE_QA_FLAGS)
  add_compile_definitions(ICCDEV_ENABLE_QA_FLAGS=1)
endif()

if(ICCDEV_SUPPRESS_LEGACY_CRT_WARNINGS AND MSVC)
  add_compile_definitions(
    _CRT_NONSTDC_NO_WARNINGS
    _CRT_SECURE_NO_WARNINGS)
endif()

# ----------------------------------------------------------------------
# Build Status Output
# ----------------------------------------------------------------------
message(STATUS "ENABLE_TESTS               = ${ENABLE_TESTS}")
message(STATUS "ENABLE_TOOLS               = ${ENABLE_TOOLS}")
message(STATUS "ICCDEV_ENABLE_CTEST         = ${ICCDEV_ENABLE_CTEST}")
message(STATUS "ENABLE_WXWIDGETS           = ${ENABLE_WXWIDGETS}")
message(STATUS "ENABLE_SHARED_LIBS         = ${ENABLE_SHARED_LIBS}")
message(STATUS "ENABLE_STATIC_LIBS         = ${ENABLE_STATIC_LIBS}")
message(STATUS "ENABLE_ICCXML              = ${ENABLE_ICCXML}")
message(STATUS "ENABLE_ICCJSON             = ${ENABLE_ICCJSON}")
message(STATUS "ICC_JSON_MAX_FILE_MB       = ${ICC_JSON_MAX_FILE_MB}")
message(STATUS "ENABLE_IMAGE_TOOLS         = ${ENABLE_IMAGE_TOOLS}")
message(STATUS "ENABLE_CMM_TOOLS           = ${ENABLE_CMM_TOOLS}")
message(STATUS "ENABLE_IIS_TOOLS           = ${ENABLE_IIS_TOOLS}")
message(STATUS "ICCDEV_WINDOWS_UNIFIED_RUNTIME = ${ICCDEV_WINDOWS_UNIFIED_RUNTIME}")
message(STATUS "ICC_TRACE_NAN_ENABLED      = ${ICC_TRACE_NAN_ENABLED}")
message(STATUS "ICCDEV_ENABLE_TAINT_TRACE  = ${ICCDEV_ENABLE_TAINT_TRACE}")
message(STATUS "ICC_CLUT_DEBUG             = ${ICC_CLUT_DEBUG}")
message(STATUS "ICC_AVX2_CLUT_DEBUG        = ${ICC_AVX2_CLUT_DEBUG}")
message(STATUS "ICC_ENABLE_ASSERTS         = ${ICC_ENABLE_ASSERTS}")
message(STATUS "ICC_LOG_SAFE               = ${ICC_LOG_SAFE}")
message(STATUS "ICC_VERBOSE_CALC_APPLY     = ${ICC_VERBOSE_CALC_APPLY}")
message(STATUS "ICC_USE_ZLIB               = ${ICC_USE_ZLIB}")
message(STATUS "ICCDEV_ENABLE_QA_FLAGS     = ${ICCDEV_ENABLE_QA_FLAGS}")
message(STATUS "ICCDEV_ENABLE_STRICT_WARNINGS = ${ICCDEV_ENABLE_STRICT_WARNINGS}")
message(STATUS "ICCDEV_SUPPRESS_LEGACY_CRT_WARNINGS = ${ICCDEV_SUPPRESS_LEGACY_CRT_WARNINGS}")
message(STATUS "ICCDEV_ENABLE_AVX2         = ${ICCDEV_ENABLE_AVX2}")
message(STATUS "ICCDEV_ENABLE_AVX512       = ${ICCDEV_ENABLE_AVX512}")
message(STATUS "ICCDEV_ENABLE_APPLE_NEON   = ${ICCDEV_ENABLE_APPLE_NEON}")
message(STATUS "ICCDEV_LOCAL_PACKED_CPU    = ${ICCDEV_LOCAL_PACKED_CPU}")
message(STATUS "ICCDEV_LOCAL_PACKED_GPU    = ${ICCDEV_LOCAL_PACKED_GPU}")
message(STATUS "ICCDEV_ENABLE_TELEMETRY     = ${ICCDEV_ENABLE_TELEMETRY}")
message(STATUS "ICCDEV_LIBCPP_HARDENING_MODE = ${ICCDEV_LIBCPP_HARDENING_MODE}")
message(STATUS "ENABLE_SANITIZERS          = ${ENABLE_SANITIZERS}")
message(STATUS "ENABLE_ASAN                = ${ENABLE_ASAN}")
message(STATUS "ENABLE_UBSAN               = ${ENABLE_UBSAN}")
message(STATUS "ENABLE_INTEGER_SANITIZER   = ${ENABLE_INTEGER_SANITIZER}")
message(STATUS "ENABLE_FLOAT_SANITIZER     = ${ENABLE_FLOAT_SANITIZER}")
message(STATUS "ENABLE_MACOS_GUARD_MALLOC  = ${ENABLE_MACOS_GUARD_MALLOC}")
message(STATUS "ENABLE_TSAN                = ${ENABLE_TSAN}")
message(STATUS "ENABLE_MSAN                = ${ENABLE_MSAN}")
message(STATUS "ENABLE_LSAN                = ${ENABLE_LSAN}")
message(STATUS "ENABLE_FUZZING             = ${ENABLE_FUZZING}")
message(STATUS "ENABLE_COVERAGE            = ${ENABLE_COVERAGE}")
message(STATUS "ENABLE_PROFILING           = ${ENABLE_PROFILING}")
message(STATUS "ENABLE_SPECTRE_MITIGATION  = ${ENABLE_SPECTRE_MITIGATION}")
message(STATUS "SANITIZER_RECOVER          = ${SANITIZER_RECOVER}")
message(STATUS "ENABLE_LTO                 = ${ENABLE_LTO}")
if(UBSAN_IGNORELIST AND ICCDEV_COMPILER_IS_CLANG)
  message(STATUS "UBSAN_IGNORELIST           = ${UBSAN_IGNORELIST}")
endif()
message(STATUS "")

# ----------------------------------------------------------------------
# Sanitizer Configuration
# ----------------------------------------------------------------------

# Validate conflicting sanitizer options
if(ENABLE_TSAN AND (ENABLE_ASAN OR ENABLE_SANITIZERS OR ENABLE_LSAN OR ENABLE_FUZZING))
  message(FATAL_ERROR "ThreadSanitizer cannot be used with AddressSanitizer or LeakSanitizer (ENABLE_FUZZING and ENABLE_SANITIZERS include AddressSanitizer)")
endif()

if(ENABLE_MSAN AND (ENABLE_ASAN OR ENABLE_SANITIZERS OR ENABLE_TSAN OR ENABLE_LSAN OR ENABLE_FUZZING))
  message(FATAL_ERROR "MemorySanitizer cannot be combined with other sanitizers (ENABLE_FUZZING and ENABLE_SANITIZERS include AddressSanitizer)")
endif()

if(ENABLE_MACOS_GUARD_MALLOC)
  if(NOT ICCDEV_IS_MACOS)
    message(FATAL_ERROR "ENABLE_MACOS_GUARD_MALLOC is only supported on macOS")
  endif()
  if(ENABLE_ASAN OR ENABLE_SANITIZERS OR ENABLE_FUZZING OR ENABLE_TSAN OR ENABLE_MSAN OR ENABLE_LSAN)
    message(FATAL_ERROR "GuardMalloc interposes malloc at runtime; use a non-sanitizer Debug build")
  endif()
  foreach(_iccdev_macos_link_flags
      CMAKE_EXE_LINKER_FLAGS
      CMAKE_SHARED_LINKER_FLAGS
      CMAKE_MODULE_LINKER_FLAGS)
    if("${${_iccdev_macos_link_flags}}" MATCHES "(^|[ ,])-Wl,-no_uuid($|[ ,])|(^|[ ,])-no_uuid($|[ ,])")
      message(FATAL_ERROR "GuardMalloc requires Mach-O LC_UUID load commands; remove -no_uuid from ${_iccdev_macos_link_flags}")
    endif()
  endforeach()
  add_compile_options(-g -fno-omit-frame-pointer)
  message(STATUS ">>> macOS GuardMalloc mode enabled")
  message(STATUS ">>> Run tools with DYLD_INSERT_LIBRARIES=/usr/lib/libgmalloc.dylib")
  message(STATUS ">>> Build target check-macos-guard-malloc verifies LC_UUID on built tools")
endif()

# Warn about ignored individual sanitizer options when using combined options
if(ENABLE_FUZZING OR ENABLE_SANITIZERS)
  set(_ignored_options "")
  if(ENABLE_ASAN)
    list(APPEND _ignored_options "ENABLE_ASAN")
  endif()
  if(ENABLE_UBSAN)
    list(APPEND _ignored_options "ENABLE_UBSAN")
  endif()
  if(ENABLE_INTEGER_SANITIZER)
    list(APPEND _ignored_options "ENABLE_INTEGER_SANITIZER")
  endif()
  if(ENABLE_FLOAT_SANITIZER)
    list(APPEND _ignored_options "ENABLE_FLOAT_SANITIZER")
  endif()
  if(ENABLE_TSAN)
    list(APPEND _ignored_options "ENABLE_TSAN")
  endif()
  if(ENABLE_MSAN)
    list(APPEND _ignored_options "ENABLE_MSAN")
  endif()
  if(ENABLE_LSAN)
    list(APPEND _ignored_options "ENABLE_LSAN")
  endif()
  if(_ignored_options)
    string(REPLACE ";" ", " _ignored_str "${_ignored_options}")
    if(ENABLE_FUZZING)
      message(WARNING "ENABLE_FUZZING overrides individual sanitizer options. Ignoring: ${_ignored_str}")
    else()
      message(WARNING "ENABLE_SANITIZERS overrides individual sanitizer options. Ignoring: ${_ignored_str}")
    endif()
  endif()
  unset(_ignored_options)
  unset(_ignored_str)
endif()

# Compose sanitizer flags
set(SANITIZER_FLAGS "")
set(SANITIZER_LIST "")
set(ICCDEV_COMPILER_IS_CLANG FALSE)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set(ICCDEV_COMPILER_IS_CLANG TRUE)
endif()

if(ENABLE_FUZZING)
  message(STATUS ">>> Fuzzing instrumentation enabled (libFuzzer + ASan + UBSan)")
  message(STATUS ">>> Fuzzer harnesses live on the CFL branch")
  # DO NOT apply fuzzer flags globally - causes linker conflicts with regular tools
  # Fuzzer targets get flags via target_compile_options/target_link_options
elseif(ENABLE_SANITIZERS)
  if(MSVC)
    list(APPEND SANITIZER_FLAGS "/fsanitize=address")
    if(ICCDEV_COMPILER_IS_CLANG)
      message(STATUS ">>> Sanitizers enabled: ASan + UBSan + bounds + IntSan + float-divide-by-zero + float-cast-overflow")
      list(APPEND SANITIZER_LIST "undefined" "bounds" "integer"
           "float-divide-by-zero" "float-cast-overflow")
    else()
      message(STATUS ">>> Sanitizers enabled: ASan (native MSVC)")
    endif()
  else()
    list(APPEND SANITIZER_LIST "address" "undefined")
    if(ICCDEV_COMPILER_IS_CLANG)
      message(STATUS ">>> Sanitizers enabled: ASan + UBSan + IntSan + float-divide-by-zero + float-cast-overflow")
      list(APPEND SANITIZER_LIST "integer" "float-divide-by-zero" "float-cast-overflow")
    else()
      message(STATUS ">>> Sanitizers enabled: ASan + UBSan + float-divide-by-zero + float-cast-overflow")
      message(STATUS ">>> IntegerSanitizer requires Clang; skipping for ${CMAKE_CXX_COMPILER_ID}")
      list(APPEND SANITIZER_LIST "float-divide-by-zero" "float-cast-overflow")
    endif()
  endif()
else()
  # Individual sanitizer options
  if(ENABLE_ASAN)
    message(STATUS ">>> AddressSanitizer enabled")
    if(MSVC)
      list(APPEND SANITIZER_FLAGS "/fsanitize=address")
    else()
      list(APPEND SANITIZER_LIST "address")
    endif()
  endif()
  if(ENABLE_UBSAN)
    message(STATUS ">>> UndefinedBehaviorSanitizer enabled")
    if(MSVC AND ICCDEV_COMPILER_IS_CLANG AND ENABLE_ASAN)
      # The Windows ASan DLL also exports the UBSan handlers.
      list(APPEND SANITIZER_LIST "undefined" "bounds")
    elseif(MSVC)
      message(WARNING "UndefinedBehaviorSanitizer not available on MSVC")
    else()
      list(APPEND SANITIZER_LIST "undefined")
    endif()
  endif()
  if(ENABLE_INTEGER_SANITIZER)
    message(STATUS ">>> IntegerSanitizer enabled (unsigned-integer-overflow, implicit conversions)")
    if(ICCDEV_COMPILER_IS_CLANG)
      list(APPEND SANITIZER_LIST "integer")
    else()
      message(FATAL_ERROR "IntegerSanitizer requires Clang compiler")
    endif()
  endif()
  if(ENABLE_FLOAT_SANITIZER)
    message(STATUS ">>> Float sanitizers enabled (float-divide-by-zero, float-cast-overflow)")
    if(MSVC AND NOT (ICCDEV_COMPILER_IS_CLANG AND ENABLE_ASAN))
      message(WARNING "Float sanitizers not available on MSVC")
    else()
      list(APPEND SANITIZER_LIST "float-divide-by-zero" "float-cast-overflow")
    endif()
  endif()
  if(ENABLE_TSAN)
    message(STATUS ">>> ThreadSanitizer enabled")
    if(MSVC)
      message(WARNING "ThreadSanitizer not available on MSVC")
    else()
      list(APPEND SANITIZER_LIST "thread")
    endif()
  endif()
  if(ENABLE_MSAN)
    message(STATUS ">>> MemorySanitizer enabled (Clang only)")
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      message(FATAL_ERROR "MemorySanitizer requires Clang compiler")
    endif()
    if(MSVC)
      message(FATAL_ERROR "MemorySanitizer not available on MSVC")
    else()
      list(APPEND SANITIZER_LIST "memory")
      if(DEFINED ENV{ICCDEV_MSAN_LIBCXX_DIR} AND
         NOT "$ENV{ICCDEV_MSAN_LIBCXX_DIR}" STREQUAL "")
        message(STATUS
          "MemorySanitizer runtime: $ENV{ICCDEV_MSAN_LIBCXX_DIR}")
      else()
        message(WARNING
          "ENABLE_MSAN instruments iccDEV targets only. Distribution C++ and "
          "libxml2 libraries can produce false reports. Set "
          "ICCDEV_MSAN_LIBCXX_DIR to an instrumented runtime and use the "
          "MSan runtime bootstrap and QA scripts for actionable evidence.")
      endif()
    endif()
  endif()
  if(ENABLE_LSAN)
    message(STATUS ">>> LeakSanitizer enabled")
    if(MSVC)
      message(WARNING "LeakSanitizer not available on MSVC")
    else()
      list(APPEND SANITIZER_LIST "leak")
    endif()
  endif()
endif()

# Apply sanitizer flags for GCC/Clang
if(SANITIZER_LIST)
  string(REPLACE ";" "," SANITIZER_STRING "${SANITIZER_LIST}")
  list(APPEND SANITIZER_FLAGS "-fsanitize=${SANITIZER_STRING}")
  if(MSVC)
    list(APPEND SANITIZER_FLAGS "/Oy-")
  else()
    list(APPEND SANITIZER_FLAGS "-fno-omit-frame-pointer")
  endif()
  if(NOT SANITIZER_RECOVER)
    # Make UndefinedBehaviorSanitizer violations fatal (abort on first UB)
    list(FIND SANITIZER_LIST "undefined" _ubsan_idx)
    if(NOT _ubsan_idx EQUAL -1)
      list(APPEND SANITIZER_FLAGS "-fno-sanitize-recover=undefined")
    endif()
    # Make IntegerSanitizer violations fatal (abort on unsigned overflow)
    list(FIND SANITIZER_LIST "integer" _intsan_idx)
    if(NOT _intsan_idx EQUAL -1)
      list(APPEND SANITIZER_FLAGS "-fno-sanitize-recover=integer")
    endif()
    # Make float sanitizer violations fatal (div-by-zero, cast overflow)
    list(FIND SANITIZER_LIST "float-divide-by-zero" _fdz_idx)
    if(NOT _fdz_idx EQUAL -1)
      list(APPEND SANITIZER_FLAGS "-fno-sanitize-recover=float-divide-by-zero")
    endif()
    list(FIND SANITIZER_LIST "float-cast-overflow" _fco_idx)
    if(NOT _fco_idx EQUAL -1)
      list(APPEND SANITIZER_FLAGS "-fno-sanitize-recover=float-cast-overflow")
    endif()
  else()
    message(STATUS ">>> Sanitizer recovery enabled (runtime UBSAN_OPTIONS controls halt behavior)")
  endif()
  # Apply UBSAN ignorelist for compile-time suppression of known-benign findings
  if(UBSAN_IGNORELIST AND ICCDEV_COMPILER_IS_CLANG)
    if(IS_ABSOLUTE "${UBSAN_IGNORELIST}")
      set(_abs_ignorelist "${UBSAN_IGNORELIST}")
    else()
      set(_abs_ignorelist "${CMAKE_CURRENT_LIST_DIR}/../../${UBSAN_IGNORELIST}")
      get_filename_component(_abs_ignorelist "${_abs_ignorelist}" ABSOLUTE)
    endif()
    if(EXISTS "${_abs_ignorelist}")
      list(APPEND SANITIZER_FLAGS "-fsanitize-ignorelist=${_abs_ignorelist}")
      message(STATUS ">>> UBSAN ignorelist: ${_abs_ignorelist}")
    else()
      message(WARNING "UBSAN_IGNORELIST resolved to '${_abs_ignorelist}' but file not found")
    endif()
  elseif(UBSAN_IGNORELIST)
    message(WARNING "UBSAN_IGNORELIST is supported only by Clang; ignoring it for ${CMAKE_CXX_COMPILER_ID}")
  endif()
endif()

# Apply all sanitizer flags
if(SANITIZER_FLAGS)
  if(MSVC AND ICCDEV_COMPILER_IS_CLANG AND SANITIZER_LIST AND (ENABLE_SANITIZERS OR ENABLE_ASAN))
    # Pass Clang-only switches through the CL driver as individual arguments.
    list(TRANSFORM SANITIZER_FLAGS PREPEND "/clang:" REGEX "^-f")
    add_compile_options(${SANITIZER_FLAGS})
    string(JOIN " " FINAL_SAN_FLAGS ${SANITIZER_FLAGS})
  else()
    string(JOIN " " FINAL_SAN_FLAGS ${SANITIZER_FLAGS})
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${FINAL_SAN_FLAGS}")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${FINAL_SAN_FLAGS}")
  endif()
  if(NOT MSVC)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${FINAL_SAN_FLAGS}")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${FINAL_SAN_FLAGS}")
  endif()
  message(STATUS ">>> Final sanitizer flags: ${FINAL_SAN_FLAGS}")
endif()

if(MSVC)
  unset(ICCDEV_CLANGCL_MSVC_ASAN_DLL CACHE)
  set(_iccdev_clangcl_asan OFF)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND (ENABLE_ASAN OR ENABLE_SANITIZERS OR ENABLE_FUZZING))
    set(_iccdev_clangcl_asan ON)
  endif()
  unset(ICCDEV_CLANGCL_ASAN_RUNTIME_DLL CACHE)
  unset(ICCDEV_CLANGCL_ASAN_RUNTIME_DLL)

  if(_iccdev_clangcl_asan)
    if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY OR CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "")
      set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
      message(STATUS ">>> ClangCL AddressSanitizer uses the non-debug MSVC DLL runtime (/MD); clang-cl rejects /MDd with /fsanitize=address")
    elseif(CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "Debug")
      message(FATAL_ERROR "ClangCL AddressSanitizer rejects the debug MSVC runtime (/MDd). Use -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL or MultiThreaded.")
    endif()

    set(_iccdev_clangcl_asan_arch "x86_64")
    if(CMAKE_VS_PLATFORM_NAME STREQUAL "Win32")
      set(_iccdev_clangcl_asan_arch "i386")
    elseif(CMAKE_VS_PLATFORM_NAME MATCHES "ARM64")
      set(_iccdev_clangcl_asan_arch "aarch64")
    endif()

    # LLVM can be upgraded in place; refresh paths derived from its resource dir.
    foreach(_iccdev_clangcl_runtime_var
        _iccdev_clangcl_asan_dynamic
        _iccdev_clangcl_asan_thunk
        _iccdev_clangcl_asan_runtime_dll)
      unset(${_iccdev_clangcl_runtime_var} CACHE)
      unset(${_iccdev_clangcl_runtime_var})
    endforeach()
    # VS 2022's LLVM 19 ASan can fail during interception before main.
    # Select the import library, thunk and DLL as a unit. Never swap just the DLL.
    if(ICCDEV_CLANGCL_USE_MSVC_ASAN)
      if(NOT CMAKE_VS_PLATFORM_NAME STREQUAL "x64" OR "$ENV{VCToolsInstallDir}" STREQUAL "")
        message(FATAL_ERROR "MSVC ASan requires an x64 build from Visual Studio Developer PowerShell (VCToolsInstallDir).")
      endif()
      if(NOT CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "MultiThreadedDLL")
        message(FATAL_ERROR "MSVC ASan with ClangCL requires CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL (/MD).")
      endif()
      file(TO_CMAKE_PATH "$ENV{VCToolsInstallDir}" _iccdev_vc_tools)
      set(_iccdev_clangcl_asan_dynamic "${_iccdev_vc_tools}/lib/x64/clang_rt.asan_dynamic-x86_64.lib")
      set(_iccdev_clangcl_asan_thunk "${_iccdev_vc_tools}/lib/x64/clang_rt.asan_dynamic_runtime_thunk-x86_64.lib")
      set(_iccdev_msvc_asan_dll "${_iccdev_vc_tools}/bin/Hostx64/x64/clang_rt.asan_dynamic-x86_64.dll")
      foreach(_file IN ITEMS "${_iccdev_clangcl_asan_dynamic}" "${_iccdev_clangcl_asan_thunk}" "${_iccdev_msvc_asan_dll}")
        if(NOT EXISTS "${_file}")
          message(FATAL_ERROR "Missing Visual C++ AddressSanitizer runtime file: ${_file}")
        endif()
      endforeach()
      set(ICCDEV_CLANGCL_MSVC_ASAN_DLL "${_iccdev_msvc_asan_dll}" CACHE INTERNAL "Selected Visual C++ ASan runtime")
      set(_iccdev_clangcl_asan_runtime_dll "${_iccdev_msvc_asan_dll}")
    else()
      execute_process(
        COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir
        OUTPUT_VARIABLE _iccdev_clangcl_resource_dir
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
      )
      set(_iccdev_clangcl_asan_lib_dir "${_iccdev_clangcl_resource_dir}/lib/windows")
      find_library(_iccdev_clangcl_asan_dynamic
        NAMES "clang_rt.asan_dynamic-${_iccdev_clangcl_asan_arch}"
        PATHS "${_iccdev_clangcl_asan_lib_dir}"
        NO_DEFAULT_PATH)
      find_library(_iccdev_clangcl_asan_thunk
        NAMES "clang_rt.asan_dynamic_runtime_thunk-${_iccdev_clangcl_asan_arch}"
        PATHS "${_iccdev_clangcl_asan_lib_dir}"
        NO_DEFAULT_PATH)
      if(NOT _iccdev_clangcl_asan_dynamic OR NOT _iccdev_clangcl_asan_thunk)
        message(FATAL_ERROR "ClangCL AddressSanitizer runtime libraries were not found in ${_iccdev_clangcl_asan_lib_dir}")
      endif()
      find_file(_iccdev_clangcl_asan_runtime_dll
        NAMES "clang_rt.asan_dynamic-${_iccdev_clangcl_asan_arch}.dll"
        PATHS "${_iccdev_clangcl_asan_lib_dir}"
        NO_DEFAULT_PATH)
      if(NOT _iccdev_clangcl_asan_runtime_dll)
        message(FATAL_ERROR "ClangCL AddressSanitizer runtime DLL was not found in ${_iccdev_clangcl_asan_lib_dir}")
      endif()
    endif()
    set(ICCDEV_CLANGCL_ASAN_RUNTIME_DLL
        "${_iccdev_clangcl_asan_runtime_dll}"
        CACHE FILEPATH "ClangCL AddressSanitizer runtime DLL staged with Windows tools" FORCE)

    # LLD tail merging can place ASan globals inside another global's redzone.
    get_filename_component(_iccdev_clangcl_linker "${CMAKE_LINKER}" NAME)
    string(TOLOWER "${_iccdev_clangcl_linker}" _iccdev_clangcl_linker)
    if(_iccdev_clangcl_linker MATCHES "^lld-link(\\.exe)?$")
      add_link_options("/OPT:NOLLDTAILMERGE")
    endif()
    unset(_iccdev_clangcl_linker)

    add_link_options(
      "${_iccdev_clangcl_asan_dynamic}"
      "${_iccdev_clangcl_asan_thunk}"
      "/include:__asan_seh_interceptor"
      "/wholearchive:${_iccdev_clangcl_asan_thunk}"
      "/INFERASANLIBS:NO"
    )
  elseif(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY OR CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
  endif()
  unset(_iccdev_clangcl_asan)
endif()

# Apply coverage instrumentation flags
if(ENABLE_COVERAGE)
  message(STATUS ">>> Coverage instrumentation enabled")
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # Threaded CLI tools need atomic counters for consistent branch totals.
    set(COVERAGE_COMPILE_FLAGS "-fprofile-instr-generate -fcoverage-mapping -fprofile-update=atomic")
    set(COVERAGE_LINK_FLAGS "-fprofile-instr-generate")
    message(STATUS ">>> Using Clang source-based coverage with atomic counters (llvm-profdata/llvm-cov)")
  else()
    # GCC gcov-based coverage
    set(COVERAGE_COMPILE_FLAGS "--coverage")
    set(COVERAGE_LINK_FLAGS "--coverage")
    message(STATUS ">>> Using GCC gcov-based coverage")
  endif()
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COVERAGE_COMPILE_FLAGS}")
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${COVERAGE_COMPILE_FLAGS}")
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${COVERAGE_LINK_FLAGS}")
  set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${COVERAGE_LINK_FLAGS}")
endif()

# Apply profiling instrumentation flags
if(ENABLE_PROFILING)
  message(STATUS ">>> Profiling instrumentation enabled (-pg)")
  add_compile_options(-pg -fno-omit-frame-pointer)
  # Executables need the profiling startup/runtime objects selected by -pg.
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -pg")
  # GCC accepts -pg for shared links. Clang does not need it there and emits an
  # unused-command-line-argument warning when it is passed to a shared link.
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -pg")
  endif()
endif()

# ----------------------------------------------------------------------
# Link-Time Optimization (LTO/IPO)
# ----------------------------------------------------------------------
#
# LTO is enabled by default for Release builds when the compiler supports it
# and no coverage/profiling/sanitizer instrumentation is active.
#
# Users can override this by passing -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
# on the cmake command line.  This is useful when consuming static archives
# (.a files) with a linker that does not support LLVM bitcode (e.g. /usr/bin/ld).

include(CheckIPOSupported)
include(CheckCXXCompilerFlag)

# Helper: probe a compiler flag and add it only if truly accepted without warning/error.
# Uses -Werror=unused-command-line-argument during the probe so that flags which
# Clang silently accepts but marks as "unused" (e.g. -fstack-clash-protection on
# aarch64 Clang 11) are correctly rejected rather than added to the build.
# VAR is a unique cache variable name used to memoize the probe result.
macro(_iccdev_add_cxx_flag_if_supported FLAG VAR)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(CMAKE_REQUIRED_FLAGS "-Werror=unused-command-line-argument")
  endif()
  check_cxx_compiler_flag("${FLAG}" ${VAR})
  unset(CMAKE_REQUIRED_FLAGS)
  if(${VAR})
    add_compile_options("${FLAG}")
  endif()
endmacro()

function(_iccdev_configure_fortify_source PLATFORM_NAME)
  if(_is_multi_config)
    set(_optimized "$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>")
    add_compile_definitions("$<${_optimized}:_FORTIFY_SOURCE=2>")
    add_compile_options("$<$<NOT:${_optimized}>:-U_FORTIFY_SOURCE>")
  elseif(_ICCDEV_BUILD_TYPE_UPPER IN_LIST _ICCDEV_RELEASE_BUILD_TYPES)
    add_compile_definitions(_FORTIFY_SOURCE=2)
    message(STATUS "${PLATFORM_NAME}: _FORTIFY_SOURCE=2 enabled for optimized ${CMAKE_BUILD_TYPE} build")
  else()
    add_compile_options(-U_FORTIFY_SOURCE)
    message(STATUS "${PLATFORM_NAME}: _FORTIFY_SOURCE undefined for non-optimized ${CMAKE_BUILD_TYPE} build")
  endif()
endfunction()

if(SANITIZER_FLAGS OR ENABLE_COVERAGE OR ENABLE_PROFILING)
  set(ipo_supported TRUE)
  set(ipo_output "IPO support not probed because instrumentation disables LTO")
else()
  check_ipo_supported(RESULT ipo_supported OUTPUT ipo_output LANGUAGES CXX)
endif()

if(DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  # User explicitly set LTO preference via -D flag; respect it unconditionally
  message(STATUS ">>> Link-Time Optimization (LTO): ${CMAKE_INTERPROCEDURAL_OPTIMIZATION} (user override)")
elseif(NOT ENABLE_LTO)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
  message(STATUS ">>> Link-Time Optimization (LTO) disabled: ENABLE_LTO=OFF")
elseif(DEFINED VCPKG_TARGET_TRIPLET AND ENABLE_STATIC_LIBS AND NOT ENABLE_SHARED_LIBS)
  # Packaged static vcpkg builds are consumed by non-Clang toolchains and linkers.
  # Keep these archives free of LLVM bitcode even when the port forgets to pass
  # -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF.
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
  message(STATUS ">>> Link-Time Optimization (LTO) disabled: vcpkg static package build")
elseif(ipo_supported)
  if(SANITIZER_FLAGS OR ENABLE_COVERAGE OR ENABLE_PROFILING)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
    set(_lto_reason "")
    if(ENABLE_COVERAGE)
      set(_lto_reason "ENABLE_COVERAGE is ON")
    elseif(ENABLE_PROFILING)
      set(_lto_reason "ENABLE_PROFILING is ON")
    elseif(SANITIZER_FLAGS)
      set(_lto_reason "sanitizers are enabled")
    endif()
    message(STATUS ">>> Link-Time Optimization (LTO) disabled: ${_lto_reason}")
  elseif(WIN32 AND ENABLE_SHARED_LIBS)
    # WINDOWS_EXPORT_ALL_SYMBOLS requires standard COFF objects at link time.
    # MSVC /GL (whole-program optimization) produces LTCG bytecode objects that
    # bypass the WEAS symbol scanner, resulting in missing DLL exports and
    # LNK2001 unresolved externals when consumers link the import library.
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
    message(STATUS ">>> Link-Time Optimization (LTO) disabled: WINDOWS_EXPORT_ALL_SYMBOLS requires COFF objects")
  elseif(MINGW AND ENABLE_STATIC_LIBS AND NOT ENABLE_SHARED_LIBS)
    # MinGW static tool links can fail when executable objects use -flto while
    # iccDEV static archives intentionally disable IPO for native COFF output.
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)
    message(STATUS ">>> Link-Time Optimization (LTO) disabled: MinGW static builds require native COFF objects")
  elseif(_is_multi_config)
    # Multi-config generator (Visual Studio, Xcode, Ninja Multi-Config):
    # enable LTO for Release only
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    message(STATUS ">>> Link-Time Optimization (LTO) enabled for Release configuration (multi-config)")
  elseif(_ICCDEV_BUILD_TYPE_UPPER STREQUAL "RELEASE")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    message(STATUS ">>> Link-Time Optimization (LTO) enabled for Release builds")
  else()
    message(STATUS ">>> Link-Time Optimization (LTO) disabled: build type is '${CMAKE_BUILD_TYPE}'")
  endif()
else()
  message(STATUS ">>> Link-Time Optimization (LTO) not supported: ${ipo_output}")
endif()

# ----------------------------------------------------------------------
# Build Context Detection: Top-Level vs Subproject
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Build Context Check ###")
endif()

if(${CMAKE_SOURCE_DIR} STREQUAL ${CMAKE_CURRENT_SOURCE_DIR})
  # Top-level project: full install/build mode
  option(ENABLE_CPACK_PACKAGING "Enable CPack native packages and portable archives." ON)
  if(VERBOSE_CONFIG)
    message(STATUS "RefIccMAX is being built as a top-level project.")
    message(STATUS "ENABLE_INSTALL_RIM      = ${ENABLE_INSTALL_RIM}")
    message(STATUS "ENABLE_CPACK_PACKAGING  = ${ENABLE_CPACK_PACKAGING}")
  endif()
else()
  # Subproject: disable install to avoid polluting parent build
  set(ENABLE_CPACK_PACKAGING OFF CACHE BOOL "Packaging disabled in subproject mode" FORCE)
  set(ENABLE_STATIC_LIBS ON  CACHE BOOL "Force static linking in subproject" FORCE)
  set(ENABLE_SHARED_LIBS OFF CACHE BOOL "Disable shared libs in subproject" FORCE)

  if(VERBOSE_CONFIG)
    message(STATUS "RefIccMAX included as subproject - installation is disabled.")
    message(STATUS "ENABLE_INSTALL_RIM      = ${ENABLE_INSTALL_RIM}")
    message(STATUS "ENABLE_CPACK_PACKAGING  = ${ENABLE_CPACK_PACKAGING}")
    message(STATUS "ENABLE_STATIC_LIBS      = ${ENABLE_STATIC_LIBS}")
    message(STATUS "ENABLE_SHARED_LIBS      = ${ENABLE_SHARED_LIBS}")
  endif()
endif()
# ----------------------------------------------------------------------
# Build Type Status Display (type already set earlier)
# ----------------------------------------------------------------------

message(STATUS "")
message(STATUS "### Build Type Configuration ###")
if(_is_multi_config)
  message(STATUS "Available configurations: ${CMAKE_CONFIGURATION_TYPES} (select with --config)")
  if(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config")
    message(STATUS "Default build.ninja configuration: ${CMAKE_DEFAULT_BUILD_TYPE}")
  endif()
else()
  message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
endif()

# ----------------------------------------------------------------------
# Compiler Flag Setup (Baseline)
# ----------------------------------------------------------------------

if(VERBOSE_CONFIG)
  message(STATUS "")
  message(STATUS "### Initializing Compiler Flags ###")
endif()

# Platform-Specific Flags - MINIMAL (no extra flags for Release/Debug)
if(MSVC)
  message(STATUS "Configuring MSVC runtime and flags (CMake defaults)")
  message(STATUS "  MSVC runtime:   ${CMAKE_MSVC_RUNTIME_LIBRARY}")
  message(STATUS "  DEBUG:          CMake defaults only")
  message(STATUS "  RELEASE:        CMake defaults only")
  message(STATUS "  RELWITHDEBINFO: CMake defaults only")
  message(STATUS "  MINSIZEREL:     CMake defaults only")
elseif(UNIX)
    # Debug: CMake defaults only (no extra flags)
    # CMAKE_CXX_FLAGS_DEBUG uses CMake defaults
    # Release: CMake defaults only (no extra flags)
    # CMAKE_CXX_FLAGS_RELEASE uses CMake defaults
    message(STATUS "Configuring GCC/Clang runtime and flags (CMake defaults)")
    message(STATUS "  DEBUG:          CMake defaults only")
    message(STATUS "  RELEASE:        CMake defaults only")
    message(STATUS "  RELWITHDEBINFO: CMake defaults only")
    message(STATUS "  MINSIZEREL:     CMake defaults only")
endif()

# ----------------------------------------------------------------------
# Architecture and Platform Detection
# ----------------------------------------------------------------------
if(APPLE)
  message(STATUS "Detected platform: Apple ${ICCDEV_APPLE_PLATFORM}")

  if(ICCDEV_IS_MACOS)
    # Host architecture (where CMake is running)
    set(_HOST_ARCH "${CMAKE_HOST_SYSTEM_PROCESSOR}")
    if(NOT _HOST_ARCH)
      execute_process(COMMAND uname -m
        OUTPUT_VARIABLE _HOST_ARCH
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif()
    string(TOLOWER "${_HOST_ARCH}" _HOST_ARCH_LC)
    if(_HOST_ARCH_LC MATCHES "^arm64e?$")
      set(_HOST_ARCH "arm64")
    elseif(_HOST_ARCH_LC MATCHES "^(x86_64|amd64)$")
      set(_HOST_ARCH "x86_64")
    endif()
    message(STATUS "Host architecture       : ${_HOST_ARCH}")

    # Detect Rosetta (1 means translated).
    execute_process(
      COMMAND /usr/sbin/sysctl -n sysctl.proc_translated
      OUTPUT_VARIABLE _ROSETTA
      ERROR_QUIET
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_ROSETTA STREQUAL "1")
      message(STATUS "Rosetta translation     : active (terminal running under Rosetta)")
    else()
      message(STATUS "Rosetta translation     : not active")
    endif()

    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES OR CMAKE_OSX_ARCHITECTURES STREQUAL "")
      set(CMAKE_OSX_ARCHITECTURES "${_HOST_ARCH}" CACHE STRING "macOS architectures" FORCE)
      message(STATUS "Defaulting target archs : ${CMAKE_OSX_ARCHITECTURES}")
    endif()
  endif()

  set(_iccdev_arm64_32_allowed FALSE)
  if(ICCDEV_APPLE_PLATFORM STREQUAL "watchos")
    set(_iccdev_arm64_32_allowed TRUE)
  endif()
  iccdev_normalize_apple_architectures(_iccdev_archs_final
    "${_iccdev_arm64_32_allowed}" "${ICCDEV_APPLE_PLATFORM}")
  if(NOT _iccdev_archs_final STREQUAL "${CMAKE_OSX_ARCHITECTURES}")
    set(CMAKE_OSX_ARCHITECTURES "${_iccdev_archs_final}"
      CACHE STRING "Apple target architectures" FORCE)
  endif()
  message(STATUS "Requested target archs  : ${CMAKE_OSX_ARCHITECTURES}")

  # Add compile definitions for single-arch builds
  list(LENGTH CMAKE_OSX_ARCHITECTURES _ARCHLEN)
  if(_ARCHLEN EQUAL 1)
    list(GET CMAKE_OSX_ARCHITECTURES 0 _ONLY_ARCH)
    if(_ONLY_ARCH STREQUAL "arm64")
      add_compile_definitions(ARM64)
      message(STATUS "Macro defined           : ARM64")
    endif()
  endif()

  message(STATUS "Final Apple architectures: ${CMAKE_OSX_ARCHITECTURES}")

  # Apple hardening flags (parity with Linux)
  # Base set: works on any C++17-capable compiler.
  add_compile_options(
    -Wall
    -Wextra
    -Wformat
    -Wformat-security
    -Wimplicit-fallthrough
    -Wsign-compare
    # C++-only: GCC rejects it outright on a C translation unit
    # ("valid for C++/ObjC++ but not for C"), which -Werror turns into a
    # hard error and CI's zero-warning grep fails on regardless (#2276).
    $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
    -Wuninitialized
    -fstack-protector-strong
  )

  # Strict warning tier: requires GCC 15+ or Clang 14+ for reliable analysis.
  # Older compilers still build; they just produce fewer diagnostics.
  set(_iccdev_strict_capable FALSE)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS "15.0")
    set(_iccdev_strict_capable TRUE)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS "14.0")
    set(_iccdev_strict_capable TRUE)
  endif()
  if(ICCDEV_ENABLE_STRICT_WARNINGS AND _iccdev_strict_capable)
    add_compile_options(
      -Werror=uninitialized
      -Wshadow
      -Wnull-dereference
      -Wundef
      -Wpointer-arith
    )
    message(STATUS "Apple ${ICCDEV_APPLE_PLATFORM}: strict warnings ENABLED (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
  elseif(ICCDEV_ENABLE_STRICT_WARNINGS)
    message(STATUS "Apple ${ICCDEV_APPLE_PLATFORM}: strict warnings DISABLED -- ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} below floor (GCC 15 / Clang 14). Base hardening still active.")
  else()
    message(STATUS "Apple ${ICCDEV_APPLE_PLATFORM}: strict warnings DISABLED by ICCDEV_ENABLE_STRICT_WARNINGS=OFF. Base hardening still active.")
  endif()

  _iccdev_configure_fortify_source("Apple ${ICCDEV_APPLE_PLATFORM}")

  message(STATUS "Apple ${ICCDEV_APPLE_PLATFORM} build: Warning flags and security hardening applied.")

elseif(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
  message(STATUS "Detected platform: Linux")

  # Recommended flags for Linux/Clang or GCC.
  # Base set: works on any C++17-capable compiler (GCC 11+, Clang 14+).
  add_compile_options(
    -Wall
    -Wextra
    -Wformat
    -Wformat-security
    -Wimplicit-fallthrough
    -Wsign-compare
    # C++-only: GCC rejects it outright on a C translation unit
    # ("valid for C++/ObjC++ but not for C"), which -Werror turns into a
    # hard error and CI's zero-warning grep fails on regardless (#2276).
    $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
    -Wuninitialized
  )
  # Hardening flags probed individually: constrained toolchains (e.g. Clang 11
  # on Raspberry Pi aarch64) may not support all flags and would emit warnings
  # that confuse non-technical users.  Only add what the compiler accepts.
  _iccdev_add_cxx_flag_if_supported(-fstack-protector-strong _ICCDEV_HAVE_STACK_PROTECTOR_STRONG)
  _iccdev_add_cxx_flag_if_supported(-fstack-clash-protection _ICCDEV_HAVE_STACK_CLASH_PROTECTION)

  # Strict warning tier: requires GCC 15+ or Clang 14+ so all contributors and
  # CI see the same diagnostics. Older toolchains still build; they get the
  # base set above plus reduced analysis. GCC 15+ and supported Clang tool
  # builds meet the floor.
  set(_iccdev_strict_capable FALSE)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS "15.0")
    set(_iccdev_strict_capable TRUE)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS "14.0")
    set(_iccdev_strict_capable TRUE)
  endif()
  if(ICCDEV_ENABLE_STRICT_WARNINGS AND _iccdev_strict_capable)
    add_compile_options(
      -Werror=uninitialized
      -Wshadow
      -Wnull-dereference
      -Wundef
      -Wpointer-arith
    )
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      add_compile_options(-Wlogical-op)
    endif()
    message(STATUS "Linux: strict warnings ENABLED (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
  elseif(ICCDEV_ENABLE_STRICT_WARNINGS)
    message(STATUS "Linux: strict warnings DISABLED -- ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} below floor (GCC 15 / Clang 14). Base hardening still active. Upgrade to match CI diagnostics.")
  else()
    message(STATUS "Linux: strict warnings DISABLED by ICCDEV_ENABLE_STRICT_WARNINGS=OFF. Base hardening still active.")
  endif()

  # Opt-in: Effective C++ ruleset (currently ~3000 sites; multi-PR cleanup)
  option(ENABLE_STRICT_EFFC "Enable -Weffc++ (Effective C++ guidelines)" OFF)
  if(ENABLE_STRICT_EFFC)
    add_compile_options(-Weffc++)
  endif()

  # Opt-in: float-to-double promotion warnings (~2000 sites; library-wide cleanup)
  option(ENABLE_DOUBLE_PROMOTION "Enable -Wdouble-promotion" OFF)
  if(ENABLE_DOUBLE_PROMOTION)
    add_compile_options(-Wdouble-promotion)
  endif()

  # Hardening: RELRO and BIND_NOW for executables
  add_link_options(-Wl,-z,relro,-z,now)

  _iccdev_configure_fortify_source("Linux")

  message(STATUS "Linux build: Warning flags and security hardening applied.")

elseif(EMSCRIPTEN)
  message(STATUS "Detected platform: Emscripten (WebAssembly)")

  # Emscripten uses its own toolchain -- no ELF hardening, no stack-protector.
  # Warning flags only; linker/runtime flags are set by emcmake/emcc.
  # Base set: works on any C++17-capable Emscripten toolchain.
  add_compile_options(
    -Wall
    -Wextra
    -Wformat
    -Wformat-security
    -Wimplicit-fallthrough
    -Wsign-compare
    # C++-only: GCC rejects it outright on a C translation unit
    # ("valid for C++/ObjC++ but not for C"), which -Werror turns into a
    # hard error and CI's zero-warning grep fails on regardless (#2276).
    $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
    -Wuninitialized
  )

  # Strict tier (Emscripten ships clang; gate on Clang 14+ for parity with Linux/macOS)
  if(ICCDEV_ENABLE_STRICT_WARNINGS
     AND CMAKE_CXX_COMPILER_ID MATCHES "Clang"
     AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS "14.0")
    add_compile_options(
      -Werror=uninitialized
      -Wshadow
      -Wnull-dereference
      -Wundef
      -Wpointer-arith
    )
    message(STATUS "Emscripten: strict warnings ENABLED (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
  elseif(ICCDEV_ENABLE_STRICT_WARNINGS)
    message(STATUS "Emscripten: strict warnings DISABLED -- ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} below floor (Clang 14).")
  else()
    message(STATUS "Emscripten: strict warnings DISABLED by ICCDEV_ENABLE_STRICT_WARNINGS=OFF.")
  endif()

  message(STATUS "Emscripten build: Warning flags applied (no ELF hardening).")

elseif(WIN32)
  message(STATUS "Detected platform: Windows")

  if(MSVC)
    # Windows + MSVC flags
    add_compile_options(/std:c++17 /D_WINDOWS /EHsc /GS)

    # ASLR + DEP + CET shadow stacks
    add_link_options(/DYNAMICBASE /NXCOMPAT)
    string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}" _iccdev_msvc_platform)
    # CET (Control-flow Enforcement Technology) requires VS 2019 16.7+ and is
    # not accepted by the MSVC ARM/ARM64 linker.
    if(MSVC_VERSION GREATER_EQUAL 1927 AND NOT _iccdev_msvc_platform MATCHES "^arm")
      add_link_options(/CETCOMPAT)
    endif()

    message(STATUS "Windows build: Compiler flags set for MSVC with C++17, buffer security, and ASLR/DEP.")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(STATUS "Windows build: Using CMake C++17 defaults for MinGW/Clang.")
  else()
    message(STATUS "Windows build: Using compiler defaults for ${CMAKE_CXX_COMPILER_ID}.")
  endif()

else()
  message(FATAL_ERROR "Unsupported or unknown platform. Aborting build configuration.")
endif()

# Prevent old-style path-based linking
unset(IccProfLib2_LIBRARIES CACHE)
unset(IccProfLib2_LIBRARY CACHE)
unset(IccProfLib2_LIB CACHE)
unset(IccProfLib2 CACHE)

message(STATUS "")
#
# Target installation folders
#

SET (TARGET_INCLUDE_FOLDER
    ${PROJECT_NAME}
    CACHE STRING
    "Optional folder below system include folder to install include files."
    )

IF(NOT CMAKE_MODULES_INSTALL_DIR)
  SET (CMAKE_MODULES_INSTALL_DIR
    "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_DOWN_NAME}"
    CACHE STRING
    "The folder where to install cmake files."
    )
ENDIF(NOT CMAKE_MODULES_INSTALL_DIR)


SET (TARGET_PKGCONFIG_FOLDER
    "pkgconfig"
    CACHE STRING
    "The folder below system library folder where to install pkgconfig files."
    )

SET (TARGET_DOCUMENTATION_FOLDER
    "share/doc/${PACKAGE_NAME}-api"
    CACHE STRING
    "The folder below system prefix where to install api documentation files."
    )

# additional cmake modules for loading libraries
SET (CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/Modules/")


SET( TOP_SOURCE_DIR ../.. )
# NOTE: IccProfLib include now propagated via target_include_directories(PUBLIC) on IccProfLib2

#
# Core library
#
if(VERBOSE_CONFIG)
  message(STATUS "## Project Configuration ##")
  message(STATUS "Adding subdirectory for IccProfLib.")
endif()
add_subdirectory(IccProfLib)

# Set default link target for IccProfLib (matches build configuration)
# Use CACHE INTERNAL so that it's available in Tools/* subdirectories
IF(ENABLE_SHARED_LIBS)
  set(TARGET_LIB_ICCPROFLIB IccProfLib2 CACHE INTERNAL "Link target for IccProfLib2")
ELSE()
  set(TARGET_LIB_ICCPROFLIB IccProfLib2-static CACHE INTERNAL "Link target for IccProfLib2")
ENDIF()

#
# Optional external dependency: LibXML2
#
if(ENABLE_ICCXML)
  if(VERBOSE_CONFIG)
    message(STATUS "ICCXML support enabled")
  endif()

  # LibXml2 already found unconditionally above; resolve target vs legacy variables
  if(LibXml2_FOUND)
    if(VERBOSE_CONFIG)
      message(STATUS "Found LibXml2 via system or toolchain integration")
    endif()
    set(HAVE_LIBXML2 TRUE)

    # Use imported CMake target if available
    if(TARGET LibXml2::LibXml2)
      set(LIBXML2_LIBRARIES LibXml2::LibXml2)
    endif()
  else()
    message(WARNING "LibXml2 not found; falling back to internal IccXML/libxml2")

    set(HAVE_LIBXML2 TRUE)
    include_directories(${CMAKE_CURRENT_SOURCE_DIR}/IccXML/libxml2)
    add_subdirectory(IccXML/libxml2)
    set(LIBXML2_LIBRARIES xml2-static)
  endif()
endif()

#
# XML library
#
if(ENABLE_ICCXML)
  if(VERBOSE_CONFIG)
    message(STATUS "Adding subdirectory for IccXML.")
  endif()
  add_subdirectory(IccXML)

  # Set default link target for IccXML (matches build configuration)
  IF(ENABLE_SHARED_LIBS)
    set(TARGET_LIB_ICCXML IccXML2 CACHE INTERNAL "Link target for IccXML2")
  ELSE()
    set(TARGET_LIB_ICCXML IccXML2-static CACHE INTERNAL "Link target for IccXML2")
  ENDIF()
endif()

# NOTE: IccXML and generated-header includes now propagated via
# target_include_directories(PUBLIC) on IccProfLib2 and IccXML2 targets

# Ensure generated version headers are available globally
include_directories(${CMAKE_CURRENT_BINARY_DIR}/IccProfLib)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/IccXML)

#
# JSON library (parallel to IccXML, uses nlohmann/json)
#
IF(ENABLE_ICCJSON)
  if(VERBOSE_CONFIG)
    if(ICCDEV_NLOHMANN_JSON_SHA)
      message(STATUS "nlohmann_json          : ${nlohmann_json_SOURCE_DIR} (commit: ${ICCDEV_NLOHMANN_JSON_SHA})")
    else()
      message(STATUS "nlohmann_json          : ${nlohmann_json_DIR} (version: ${nlohmann_json_VERSION})")
    endif()
  endif()

  # ICC_JSON_ORDERED: use nlohmann::ordered_json for deterministic key order.
  # Default OFF (unordered is faster). Enable for reproducible output / CI logs.
  IF(ICC_JSON_ORDERED)
    message(STATUS "IccJSON key order      : ordered (deterministic)")
  ELSE()
    message(STATUS "IccJSON key order      : unordered (faster)")
  ENDIF()

  message(STATUS "Adding subdirectory for IccJSON.")
  add_subdirectory(IccJSON)

  # Set default link target for IccJSON (matches build configuration)
  IF(ENABLE_SHARED_LIBS)
    set(TARGET_LIB_ICCJSON IccJSON2 CACHE INTERNAL "Link target for IccJSON2")
  ELSE()
    set(TARGET_LIB_ICCJSON IccJSON2-static CACHE INTERNAL "Link target for IccJSON2")
  ENDIF()

  # Ensure IccJSON headers are available globally
  include_directories(${TOP_SOURCE_DIR}/IccJSON/IccLibJSON/)
  include_directories(${CMAKE_CURRENT_BINARY_DIR}/IccJSON)
ENDIF(ENABLE_ICCJSON)

#
# IccConnect library (JSON-configurable CMM transform construction)
#
IF(ENABLE_ICCJSON)
  message(STATUS "Adding subdirectory for IccConnect.")
  add_subdirectory(IccConnect)

  # Set default link target for IccConnect (matches build configuration)
  IF(ENABLE_SHARED_LIBS)
    set(TARGET_LIB_ICCCONNECT IccConnect2 CACHE INTERNAL "Link target for IccConnect2")
  ELSE()
    set(TARGET_LIB_ICCCONNECT IccConnect2-static CACHE INTERNAL "Link target for IccConnect2")
  ENDIF()

  # Ensure IccConnect headers are available globally
  include_directories(${TOP_SOURCE_DIR}/IccConnect/IccLibConnect/)
  include_directories(${CMAKE_CURRENT_BINARY_DIR}/IccConnect)
ENDIF()

# Diagnostic: Output current linker flags
if(VERBOSE_CONFIG)
  message(STATUS "CMAKE_EXE_LINKER_FLAGS = ${CMAKE_EXE_LINKER_FLAGS}")
  message(STATUS "CMAKE_SHARED_LINKER_FLAGS = ${CMAKE_SHARED_LINKER_FLAGS}")
  message(STATUS "CMAKE_MODULE_LINKER_FLAGS = ${CMAKE_MODULE_LINKER_FLAGS}")
endif()


 # Function to add and log subdirectories
function(add_tool_subdirectory TOOL_SUBDIRECTORY)
    message(STATUS "Adding Subdirectory: ${TOOL_SUBDIRECTORY}...")
    add_subdirectory(${TOOL_SUBDIRECTORY})
    message(STATUS "Successfully added Subdirectory: ${TOOL_SUBDIRECTORY}")
endfunction()

function(iccdev_fixup_msvc_compile_pdb TARGET_NAME)
  if(MSVC AND TARGET "${TARGET_NAME}")
    set_target_properties(${TARGET_NAME} PROPERTIES
      COMPILE_PDB_NAME "${TARGET_NAME}"
      COMPILE_PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/compile-pdb/$<CONFIG>"
    )
  endif()
endfunction()

# Share IccVizModel sources and headers between the command line tools and
# external consumers. The interface source inherits each consumer's flags.
get_filename_component(ICCDEV_ICCVIZ_DIR
  "${CMAKE_CURRENT_SOURCE_DIR}/../../Tools/CmdLine/IccProfilePlot" ABSOLUTE)

add_library(IccVizEngineHeaders INTERFACE)
target_include_directories(IccVizEngineHeaders INTERFACE "${ICCDEV_ICCVIZ_DIR}")

add_library(IccVizEngine INTERFACE)
target_link_libraries(IccVizEngine INTERFACE IccVizEngineHeaders)
target_sources(IccVizEngine INTERFACE "${ICCDEV_ICCVIZ_DIR}/IccVizModel.cpp")

IF(ENABLE_TOOLS)
  include_directories(${TOP_SOURCE_DIR}/Tools/CmdLine)

  if(ICCDEV_LOCAL_PACKED_GPU AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Both grid tools use the same CUDA module. Keep the TIFF module separate.
    find_program(ICCDEV_PTX_CLANG NAMES clang-22 clang++-22 REQUIRED)
    set(ICCDEV_PTX_ARCH "sm_86" CACHE STRING "Minimum CUDA architecture for the packed and grid kernels")
    set_property(CACHE ICCDEV_PTX_ARCH PROPERTY STRINGS sm_75 sm_80 sm_86 sm_89 sm_90 sm_100 sm_120)
    # Clang defaults to PTX 4.2 without a CUDA toolkit. Select a compatible
    # ISA for both modules and use the same minimum in device selection.
    if(ICCDEV_PTX_ARCH MATCHES "^sm_(75|80|86)$")
      set(_iccdev_ptx_isa "+ptx71")
    elseif(ICCDEV_PTX_ARCH MATCHES "^sm_(89|90)$")
      set(_iccdev_ptx_isa "+ptx78")
    elseif(ICCDEV_PTX_ARCH MATCHES "^sm_(100|120)$")
      set(_iccdev_ptx_isa "+ptx87")
    else()
      message(FATAL_ERROR "Unsupported ICCDEV_PTX_ARCH=${ICCDEV_PTX_ARCH}")
    endif()
    string(SUBSTRING "${ICCDEV_PTX_ARCH}" 3 -1 _iccdev_ptx_capability)
    set(_iccdev_ptx_flags -x cuda --cuda-device-only "--cuda-gpu-arch=${ICCDEV_PTX_ARCH}"
        -Xclang -target-feature -Xclang "${_iccdev_ptx_isa}" -O2 -ffp-contract=off -S -nocudainc -nocudalib)
    set(_grid_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Tools/CmdLine/IccApplyProfiles")
    set(_grid_ptx "${CMAKE_CURRENT_BINARY_DIR}/GridGpuKernel.ptx")
    set(_grid_header "${CMAKE_CURRENT_BINARY_DIR}/GridGpuCudaPtx.h")
    set(_embed_ptx "${CMAKE_CURRENT_SOURCE_DIR}/Tools/IccApplyProfiles/EmbedPtx.cmake")
    add_custom_command(
      OUTPUT "${_grid_header}"
      BYPRODUCTS "${_grid_ptx}"
      COMMAND "${ICCDEV_PTX_CLANG}" ${_iccdev_ptx_flags} "${_grid_dir}/GridGpuKernel.cu" -o "${_grid_ptx}"
      COMMAND "${CMAKE_COMMAND}" "-DPTX=${_grid_ptx}" "-DHEADER=${_grid_header}" -P "${_embed_ptx}"
      DEPENDS "${_grid_dir}/GridGpuKernel.cu" "${_embed_ptx}"
      COMMENT "Compiling and embedding the ${ICCDEV_PTX_ARCH} grid kernels"
      VERBATIM)
    add_library(IccGridGpuCuda OBJECT "${_grid_dir}/PackedGpuCuda.cpp" "${_grid_header}")
    target_include_directories(IccGridGpuCuda PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(IccGridGpuCuda PRIVATE ICCDEV_CUDA_GRID_TOOLS=1
      ICCDEV_PTX_CAPABILITY=${_iccdev_ptx_capability})
    target_link_libraries(IccGridGpuCuda INTERFACE ${CMAKE_DL_LIBS})
  endif()

  # Add XML-related tools
  IF(ENABLE_ICCXML)
    ADD_SUBDIRECTORY(Tools/IccFromXml)
    ADD_SUBDIRECTORY(Tools/IccToXml)
  ENDIF()

  # Add JSON-related tools
  IF(ENABLE_ICCJSON AND TARGET_LIB_ICCJSON)
    message(STATUS "Adding Subdirectory IccFromJson.")
    ADD_SUBDIRECTORY(Tools/IccFromJson)
    message(STATUS "Adding Subdirectory IccToJson.")
    ADD_SUBDIRECTORY(Tools/IccToJson)
  ENDIF()
  IF(TARGET_LIB_ICCCONNECT)
    ADD_SUBDIRECTORY(Tools/IccApplyNamedCmm)
  ELSE()
    message(STATUS "IccJSON disabled - skipping JSON runtime-config tools.")
  ENDIF()
  ADD_SUBDIRECTORY(Tools/IccDumpProfile)
  ADD_SUBDIRECTORY(Tools/IccPawgReport)
  ADD_SUBDIRECTORY(Tools/IccRoundTrip)
  ADD_SUBDIRECTORY(Tools/IccBenchApply)
  ADD_SUBDIRECTORY(Tools/IccFromCube)
  ADD_SUBDIRECTORY(Tools/IccV5DspObsToV4Dsp)
  ADD_SUBDIRECTORY(Tools/IccApplyToLink)
  IF(TARGET_LIB_ICCCONNECT)
    ADD_SUBDIRECTORY(Tools/IccApplySearch)
    ENDIF()
    ADD_SUBDIRECTORY(Tools/IccProfileVisualize)
    ADD_SUBDIRECTORY(Tools/IccProfilePlot)

    # Ensure IccXML-dependent tools are built after IccXML library (safety net)
  IF(ENABLE_ICCXML)
    IF(TARGET iccFromXml AND TARGET ${TARGET_LIB_ICCXML})
      ADD_DEPENDENCIES(iccFromXml ${TARGET_LIB_ICCXML})
    ENDIF()
    IF(TARGET iccToXml AND TARGET ${TARGET_LIB_ICCXML})
      ADD_DEPENDENCIES(iccToXml ${TARGET_LIB_ICCXML})
    ENDIF()
  ENDIF()

  # Ensure IccJSON-dependent tools are built after IccJSON library (safety net)
  IF(ENABLE_ICCJSON)
    IF(TARGET iccFromJson AND TARGET ${TARGET_LIB_ICCJSON})
      ADD_DEPENDENCIES(iccFromJson ${TARGET_LIB_ICCJSON})
    ENDIF()
    IF(TARGET iccToJson AND TARGET ${TARGET_LIB_ICCJSON})
      ADD_DEPENDENCIES(iccToJson ${TARGET_LIB_ICCJSON})
    ENDIF()
  ENDIF()


  if(ENABLE_IMAGE_TOOLS)
    message(STATUS "Adding Subdirectory IccHeifDump.")
    ADD_SUBDIRECTORY(Tools/IccHeifDump)

    message(STATUS "Adding Subdirectory IccJpegDump.")
    ADD_SUBDIRECTORY(Tools/IccJpegDump)

    # PNG already found above when image tools are enabled.
    message(STATUS "Checking for PNG...")
    if(PNG_FOUND)
      message(STATUS "PNG Library            : ${PNG_LIBRARIES}")
      message(STATUS "PNG Include Directory  : ${PNG_INCLUDE_DIRS}")
      message(STATUS "PNG Version            : ${PNG_VERSION}")
    else()
      message(FATAL_ERROR " PNG not found. Please install libpng-dev or install via vcpkg.")
    endif()
    if(VERBOSE_CONFIG)
      message(STATUS "Adding Subdirectory IccPngDump.")
    endif()
    ADD_SUBDIRECTORY(Tools/IccPngDump)

    # TIFF already found above; scope includes to targets, not globally
    if (TIFF_FOUND)
      # TIFF includes are now scoped to each tool via target_include_directories

      # Add TIFF-dependent tools
      if(VERBOSE_CONFIG)
        message(STATUS "Adding Subdirectory IccApplyProfiles.")
      endif()
      IF(TARGET_LIB_ICCCONNECT)
        ADD_SUBDIRECTORY(Tools/IccApplyProfiles)
      ENDIF()
      if(VERBOSE_CONFIG)
        message(STATUS "Adding subdirectory IccSpecSepToTiff.")
      endif()
      ADD_SUBDIRECTORY(Tools/IccSpecSepToTiff)
      if(VERBOSE_CONFIG)
        message(STATUS "Adding Subdirectory IccTiffDump.")
      endif()
      ADD_SUBDIRECTORY(Tools/IccTiffDump)
    else()
      message(FATAL_ERROR "TIFF library not found. Please install libtiff-dev.")
    endif()
  endif()

  if(WIN32 AND ENABLE_CMM_TOOLS)
    if(VERBOSE_CONFIG)
      message(STATUS "Adding Subdirectory IccDEVCmm.")
    endif()
    ADD_SUBDIRECTORY(Tools/IccDEVCmm)
  endif()

  if(WIN32 AND ENABLE_IIS_TOOLS)
    if(VERBOSE_CONFIG)
      message(STATUS "Adding Subdirectory IccIisIsapi.")
    endif()
    ADD_SUBDIRECTORY(Tools/IccIisIsapi)
  endif()

  # wxWidgets GUI tool (optional, controlled by ENABLE_WXWIDGETS)
  if(ENABLE_WXWIDGETS)
    find_package(wxWidgets QUIET COMPONENTS core base)
    if(wxWidgets_FOUND)
      include(${wxWidgets_USE_FILE})
      message(STATUS "wxWidgets found: ${wxWidgets_LIBRARIES}")
      message(STATUS "Adding Subdirectory wxProfileDump.")
      ADD_SUBDIRECTORY(Tools/wxProfileDump)
    else()
      message(STATUS "wxWidgets not found - skipping wxProfileDump.")
    endif()
  else()
    message(STATUS "wxWidgets disabled by ENABLE_WXWIDGETS=OFF - skipping wxProfileDump.")
  endif()

  set(_iccdev_tool_targets
      iccFromXml
      iccToXml
      iccFromJson
      iccToJson
      iccHeifDump
      iccJpegDump
      iccApplyNamedCmm
      iccDumpProfile
      iccPawgReport
      iccRoundTrip
      iccFromCube
      iccV5DspObsToV4Dsp
      iccApplyToLink
      iccApplySearch
      iccPngDump
      iccIisIsapi
      iccIisIsapiSmoke
      iccApplyProfiles
      iccSpecSepToTiff
      iccTiffDump
      iccDumpProfileGui
      iccProfileVisualize
  )
  foreach(_iccdev_tool_target IN LISTS _iccdev_tool_targets)
    iccdev_fixup_msvc_compile_pdb(${_iccdev_tool_target})
  endforeach()

  if(ICCDEV_IS_MACOS AND ENABLE_MACOS_GUARD_MALLOC)
    add_custom_target(check-macos-guard-malloc
      COMMAND "${CMAKE_COMMAND}"
        "-DICCDEV_BINARY_DIR=${CMAKE_BINARY_DIR}"
        -P "${CMAKE_CURRENT_LIST_DIR}/VerifyMacOSGuardMalloc.cmake"
      COMMENT "Verify macOS tool binaries carry LC_UUID for libgmalloc"
      VERBATIM)
    foreach(_iccdev_tool_target IN LISTS _iccdev_tool_targets)
      if(TARGET "${_iccdev_tool_target}")
        add_dependencies(check-macos-guard-malloc "${_iccdev_tool_target}")
      endif()
    endforeach()
  endif()

  if(WIN32 AND ICCDEV_WINDOWS_UNIFIED_RUNTIME)
    if(_is_multi_config)
      set(_iccdev_windows_stage_runtime_dir "${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}/$<CONFIG>")
      set(_iccdev_windows_stage_config "$<CONFIG>")
    else()
      set(_iccdev_windows_stage_runtime_dir "${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}")
      set(_iccdev_windows_stage_config "${CMAKE_BUILD_TYPE}")
    endif()

    function(iccdev_add_windows_runtime_stage TARGET_NAME)
      add_custom_target(${TARGET_NAME} ${ARGN}
        COMMAND "${CMAKE_COMMAND}"
          "-DICCDEV_BUILD_DIR=${CMAKE_BINARY_DIR}"
          "-DICCDEV_RUNTIME_DIR=${_iccdev_windows_stage_runtime_dir}"
          "-DICCDEV_CONFIG=${_iccdev_windows_stage_config}"
          -P "${CMAKE_CURRENT_LIST_DIR}/StageWindowsRuntime.cmake"
        COMMENT "Stage Windows runtime DLL dependencies into ${ICCDEV_WINDOWS_RUNTIME_OUTPUT_DIR}"
        VERBATIM)
    endfunction()

    # Explicit tool subsets need the external DLLs without building every CLI.
    iccdev_add_windows_runtime_stage(iccdev-stage-windows-runtime-only)
    iccdev_add_windows_runtime_stage(iccdev-stage-windows-runtime ALL)

    set(_iccdev_windows_runtime_dependencies
      ${_iccdev_tool_targets}
      IccProfLib2
      IccXML2
      IccJSON2
      IccConnect2
      RefIccMAX
    )
    foreach(_iccdev_windows_runtime_dependency IN LISTS _iccdev_windows_runtime_dependencies)
      if(TARGET "${_iccdev_windows_runtime_dependency}")
        add_dependencies(iccdev-stage-windows-runtime "${_iccdev_windows_runtime_dependency}")
      endif()
    endforeach()
  endif()

ENDIF(ENABLE_TOOLS)

# Include Testing definitions under the existing option. Including them at the
# root avoids a Testing subproject in Xcode and Visual Studio.
if(ICCDEV_ENABLE_CTEST)
  if(NOT ENABLE_TESTS)
    message(FATAL_ERROR "ICCDEV_ENABLE_CTEST requires ENABLE_TESTS=ON")
  endif()
  if(NOT ENABLE_TOOLS)
    message(FATAL_ERROR "ICCDEV_ENABLE_CTEST requires ENABLE_TOOLS=ON")
  endif()
  enable_testing()
endif()
if(ENABLE_TESTS)
  include("${CMAKE_CURRENT_LIST_DIR}/Testing/CMakeLists.txt")
endif()

CONFIGURE_FILE(
    "${CMAKE_CURRENT_SOURCE_DIR}/${PROJECT_NAME}Uninstall.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Uninstall.cmake"
    IMMEDIATE @ONLY)

ADD_CUSTOM_TARGET( uninstall
  "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Uninstall.cmake")

ADD_CUSTOM_TARGET( uninstall-runtime
  "${CMAKE_COMMAND}"
  "-DICCDEV_UNINSTALL_MANIFEST=${CMAKE_CURRENT_BINARY_DIR}/install_manifest_${ICCDEV_RUNTIME_COMPONENT}.txt"
  -P "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Uninstall.cmake")

# Report the target ABI even when configuring on a host of a different width.
set(_iccdev_target_bits "")
if(CMAKE_SIZEOF_VOID_P)
  math(EXPR _iccdev_target_bits "${CMAKE_SIZEOF_VOID_P} * 8")
endif()
message("Configured ${PROJECT_NAME}-${CMAKE_SYSTEM_NAME}${_iccdev_target_bits}-${${PROJECT_UP_NAME}_VERSION_FULL}")

#
# Misc.
#

#cmake settings for use by find_package
include(CMakePackageConfigHelpers)

CONFIGURE_FILE (
                "${CMAKE_CURRENT_SOURCE_DIR}/${PROJECT_NAME}Config.cmake.in"
                "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
                @ONLY
        )

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
  VERSION "${${PROJECT_UP_NAME}_VERSION}"
  COMPATIBILITY SameMajorVersion
)

IF(ENABLE_INSTALL_RIM)
  INSTALL ( FILES
                "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
                "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
                DESTINATION ${CMAKE_MODULES_INSTALL_DIR} COMPONENT ${ICCDEV_DEVELOPMENT_COMPONENT}
        )

  # Install exported targets file alongside the Config
  INSTALL( EXPORT RefIccMAXTargets
           NAMESPACE RefIccMAX::
           DESTINATION ${CMAKE_MODULES_INSTALL_DIR}
           COMPONENT ${ICCDEV_DEVELOPMENT_COMPONENT}
  )
ENDIF(ENABLE_INSTALL_RIM)

# Build-tree export is independent of install(EXPORT) registration.
set(_iccdev_build_targets)
foreach(_iccdev_library IccProfLib2 IccXML2 IccJSON2 IccConnect2)
  if(ENABLE_SHARED_LIBS AND TARGET ${_iccdev_library})
    list(APPEND _iccdev_build_targets ${_iccdev_library})
  endif()
  if(ENABLE_STATIC_LIBS AND TARGET ${_iccdev_library}-static)
    list(APPEND _iccdev_build_targets ${_iccdev_library}-static)
  endif()
endforeach()
export( TARGETS ${_iccdev_build_targets}
        NAMESPACE RefIccMAX::
        FILE "${CMAKE_CURRENT_BINARY_DIR}/RefIccMAXTargets.cmake"
)

if(ENABLE_CPACK_PACKAGING AND ENABLE_INSTALL_RIM)
  include("${CMAKE_CURRENT_SOURCE_DIR}/Packaging/RefIccMAXCPack.cmake")
endif()
