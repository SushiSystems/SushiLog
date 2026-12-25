# cli

The `sl` command line interface. `sushilog/cli.py` parses the commands `build`, `test`, `run`,
`clean` and `check`, and a module of `sushilog/services/` does the work of each. It also registers
sushicore's shared `package` command. The `docs` group, with its one command `bundle`, the config
loader, the console, the process runner and the CMake driver come from sushicore, at the version
`pyproject.toml` pins. `tests/` is the pytest suite:
`cd cli && python -m pytest tests -q`.

## config.py

Configuration is layered, lowest precedence first: built-in defaults, `config.toml`,
`config.local.toml`, then `SL_*` environment variables such as `SL_CXX`. SushiLog pins no
toolchain: `sl` builds with the pinned `cxx`, else a clang++ on PATH, else CMake's platform
default. A found compiler with a found ninja takes the Ninja generator; with no compiler CMake
chooses its own.

## Package contract

SushiCore builds a SushiLog package for a consumer by running `sl build --type <type>
--build-dir build/pkg-<id> --lean` and then `sl package --build-dir build/pkg-<id> --prefix <p>
--no-archive --force` in this checkout. `--build-dir` names the tree below the checkout, and
`--lean` builds no tests (`SL_BUILD_TESTS=OFF`); SushiLog has no examples or benchmarks. `build`
always passes `SL_BUILD_TESTS`, so a tree switches between the two by reconfiguring. `package` is
sushicore's shared command. `SUSHISTACK_CXX` names a compiler that outranks the configured one.
`cli/sushistack.deps.toml` names this CLI in `[module] cli`.

## console.py

The console is built on first use, through sushicore's `LazyConsole`. Building it needs this
repository's `cli/` folder, so building it at import time would make `sl --help` fail outside a
checkout.

## env.py

With a compiler found, cmake and ctest run under the current environment, with the compiler's
folder first on PATH unless PATH finds that compiler by itself, its `lib` folder on
`LD_LIBRARY_PATH` outside Windows, and, on Windows with `vs_vcvars` set, the Visual Studio
environment that `vcvars64.bat` produces, cached in the build tree. sushicore's `CompilerBuildEnv`
composes it. A compiler in `/usr/bin` or `/bin`, and one named without a path, add no folder.

## services/

| Module | Holds |
| --- | --- |
| `build.py`, `compiler_arguments.py` | `sl build`: when a tree needs a configure, and the compiler arguments of this machine |
| `testing.py`, `package_check.py` | `sl test`, and the consumer of `sl test --package` |
| `run.py`, `check.py`, `checkers.py` | `sl run`, `sl check`, and the shared checkers with their rules |
| `build_type.py`, `sanitizer.py`, `build_trees.py` | The types, the sanitizers and the tree of each pair |
| `clean_target.py` | What `sl clean` acts on |
| `workspace.py`, `service_console.py` | What a service acts on and prints through |

Each build type and each sanitizer has its own tree, `build/<name>-<type>/`: `default-debug`,
`default-release`, `asan-debug`, `tsan-debug`. Debug is the default type. A configure of a tree
with another type is refused, so switching never rebuilds a tree. Every configure sets the memory
gate of sushicore as the compiler and linker launcher, and a compile runs the jobs of `--jobs`,
else of the `build_jobs` key, else of the hardware threads; `--report` prints the time and memory
peak per kind of edge. Another path is `--build-dir`.

`sl test` leaves the quarantined tests out. `sl test --package` installs the tree, builds
`tests/package/` against the install and runs its two tests. `sl check` runs the shared checkers
and, with `--rule`, only those whose `--list-rules` names the rule.

Each command's function takes a `Workspace`: the root, the configuration, the console, the command
runner and, when given, the environment cmake and ctest run under. The commands of `cli.py` hand on
Typer's context object as that workspace; `sl` leaves it unset, so the service works on the checkout
it runs in, and a test passes a scratch checkout with sushicore's `RecordingRunner` and
`RecordingConsole`, which start and print nothing.
