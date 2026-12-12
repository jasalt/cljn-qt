# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks](https://eugenkiss.github.io/7guis/tasks), not seven different widget sets. All seven tasks run in the `handles/` style. Counter, Temperature Converter, Flight Booker, Timer and CRUD also run in the `mounted/` style. Circle Drawer and Cells don't have mounted versions yet ([see why](#not-implemented-yet)).

From the repository root, with the `../clojurenative` checkout:

```sh
devenv shell
examples/7guis/run                       # list the runnable namespaces
examples/7guis/run handles.cells
examples/7guis/run mounted.crud
examples/7guis/run checks                # every check, offscreen
```

The local runner uses JIT and adds this directory to the module path. It doesn't change the repository's `./run` AOT or `./dev` nREPL launchers. The first start of each namespace compiles for some seconds.

| Directory | Contents |
|---|---|
| [`domain/`](domain) | Task semantics without Qt: conversion, date validation, timer arithmetic, filtering, undo history, formula parsing and propagation. Both approaches use it, so their differences are wiring only. |
| [`handles/`](handles) | Imperative: `qt/make` (or `ui/build` once for a static layout), `qt/on!`, `qt/set!`. Widgets, or an atom beside them, hold state; handlers write whichever widgets change. |
| [`mounted/`](mounted) | Reconciled: one atom per window, a view function of it, `ui/mount! … {:watch [state]}`. Handlers only update the atom. |
| [`checks/`](checks) | Offscreen checks. [`checks.user`](checks/user.jank) types, clicks, drags, sends mouse and key events and runs timed steps. Each GUI check runs the same steps against every approach. |

## Task notes

**Counter.** `handles/` writes the field in the click handler. `mounted/` only increments; three clicks before a render yield `3` in **one** render because each occurrence is folded into the atom. A boolean or "latest event" signal would miss clicks. This is REScala's `fold` over an event.

**Temperature Converter: who owns the text?** In `handles/`, Qt owns both strings. A `:text-edited` handler converts valid input and sets **only the other field**. It doesn't listen to `:text-changed`: a programmatic write must not become a fresh edit and round-trip the user's `100.00` to `100`. In `mounted/`, an edit updates one atom containing both strings. [`domain.temperature/edit`](domain/temperature.jank) keeps incomplete text such as `-`, and the other field retains its last good value.

**Flight Booker.** `handles/` has no state outside the widgets. A `refresh!` reads the three inputs back into a domain map and reapplies `flight/status`. Every signal path must remember to call it. `mounted/` derives `:enabled` and the invalid style in the view, so it cannot forget one. The view can't describe combo items, so both add them once through `native/with`.

**Timer.** A `QTimer` timeout is a wakeup, not a measured interval. Both versions sample a monotonic clock, so the gauge stays correct under a busy event loop. (Compilation delayed the first tick by over 3 s in the check.) The timer is parented to the window, so destroying the window stops it. In `mounted/` the timer is an effect *beside* the view, not a node in it: a `QTimer` child in a layout description would not mean anything.

**Timestamped Timer experiment.** Run `examples/7guis/run reactive.timer` or `QT_QPA_PLATFORM=offscreen examples/7guis/run checks.timer-replay`. Unlike the baselines, this variant samples a steady clock on reset and duration changes as well as on timeout. A pure step accounts for the preceding interval under the old settings. The check replays the same inputs through the step and the mounted controls without sleeping.

**CRUD.** The selection is a person id, not a row index. The check uses two people with the same surname under a filter to catch row/id confusion. Filtering the selected person away clears the selection, so Update/Delete can't act on an invisible row. `handles/` lays out once with `ui/build`, then refills a `QListWidget`. Repopulating needs `blockSignals`, or Qt's own `currentRowChanged` reads as a user selection. `mounted/` uses a `QListView` and `cljn-qt.model`. Item views are not reconciled children, so an atom watch resets the model and restores the current row. A `syncing` flag separates that from a user selection: the same issue, in a different place.

**Circle Drawer** (`handles/` only). The canvas is a `cljn-qt.paint` widget. Input arrives through `qt/on-event!`, the menu is a native `QMenu`, and the diameter dialog is built with `ui/build`. Undo comes from persistent data: [`domain.circles`](domain/circles.jank) keeps the history as a vector of circle vectors. The dialog previews a diameter outside the history and commits once when it closes. The check drags the slider twice and requires a single undo to restore the original circle. Undo and Redo are disabled while a preview is open. The paint API has no ellipse or fill command, so circles are 48-segment polylines and the selection fill is a thick ring.

