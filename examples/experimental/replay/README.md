# Read-only replay pilot

A fault's trace replayed before and after its fix, with the first changed observation and both observations of any step (beads `cljn-qt-cpl.4`). It isn't a 7GUIs task, so it lives here, but its fault corpus is: Circle Drawer, CRUD, Cells and Flight mutants replayed through the 7GUIs domains and windows. The `run` script therefore puts `examples/7guis` on the module path instead of copying about 1,700 lines of tasks and checks.

```sh
devenv shell
examples/experimental/replay/run replay.viewer
examples/experimental/replay/run checks          # offscreen
```

The [editable gesture workbench](../workbench/README.md) is the follow-up, with its own copy of `support.replay`.

Beads `cljn-qt-cpl.4`; [suggested supplemental examples §4](../suggested-supplemental-examples-for-7guis.md). [`support.replay`](support/replay.jank) (63 lines) replays one trace through two systems, before and after a fix. Each run gives one observation per command, and the comparison reports the first changed observation. Filters by command and observation key are views over the compared rows: the recorders aren't changed, and filtering never replays. [`support.replay-faults`](support/replay_faults.jank) (165 lines) holds 10 faults the checks already catch:
- the six Circle Drawer command mutants (bounded undo and Escape-commits-preview get their own short traces, since the prefix doesn't reach them);
- two CRUD notification mutants, replayed through `mounted.crud` windows;
- the `cells-pull` shallow-dirty control;
- a Flight reply applied without its request number.

[`replay.viewer`](replay/viewer.jank) (104 lines) shows the rows with changes marked, the first changed observation and both observations of the selected row. [`checks.replay`](checks/replay.jank) checks the comparison:
- every fault diverges, first at its recorded observation;
- fixed against fixed never diverges, and the Qt CRUD runs included replay identically twice;
- filters keep trace indices and never replay.

**Predicted first divergence against observed.** Each fault's first divergent observation was written down from the mutant's code before anything was replayed (`:predicted`). For 6 of 10 the prediction was exact. One had the right step but the wrong keys, and three were wrong:
- every slider move commits: predicted at the second preview, but the first already commits;
- undo forgets redo: predicted at the undo during a drag, which is refused;
- shallow dirty: predicted at a direct user, but the stale cell was two levels down.

The recorded value is the observed one.

**Viewer against the existing reports (logs + REPL).** The 10 faults were presented in a seeded random order. For logs, "steps" counts running the check, plus, when the check's report isn't the first changed observation, replaying both systems and reading rows up to it.

| | correct first divergence | steps (sum) | wrong reports |
|---|---|---|---|
| Existing check reports | 7 of 10 | 41 | bounded undo: the restoration law reports step 4, observation 8; undo forgets redo: the law reports step 0, observation 9; stale reply: the Flight check asserts on a scripted state, no step |
| Viewer | 10 of 10 | 10 | — |

The law checks report the first *state* where a violating command can be constructed, which precedes the first divergence a replay can show. Both answers are useful, but they are different answers.

**Decision: keep `support.replay` and the check; leave the viewer as is, and keep the workbench parked.** The viewer's 10/10 comes from `support.replay/first-divergence`. Calling the same function from the REPL gives the same answer in one step. So what beats the logs is the before/after comparison, not the window. Timings are machine time (1–1,500 ms per fault, dominated by Qt CRUD windows) and say nothing about people. No person debugged with either method, so the planned human measurement of steps and time is still open. It needs participants who don't know the faults, and the predictions above show that knowing the code doesn't give the answer. Not attempted: source editing, patch reconciliation, live revisions, effect or constraint panels.
