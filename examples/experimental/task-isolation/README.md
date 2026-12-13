# Cancellation isolation with real tasks (#3)

A `cljn-qt.task` check, not a GUI example: two owners start native work that ignores cancellation, and one is cancelled while its work runs or while its delivery is queued. Moved out of `examples/7guis` because it uses none of the seven tasks.

```sh
devenv shell
examples/experimental/task-isolation/run checks          # every check, offscreen
```

`support.user` holds the run helper, kept local so the experiment doesn't depend on 7GUIs code.

**Cancellation isolation with real tasks** (#3, Leijen §3.4; [`support.native-work`](support/native_work.jank), [`checks.task-isolation`](checks/task_isolation.jank)). The simulated booking above uses `qt/later!`. This check uses `cljn-qt.task/start!` with `:owner`.

The work is one C++ call that ignores cancellation. It blocks on a gate, then returns 42 or throws `std::runtime_error`. It runs in `start!`'s ClojureNative `future`, not on `QThreadPool`, because `docs/qt-api/threads.md` leaves the GC question there unverified. The gate makes the order deterministic.

Two owners, A and B, start work. A is cancelled either by destroying its window or by `task/cancel!`, at one of two moments:
- **While running:** both workers are still blocked. They are released afterwards and finish.
- **While queued:** A's worker has already returned and its delivery is waiting on a GUI thread that the check keeps busy.

All 8 combinations (success/error × destroy/`cancel!` × running/queued) pass:
- A receives no result and no error.
- A's `:on-finished` runs exactly once: `:cancelled` when cancelled while running, the worker's own `:done` or `:failed` when cancelled while queued, as documented.
- B receives its result or error, and its cleanup runs once.
- Both workers finish, so delivery is suppressed while the work itself is not stopped.

Controls run through the same scenario and are caught:
- **No owner check:** a plain `future` plus `later!` delivers to the dead owner, both on the success and the error path and when queued.
- **Missed cleanup.**
- **Duplicate cleanup:** cleanup is also called from the result callback.

Two injections into `cljn-qt.task` were caught and reverted: dropping the `silenced?` test in `deliver!` failed the queued cases, and delivering `:on-finished` twice failed every case.

This covers delivery and cleanup for one task per owner. Stopping native work early (a cancellation flag the C++ code reads) and many tasks per owner are not covered.
