# Read-only replay pilot

Beads `cljn-qt-cpl.4`; rationale in [suggestions §4](../suggestions.md).

## Question

A fault's trace is replayed before and after its fix. Does a viewer showing the first changed observation find a fault faster than the existing check reports plus the REPL?

## Run

```sh
devenv shell
examples/experimental/replay/run replay.viewer
examples/experimental/replay/run checks          # offscreen
```

The fault corpus replays the 7GUIs tasks, so `run` puts `examples/7guis` on the module path rather than copying them.

Code: [`support.replay`](support/replay.jank) (63 lines) replays one trace through two systems and reports the first changed observation; filters are views and never replay. [`support.replay-faults`](support/replay_faults.jank) holds 10 faults that the checks already catch: six Circle Drawer mutants, two CRUD notification mutants, the Cells shallow-dirty control and a stale Flight reply. [`replay.viewer`](replay/viewer.jank) (104 lines) shows the marked rows and both observations of the selected one. [`checks.replay`](checks/replay.jank) checks that every fault diverges where recorded, that fixed against fixed never diverges, and that filters keep trace indices.

## Result

Each first divergence was predicted from the mutant's code before replay. Predictions were exact for 6 of 10, had the right step but wrong keys for 1, and were wrong for 3. Knowing the code doesn't give the answer.

| 10 faults, seeded order | Correct first divergence | Steps |
|---|---|---|
| Existing check reports + REPL | 7 | 41 |
| Viewer | 10 | 10 |

The law checks report the first *state* where a violating command can be built, which precedes the first divergence a replay can show. Both answers are useful, but they're different answers.

## Decision

Keep `support.replay` and the check, and leave the viewer as is. The win comes from `first-divergence`, and calling it from the REPL gives the same answer in one step. The before/after comparison beats the logs, not the window. The [workbench](../workbench/README.md) is the follow-up.

## Limits

Timings are machine time, not people. A human study needs participants who don't know the faults. Not attempted: source editing, patch reconciliation, live revisions.
