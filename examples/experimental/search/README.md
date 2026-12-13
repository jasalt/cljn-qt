# Search as you type with overlapping native work

Beads `cljn-qt-cpl.1`, [prompt](todo.md), from [the supplemental suggestion](../suggested-supplemental-examples-for-7guis.md) §1. Moved out of `examples/7guis` because it is not one of the seven tasks.

```sh
devenv shell
examples/experimental/search/run checks          # every check, offscreen
examples/experimental/search/run search.direct
examples/experimental/search/run search.effects
examples/experimental/search/run search.latest
```

Shared code is copied, not imported, so the experiment doesn't depend on 7GUIs: `support.trace`, `support.clock` and `support.effects` (the owned effect runner) are copies of the 7GUIs versions, and `support.user` holds the run/step helpers. User input comes from `cljn-qt.test`.

**Search as you type** (beads `cljn-qt-cpl.1`, [prompt](todo.md); [`domain.search`](domain/search.jank), [`support.dictionary`](support/dictionary.jank), [`search/`](search), [`checks.search`](checks/search.jank)). Async Flight refuses a second request. Here one window holds a debounce timer and several lookups at once. A lookup scans 50,000 generated words in C++, with configurable latency and failure, an optional gate per request so a check orders the replies, and two worker variants: one C++ call that ignores cancellation, and a cooperative loop that checks `cancelled?` between eight chunks and reports progress.

The domain decides what is requested and what is shown, so the wirings differ only in how requests run and stop. `[:edit text]` starts a new debounce generation, and `[:fire g]` issues a request only for the current generation. Two delivery policies:
- **Latest only:** an edit abandons outstanding requests for other queries, and a reply is shown only if it is newer than the one shown.
- **Every result:** each reply goes into a log in request order. Early replies wait in a buffer, so cancelling can't hide a race. At most `:max-outstanding` (4) requests run at once; a query fired while full waits and is issued when a slot frees.

The three wirings share one mounted window:
- [`search.direct`](search/direct.jank) (23 lines): `task/start!` with `:owner` per request, never cancelled. The domain drops stale replies.
- [`search.latest`](search/latest.jank) (25 lines): one `task/latest` slot, and `task/run!` cancels the previous task. This is `task/latest`'s first consumer outside `task_test`.
- [`search.effects`](search/effects.jank) (42 lines): `support.effects` derives the debounce and one search per outstanding request from state. An abandoned request stops its effect, which cancels its task.

What the checks show (pure laws, 40 seeded interleavings, and 41 GUI scenarios with real `task/start!` workers):
- **Stale replies.** An older success or error released after a newer one never replaces it, in all five wiring/policy pairs. `direct` leaves this to the domain: the old task finishes and its reply is dropped. In `latest` and `effects`, the old task is cancelled, so `cljn-qt.task` suppresses the reply before it reaches the domain.
- **Close.** Closing with a pending debounce, outstanding requests or both delivers nothing afterwards, and each task's cleanup runs exactly once with `:cancelled`. The debounce never fires, because its `QTimer` dies with the window. Workers that ignore cancellation still finish. A plain `future` + `qt/later!` wiring is the negative control and is caught delivering after close.
- **Two owners.** Closing one window doesn't affect another window's request.
- **Debounce races.** Keys typed during the debounce give one request for the last text. An edit after a request started abandons it under latest-only, and keeps it under every-result.
- **`task/latest` with every result** stalls the log: `run!` cancels request 1, which the domain still waits for. This is a recorded negative result. `task/latest` fits only the latest-only policy.

Measured over one typing script (8 keys at about 16 keys/s, with two pauses), a 120 ms service and three scans per lookup:

| Wiring/policy | Debounce | Requests | Native work started / stopped early | Most in flight | Domain steps | Dropped by domain | Renders | Last key → result |
|---|---|---|---|---|---|---|---|---|
| direct, latest | 0 | 8 | 8 / 0 | 8 | 67–87 | 46–62 | 31–36 | 295–334 ms |
| latest, latest | 0 | 8 | 8 / 5 | 2 | 40 | 0 | 39–40 | 135–138 ms |
| effects, latest | 0 | 8 | 8 / 5 | 1 | 39–41 | 0 | 38–40 | 136–137 ms |
| direct or effects, every | 0 | 8 | 8 / 0 | 3 | 84–87 | 0 | 76–82 | 136–137 ms |
| any | 100 ms | 3 | 3 / 0 | 1 | 34–38 | 0 | 33–37 | 231–243 ms |

The ranges are from three runs. Most of `direct`'s dropped completions are progress reports from abandoned requests. Its eight overlapping scans compete for the CPU, which doubles the visible latency. `latest` has up to two lookups in flight because `run!` starts the new task before cancelling the old one; `support.effects` stops before it starts. Every-result renders about twice as often, once per logged reply. A 100 ms debounce makes the wirings indistinguishable on this script: one request per pause, at the cost of the debounce in the latency.

What `cljn-qt.task` already guarantees, and the example didn't have to add: silenced delivery after `cancel!` (including a delivery already queued), cleanup through `:on-finished` exactly once, cancellation when the `:owner` is destroyed, and coalesced progress. `:max-buffered` belongs to `task/worker`, which no wiring needs. What the example proves on top: the stale-reply policy per query (a domain decision, and the only protection `direct` has), the debounce generation, and bounded work. With latest-only, only cancellation bounds native work. Without it, the work grows with the keys typed during one lookup (8 in flight). With every-result, the domain's cap bounds it in every wiring.

**`task/latest`: keep, unchanged.** It is the shortest correct latest-only wiring and does what its docstring says. Two limits go into its docs rather than its code: it is a latest-only policy, and the old and new tasks briefly overlap. `support.effects` gives the same results with 17 more lines and also covers the debounce and every-result, but it remains example-local.

On the open question of flushable promises: the per-request gates made the reply order deterministic without fake promises. What the checks still lack is a way to wait until every delivery has run. They poll the native in-flight counter and then wait 50 ms for the queued deliveries. A task-level "await quiescence" would remove that wait. It hasn't been added, because one consumer doesn't justify it.
