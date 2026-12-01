# Agent instructions

Standard: sushiskills
Company layer: sushisystems

This repository holds SushiLog, the one logger of the Sushi libraries. It follows the Sushi
Systems skills: load `sushiskills` before working here; it names the skill each task needs. The
contract of the library is `sushisystems/sushisystems-logging/INTERFACE.md` and
`skills/logging/SKILL.md` in SushiSkills.

Build and test through `sl` only (`sl build`, `sl test`, `sl check`); never call CMake, Ninja or
CTest directly.

Check before reporting work as finished:

```
python -m sushicore.tools check .
```

<!-- agent-block:begin -->
## Backlog and design

1. Session start, when the owner gave no task: `sl backlog next`. Take what it gives. A task
   from the owner comes first.
2. A defect or limitation turns up: `sl backlog add issue ...` or `sl backlog add work ...`
   at once.
3. Before changing a module: `sl design owner <path>`, and `sl backlog here <path>` for
   the open entries on it.
4. Finishing: `sl backlog close <ID>` in the same commit, and the changelog line it prints.
   The commit message ends with `Backlog: <ID>`, or `Backlog: none (<reason>)`; an open entry on a
   changed file is closed or named there.
5. Once per clone: `python -m sushicore.tools install-hooks .`.

State is read with these commands. It is never read from a markdown file or the git log.

## Skills

Load `sushiskills` and `sushisystems-specific` before any work. With each doctrine skill a task
loads, load the Sushi skill that `sushisystems-specific` names beside it.
<!-- agent-block:end -->
