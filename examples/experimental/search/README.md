# Search as you type with overlapping native work

Beads `cljn-qt-cpl.1`; rationale in [suggestions §1](../suggestions.md).

## Question

Async Flight refuses a second request. Here one window holds a debounce timer and several native lookups at once. Which wiring keeps stale replies out and work bounded, and how much of that does `cljn-qt.task` already guarantee?

## Run

```sh
devenv shell
examples/experimental/search/run search.direct
examples/experimental/search/run search.latest
examples/experimental/search/run search.effects
examples/experimental/search/run checks          # offscreen
```

Code: [`domain.search`](domain/search.jank) decides what is requested and shown. [`support.dictionary`](support/dictionary.jank) scans 50,000 words in C++, with latency, failure, per-request gates, and either a non-cooperative or a cooperative chunked worker. `support.trace`, `support.clock` and `support.effects` are copies of the 7GUIs versions.

Policies: **latest only**, where an edit abandons other queries and only a newer reply is shown; and **every result**, where replies are logged in request order, at most 4 outstanding.

| Wiring | Lines | How requests stop |
|---|---|---|
| [`search.direct`](search/direct.jank) | 23 | never: `task/start!` per request; the domain drops stale replies |
| [`search.latest`](search/latest.jank) | 25 | one `task/latest` slot; `run!` cancels the previous task |
| [`search.effects`](search/effects.jank) | 41 | `support.effects` derives debounce and searches; an abandoned request stops its task |

## Result

Pure laws, 40 seeded interleavings and 41 GUI scenarios with real workers:
- **Stale replies** never replace a newer one in any wiring/policy pair.
- **Close** delivers nothing afterwards, and cleanup runs once with `:cancelled`. A plain `future` + `qt/later!` control is caught.
- **Two owners:** closing one window doesn't affect the other.
- **Debounce:** keys typed during the debounce give one request.
- **`task/latest` with every result stalls** (it cancels a request the log waits for). That is a recorded negative result.

One typing script (8 keys at about 16 keys/s, a 120 ms service), three runs:

| Wiring, policy | Debounce | In flight (max) | Stopped early | Renders | Last key → result |
|---|---|---|---|---|---|
| direct, latest | 0 | 8 | 0 | 31–36 | 295–334 ms |
| latest, latest | 0 | 2 | 5 | 39–40 | 135–138 ms |
| effects, latest | 0 | 1 | 5 | 38–40 | 136–137 ms |
| direct or effects, every | 0 | 3 | 0 | 76–82 | 136–137 ms |
| any | 100 ms | 1 | 0 | 33–37 | 231–243 ms |

`direct`'s eight overlapping scans compete for the CPU and double the latency. Under latest-only, only cancellation bounds native work. A 100 ms debounce makes all wirings equivalent on this script.

## Decision

**`task/latest`: keep, unchanged.** It is the shortest correct latest-only wiring. Its docs gain two limits: it is latest-only, and the old and new tasks overlap briefly. `support.effects` stays example-local.

`cljn-qt.task` already gave silenced delivery after cancel, exactly-once cleanup, owner cancellation and progress coalescing. The example adds the per-query stale-reply policy, the debounce generation and bounded work.

## Limits

The checks wait for in-flight work by polling plus a 50 ms sleep. A task-level "await quiescence" would remove that, but one consumer doesn't justify it.
