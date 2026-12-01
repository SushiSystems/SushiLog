# SushiLog

SushiLog is the one logger of the Sushi libraries: SushiRuntime, SushiDSP, SushiBLAS, SushiAI and
SushiEngine all link it, so a process that loads several of them holds one queue, one thread and
one sink. Each project keeps its own log macros, its `LogProject` and its level variable, such as
`SR_LOG_LEVEL`, and writes through SushiLog.

It is a C++17 library that depends on the C++ standard library only. CMake installs it as the
package `SushiLog`, with two targets: `SushiLog::SushiLog`, a shared library, and
`SushiLog::SushiLogStatic`, a static one whose symbols stay hidden, for a plug-in a host may load
twice.

A project declares its `LogProject` once and a category per module:

```cpp
    constexpr SushiLog::LogProject K_EXIT_PROJECT{"exittest", "EXITTEST_LOG_LEVEL"};
    constexpr SushiLog::LogCategory K_SHUTDOWN_LOG_CATEGORY =
        SushiLog::make_log_category(K_EXIT_PROJECT, "shutdown");
```

Source: `tests/foundation/log/test_log_calls/test_exit.cpp`

It then logs through its own macro, `SAMPLE_LOG_ERROR(K_SHUTDOWN_LOG_CATEGORY, "logged during
exit");`, and `EXITTEST_LOG_LEVEL` sets what it sees. The macros of a project are in
[`docs/guides/LOGGING_GUIDE.md`](docs/guides/LOGGING_GUIDE.md).

## Build

Standalone, with Git, Python 3.11, CMake and a C++17 compiler:

```bash
git clone https://github.com/SushiSystems/SushiLog.git
cd SushiLog
pip install -e ./cli
sl build
sl test --label small --label medium
```

With SushiHub: `hub add sushilog` and `hub install-cli sushilog`, or `hub link sushilog <path>`
for a checkout you already have. [`docs/getting_started/INSTALL.md`](docs/getting_started/INSTALL.md)
has the prerequisites for both.

## Status

Records leave the calling thread through one queue and reach one sink on SushiLog's thread; levels
are set per project and per module; a host takes the records through a sink of its own or the C
interface. Not built yet: a log-once and rate limit per call site, structured fields, the thread's
name on a record, a record path for a real-time thread, and Python calls. A process that skips
static destruction loses the records still queued. Every open entry is in
[`docs/backlog/README.md`](docs/backlog/README.md).

## Documentation

The manual starts at [`docs/README.md`](docs/README.md); a contributor reads
[`docs/CONTRIBUTING.md`](docs/CONTRIBUTING.md).

## Licence

SushiLog is open source under the Apache License 2.0; see [`LICENSE`](LICENSE). The components
it uses are listed in [`NOTICE.md`](NOTICE.md).
