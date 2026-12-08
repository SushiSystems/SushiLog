# log

The logger. It owns the level of every project and category, the record line, the bounded queue
and the thread that empties it, the sink, the C interface and the ABI check. It depends on the
C++ standard library only.

## Public entry points

| Header | Holds |
| --- | --- |
| `SushiLog/log/log_level.hpp` | `LogLevel`, Trace 0 to Off 6; the numbers are part of the C interface |
| `SushiLog/log/log_project.hpp` | `LogProject`: a project's name and the variable that sets its levels |
| `SushiLog/log/log_category.hpp` | `LogCategory` and `make_log_category`: a project and a module |
| `SushiLog/log/log_record.hpp` | `LogRecord`, the fields a sink receives |
| `SushiLog/log/log_sink.hpp` | `LogSink`, the callable a sink is stored as |
| `SushiLog/log/delegate.hpp` | `Delegate`, the move-only callable `LogSink` is built on, and `delegate_fits_v`, whether a callable fits its storage |
| `SushiLog/log/level_setting.hpp` | `LevelSetting` and `parse_level_setting`, the reading of a level variable's value with no environment |
| `SushiLog/log/log_clock.hpp` | `LogClock`, `system_clock_ns`, `exchange_log_clock` and `ScopedLogClock`: the clock a record takes its time from, the system clock by default |
| `SushiLog/log/log_executor.hpp` | `LogExecutor`, `LogTask`, `set_log_executor` and `ScopedLogExecutor`: the port that runs delivery, the logger's own thread by default |
| `SushiLog/log/log_manual.hpp` | `ManualLogClock` and `ManualLogExecutor`: the in-memory adapters of the clock and executor ports, which a test moves and runs by hand |
| `SushiLog/log/thread_numbers.hpp` | `ThreadNumbers`, which numbers identities in the order first seen; the record line numbers threads with it |
| `SushiLog/log/log_calls.hpp` | `set_log_level`, `log_level`, `set_log_sink`, `exchange_log_sink`, `set_log_synchronous`, `log_synchronous`, `shut_down_logging`, `log_forward_sink`, `log_at`, `K_LOG_QUEUE_CAPACITY` |
| `SushiLog/log/log_capture.hpp` | `LogRecorder`, the in-memory sink, and `LogCapture`, which sets it with synchronous delivery for one scope and puts back what it found |
| `SushiLog/log/log_front.hpp` | `SL_LOG_FRONT_AT` and `log_level_ceiling`, on which a project defines its macros |
| `SushiLog/log/log_abi.hpp` | `K_ABI_VERSION`, `abi_version` and the check a front runs on its first call |
| `SushiLog/log/log_c_sink.h` | The C interface: `SushiLogRecord`, `sl_set_log_sink`, `sl_set_log_synchronous`, `sl_forward_record` |
| `SushiLog/log/shut_down_policy.hpp` | In `Detail`, not for callers: `ShutDownPolicy`, what each way the logger ends may wait for and write to, and `is_acquired_within`, the lock every lock of a log call goes through, bounded only while the process is ending |
| `SushiLog/log/export.hpp` | `SUSHILOG_API`; empty under `SUSHILOG_STATIC` |

## Bricks under source/

Each file holds one responsibility; `logger.cpp` composes them and adds nothing.

| Brick | Holds |
| --- | --- |
| `level_table` | `LevelTable`: the atomic level of each category, the level of each project, which projects this logger owns |
| `level_environment` | `read_level_environment`: reads a project's variable once, when the table adds the project, and parses it with `parse_level_setting` |
| `level_setting` | `parse_level_setting`, the grammar of a level variable's value |
| `log_clock` | The clock a record takes its time from and its exchange |
| `log_executor` | `set_log_executor`, which hands the executor to the writer |
| `level_name` | The label of each level and the level a word names |
| `record_format` | `QueuedRecord`, `make_record` and the number of the calling thread |
| `own_record` | The records the logger writes about itself, under `sushilog.log` |
| `log_queue` | `LogQueue`: the bounded queue, the drop count and the drop report |
| `sink_holder` | `SinkHolder`: the sink, its swap, a sink that throws or re-enters |
| `log_writer` | `LogWriter`: the thread, synchronous delivery, the order of `FATAL`, the end at exit |
| `forward_sink` | `forwarded_record`: another logger's record as this one queues it |
| `library_path` | The file the library was loaded from, for the ABI message |
| `process_exit` | `is_process_ending` and `shut_down_path_now`: whether the system already ended the other threads, the one platform check of the shut-down |
| `stderr_line` | `write_stderr_line`, the one place the logger writes to the console |
| `logger` | `Logger` and `logger()`: the composition, never destroyed |
| `log_calls`, `log_front`, `log_abi`, `log_c_sink` | The definitions of the public headers of the same name |

## Behaviour

A record passes two gates. The ceiling of its translation unit compiles a call past it to
nothing; the atomic level of its category, `WARN` unless something sets it, costs one relaxed
load. A project's variable sets its levels the first time one of its categories is used.

A level call for a project or a category adds it when it is new, reading the project's variable
first, so a call made before the first log call wins over the variable, and every category of a
project set that way starts at its level.

The queue holds 4096 records. A record that finds it full is dropped, and the next record
delivered is preceded by a `WARN` naming how many were dropped. `FATAL` waits for the queue,
is delivered on the calling thread and flushes every stream. A sink that throws, logs from
inside itself or sets the sink or the mode from inside itself loses nothing: the record and the
reason go to stderr.

The logger is never destroyed. `shut_down_logging()`, called from `main()` before it returns,
stops the logger's thread, which first empties the queue, and delivers anything left to the sink
before it returns; a later call is delivered on the calling thread. It waits up to two seconds
for the writer's lock and then up to two seconds for the thread; past the lock wait the queue is
lost, and what is left goes to the sink, or to stderr when the sink is busy. Joining the thread
and the sink's own delivery have no bound. Only the first call acts.

A process that never calls it is shut down when the library's statics die, with the thread
detached, not joined, and no sink call. With every thread alive (Linux, or a static SushiLog), the thread still
empties the queue into the sink, waited for at most two seconds; what it leaves goes to stderr.
When SushiLog is a DLL on Windows, the system has already ended every other thread at that point,
so nothing waits and the records still queued are lost.

While the process is ending, every lock a log call takes (the writer's, the sink's, the level table's and the
clock's) is tried for at most two seconds, because its holder may be a thread the system ended; a
lock still held then abandons the logger and every later record is dropped. In a process that is
not ending nothing changes: a lock is waited for, a slow sink delays a record and never diverts it,
and `set_log_sink` waits for the sink in use.

A front's first call compares the `K_ABI_VERSION` it was compiled with to `abi_version()` of the
loaded library; when they differ it writes one line naming the project, both versions and the
library's path, then terminates.

The tests are in `tests/foundation/log/`.
