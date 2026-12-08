# tests/foundation/log

The tests of the `log` module. `test_log_calls/` holds the tests of `log_calls.hpp`, one file per
behaviour: levels, the level variable, the record line, the sink, the queue, `FATAL`, re-entry,
forwarding, process exit and `shut_down_logging`. `test_log_capture.cpp` tests `LogRecorder` and `LogCapture` of
`log_capture.hpp`. `test_shut_down_policy.cpp` tests `shut_down_policy.hpp`: what each shutdown path
may wait for, join and write, and that `is_acquired_within` gives up on a held lock within its
bound while the process ends.

| Helper | Does |
| --- | --- |
| `sample_front.hpp` | `SAMPLE_LOG_*`, a front as a Sushi project writes one, over `SL_LOG_FRONT_AT` |
| `environment_variable.hpp` | `ScopedEnvironmentVariable`, which sets a level variable for one test and puts the old value back |
| `delivery_mode_guard.hpp` | `SinkGuard` and `DeliveryModeGuard`, which put back the sink and the delivery mode a medium test found |
| `compile_*.cpp` | Compile-time promises as `static_assert`s; the build compiles them and the runner lists nothing |
