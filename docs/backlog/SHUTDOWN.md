# Shutdown

| ID | Pri | State | Title | Done when | Blocked by | Source | Origin | Opened |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| B-29 | P3 | open | A process that skips static destruction loses the records still queued | a limitation chosen on purpose; the detail file gives the reason |  |  |  | 2026-10-19 |
| B-30 | P3 | open | On Windows the logger's thread can end inside a sink call at exit | a limitation chosen on purpose; the detail file gives the reason |  |  |  | 2026-10-19 |
| B-32 | P1 | open | The logger locks and joins from a static destructor, which can hang a process at exit | No lock, join or sink call runs from a static destructor, and a test ends a process while a thread holds the writer's lock |  | `modules/foundation/log/source/logger.cpp` |  | 2026-12-07 |
