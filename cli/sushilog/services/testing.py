# testing.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Runs SushiLog's tests through the shared test command."""

from __future__ import annotations

from collections.abc import Sequence

from sushicore.testing import ModuleTests, TestLabel, run_tests, select_labels
from sushicore.testing.program_runner import ProgramRunner

from ..config import PROFILE
from .build import build
from .build_trees import build_dir
from .build_type import K_CMAKE_BUILD_TYPE, K_DEFAULT_TYPE, BuildType
from .package_check import check_package
from .sanitizer import Sanitizer
from .workspace import Workspace, current_workspace


def test(build_type: BuildType = K_DEFAULT_TYPE, sizes: Sequence[TestLabel] = (),
         filter: str | None = None, sanitizer: Sanitizer | None = None,
         jobs: int | None = None, package: bool = False, repeat: int = 0,
         every_size: bool = False, workspace: Workspace | None = None) -> int:
    """Builds when needed, then runs the tests *sizes* and *filter* select through sushicore.

    Args:
        sizes: The sizes to run; none runs small and medium.
        filter: A GoogleTest filter over the `Suite.Case` names, applied to each shard of the sizes.
        sanitizer: Builds and tests that sanitizer's tree.
        jobs: Tests run at once; none takes the build_jobs key, else the count sushicore chooses.
        package: Also installs the tree, builds tests/package/ against the install and runs
            its two tests, one per library target.
        repeat: Reruns each test up to this many times, stopping at its first failure.
        every_size: Runs every size, the large tests included.
        workspace: The checkout to test; none tests the one `sl` runs in.
    """
    space = workspace or current_workspace()
    rc = build(build_type, sanitizer=sanitizer, workspace=space)
    if rc != 0:
        return rc

    root, cfg, driver = space.root, space.config, space.driver
    tree = build_dir(root, sanitizer, build_type)
    config = K_CMAKE_BUILD_TYPE[build_type]
    env = space.build_env(tree)
    module = ModuleTests(
        profile=PROFILE, project_root=lambda: root, console=lambda: space.console,
        build_tree=lambda: tree, run=space.runner.run,
        run_ctest=lambda directory, **options: driver.ctest_run(
            cfg, directory, env, config=config, **options),
        # A filtered run starts the program itself: CTest cannot narrow a shard's cases.
        run_program=ProgramRunner(tree, space.runner.run, env),
        # The build above succeeded just now, so the tree is current whatever its generator.
        rebuilt=lambda directory: True,
        configured_jobs=lambda: cfg.build_jobs)
    selection = select_labels(sizes, every_size=every_size)
    rc = run_tests(module, selection, name_filter=filter, repeat=repeat, jobs=jobs,
                   every_size=every_size)
    if rc != 0 or not package:
        return rc
    return check_package(space, tree, env, config)
