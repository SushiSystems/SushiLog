# Build throughput

**Status:** Open — phases 1-3 to be verified
**About:** SushiBuild policy adoption, single-compile shared and static targets and opt-in header checks
**Modules:** `cmake`

## Problem

SushiLog sits at the bottom of the SushiStack dependency tree, so every consumer package build
rebuilds or reuses it. Although SushiLog contains only 20 library source files and 34 test source
files, its `build/pkg-ff7425502c8c` Release package compiles **62 object files** (116.5 CPU-s) for
those 20 sources, a 3.1× compile multiplier caused by three build-system issues:

1. **Double compilation of library sources.** `cmake/SushiLogLibrary.cmake` passes the full
   `SUSHILOG_SOURCES` list twice to `add_library`: once into `sushilog` (`SHARED`, with
   `SUSHILOG_EXPORTS`) and a second time into `sushilog_static` (`STATIC`, with `SUSHILOG_STATIC`),
   creating 40 compiled objects from 20 files.
2. **Unconditional standalone header checks.** `cmake/SushiLogModule.cmake` calls
   `sushilog_add_header_check()` unconditionally inside `sushilog_add_module()`, compiling 22 extra
   generated `header_check/*.cpp` units in every build, including downstream consumer `pkg-*`
   package builds.
3. **Duplicated CMake policy.** `CMakeLists.txt` required CMake 3.21 and kept a local ABI-pinning
   module alongside `cmake/SushiLogBuildPolicy.cmake` instead of calling
   `include(SushiBuild)` from `sushicore` (`build-throughput`, boundary 6).

## Solution

Adopt `include(SushiBuild)` from `sushicore`, gate header checks behind an opt-in option, and
compile visibility-invariant library implementation units once in a shared `OBJECT` library.

- Upgrade `CMakeLists.txt` to CMake 3.29 and call `include(SushiBuild)` (`sushi_build_policy()`,
  `sushi_pin_abi()`, `sushi_sanitizers()`), deleting local ABI pinning and sanitizer boilerplate
  while retaining SushiLog's warning target and C/C++ package install rules.
- Gate `sushilog_add_header_check()` behind `SL_HEADER_CHECKS` defaulting to `OFF` through
  `sushicore`'s shared header-check module so default development and `pkg-*` builds compile zero
  header-check units while CI keeps header self-containment verified.
- Gate `sushilog_static` behind `SL_BUILD_STATIC` (default `ON` for full compatibility with plugin
  consumers). Sharing one `OBJECT` library across `sushilog` (`SHARED`) and `sushilog_static`
  (`STATIC`) was ruled out because every SushiLog translation unit transitively includes
  `SUSHILOG_API`, which embeds Windows `.drectve /EXPORT` directives into compiled objects when
  `SUSHILOG_EXPORTS` is defined. Consumers that only link `SushiLog::SushiLog` can pass
  `-DSL_BUILD_STATIC=OFF` to cut library compiles in half safely.

## Literature review

- **John Lakos, *Large-Scale C++ Software Design* (Addison-Wesley, 1996).** Separating physical
  compilation units from packaging targets removes redundant recompilation when one library ships
  both shared and static forms.

## Design

### SOLID boundaries

- **Single Responsibility (compilation vs. packaging).** Because every SushiLog implementation unit
  transitively includes `SUSHILOG_API` headers, sharing compiled `.obj` files between `SHARED`
  (`SUSHILOG_EXPORTS`) and `STATIC` (`SUSHILOG_STATIC`) leaks Windows `.drectve /EXPORT` directives
  into static archives. Gating `sushilog_static` behind `SL_BUILD_STATIC` lets consumers that only
  need `SushiLog::SushiLog` skip the second compilation cleanly without corrupting static linkage.
- **Single Responsibility (verification vs. build).** Moving `sushilog_add_header_check()` behind
  `SL_HEADER_CHECKS` (default `OFF`) keeps standalone header compilation out of `pkg-*` builds.
- **Dependency Inversion (shared policy).** Calling `include(SushiBuild)` aligns SushiLog's linker
  (`LLD`), Debug line tables (`-gline-tables-only`) and Windows CRT/STL pinning with the rest of
  the stack in one place.

Because a full SushiLog build finishes well under two minutes, `build-throughput`'s "Measure first"
and precompiled-header defaults do not justify adding PCH overhead here; removing the 3.1×
redundant compile multiplier and aligning with `SushiBuild` is the complete optimization.

### Alternatives set aside

- **Dropping `sushilog_static`.** Rejected because plugins that a host may load twice require the
  hidden-symbol static library joining the host via the C ABI (`cmake/SushiLogLibrary.cmake`).
- **Adding a precompiled header for 20 source files.** Rejected because building a PCH costs more
  than compiling 20 small translation units once.

## Phases

| Id | Phase | State |
| --- | --- | --- |
| 1 | Adopt include(SushiBuild) on CMake 3.29 and remove duplicated ABI pinning, linker and build-policy files | building |
| 2 | Gate standalone header checks behind SL_HEADER_CHECKS OFF via SushiHeaderChecks | building |
| 3 | Share visibility-invariant sources through an object library across sushilog and sushilog_static | building |

## Open questions

- **Option to omit `sushilog_static` in consumer `pkg-*` builds.** Confirm whether `SL_BUILD_STATIC`
  should stay `ON` by default in consumer packages or only build when a consumer plugin requests
  `SushiLog::SushiLogStatic`.
