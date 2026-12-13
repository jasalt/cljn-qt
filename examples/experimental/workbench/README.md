# Editable gesture workbench

Beads `cljn-qt-d5r`. The follow-up to the [read-only replay pilot](../replay/README.md); its replay-win gate was explicitly waived for this example-local editor.

## Question

Apply a Saved and a Draft snapping rule to one recorded Circle Drawer input. Can a user see where they diverge, explain why, search for a rule that meets a goal, and branch the history without losing anything?

## Run

```sh
devenv shell
examples/experimental/workbench/run workbench.editor
examples/experimental/workbench/run checks          # offscreen
```

`domain.circles` and `support.replay` are copies of the 7GUIs versions.

Try it: click the circle in **Draft** to grab it, move it, set **Draft snap x/y** (e.g. 32 and 1), then click again to drop it (Escape cancels). The divergence strip marks every event where Saved and Draft differ.

| Feature | Namespace | What it does |
|---|---|---|
| Divergence strip, overlay | [`workbench.diff`](workbench/diff.jank) | marks events where observations differ; the overlay ghosts Saved circles on Draft |
| Branching history | [`workbench.gesture`](workbench/gesture.jank) | scrubbing never forks; a Draft edit at a past event starts a branch, and the old one keeps its future |
| Rule landscape | [`workbench.landscape`](workbench/landscape.jank) | one row per rule, one column per event, coloured by circle offset |
| Goal mode | [`workbench.goal`](workbench/goal.jank) | "centre the circle here after this event": replays every rule in 1..64 and groups those that meet the goal |
| Why? | [`workbench.why`](workbench/why.jank) | derivation records give the snap arithmetic, e.g. `x: 96 = 80 + 16 × round((93 − 80) / 16)` |
| Shrink | [`workbench.shrink`](workbench/shrink.jank) | reduces a trace by whole gestures and moves while a property holds; saves it as a branch |
| Native lanes | [`workbench.lanes`](workbench/lanes.jank) | files what `qt/observe!` saw per input: events, signals, property writes, renders |
| Interaction state | [`workbench.machine`](workbench/machine.jank) | idle, hover and dragging per event; inserts a release or cancel as a new branch |
| Capsules | [`workbench.capsule`](workbench/capsule.jank) | version-1 EDN with all branches; loading rebuilds histories by a fresh fold |

## Result

[`checks.workbench`](checks/workbench.jank) compares every cached state and landscape cell to a fresh fold, and round-trips a three-branch capsule. It checks that a scripted click's lanes equal the observer stream and that no observer remains. Every derived transition must be in the declared machine. Shrinking a 30-event trace gives a 1-minimal reproduction of at most 5 events. Explanations match the drawn centre and are dependency-sensitive. Goal candidates meet their goal on a fresh replay. A Qt check changes a spin box mid-grab.

## Decision

The only library addition is the generic `qt/observe!` hook ([ADR](../../../docs/adr/2026-12-13-observation-hook.md)). Everything else stays example-local.

## Limits

The workbench edits one rule of its own input canvas, not arbitrary source or other applications. This is no evidence that a viewer beats the REPL.
