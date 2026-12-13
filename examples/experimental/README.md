# Experimental examples

Examples that aren't one of the [7GUIs tasks](../7guis/README.md). Each one isolates a single question that 7GUIs doesn't raise, and has its own `run` script and checks:

```sh
devenv shell
examples/experimental/<name>/run               # list the runnable namespaces
examples/experimental/<name>/run checks        # every check, offscreen
```

| Example | Question | Beads |
|---|---|---|
| [`constraints`](constraints/README.md) | Multi-way constraints: who wrote a value (provenance), weakest-stay planning, and a constraint system that changes shape (resize dialog, QuickPlan, Agenda). | #5 |
| [`switch`](switch/README.md) | Where does a switched-out counter's count live: reset, pause or history? | #10 |
| [`search`](search/README.md) | Search as you type with several native lookups in flight for one owner. | `cljn-qt-cpl.1` |
| [`task-isolation`](task-isolation/README.md) | Does cancelling one owner's `cljn-qt.task` leave another owner's work untouched? | #3 |
| [`partial-state`](partial-state/README.md) | Two editable views of partial state: update intentions and their merges. | `cljn-qt-cpl.3` |
| [`replay`](replay/README.md) | Read-only replay: does a before/after viewer find a fault's first divergence faster than logs? | `cljn-qt-cpl.4` |
| [`grade-grid`](grade-grid/README.md) | A sparse 2,000 × 1,000 grade book: which computation policy keeps derived values cheap? | `cljn-qt-cpl.5` |
| [`workbench`](workbench/README.md) | An editable gesture workbench: saved vs draft snapping rules on one recorded input. | `cljn-qt-d5r` |

Most examples copy the few 7GUIs support files they need (`support.trace`, `support.clock`, `support.effects`, `domain.circles`), so they don't depend on 7GUIs code. `replay` is the exception: it replays the 7GUIs tasks themselves, so its `run` adds `examples/7guis` to the module path.

[`suggestions.md`](suggestions.md) gives the rationale for choosing these examples, plus the ones that were parked.
