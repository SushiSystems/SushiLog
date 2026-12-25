# project.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Drives SushiLog's build, test and check steps.

Holds the build policy: one tree per build type and sanitizer, the memory gate every compile
runs behind, the test sizes and their CTest labels, the install the package test builds against,
and the check command. cmake and ctest run through ``sushicore.cmake_driver.CMakeDriver`` under the
environment ``sushilog.env`` assembles.
"""

from __future__ import annotations

import enum
import subprocess
import sys
from collections.abc import Callable, Mapping, Sequence
from dataclasses import dataclass
from functools import cached_property
from pathlib import Path
from typing import Protocol

from sushicore import build_admission, build_report, cmake_cache
from sushicore.build_tree import K_DEFAULT_BUILD_TYPE, tree_dir
from sushicore.cmake_driver import CMakeDriver
from sushicore.discovery import ExecutableIndex
from sushicore.job_resolution import resolve_jobs
from sushicore.ninja_log import mark_ninja_log
from sushicore.proc import CommandRunner, ConsoleLike, Runner
from sushicore.run_program import run_program
from sushicore.testing import ModuleTests, TestLabel, run_tests, select_labels
from sushicore.testing.program_runner import ProgramRunner
from sushicore.toolchain_args import c_compiler_for
from sushicore.tree_guard import refuse_unfit_tree

from .. import console
from ..config import PROFILE, Config, find_project_root, load_config
from ..env import load_build_env


class BuildType(str, enum.Enum):
    """Names the build types `--type` accepts."""

    DEBUG = "debug"
    RELEASE = "release"
    RELWITHDEBINFO = "relwithdebinfo"


class Sanitizer(str, enum.Enum):
    """Names the sanitizer builds `--sanitize` accepts; each is an SL_SANITIZE value."""

    ADDRESS = "address"
    THREAD = "thread"


K_CMAKE_BUILD_TYPE = {
    BuildType.DEBUG: "Debug",
    BuildType.RELEASE: "Release",
    BuildType.RELWITHDEBINFO: "RelWithDebInfo",
}

K_DEFAULT_TYPE = BuildType(K_DEFAULT_BUILD_TYPE.lower())

K_TREE_NAME = {None: "default", Sanitizer.ADDRESS: "asan", Sanitizer.THREAD: "tsan"}

K_PACKAGE_SOURCE = Path("tests", "package")

#: The arguments after the interpreter that run SushiCore's check command.
K_CHECK_ALL = ("-m", "sushicore.tools", "check")



class ServiceConsole(ConsoleLike, Protocol):
    """The console methods the project service prints through, beyond what the runner uses."""

    def info(self, text: str) -> None:
        """Prints an information line."""

    def header(self, title: str) -> None:
        """Prints a section header."""


@dataclass(frozen=True)
class Workspace:
    """Holds what the project service acts on and acts through.

    Attributes:
        root: The checkout's root folder.
        config: The resolved configuration.
        console: Where the service prints.
        runner: What starts cmake, ctest and the checkers.
        environment: The environment cmake and ctest run under; ``None`` assembles it per tree
            through ``sushilog.env.load_build_env``.
        checkers: Returns the modules of the shared checkers `sl check --report` and `--rule` run
            one by one; none reads the list ``sushicore.tools.check_all`` runs.
        list_rules: Returns the rules a checker module lists; none starts it with --list-rules.
    """

    root: Path
    config: Config
    console: ServiceConsole
    runner: CommandRunner
    environment: Mapping[str, str] | None = None
    checkers: Callable[[], Sequence[str]] | None = None
    list_rules: Callable[[str], frozenset[str]] | None = None

    @cached_property
    def driver(self) -> CMakeDriver:
        """Returns the cmake and ctest driver over this workspace's console and runner."""
        return CMakeDriver(self.console, self.runner)

    def shared_checkers(self) -> Sequence[str]:
        """Returns the module of each shared checker, in the order SushiCore's check runs them."""
        return (self.checkers or package_checkers)()

    def rules_of(self, module: str) -> frozenset[str]:
        """Returns the rule names the checker *module* lists."""
        return (self.list_rules or rules_of)(module)

    def build_env(self, tree: Path) -> dict[str, str]:
        """Returns the environment cmake and ctest run under for *tree*."""
        if self.environment is not None:
            return dict(self.environment)
        return load_build_env(self.config, tree)


