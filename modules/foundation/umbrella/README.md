# umbrella

`SushiLog/SushiLog.hpp`, which includes every public C++ header of the `log` module except the
test stand-ins, so a consumer writes one include. It leaves `SushiLog/log/log_c_sink.h` out: a C
host or a plug-in that joins through the C interface includes it on its own. It depends on `log`.

`SushiLog/SushiLogTesting.hpp` is the second umbrella, for a consumer's own tests. It includes
`log_capture.hpp` (the capture sink) and `log_manual.hpp` (the manual clock and executor), the
headers that stand in for a real part of the library in a test. The production umbrella does not
include them, and the testing umbrella includes no other umbrella.

## The rule

1. No module header, module source or test includes an umbrella. Only the examples, the package
   consumer test and the umbrella compile tests may.
2. An umbrella carries declarations only. A header that `tools/settings.py` excludes stays out.
3. An umbrella includes no other umbrella.
4. Every public header that is not excluded is in an umbrella.

`python -m sushicore.tools.layering.check_umbrella .` checks the four points.

The tests are in `tests/foundation/umbrella/`.
