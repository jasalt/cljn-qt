# Implementation prompt: search-as-you-type with overlapping native work

> Done. Since moved from `examples/7guis` to this directory; paths below are as they were when this prompt was written.

Implement a focused, example-local experiment: a search field that starts a native dictionary lookup per accepted query, with several requests outstanding for one owner. Beads: `cljn-qt-cpl.1`; rationale in [the supplemental suggestion](../suggested-supplemental-examples-for-7guis.md) §1. This is a 7GUIs-style experiment, not a new public cljn-qt API.

Work in small atomic commits. Keep existing examples and checks unchanged. At the end, report commits, commands and results, measured differences, and anything deliberately left out.

## Read first

- `examples/7guis/README.md`: Owned effects, Cancellation isolation with real tasks, Handler cost on high-frequency input.
- `src/cljn_qt/task.jank` and `docs/qt-api/threads.md`: `start!`, `latest`/`run!`, `:owner`, progress coalescing, `cancel!` semantics (silenced delivery, `:on-finished` always runs).
- `examples/7guis/support/effects.jank`, `support/native_work.jank`, `support/trace.jank`.
- `examples/7guis/reactive/flight_async.jank` and `checks/flight_async.jank`, `checks/task_isolation.jank`.
- `examples/7guis/literature.md`: Leijen 2017 §3.4 (suppressed delivery vs stopped work), Willow, Adamsen et al.

Async Flight refuses a second request while one is in flight, so no current example has more than one task per owner. That is the variable this experiment adds.

## The question

> When one owner holds a debounce timer and several overlapping native requests, which wiring keeps stale replies from overwriting newer queries, keeps work bounded, and cleans up exactly once on close, and which parts of that does `cljn-qt.task` already guarantee?

## Scope and non-goals

- Build inside `examples/7guis/`: one pure domain, a native dictionary in `support/`, three wirings in a new `search/` directory, one check namespace.
- The domain decides *what* is requested and *what* is shown, so the three wirings differ only in *how* requests run and stop. Don't copy domain logic into a wiring.
- No new cljn-qt API, no change to `cljn-qt.task` or `support.effects` unless a check proves a defect (then a separate commit with its own check).
- No bounded schedule exploration; named interleavings only. No real I/O, no `QThreadPool`.

## Domain (`domain/search.jank`)

A fold over commands, policy chosen at construction:

- `[:edit text]` restarts the debounce (a new generation number). Under *latest only*, outstanding requests whose query is no longer the text are abandoned.
- `[:fire g]` accepts only the current generation. It issues request `n` for the text unless the text is blank, already shown or already requested. Under *latest only* it abandons every other outstanding request; under *every result* it waits while `:max-outstanding` requests are out.
- `[:progress n fraction]`, `[:reply n result]`, `[:failed n message]` apply only to an outstanding request; anything else is counted as dropped.
- **Latest only:** a reply is shown only if its query is still current.
- **Every result:** each reply is logged in query (request) order, buffering early arrivals, so cancellation can't hide a race.
- `effects` derives `{:debounce spec, [:search n] spec}` from state for the effect-runner wiring.

## Native dictionary (`support/dictionary.jank`)

Tens of thousands of generated words in C++, substring search with cost proportional to dictionary size. A per-request service config gives latency, failure and an optional gate (deterministic ordering in checks). Two worker variants: one C++ call that ignores cancellation, and a cooperative one that checks `cancelled?` between chunks and reports progress. Count native work started, finished and stopped early, and the maximum in flight.

## Wirings (`search/`)

All three share one mounted view, so renders are comparable.

1. `search.direct`: `task/start!` with `:owner` per issued request, never cancelled; the domain drops stale replies.
2. `search.latest`: one `task/latest` slot and `task/run!`; the slot cancels the previous task. Only the latest-only policy fits; run *every result* through it as a recorded negative result.
3. `search.effects`: `support.effects` with debounce and requests derived from state; abandoning a request stops its task.

## Checks (`checks/search.jank`)

Pure:
- stale success and error replies never overwrite a newer query; generation check on `:fire`;
- every-result ordering with out-of-order arrivals; the outstanding cap;
- a seeded random interleaving (support.trace) with invariants: shown request numbers only grow, the log is consecutive, outstanding stays within its bound.

GUI, per wiring and policy (gated service, real `task/start!` workers):
- an older success or error released after a newer one doesn't overwrite it;
- closing the window with a pending debounce and outstanding requests: no delivery afterwards, cleanup once per task, no request started from the debounce;
- two owners, one closed: the other completes;
- workers that ignore cancellation still finish (native finished = started), with no delivery;
- rapid typing (about 16 keys/s via `checks.user/keys!`): one request per pause, outstanding bounded;
- debounce races: an edit during the debounce, an edit after the request started, closing during either.

Report per wiring: domain steps (handler work), native work started and stopped early, replies dropped by the domain vs suppressed by the task or runner, renders, visible latency from last key to result.

Negative controls, each caught by a named check: a domain that applies any reply; a naive future wiring without owner; the latest wiring under every-result; a `:fire` that ignores the generation; every-result without reordering.

## Documentation

README task note: the question, the three wirings, what `cljn-qt.task` already guarantees (progress coalescing, `:max-buffered` for workers, `:owner` cancellation, silenced delivery after `cancel!`) versus what the example proves (stale-reply policy per query, debounce interaction, bounded outstanding work), the measured table, and the evidence on `task/latest` (keep, change or remove).
