# build.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Configures and builds a tree of SushiLog."""

from __future__ import annotations

from collections.abc import Sequence
from pathlib import Path

from sushicore import build_admission, build_report, cmake_cache
from sushicore.cmake_driver import CMakeDriver
from sushicore.job_resolution import resolve_jobs
from sushicore.ninja_log import mark_ninja_log
from sushicore.tree_guard import refuse_unfit_tree

from ..config import Config
from .build_trees import build_dir
from .build_type import K_CMAKE_BUILD_TYPE, K_DEFAULT_TYPE, BuildType
from .compiler_arguments import compiler_arguments
from .sanitizer import Sanitizer
from .workspace import Workspace, current_workspace


def _needs_configure(driver: CMakeDriver, cfg: Config, tree: Path,
                     sanitizer: Sanitizer | None, lean: bool = False) -> bool:
    """Returns whether *tree* must be configured before it is compiled."""
    if not (tree / "CMakeCache.txt").is_file():
        return True
    expect = {"SL_SANITIZE": sanitizer.value if sanitizer else "",
              "SL_BUILD_TESTS": _on_off(not lean)}
    generator = cfg.resolved_generator()
    if generator:
        return driver.needs_configure(tree, generator, expect=expect)
    return any(cmake_cache.cached_value(tree, key) != value for key, value in expect.items())


def _on_off(value: bool) -> str:
    """Returns the CMake spelling of a boolean option."""
    return "ON" if value else "OFF"


def build(build_type: BuildType = K_DEFAULT_TYPE,
          defines: Sequence[str] = (), sanitizer: Sanitizer | None = None,
          lean: bool = False, tree_path: str | None = None, jobs: int | None = None,
          report: bool = False, workspace: Workspace | None = None) -> int:
    """Configures the tree of *sanitizer* and *build_type* when it needs it, then compiles it.

    Args:
        build_type: Picks the tree; a tree keeps the type it was configured with.
        defines: `VAR=VALUE` cache variables; any of them reconfigures a configured tree.
        sanitizer: Builds in that sanitizer's own tree, build/asan-<type>/ or build/tsan-<type>/.
        lean: Builds no tests; what a library package is built as. SushiLog has no examples or
            benchmarks to leave out.
        tree_path: The tree to build in, below the project root, in place of the default one.
        jobs: Compile jobs; none takes the build_jobs key, else the hardware threads, which the
            memory gate then admits.
        report: Prints and writes the build report after the compile.
        workspace: The checkout to build; none builds the one `sl` runs in.

    Raises:
        ConfigError: The tree was configured as another build type, with another generator or for
            another source folder, or *defines* names a build type.
        BuildStoppedError: The memory gate's stop file exists.
    """
    space = workspace or current_workspace()
    root, cfg, driver = space.root, space.config, space.driver
    tree = build_dir(root, sanitizer, build_type, tree_path)
    cmake_type = K_CMAKE_BUILD_TYPE[build_type]
    refuse_unfit_tree(driver, tree, build_type=cmake_type, generator=cfg.resolved_generator(),
                      source=root, program="sl", defines=defines)
    env = space.build_env(tree)

    if defines or _needs_configure(driver, cfg, tree, sanitizer, lean):
        command = [driver.cmake(cfg), "-S", str(root), "-B", str(tree),
                   f"-DCMAKE_BUILD_TYPE={cmake_type}",
                   f"-DSL_SANITIZE={sanitizer.value if sanitizer else ''}",
                   f"-DSL_BUILD_TESTS={_on_off(not lean)}",
                   *compiler_arguments(cfg)]
        gate = build_admission.launcher_defines(
            tree, build_admission.compiler_cache(cfg.ccache_exe))
        for define in (*defines, *gate):
            command += ["-D", define]
        rc = driver.configure(command, cwd=root, env=env)
        if rc != 0:
            return rc

    mark = mark_ninja_log(tree)
    rc = driver.compile(cfg, tree, cwd=root, env=env, config=cmake_type,
                         jobs=resolve_jobs(jobs, cfg.build_jobs, build_admission.hardware_threads))
    if report:
        summary = build_report.of_build(tree, mark, build_admission.state_dir(tree))
        for line in summary.lines():
            space.console.info(line)
        space.console.info(f"Report: {summary.write(tree)}")
    return rc
