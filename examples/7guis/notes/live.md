# Live revisions

The live-revision host for Timer and Circle Drawer (#6): migrations, properties checked before the swap, reload mid-interaction, and a ClojureNative reload hazard. Shared host: [`live.host`](../live/host.jank).

## Live revision pilot

Code: [`live.timer`](../live/timer.jank), revisions in [`live/timer/`](../live/timer), [`checks.live-timer`](../checks/live_timer.jank).

The host keeps the state as plain data, plus the *symbol* of the current revision namespace, the window, mount and `QTimer`, all in `defonce` atoms. The view and ticker resolve the revision's vars on every call, so no old fn value survives an upgrade. A revision provides `view`, `tick`, `valid?` and `migrate`. `upgrade!` migrates a copy, rejects it if it contains a fn or fails `valid?`, and only then swaps state and revision together on the GUI thread.

| Revision | Change | Result |
|---|---|---|
| r2 | adds a milliseconds label | widgets and `QTimer` keep identity; ticking continues |
| r-bad | puts a fn in the state | refused at path `[:format]` |
| r3-naive | renames keys to ms without converting | refused by `valid?` |
| r3 | converts to ms | accepted; slider and tick use the new shape |

Not measurable offscreen: focus, scroll position and edit-to-visible latency.

## Properties before the swap

`valid?` checks shape, so it can't tell 3.7 s converted to 3700 ms from 3.7 s truncated to 3 ms. A revision may also provide `(properties before after)`. The host runs it on the migrated copy, after `valid?` and before the swap. Timer r3 uses `domain.timer` as the oracle: same elapsed time within 1 ms, same slider position, same running state, and ticking commutes with migration. These hold on 248 seeded states, and r1 → r3 equals r1 → r2 → r3.

Controls that pass `valid?` but fail a property: `r3-coerced` (truncates) and `r3-slow-tick` (adds seconds to ms). After a refusal, the revision, state, widgets, text and running `QTimer` are unchanged. Circles r2 checks committed history, id continuity and #1's command laws (now shared in [`support.circle-laws`](../support/circle_laws.jank)). It refuses a migration that restarts ids. Four injected host bugs are caught. Not covered: Edwards' Kelvin and CRUD-column scenarios.

## Reload during an interaction

Code: [`live.circles`](../live/circles.jank), [`checks.live-circles`](../checks/live_circles.jank).

The interaction policy is the revision's `migrate`: r2 cancels a drag or preview in progress and keeps the history. Its `valid?` refuses any state with an interaction in progress, so a migration that keeps the drag is rejected. Mid-drag, the circle returns to its pre-drag position, and the rest of the gesture commits nothing. Mid-dialog, the dialog effect stops, and a slider value sent to the old dialog is dropped, not delivered. Both injected bugs are caught: committing the drag, and delivering stale commands.

## A ClojureNative reload hazard found while probing

A function value captured *before* a `defn` redefinition and never called stays a lazy `deferred_cpp_function`. Calling it for the first time rebinds the var's root to the old code, so the var silently reverts for every caller:
1. capture `old f`;
2. redefine `f`;
3. call through the var: v2;
4. call `old`: v1;
5. call through the var again: **v1**.

This is another reason the host holds symbols rather than fn values. It would hit any `qt/on!` handler that first fires after a reload. It is kept as a local draft, [issue 6](../../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var).