**Cells** (`handles.cells` and `reactive.cells`). A `QTableWidget` shows values. Double-click swaps in the formula and opens Qt's editor; Escape restores the value through the delegate's `closeEditor`. On commit, [`domain.cells/edit`](domain/cells.jank) rewires dependencies and returns the cells whose values changed. Only those cells are rewritten, with signals blocked. The domain check shows that its breadth-first propagation is **not glitch-free**: in a diamond, one cell is evaluated twice and sees an old input once. That intermediate value never reaches Qt, because the table receives only the final sheet. Run `examples/7guis/run reactive.cells` to compare a dependency-ordered pass in the same editor. It walks the reachable user edges to plan the turn, then evaluates a formula only if an input changed. On the unequal-path diamond, the join runs once, after both branches, with the same final sheet. The tradeoff is that it traverses reachable edges even where an unchanged value stops evaluation early.

## What the papers change about the design

See also [Choosing semantics for a reactive 7GUIs variant](reactive-reading.md) for the follow-up reading and proposed Timer and Cells comparisons.

- **[Kiss, *Comparison of Object-Oriented and Functional Programming for GUI Development*](https://github.com/7guis/7guis/blob/master/thesis.pdf), §§3.3–3.9.** Keep the awkward interactions: a date field must admit invalid text, and a dozen slider moves in Circle Drawer are one undo step. Compare how easily a reader can find a dependency and change it, not just line counts.
- **[Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4.** Decide ownership per *property*, not per widget. Application-owned values are derived: gauge, enabled, styles. Toolkit-owned values are observed: list selection, table edits. For shared properties such as editable text, merge user and application updates by listening to user-originated signals (`:text-edited`, `cellChanged` with blocked writes). Cursor, focus and scroll stay in Qt. Subscriptions live as long as their widgets: timers and menus are parented, models are parented to the window, and `ui/unmount!` destroys the tree.
- **[Salvaneschi, Hintz & Mezini, *REScala*](https://dl.acm.org/doi/epdf/10.1145/2577080.2577083), §§3–5.** A Qt "signal" is a discrete occurrence; a REScala signal is a value that can be sampled. Counter folds occurrences. Book samples the dates *on click* and does not book whenever they change. A changed-cell set drives incremental table writes. REScala's height-ordered propagation prevents glitches, but atom watches plus coalesced renders are not that guarantee. Here, related outputs are computed from one immutable snapshot and effects are published after the transition.

## Findings for cljn-qt

Measured with the examples here. Line counts exclude `domain/`: Counter 15/20 (handles/mounted), Temperature 17/22, Flight 34/38, Timer 36/36, CRUD 69/87. On these small tasks, the mounted versions are not shorter. Their gain is that derived properties cannot be left stale, while user-owned state at the Qt boundary still needs explicit care.

1. **Fixed: subclass properties shadowed by base declarations.** `(qt/set! dialog :modal true)` threw "read-only": `QWidget` declares a read-only `modal` and `QDialog` redeclares it writable, but reflection kept the first declaration. `core.jank` now keeps the last, as Qt does; `smoke_test` covers it.
2. **Item population is the main gap.** Combo items, list items and table cells all need `native/with` or a `cpp/raw` helper. CRUD's mounted list needs a hand-written watch, a model and a re-entrancy flag. A declarative `:items` prop for combos and lists, plus a table model (`cljn-qt.model` is list-only), would remove most native code here.
3. **Non-QObject handles.** `QTableWidgetItem` is not a `QObject`, so it has no id; Cells needs about 20 lines of C++ to read and write cell text. A table model would avoid items altogether.
4. **Quiet writes.** `qt/set-quiet!` covers properties, but repopulating a list (`clear`, `addItems`, `setCurrentRow`) needs a `blockSignals` around several native calls. A `(qt/quietly id f)` would make the intent explicit.
5. **Effects beside a mount.** Mounted Timer and CRUD attach a `QTimer` or model to `ui/root` by hand. A mount option for owned effects with cleanup, or keyed non-widget children, would make the ownership explicit.
6. **Painting.** Circle Drawer needs ellipses and fills; polylines approximate them.
7. **Slots.** Starting a `QTimer` needs `native/with` and `cpp/.start`. Reflection reaches properties and signals, not slots. A `qt/invoke!` for slots and `Q_INVOKABLE`s would cover the remaining common no-argument calls (`start`, `close`, `selectAll`).
8. **Testing.** User-level input helpers ([`checks/user.jank`](checks/user.jank)) belong in the library's test support. Qt 6 delegates commit on Return through a queued call, so a synchronous check must process events after the key press.

## Not implemented yet

- **Mounted Circle Drawer and Cells.** In both, most of the state is in a non-child Qt object: the canvas painting and menu, or table items. A mounted version would mostly duplicate `handles/` around a `ui/mount!` shell until items, models and owned effects exist (findings 2, 3 and 5).
- **A general signals/events library.** The `reactive/` examples test a timestamped fold and dependency-ordered formula updates separately; they do not implement general `hold`/`snapshot` adapters or distributed propagation. Representing the count with an atom does not require REScala.
- `defclass :generated` widgets, `:moc` objects and the `:runtime` backend are alternatives for virtual overrides and Qt-visible properties. None of the tasks needs them yet.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