def current_workspace() -> Workspace:
    """Returns the workspace of the checkout `sl` runs in, with the real console and runner."""
    return Workspace(find_project_root(), load_config(), console, Runner(console, PROFILE.program))


def build_dir(root: Path, sanitizer: Sanitizer | None, build_type: BuildType,
              requested: str | None = None) -> Path:
    """Returns the build tree: *requested* below *root* when given, else the one of the pair.

    The pair is *sanitizer* and *build_type*: `build/default-debug`, `build/asan-debug`.
    """
    if requested:
        return root / requested
    return tree_dir(root, K_TREE_NAME[sanitizer], K_CMAKE_BUILD_TYPE[build_type])


def _compiler_arguments(cfg: Config) -> list[str]:
    """Returns the generator and compiler arguments of a configure."""
    arguments: list[str] = []
    generator = cfg.resolved_generator()
    if generator:
        arguments += ["-G", generator]
    if generator == "Ninja":
        arguments += [f"-DCMAKE_MAKE_PROGRAM={cfg.resolved_ninja()}"]
    compiler = cfg.resolved_compiler()
    if compiler:
        arguments += [f"-DCMAKE_CXX_COMPILER={compiler}",
                      f"-DCMAKE_C_COMPILER={c_compiler_for(compiler)}"]
    return arguments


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
                   *_compiler_arguments(cfg)]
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


