# test_check.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Tests of `sl check`: the checkers it runs and how their rules are read."""

from __future__ import annotations

import sys
from dataclasses import replace

import pytest

from sushilog.services import check as check_service, checkers as checkers_service
from sushilog.services.workspace import Workspace

K_MODULES = (
    "sushicore.tools.documentation.check_docs_layout",
    "sushicore.tools.logs.check_logging",
)


@pytest.mark.medium
class TestCheck:
    """Which checkers `check` runs, and what it returns."""

    def test_check_runs_the_package_check_command_over_the_checkout(self, project):
        assert check_service.check(workspace=project.workspace) == 0

        assert project.commands == [
            [sys.executable, "-m", "sushicore.tools", "check", str(project.root)]]

    def test_check_returns_the_package_check_exit_code(self, project):
        project.runner.script(3)

        assert check_service.check(workspace=project.workspace) == 3

    def test_check_report_runs_each_shared_checker_module_with_report(self, project):
        space = _with_checkers(project, {})

        assert check_service.check(report=True, workspace=space) == 0

        assert project.commands == [
            [sys.executable, "-m", module, str(project.root), "--report"] for module in K_MODULES]

    def test_check_returns_the_highest_checker_exit_code(self, project):
        project.runner.script(0).script(3)

        assert check_service.check(report=True, workspace=_with_checkers(project, {})) == 3

    def test_check_with_a_rule_runs_only_the_checkers_that_list_it(self, project):
        space = _with_checkers(
            project, {"sushicore.tools.logs.check_logging": frozenset({"rule_x"})})

        assert check_service.check(rule="rule_x", workspace=space) == 0

        assert project.commands == [
            [sys.executable, "-m", "sushicore.tools.logs.check_logging", str(project.root),
             "--rule", "rule_x"]]

    def test_check_with_an_unknown_rule_fails_and_says_so(self, project):
        space = _with_checkers(project, {})

        assert check_service.check(rule="rule_none", workspace=space) == 1

        assert project.console.texts("error") == ["no shared checker has the rule rule_none"]

    def test_rules_of_reads_the_list_rules_flag_of_a_module(self, tmp_path, monkeypatch):
        (tmp_path / "check_fake.py").write_text(
            "import sys\nif sys.argv[1:] == ['--list-rules']:\n    print('rule_a\\nrule_b')\n",
            encoding="utf-8")
        monkeypatch.setenv("PYTHONPATH", str(tmp_path))

        assert checkers_service.rules_of("check_fake") == frozenset({"rule_a", "rule_b"})


def _with_checkers(project, tables: dict[str, frozenset[str]]) -> Workspace:
    """Returns the workspace with two shared checkers, each listing the rules *tables* gives it."""
    return replace(project.workspace, checkers=lambda: K_MODULES,
                   list_rules=lambda module: tables.get(module, frozenset()))
