# Effects, render discipline and event cost

Owned effects (#3), the "no render triggers a render" check, handler cost on high-frequency input, and the animation consumer.

## Owned effects

Code: [`support.effects`](../support/effects.jank), [`checks.flight-async`](../checks/flight_async.jank).

A window derives the effects it wants from its state as `{key spec}`, like an Elm subscription. The runner diffs that map after each change: it starts new keys, restarts changed ones and stops removed ones. Effects are keyed `[owner key]` and stop when the owner is destroyed. A completion is delivered only while its effect is current and its owner alive; otherwise it's dropped and counted.

| Consumer | Effect |
|---|---|
| `reactive.timer` | `:ticker` exists only while `elapsed < duration` |
| `reactive.circles` | `:dialog` exists only while a diameter is previewed |
| [`reactive.flight-async`](../reactive/flight_async.jank) | a simulated 400 ms booking. A second click is refused, a date edit abandons the request, and a stale reply is ignored |

The booking is *external*: the runner records its id in a journal, so replaying a window's command log sends no new request (at most once per journal). Checks cover stale replies, closing before the reply, and two windows on one runner. Each of four injected runner bugs fails its matching check.

**Did it reduce code?** No, it moved code (`reactive.timer` +15/−7, `reactive.circles` +31/−7, runner 98 lines). What it bought is checkable lifetime: whether a timer runs is a function of state, and owner death is handled in one place. **Decision:** the runner stays example-local until a user outside these examples needs it. `cljn-qt.task` already covers owner cancellation for background work.

These checks also found a library crash: a delayed `qt/later!` still pending at exit was destroyed after its JIT code was gone. Delayed jobs now use a self-deleting, unparented `QTimer`.

## No render triggers a render

Code: [`checks.render-cascade`](../checks/render_cascade.jank), after Willow.

For each mounted example, the check applies one input at a time and lets the event loop settle twice. An input may cause at most one render, and the second settle must cause none. This catches the indirect case too: a render's `setValue` emitting a signal whose handler swaps the atom. All five mounted tasks render once per input. The negative control (unguarded `mounted.resize`, in `experimental/constraints`) renders 1–4 times per input and fails.

## Handler cost on high-frequency input

Code: [`checks.handler-cost`](../checks/handler_cost.jank), after Willow.

Does a 1000-event burst need throttling? Counts come from wrapping domain vars. Times are offscreen JIT.

| 1000 hover moves | Before `cljn-qt-sas.4` | After |
|---|---|---|
| Paint widget, no handler | 1 ms | – |
| No-op `qt/on-event!` handler | 304–312 ms | 7 ms |
| `handles.circles` hover | 318–322 ms | 12 ms |
| Domain work alone | 2–4 ms | – |

What this shows:
- Domain work per event is about 3 µs.
- Qt coalesces 1000 `update()` calls into one paint.
- `mount!` coalesces 1000 timer wakeups in one turn into one render.
- The cost was the event bridge: about 0.3 ms per event to build the event map, 120 ms of it `kebab` on the type name. Caching the keywords fixed it in the library.

**Decision:** no example-level throttling and no API. Nothing measured exceeds a frame budget because of handler or domain work.

## Invalid-date fade

Code: [`reactive.flight-fade`](../reactive/flight_fade.jank), [`checks.flight-fade`](../checks/flight_fade.jank).

Each invalid date field derives a `{:kind :fade}` effect: a `QVariantAnimation` whose value sets the background alpha. A valid date or a closed window destroys it and clears the style. The check drives it through `currentTime` with a manual clock, because a running animation overrides `setCurrentTime` on its next frame. Another invalid edit keeps the same effect and alpha, since `mount!` writes only changed props.

Two library findings:
- `QVariantAnimation` isn't in the `qt/make` class list, so the example constructs it with `native/defctor` and `native/make`.
- Integer variants used to become `qlonglong`, which `QVariantAnimation` can't interpolate, so the animation silently didn't run. `jqt::to_variant` now gives `int` when the value fits, as PySide does.
