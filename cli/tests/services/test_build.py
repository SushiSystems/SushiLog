# test_build.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Tests of `sl build`: the tree it takes, what it hands cmake and what it refuses."""

from __future__ import annotations

from dataclasses import replace
from pathlib import Path

import pytest
from command_lines import defines_of, is_compile, is_configure, value_after
from sushicore import build_admission
from sushicore.errors import ConfigError

from sushilog.services import build as build_service, testing as testing_service
from sushilog.services.build_type import BuildType
from sushilog.services.sanitizer import Sanitizer


@pytest.mark.medium
class TestBuild:
    """What `build` hands cmake for a scratch checkout."""

    def test_build_configures_an_empty_tree_then_compiles(self, project):
        assert build_service.build(BuildType.RELEASE, workspace=project.workspace) == 0

        configure, compile_ = project.commands
        assert is_configure(configure) and is_compile(compile_)
        assert Path(value_after(configure, "-B")) == project.root / "build" / "default-release"
        assert "-DCMAKE_BUILD_TYPE=Release" in configure
        assert "-DSL_SANITIZE=" in configure
        assert "-DCMAKE_CXX_COMPILER=clang++" in configure

    def test_build_leaves_a_configured_tree_alone(self, project):
        project.configure_tree("Debug")

        assert build_service.build(workspace=project.workspace) == 0

        assert [is_compile(command) for command in project.commands] == [True]

    def test_build_with_a_define_reconfigures(self, project):
        project.configure_tree("Debug")

        assert build_service.build(defines=["FOO=1"], workspace=project.workspace) == 0

        configure = project.commands[0]
        assert is_configure(configure) and value_after(configure, "-D") == "FOO=1"

    def test_build_with_a_sanitizer_uses_its_own_tree(self, project):
        assert build_service.build(BuildType.DEBUG, sanitizer=Sanitizer.THREAD,
                                     workspace=project.workspace) == 0

        configure = project.commands[0]
        assert Path(value_after(configure, "-B")).name == "tsan-debug"
        assert "-DSL_SANITIZE=thread" in configure

    def test_build_without_a_type_configures_debug_in_the_default_tree(self, project):
        assert build_service.build(workspace=project.workspace) == 0

        configure = project.commands[0]
        assert "-DCMAKE_BUILD_TYPE=Debug" in configure
        assert Path(value_after(configure, "-B")) == project.tree

    def test_build_refuses_a_tree_of_another_type_and_runs_nothing(self, project):
        tree = project.configure_tree("Debug")
        cache = tree / "CMakeCache.txt"
        cache.write_text(cache.read_text(encoding="utf-8").replace("=Debug", "=Release"),
                         encoding="utf-8")

        with pytest.raises(ConfigError, match="Release tree"):
            build_service.build(BuildType.DEBUG, workspace=project.workspace)

        assert project.commands == []

    def test_build_refuses_a_tree_of_another_generator_and_keeps_it(self, project):
        tree = project.configure_tree("Debug")
        cache = tree / "CMakeCache.txt"
        cache.write_text(cache.read_text(encoding="utf-8").replace("=Ninja", "=Another Generator"),
                         encoding="utf-8")
        (tree / "object.o").write_text("", encoding="utf-8")

        with pytest.raises(ConfigError, match="`sl clean`"):
            build_service.build(BuildType.DEBUG, workspace=project.workspace)

        assert project.commands == []
        assert (tree / "object.o").is_file()

    def test_build_refuses_a_define_naming_the_build_type(self, project):
        with pytest.raises(ConfigError, match="CMAKE_BUILD_TYPE"):
            build_service.build(defines=["CMAKE_BUILD_TYPE=Release"],
                                  workspace=project.workspace)

    def test_build_refuses_a_stopped_gate_and_runs_nothing(self, project):
        stop = build_admission.stop_file(project.tree)
        stop.parent.mkdir(parents=True)
        stop.write_text("", encoding="utf-8")

        with pytest.raises(build_admission.BuildStoppedError):
            build_service.build(workspace=project.workspace)

        assert project.commands == []

    def test_build_configures_with_the_gate_as_compiler_and_linker_launcher(self, project):
        assert build_service.build(workspace=project.workspace) == 0

        launchers = {define.split("=", 1)[0]: define.split("=", 1)[1]
                     for define in defines_of(project.commands[0])
                     if "_LAUNCHER=" in define}
        assert set(launchers) == {"CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER",
                                  "CMAKE_CXX_LINKER_LAUNCHER"}
        assert all("build_gate" in value for value in launchers.values())

    def test_build_compiles_on_the_stated_parallel_level_without_jobs(self, project, monkeypatch):
        monkeypatch.setenv("CMAKE_BUILD_PARALLEL_LEVEL", "7")
        project.configure_tree("Debug")

        assert build_service.build(workspace=project.workspace) == 0

        assert value_after(project.commands[0], "--parallel") == "7"

    def test_build_compiles_on_the_jobs_the_user_gave(self, project):
        project.configure_tree("Debug")

        assert build_service.build(jobs=3, workspace=project.workspace) == 0

        assert value_after(project.commands[0], "--parallel") == "3"

    def test_the_build_jobs_key_is_the_count_of_a_compile_and_the_most_of_a_test_run(self, project):
        """Check that the key the --jobs help names is read; free memory may lower a test run further."""
        project.configure_tree("Debug")
        settings = replace(project.workspace.config, build_jobs=5)

        assert testing_service.test(BuildType.DEBUG,
                                    workspace=replace(project.workspace, config=settings)) == 0

        compile_ = next(command for command in project.commands if "--build" in command)
        assert value_after(compile_, "--parallel") == "5"
        assert any("default 5" in text for text in project.console.texts("info"))

    def test_build_with_report_prints_and_writes_it_after_the_compile(self, project):
        project.configure_tree("Debug")

        assert build_service.build(report=True, workspace=project.workspace) == 0

        assert project.console.texts("info")[-1].startswith("Report: ")
        assert (project.tree / "build_report.json").is_file()
