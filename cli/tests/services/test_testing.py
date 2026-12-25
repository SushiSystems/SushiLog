# test_testing.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Tests of `sl test`: what reaches ctest, and the consumer of the package."""

from __future__ import annotations

from dataclasses import replace
from pathlib import Path

import pytest
from command_lines import is_compile, value_after
from sushicore.testing import TestLabel

from sushilog.services import testing as testing_service
from sushilog.services.build_type import BuildType


@pytest.mark.medium
class TestTest:
    """What `test` hands ctest for a scratch checkout."""

    def test_test_passes_the_sizes_the_jobs_and_the_filter_to_ctest(self, project):
        project.configure_tree("Debug")

        assert testing_service.test(BuildType.DEBUG, (TestLabel.MEDIUM, TestLabel.SMALL),
                                    filter="Small_.*", jobs=4, workspace=project.workspace) == 0

        ctest = project.commands[-1]
        assert value_after(ctest, "-L") == "^(small|medium)$"
        assert value_after(ctest, "-R") == "Small_.*"
        assert value_after(ctest, "--parallel") == "4"
        assert value_after(ctest, "-LE") == "^quarantined$"
        assert "--output-junit" in ctest
        assert value_after(ctest, "-C") == "Debug"

    def test_test_without_a_size_runs_small_and_medium(self, project):
        project.configure_tree("Debug")

        assert testing_service.test(workspace=project.workspace) == 0

        assert value_after(project.commands[-1], "-L") == "^(small|medium)$"

    def test_test_refuses_an_unfiltered_large_run_after_the_build(self, project):
        project.configure_tree("Debug")

        assert testing_service.test(sizes=(TestLabel.LARGE,), workspace=project.workspace) == 2

        assert is_compile(project.commands[-1])

    def test_test_with_package_installs_then_builds_and_runs_the_consumer(self, project):
        project.configure_tree("Debug")

        assert testing_service.test(package=True, workspace=project.workspace) == 0

        install, configure, compile_, ctest = project.commands[-4:]
        prefix = value_after(install, "--prefix")
        assert "--install" in install and Path(prefix).name == "package-prefix"
        assert Path(value_after(configure, "-S")) == project.root / "tests" / "package"
        assert f"-DCMAKE_PREFIX_PATH={prefix}" in configure
        assert is_compile(compile_)
        assert Path(value_after(ctest, "--test-dir")).name == "package"

    def test_the_consumer_compiles_with_the_configured_jobs(self, project):
        project.configure_tree("Debug")
        space = replace(project.workspace, config=replace(project.workspace.config, build_jobs=3))

        assert testing_service.test(package=True, workspace=space) == 0

        assert value_after(project.commands[-2], "--parallel") == "3"
