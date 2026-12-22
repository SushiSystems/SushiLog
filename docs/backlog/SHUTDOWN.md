# Shutdown

| ID | Pri | State | Title | Done when | Blocked by | Source | Origin | Opened |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| B-32 | P1 | open | The logger locks and joins from a static destructor, which can hang a process at exit | No lock, join or sink call runs from a static destructor, and a test ends a process while a thread holds the writer's lock |  | `modules/foundation/log/source/logger.cpp` |  | 2026-12-07 |