def test(build_type: BuildType = K_DEFAULT_TYPE, sizes: Sequence[TestLabel] = (),
         filter: str | None = None, sanitizer: Sanitizer | None = None,
         jobs: int | None = None, package: bool = False, repeat: int = 0,
         every_size: bool = False, workspace: Workspace | None = None) -> int:
    """Builds when needed, then runs the tests *sizes* and *filter* select through the shared test command.

    Args:
        sizes: The sizes to run; none runs small and medium.
        filter: A GoogleTest filter over the `Suite.Case` names; it narrows each shard of the selected sizes.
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
        run_ctest=lambda directory, **options: driver.ctest_run(cfg, directory, env, config=config, **options),
        # A filtered run starts the shards' program itself, because CTest cannot narrow a shard's cases.
        run_program=ProgramRunner(tree, space.runner.run, env),
        # The build above succeeded just now, so the tree is current whatever its generator.
        rebuilt=lambda directory: True,
        configured_jobs=lambda: cfg.build_jobs)
    selection = select_labels(sizes, every_size=every_size)
    rc = run_tests(module, selection, name_filter=filter, repeat=repeat, jobs=jobs, every_size=every_size)
    if rc != 0 or not package:
        return rc
    return _test_package(space, tree, env, config)


def _test_package(space: Workspace, tree: Path, env: dict[str, str], config: str) -> int:
    """Installs *tree*, then builds and runs the consumer of tests/package/ against the install."""
    root, cfg, driver = space.root, space.config, space.driver
    prefix = tree / "package-prefix"
    consumer = tree / "package"
    space.console.header("Package consumer")
    rc = space.runner.run([driver.cmake(cfg), "--install", str(tree), "--config", config,
                      "--prefix", str(prefix)], root, env)
    if rc != 0:
        return rc
    rc = driver.configure([driver.cmake(cfg), "-S", str(root / K_PACKAGE_SOURCE),
                            "-B", str(consumer), f"-DCMAKE_BUILD_TYPE={config}",
                            f"-DCMAKE_PREFIX_PATH={prefix}", *_compiler_arguments(cfg)],
                           cwd=root, env=env)
    if rc != 0:
        return rc
    rc = driver.compile(cfg, consumer, cwd=root, env=env, config=config)
    if rc != 0:
        return rc
    return driver.ctest_run(cfg, consumer, env, config=config)


@dataclass(frozen=True)
class CleanTarget:
    """What the shared `clean` command acts on: the checkout, where it prints and the driver."""

    root: Path
    console: ServiceConsole
    driver: CMakeDriver


def clean_target(workspace: Workspace | None = None) -> CleanTarget:
    """Returns the checkout *workspace* holds, or the one `sl` runs in, for the clean command."""
    space = workspace or current_workspace()
    return CleanTarget(space.root, space.console, space.driver)


_INDEX = ExecutableIndex(skip_dirs=PROFILE.sibling_skip_dirs())


def run(target: str | None = None, pick: bool = False, list_all: bool = False,
        app_args: Sequence[str] = (), build_type: BuildType = K_DEFAULT_TYPE,
        sanitizer: Sanitizer | None = None, workspace: Workspace | None = None) -> int:
    """Runs a program the tree of *build_type* and *sanitizer* already holds, without building first.

    Args:
        target: The program's name, matched exactly and then as a substring; with none, the pick runs.
        pick: Prompts for one built example from a list and ignores *target*.
        list_all: Makes the prompt list every program, not only the examples.
        app_args: Arguments handed to the program unchanged.
        workspace: The checkout to run from; none uses the one `sl` runs in.

    Returns:
        1 when there is no build tree or no match, else the program's exit code.
    """
    space = workspace or current_workspace()
    tree = build_dir(space.root, sanitizer, build_type)
    if not tree.is_dir():
        space.console.error(f"{tree} does not exist. Run `sl build` first.")
        return 1
    space.console.header("Project Run")
    return run_program(
        _INDEX, space.console, space.runner, build_dir=tree, project_root=space.root,
        env=space.build_env(tree), target=target, pick=pick or target is None,
        list_all=list_all, app_args=app_args)


def check(report: bool = False, rule: str | None = None,
          workspace: Workspace | None = None) -> int:
    """Runs `python -m sushicore.tools check` over the checkout, the gate every commit passes.

    With *report* or *rule* the shared checkers run one by one through their modules instead,
    since SushiCore's check command takes neither option.

    Args:
        report: Makes each shared checker print counts per rule and exit zero.
        rule: The one rule to run; only the shared checkers whose --list-rules names it run.
        workspace: The checkout to check; none checks the one `sl` runs in.

    Returns:
        The check command's exit code, the highest exit code among the checkers that ran, or 1
        when no shared checker has *rule*.
    """
    space = workspace or current_workspace()
    root = space.root
    if not report and rule is None:
        return space.runner.run([sys.executable, *K_CHECK_ALL, str(root)], root)
    modules = [module for module in space.shared_checkers()
               if rule is None or rule in space.rules_of(module)]
    if not modules:
        space.console.error(f"no shared checker has the rule {rule}")
        return 1
    arguments = (["--report"] if report else []) + (["--rule", rule] if rule else [])
    return max(space.runner.run([sys.executable, "-m", module, str(root), *arguments], root)
               for module in modules)


def package_checkers() -> tuple[str, ...]:
    """Returns the module of each checker ``sushicore.tools.check_all`` runs.

    The import reads the checkout's tools/settings.py, so it waits until a command needs it.
    """
    from sushicore.tools.check_all import K_CHECKERS, module_of
    return tuple(module_of(name) for name in K_CHECKERS)


def rules_of(module: str) -> frozenset[str]:
    """Returns the rule names the checker *module* prints for --list-rules."""
    listed = subprocess.run([sys.executable, "-m", module, "--list-rules"],
                            capture_output=True, text=True, check=False)
    return frozenset(listed.stdout.split()) if listed.returncode == 0 else frozenset()
