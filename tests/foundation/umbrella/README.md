# tests/foundation/umbrella

The test of `SushiLog/SushiLog.hpp`: it reaches the levels, the sink and the front through the
umbrella alone, and declares a type named like the C header's record, which compiles only
while the umbrella leaves `log_c_sink.h` out.

`compile_SushiLogTesting.cpp` is the test of `SushiLog/SushiLogTesting.hpp`: the capture sink, the
capture scope, the manual clock and the manual executor are reached through the testing umbrella alone.
