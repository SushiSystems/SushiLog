# Install SushiLog

SushiLog is a C++17 logging library with no dependencies beyond the standard library, so this is
quick. You need Git, Python 3.11 or newer, CMake 3.21 or newer and a C++17 compiler.

## Standalone

```bash
git clone https://github.com/SushiSystems/SushiLog.git
cd SushiLog
pip install -e ./cli
sl build
sl test --label small --label medium
```

That gives you the library and `sl`, the command you build and test it with. In PowerShell `sl`
already means `Set-Location`, so type `sushilog` instead. `pip` pulls in `sushicore` from PyPI, at
the version `cli/pyproject.toml` pins.

The tests download googletest the first time. If you only want the library, configure with
`-D SL_BUILD_TESTS=OFF` and nothing is downloaded. Ninja is used when you have it.

If it picks the wrong compiler, see "Choosing the compiler" in
[the CLI guide](../guides/CLI_GUIDE.md).

## With SushiHub

If you already use SushiHub, let it do the cloning:

```bash
hub add sushilog            # clone it into the workspace
hub install-cli sushilog    # put sl on the path
hub link sushilog <path>    # adopt a checkout you already have, instead of hub add
```

A checkout you made by hand links as it is. `hub link` doesn't change anything in it.
