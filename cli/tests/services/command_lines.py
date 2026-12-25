# command_lines.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Reads what a recorded cmake command line says."""

from __future__ import annotations


def is_configure(command: list[str]) -> bool:
    """Returns whether a recorded command is a cmake configure."""
    return "-S" in command


def is_compile(command: list[str]) -> bool:
    """Returns whether a recorded command is a cmake build."""
    return "--build" in command


def value_after(command: list[str], flag: str) -> str:
    """Returns the argument that follows *flag* in *command*."""
    return command[command.index(flag) + 1]


def defines_of(command: list[str]) -> list[str]:
    """Returns the `-D NAME=VALUE` entries of a configure, without the flag."""
    return [command[i + 1] for i, part in enumerate(command) if part == "-D"]
