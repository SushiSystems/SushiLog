# CMakeLists.txt
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.

cmake_minimum_required(VERSION 3.29)

set(SL_CMAKE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Locate sushicore's CMake module folder when configured outside CMakeDriver.
set(_sushilog_has_sushibuild FALSE)
foreach(_dir IN LISTS CMAKE_MODULE_PATH)
    if(EXISTS "${_dir}/SushiBuild.cmake")
        set(_sushilog_has_sushibuild TRUE)
        break()
    endif()
endforeach()
if(NOT _sushilog_has_sushibuild)
    find_package(Python 3.11 QUIET COMPONENTS Interpreter)
    if(Python_Interpreter_FOUND)
        execute_process(
            COMMAND "${Python_EXECUTABLE}" -c
                    "import sushicore.cmake_modules as m; print(m.K_CMAKE_MODULES.as_posix())"
            OUTPUT_VARIABLE _sushicore_cmake_dir
            RESULT_VARIABLE _sushicore_cmake_rc
            OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(_sushicore_cmake_rc EQUAL 0 AND EXISTS "${_sushicore_cmake_dir}/SushiBuild.cmake")
            list(APPEND CMAKE_MODULE_PATH "${_sushicore_cmake_dir}")
        endif()
    endif()
endif()

include(SushiBuild)
sushi_vcpkg_disable_applocal()
sushi_toolchain_bootstrap()

include("${SL_CMAKE_DIR}/SushiLogOptions.cmake")

project(SushiLog VERSION 0.5.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

sushi_build_policy()
sushi_pin_abi()
include("${SL_CMAKE_DIR}/SushiLogBuildPolicy.cmake")
include("${SL_CMAKE_DIR}/SushiLogRuntimeFiles.cmake")
include("${SL_CMAKE_DIR}/SushiLogModule.cmake")
include("${SL_CMAKE_DIR}/SushiLogLibrary.cmake")
include("${SL_CMAKE_DIR}/SushiLogInstall.cmake")
include("${SL_CMAKE_DIR}/SushiLogTests.cmake")

add_subdirectory(modules)
sushilog_compose_library()

if(SL_INSTALL)
    sushilog_install_package()
endif()

if(SL_BUILD_TESTS)
    add_subdirectory(tests)
endif()
