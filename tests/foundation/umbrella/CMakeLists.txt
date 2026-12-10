# CMakeLists.txt
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.

sushilog_add_module_tests(
    MODULE umbrella
    SOURCES
        compile_SushiLog.cpp
        compile_SushiLogTesting.cpp)
