# Live revisions

The live-revision host for Timer and Circle Drawer (#6): migrations, properties checked before the swap, reload mid-interaction, and a ClojureNative reload hazard.

## Live revision pilot

Context: #6; [`live.timer`](../live/timer.jank), revisions in [`live/timer/`](../live/timer), [`checks.live-timer`](../checks/live_timer.jank).

The mounted Timer is split into a host and revisions. The host keeps, in `defonce` atoms, plain-data state, the *symbol* of the revision namespace in charge, and the window, mount and `QTimer`. The view and the ticker resolve the revision's var on every call, so after an upgrade no old fn value stays reachable. Each revision provides `view`, `tick`, `valid?` and `migrate`. `upgrade!` loads the revision, migrates a copy of the live state, rejects it if it contains a fn or fails `valid?`, and only then swaps state and revision together on the GUI thread. Ticks are timer callbacks, not queued events, so nothing crosses a swap; that pending-event policy is "none to handle". While the timer runs, the check moves through four revisions:
- **r2** adds a milliseconds label. The new label appears, existing widgets and the `QTimer` keep their identity, and elapsed keeps growing.
- **r-bad** puts a formatter fn in the state. It is refused with the path `[:format]`, and nothing changes.
- **r3-naive** renames the keys to milliseconds without converting. That is a by-name migration, so 3.7 s would become 3 ms. `valid?` (whole ms) refuses it.
- **r3** converts explicitly. The state is `{:elapsed-ms … :duration-ms …}`, ticking continues in ms, and the slider writes the new shape.

The check also caught both injected bugs: skipping the fn check, and an r3 migration that truncates instead of converting.

Metrics the check can measure: state and widget identity survival, ticker continuity, rejected upgrades with an unchanged revision, and the absence of fns in the state. It can't measure focus or scroll position (offscreen windows have no focus), or edit-to-visible latency. Revisions are separate namespaces loaded with `require`, not the same file reloaded, so a check can script them. `load` of a namespace-named module that starts with `in-ns` also redefines vars in place.

## Properties before the swap

Context: #6.

`valid?` checks shape. It can't tell 3.7 s converted to 3700 ms from 3.7 s truncated to 3 ms, since both are whole milliseconds. A revision may now also provide `(properties before after)`, which compares the migrated copy with the live state it came from. `live.host/upgrade!` runs it after `valid?`, still on the copy and before the swap, and refuses with `{:rejected :property :failures …}`. The copy → migrate → check → swap order is unchanged, and there are no intermediate migration states.
- **Timer r3** uses `domain.timer` as the oracle for what the seconds state meant:
  - elapsed is the same time within 1 ms;
  - duration is the same slider position;
  - the timer is running after the swap exactly when it was before;
  - ticking commutes with the migration within 2 ms, including stopping at the duration. Ticks of 0, 0.1, 0.0567, 1 and 100 s are tried.
- **Seeded states:** r3's properties hold on 248 seeded `domain.timer` states (8 traces of 30 ticks, duration changes and resets; 22 states are stopped by a lowered duration).
- **Composite migration:** going r1 → r3 directly equals going r1 → r2 → r3. Neither passes through a renamed-but-unconverted state (Tesone et al.).
- **Controls that pass `valid?`:** each is refused by the property on the seeded states and on the running window. After the refusal the revision, state, widgets, shown text and running `QTimer` are unchanged.
  - **r3-coerced** renames and truncates, so 3.7 s becomes 3 ms. Caught by `:elapsed`.
  - **r3-slow-tick** migrates correctly, but its tick adds seconds to a millisecond count. Caught by `:tick`.
- **Circles r2:**
  - committed history and the shown circles are unchanged;
  - circle ids are not reissued;
  - #1's command laws hold at the migrated copy under r2's step. The laws moved from `checks.circles-commands` to [`support.circle-laws`](../support/circle_laws.jank), so one copy serves both.

  Two controls pass `valid?` and are refused mid-drag, with the drag going on: a migration that restarts `:next-id`, and an undo that forgets redo.
- **Injected bugs, all caught:**
  - the host skipping properties (both checks);
  - properties compared against the copy instead of the live state (a native throw, now refused as `:properties-threw` rather than escaping the event loop);
  - a refusal that modifies the state;
  - r3's tick property removed.
- **Fixed on the way:** r1 and r3 `valid?` required elapsed ≤ duration. `domain.timer` keeps elapsed when the duration is lowered below it, so every upgrade while the timer was stopped that way was refused.

Not covered: the Kelvin and CRUD-column scenarios (Edwards' table), and focus or scroll survival. Properties are per revision, not generated, and a revision without `properties` is checked by shape alone. r2 (a view change) has none, since its state is unchanged.

## Reload during an interaction

Context: [`live.circles`](../live/circles.jank), [`checks.live-circles`](../checks/live_circles.jank).

`reactive.circles/open!` now accepts a history atom plus step and draw fns. The live host passes ones that resolve the revision on each call. The shared upgrade logic moved to [`live.host`](../live/host.jank). The interaction policy is the revision's `migrate`: r2 cancels a drag or preview in progress and keeps past, present and future. Its `valid?` refuses any state with an interaction in progress, so a migration that keeps the drag is rejected on the copy, and the drag goes on under r1.
- **Mid-drag.** After the upgrade the circle is back at its pre-drag position and history is unchanged. The rest of the gesture (move, release) arrives under r2 and commits nothing.
- **Mid-dialog.** Dropping the preview stops the dialog effect, the dialog is destroyed, and the previewed diameter isn't committed. A slider value sent to the old dialog before its deferred deletion is counted as dropped by the effect runner, not delivered.

Two injected bugs were caught: a migration that commits the drag instead of cancelling it, and a runner that delivers stale commands.

## A ClojureNative reload hazard found while probing

Redefining a var with `defn` (through `eval` or `load`) works for every caller that goes through the var. But a function value captured *before* the redefinition and never called is still a lazy `deferred_cpp_function`. When it is called for the first time, `realize` binds the var's root to *its* compiled code, so the var silently reverts to the old definition for everyone (`compiler+runtime/src/cpp/jank/runtime/obj/deferred_cpp_function.cpp`). Reproduced in five lines:
1. capture `old f`;
2. redefine `f`;
3. call through the var: v2;
4. call `old`: v1;
5. call through the var again: **v1**.

If `old` was called once before the redefinition, the var stays v2. This is another reason the host holds symbols rather than fn values. It would affect any library handler stored as a fn value (`qt/on!` with a fn) that first fires after a reload. It is drafted, with a Qt-free repro and a suggested fix, as [issue 6](../../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var); it is kept as a local draft only.
