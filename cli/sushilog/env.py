# env.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Assembles the environment cmake and ctest run under for the compiler `sl` found.

What a found clang++ needs on Windows and how the snapshot is cached are in cli/README.md, "env.py".
"""

from __future__ import annotations

import os
from pathlib import Path

from sushicore.compiler_build_env import CompilerBuildEnv

from . import console
from .config import Config

_BUILD_ENV = CompilerBuildEnv(console=console, cache_name=".sushilog_env.json")


def load_build_env(cfg: Config, build_dir: Path) -> dict[str, str]:
    """Returns the environment of the cmake and ctest subprocesses for the compiler of *cfg*.

    Args:
        cfg: The resolved configuration.
        build_dir: Where the Visual Studio snapshot is cached.
    """
    return _BUILD_ENV.load(cfg, cfg.resolved_compiler(), build_dir, os.environ)
