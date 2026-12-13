# Effects, render discipline and event cost

Owned effects (#3), the "no render triggers a render" check, handler cost on high-frequency input and the animation consumer.

## Owned effects

Context: #3, [`support.effects`](../support/effects.jank).

A window derives the effects it wants from its state as `{key spec}`, as an Elm subscription is a function of the model. The runner diffs that map after each change: it starts new keys, restarts changed specs and stops removed ones. Every effect is keyed `[owner key]`. When the owner is destroyed, the runner stops its effects through `qt/forget-hooks`. A completion is delivered only while its effect is current and its owner is alive; otherwise it is dropped and counted. Three consumers use it:

- `reactive.timer`: `{:ticker {:kind :timer ...}}` while `elapsed < duration`, so the `QTimer` exists only while the gauge isn't full. It replaces the timer code that sat beside `ui/mount!`.
- `reactive.circles`: `{:dialog {:kind :adjust-dialog :circle c}}` while a diameter is previewed, so the pure trace covers the dialog's lifetime too. The handler for *Adjust* now only sends `[:adjust]`. Stopping the dialog without closing it (window destroyed) sends no `:finish`, so nothing is committed.
- [`reactive.flight-async`](../reactive/flight_async.jank) (new): Book starts a simulated 400 ms request. The states are `:idle → :requesting n → :booked | :failed`, following Fowler's separate states. A completion carries its request number and is applied only to the current request. A second click while requesting is **refused** (the button is disabled, and `step` ignores `[:book]`), not queued. Editing a date abandons the request.

The booking is an *external* effect: its spec has `:external [:book session n]`, and the runner records that id in a journal and doesn't start it again. Timers and dialogs are replayable and are simply re-derived. Replaying a window's command log (which holds the replies as commands) through a fresh window that shares the journal rebuilds the same state and sends no request. The same holds through a `step` redefined with `with-redefs`. This is at most once per journal, not distributed exactly-once. The session in the id came from a failing check: two windows on one journal both produced `[:book 1]`, and the second request was skipped.

[`checks.flight-async`](../checks/flight_async.jank) covers the named interleavings from the issue. An old reply after a newer request or an edit is ignored, both in `step` and live, and is counted as dropped. Closing the window before the reply suppresses delivery. Two windows booking at once on one runner, with one closed: the other completes, the closed one receives nothing, and the runner counts one delivery and one drop. The service's reply still arrives, because a sent request can't be recalled; only its delivery is suppressed. `checks.timer` requires the ticker to be absent while the gauge is full and present after raising the duration, and no tick after the window closes. `checks.circles` requires one dialog across two slider moves, and that destroying the window with the dialog open stops it and commits nothing. Injected bugs: delivering regardless of owner and token, ignoring the journal, disabling the owner hook, and a ticker that always runs. Each failed the matching check.

**Did it reduce code?** No, it moved code. `git diff --numstat`: `reactive.timer` +15/−7, `reactive.circles` +31/−7 (docstrings included); the runner is 98 non-blank lines and `reactive.flight-async` 87. What it bought is checkable lifetime: whether a timer runs or a dialog is open is a function of state, and owner death and stale completions are handled in one place instead of in each handler. This is not yet a case for a cljn-qt API (finding 5). `cljn-qt.task` already covers owner cancellation for background work. The runner's other parts (spec diffing, the journal) would need a user outside these examples first. A real async booking would use `task/start!` with `:owner`, and its `:on-done` would call `deliver!`. The simulated one uses a delayed `qt/later!`, so stale completions are tested without threads.

Writing these checks surfaced a library bug, now fixed in `kernel.hpp`. `qt/later!` with a delay used `QTimer::singleShot`, whose timer is a child of the event dispatcher. If one was still pending, or not yet deleted, when the loop stopped, Qt destroyed it in thread cleanup at exit, after the JIT code of its slot was gone: a segfault after a passing check. Delayed jobs now use an unparented single-shot `QTimer` that deletes itself after firing. One still pending at exit is leaked, not destroyed.

## No render triggers a render

Context: #3 leftover, Willow's third check; [`checks.render-cascade`](../checks/render_cascade.jank).

For each mounted 7GUIs example, the check applies inputs one at a time (typing, clicks, a slider drag, combo and checkbox changes) and lets the event loop settle twice. An input may cause at most one render, and the second settle must cause none. This makes the mounted convention "render must not write state" testable, including the indirect case: a render's `setValue` emits a signal whose `:on` handler swaps the atom. All five render once per input. Timer's Reset renders 0 times, because its `QTimer` is stopped for the check and elapsed is already 0. The resize dialog and the switch moved to `examples/experimental` with their own copy of this check. There, the unguarded resize dialog (`mounted.resize` with `guard?` false) is the negative control: 2, 3, 1 and 4 renders per input, so the check fails.

## Handler cost on high-frequency input

Context: #3, Willow; [`checks.handler-cost`](../checks/handler_cost.jank).

Counts are taken by wrapping domain vars. Each var is called once first, because of [issue 6](../../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var). Events are sent synchronously in one burst between two event-loop turns. Times are offscreen and JIT, from one machine and two runs.

| 1000 events | domain calls | paint requests | paints | renders | dispatch |
|---|---|---|---|---|---|
| Circle drag, `handles` | 1000 `hover`, 0 `nearest` | 1000 | 1 | – | 556–592 ms |
| Circle drag, `reactive` | 1000 `step` + `hover` | 1000 | 1 | – | 420–480 ms |
| Circle hover, `handles` | 1000 `hover` + 1000 `nearest` | 1000 | 1 | – | 295–318 ms |
| Circle hover, `reactive` | 1000 `step`, `hover`, `nearest` | 1000 | 1 | – | 432–463 ms |
| Timer wakeups, `reactive`, fake clock, one burst | 1000 `step` + `tick`, 1 `label` | – | – | 1 | 3–4 ms |
| Timer, real `QTimer` at 1 ms for 1 s, `handles` | ~1000 `tick` + `label` | – | – | – | – |
| same, `mounted` | ~1000 `tick` + `label` | – | – | ~1000 | – |
| same, `reactive` | ~1000 `step` + `tick` + `label` | – | – | ~1000 | – |

Where the time goes, for 1000 hover moves:

| | Time |
|---|---|
| Paint widget without a handler | 1 ms |
| A no-op `qt/on-event!` handler | 304–312 ms |
| `handles.circles` | 318–322 ms |
| The domain alone, same paths | 2–4 ms |

Building cljn-qt's event map accounts for about 280 of those ms; 120 of it is `kebab` on the event type name.

**Fixed in the library** (`cljn-qt-sas.4`). `qt/event-map` now caches the keyword per event type and per key name (`c/kebab-keyword`) and builds the map in one pass. The maps are unchanged (`smoke_test`, and equal to the old implementation on mouse, wheel, key, resize, bare and unknown events). One run after the change: a no-op handler takes 7 ms per 1000 hover moves, against 281 ms in the same session before. `handles.circles` hover dispatch takes 12 ms, against 311 ms. Drag dispatch is 292 ms (`handles`) and 131–165 ms (`reactive`). The tables above are the measurements from before the fix.

What this shows:
- **Domain work is per event and cheap.** A drag doesn't hit-test, because the dragged circle stays selected. A hover hit-tests the three circles once.
- **Painting is already coalesced by Qt.** 1000 `update()` requests give one paint. The control that draws inside the handler shows 1001 draws.
- **`mount!` coalesces renders per event-loop turn**, so a burst of 1000 Timer wakeups renders once and computes the label once. A real 1 ms `QTimer` puts every timeout in its own turn, so each tick renders. That is about 1000 renders a second, which this window keeps up with. The real timer runs at 100 ms.
- **The dominant per-event cost was the cljn-qt event bridge**, about 0.3 ms per event, not handlers or the domain. At a typical 1000 Hz mouse that's about 30 % of a core while moving. It was a library finding (finding 10), not a reason for example-level throttling, and is now fixed (see above).

So no throttling or coalescing was added, and no API: nothing measured here exceeds a frame budget because of handler or domain work.

## Invalid-date fade

Context: #3, the optional animation consumer; [`reactive.flight-fade`](../reactive/flight_fade.jank), [`checks.flight-fade`](../checks/flight_fade.jank).

This uses `mounted.flight`'s view with the invalid style removed. Each invalid date field gets an effect `{:kind :fade :field k}`, derived from state like Timer's ticker and Circle Drawer's dialog. The fade is a `QVariantAnimation` parented to the window; its value sets the field's background alpha. Stopping it, because the date became valid or the window closed, destroys the animation and clears the style.

With `(fade-kind :manual)` the animation isn't started. The check moves it through the writable `currentTime` (0, 150 and 300 ms give alpha 0, 128 and 255), as Timer replay feeds its own times.
- Another invalid edit renders but keeps the same effect and alpha, because `mount!` writes only changed props.
- A valid date destroys the animation and clears the style.
- Closing mid-fade stops it, so it isn't leaked.
- One run on the real clock reaches full alpha.
- A stop fn that doesn't destroy the animation is caught.

Two findings:
- `QVariantAnimation` is not in cljn-qt's class list, so the example registers it with `jqt::register_class`.
- Integer start and end values written from jank used to become `qlonglong` variants. `QVariantAnimation` has no interpolator for those, so `currentValue` stayed invalid and `valueChanged` never fired, without any error. This is fixed in the library: `jqt::to_variant` now gives `int` when the value fits, as PySide does, and is covered by `convert-test`. The fade now animates alpha from 0 to 255 directly.

On a running animation, `setCurrentTime` is overridden by the next frame. That is why the check uses the manual clock rather than steering a started animation.
