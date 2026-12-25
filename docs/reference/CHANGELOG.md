# Changelog

## Unreleased

- 2026-12-26 — cli: Fixed `sl test --package` compiling its consumer without reading the `build_jobs` key (`services/package_check.py`).
- 2026-12-25 — cli: Fixed `sl build` taking an older cmake from `/usr/bin` on Linux: the folder of a compiler that `PATH` finds stays in its place (`cli/sushilog/env.py`).
- 2026-12-25 — cli: Raised sushicore to 0.29.3, which ends what a stopped command left running and never waits for a dead build edge (`cli/pyproject.toml`).
- 2026-12-25 — cli: Fixed `sl build` and `sl test` ignoring the `build_jobs` config key, and raised sushicore to 0.29.0 (`services/project.py`).
- 2026-12-25 — cli: Raised sushicore to 0.28.0 and took the compiler a package build hands down from it (`cli/sushilog/config.py`).
- 2026-12-25 — cli: Fixed the build report missing builds before which ninja rewrote its log (`cli/sushilog/services/project.py`).
- 2026-12-23 — cli: Raised sushicore to 0.27.1 with the other repositories of the stack (`cli/pyproject.toml`).
- 2026-12-23 — log: Fixed the deprecation warning `Delegate` raised in C++23 consumers; its buffer has the same size and alignment (`modules/foundation/log/`).
- 2026-12-23 — tests: Fixed the tests building against a GoogleTest that only lies on `PATH`, such as a conda one (`cmake/SushiLogTests.cmake`).
- 2026-12-23 — cli: Raised sushicore to 0.27.0 with the other repositories of the stack (`cli/pyproject.toml`).
- 2026-12-23 — cli: Moved `backlog`, `design` and `map` from the Build panel of `sl --help` to Records.
- 2026-12-23 — cli: Raised sushicore to 0.26.0 with the other repositories of the stack (`cli/pyproject.toml`).
- 2026-12-17 — cmake: Adopted `SushiBuild` on CMake 3.29, gated header checks and `sushilog_static` behind options, and removed the obsolete ABI-pinning shim; not built yet (`docs/design/BUILD_THROUGHPUT/README.md`).
- 2026-12-17 — cli: Raised sushicore to 0.25.8 with the other repositories of the stack (`cli/pyproject.toml`).
- 2026-12-17 — cli: Raised sushicore to 0.25.7, the first release that carries `sl map` (`cli/pyproject.toml`).
- 2026-12-17 — cli: Added `sl map`, which opens a zoomable map of the repository's modules and answers who depends on whom (`cli/`).
- 2026-12-15 — tooling: Required sushicore 0.25.4, whose unlinked checker leaves Unity projects out (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-15 — tooling: Required sushicore 0.25.3, which reads binary Unity references and FindAssets type filters (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-15 — tooling: Required sushicore 0.25.2, whose unlinked checker keeps each stack's rules in its adapters (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-14 — ci: Pinned the sushicore every CI job installs to 0.25.1 (`.github/constraints.txt`).
- 2026-12-14 — tooling: Required sushicore 0.25.1, whose unlinked checker no longer reports vendored, harness, route and excused files (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-14 — ci: Pinned the sushicore every CI job installs to 0.25.0 (`.github/constraints.txt`).
- 2026-12-14 — tooling: Required sushicore 0.25.0, whose `check` runs the unlinked checker (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-11 — ci: Pinned the sushicore every CI job installs to 0.24.0 (`.github/constraints.txt`).
- 2026-12-10 — tooling: Required sushicore 0.24.0, which removes the pre-commit hook (`cli/pyproject.toml`, `tools/settings.py`).
- 2026-12-10 — tools: Removed the pre-commit hook; the checkers run through `python -m sushicore.tools check .` and CI, and the commit-msg hook stays (`tools/hooks/`).
- 2026-12-10 — tooling: Dropped the `Backlog:` commit line and `K_TRAILER_SINCE`, and set the tooling minimum to sushicore 0.23.0 (`tools/settings.py`, `AGENTS.md`).
- 2026-12-06 — layering: Moved the test stand-ins `log_capture.hpp` and `log_manual.hpp` out of the umbrella into the testing umbrella (`modules/foundation/umbrella/include/SushiLog/SushiLogTesting.hpp`).
- 2026-12-06 — layering: Checked the umbrella-header rule with `check_umbrella`, whose settings are in `tools/settings.py`.

## v0.5.3 — 2026-12-08

- 2026-12-08 — logging: Detached the logger's thread when a static destructor shuts it down, so a process ends with no unjoined thread for a thread checker to report (B-32, `log_writer.cpp`).
- 2026-12-07 — logging: Added `shut_down_logging()`, which stops the logger's thread and delivers the queue, waiting up to 2 s for the writer's lock and 2 s for the thread; a host calls it last in `main()` (B-32, `log_calls.hpp`).
- 2026-12-07 — logging: Fixed a process hanging at exit when the logger shut down from a static destructor; while the process ends, each lock is tried for at most 2 s (B-32, `shut_down_policy.hpp`, `process_exit.cpp`).
- 2026-12-02 — cli: Made sl check run the package check command, and its report and rule options the shared checker modules, in place of checker files that no longer exist (`project.py`, `cli.py`, `test_project.py`).
- 2026-12-01 — documentation: Give the root README its six sections (B-2).
- 2026-12-01 — docs: Gave the sushicore row of the notices its pin and licence, and listed pytest and pytest-timeout (`NOTICE.md`).
- 2026-12-01 — backlog: Moved the RW and KI entries to one table of B-<n> IDs and recorded each old ID (`docs/backlog/ID_MAP.md`).
- 2026-12-01 — deps: Required SushiCore 0.21.1 and set the tooling minimum to the same release (`cli/pyproject.toml`, `tools/settings.py`).
