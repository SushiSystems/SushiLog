# Changelog

## Unreleased

- 2026-12-02 — cli: Made sl check run the package check command, and its report and rule options the shared checker modules, in place of checker files that no longer exist (`project.py`, `cli.py`, `test_project.py`).
- 2026-12-01 — documentation: Give the root README its six sections (B-2).
- 2026-12-01 — docs: Gave the sushicore row of the notices its pin and licence, and listed pytest and pytest-timeout (`NOTICE.md`).
- 2026-12-01 — backlog: Moved the RW and KI entries to one table of B-<n> IDs and recorded each old ID (`docs/backlog/ID_MAP.md`).
- 2026-12-01 — deps: Required SushiCore 0.21.1 and set the tooling minimum to the same release (`cli/pyproject.toml`, `tools/settings.py`).

## v0.5.2 — 2026-11-24

- 2026-11-24 — cli: Required SushiCore 0.17.1 with no upper bound, so a SushiCore release no longer forces one of this library (`cli/pyproject.toml`).
