# Cancellation isolation with real tasks

GitHub #3, after Leijen §3.4. A `cljn-qt.task` check, not a GUI example.

## Question

Two owners start native work that ignores cancellation, and owner A is cancelled. Does A receive nothing, while B's work and cleanup proceed normally?

## Run

```sh
devenv shell
examples/experimental/task-isolation/run checks   # offscreen
```

Code: [`support.native-work`](support/native_work.jank), [`checks.task-isolation`](checks/task_isolation.jank).

## Result

The work is one C++ call that blocks on a gate, then returns 42 or throws. It runs in `task/start!`'s `future`, not `QThreadPool`. A is cancelled by destroying its window or by `task/cancel!`, either while its worker is running or while its delivery is queued on a busy GUI thread.

All 8 combinations (success/error × destroy/cancel × running/queued) pass:
- A receives no result and no error.
- A's `:on-finished` runs exactly once: `:cancelled` while running, the worker's own status while queued.
- B receives its result or error, and its cleanup runs once.
- Both workers finish: delivery is suppressed, the work itself isn't stopped.

Controls caught: a plain `future` + `qt/later!` (delivers to the dead owner), missed cleanup, and duplicate cleanup. Two injections into `cljn-qt.task` were caught and reverted: dropping the `silenced?` test, and delivering `:on-finished` twice.

## Decision

`cljn-qt.task` already gives owner isolation. Nothing was added.

## Limits

One task per owner. Stopping native work early (a cancellation flag the C++ code reads) isn't covered; see [search](../search/README.md) for a cooperative worker.
