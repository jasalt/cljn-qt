# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks](https://eugenkiss.github.io/7guis/tasks), not seven different widget sets. All seven tasks run in the `handles/` style. Counter, Temperature Converter, Flight Booker, Timer and CRUD also run in the `mounted/` style. Circle Drawer and Cells don't have mounted versions yet ([see why](#not-implemented-yet)). Five tasks also have a `reactive/` experiment. These are not a third style: each one changes a single propagation decision in a `handles/` or `mounted/` baseline. Counter and Temperature Converter [deliberately don't have one](#reactive-experiments).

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
| [`reactive/`](reactive) | One experiment per task, each a variation of a named baseline rather than a shared library. Timer and CRUD vary `mounted/`; Circle Drawer and Cells vary `handles/` and reuse its widgets; Flight sits between the two. See [Reactive experiments](#reactive-experiments). |
| [`support/`](support) | Effects shared across styles, so no style imports another: the steady clock used by every Timer. Also the seeded command generator and trace shrinking used by the trace checks. |
| [`bench/`](bench) | Measurements run by hand, not checks: [`bench.cells`](bench/cells.jank) times and counts a full-sheet Cells edit. |
| [`checks/`](checks) | Offscreen checks. [`checks.user`](checks/user.jank) types, clicks, drags, sends mouse and key events, runs timed steps and attaches a fatal `QAbstractItemModelTester` to a model. Each GUI check runs the same steps against every approach, plus the steps that distinguish a reactive experiment. [`checks.crud-trace`](checks/crud_trace.jank) replays seeded command traces against a pure oracle. |

## Implementation handoff

[#1](https://github.com/jasalt/cljn-qt/issues/1) and steps 1–2 of [#2](https://github.com/jasalt/cljn-qt/issues/2) are done: see [CRUD traces](#task-notes) and [Cells oracle](#task-notes). The pull-based Cells variant (#2 step 3) is a separate decision. It needs a table model, which is [#4](https://github.com/jasalt/cljn-qt/issues/4). Next is [#9: drag circles as one undoable gesture](https://github.com/jasalt/cljn-qt/issues/9). [`support.trace`](support/trace.jank) has the seeded generator and shrinking for its command traces.

**After #9:** → #3 → #4 → #5 → #10 → #6. [Reviewed order and scope](research-proposal.md#suggested-order) and [tracker #8](https://github.com/jasalt/cljn-qt/issues/8) give the later acceptance criteria; #7 is parked. [Reactive reading](reactive-reading.md) explains the experiments already built. The [first](research-proposal.md) and [second](research-proposal-2.md) proposals preserve alternatives and review decisions; their original recommendations are not additional backlog items. [Literature](literature.md) is the evidence record.

## Task notes

**Counter.** `handles/` writes the field in the click handler. `mounted/` only increments; three clicks before a render yield `3` in **one** render because each occurrence is folded into the atom. A boolean or "latest event" signal would miss clicks. This is REScala's `fold` over an event.

**Temperature Converter: who owns the text?** In `handles/`, Qt owns both strings. A `:text-edited` handler converts valid input and sets **only the other field**. It doesn't listen to `:text-changed`: a programmatic write must not become a fresh edit and round-trip the user's `100.00` to `100`. In `mounted/`, an edit updates one atom containing both strings. [`domain.temperature/edit`](domain/temperature.jank) keeps incomplete text such as `-`, and the other field retains its last good value. Converted values show up to six decimals without trailing zeros: one decimal turned 0.01 °C into `32` °F and back into `0`, while six keep `0.01` and hide floating-point noise.

**Flight Booker.** `handles/` has no state outside the widgets. A `refresh!` reads the three inputs back into a domain map and reapplies `flight/status`. Every signal path must remember to call it. `mounted/` derives `:enabled` and the invalid style in the view, so it cannot forget one. The view can't describe combo items, so both add them once through `native/with`.

**Timer.** A `QTimer` timeout is a wakeup, not a measured interval. All versions sample `std::chrono::steady_clock` (not `jank.runtime.current_time`, which is the adjustable system clock on libstdc++), so the gauge stays correct under a busy event loop. (Compilation delayed the first tick by over 3 s in the check.) The timer is parented to the window, so destroying the window stops it. In `mounted/` the timer is an effect *beside* the view, not a node in it: a `QTimer` child in a layout description would not mean anything.

**CRUD.** The selection is a person id, not a row index. The check uses two people with the same surname under a filter to catch row/id confusion. Filtering the selected person away clears the selection, so Update/Delete can't act on an invisible row. `handles/` lays out once with `ui/build`, then refills a `QListWidget`. Repopulating needs `blockSignals`, or Qt's own `currentRowChanged` reads as a user selection. `mounted/` uses a `QListView` and `cljn-qt.model`. Item views are not reconciled children, so an atom watch resets the model and restores the current row. A `syncing` flag separates that from a user selection: the same issue, in a different place.

**CRUD traces** ([`checks.crud-trace`](checks/crud_trace.jank)). A trace is a scripted prefix plus 40 seeded create/update/delete/filter/select commands. `select` names a record id, resolved to its visible row when replayed. The prefix covers duplicate surnames, deleting the row before the selection, selecting a deleted record and a surname edit that leaves the filter. After **each** command, all three GUIs are compared with an oracle built from `domain.crud` alone, not with each other. The comparison covers visible rows, current row, form text, and Update/Delete enabled iff a visible record is selected. A command the GUI offers no way to do (unlisted record, disabled button) counts as *blocked*. The oracle must predict the block, and the GUI must not act on another record instead. The two model-backed lists run under a fatal `QAbstractItemModelTester`. Their notifications must cover each projection change, and redundant valid notifications are counted separately (0 in the fixed seeds). On a failure the check prints the seed, step and diff, and a trace shortened by dropping single commands. Before acceptance, a wrong-row `changed!` was injected into `reactive.crud`. It failed at seed 1, step 3 and shrank to *create, select, update*. A remove without notifications failed `checks.crud`, and a removal announced for one row while two left aborted under the tester (exit 134). The check also verifies that two mutants, one dropping notifications and one notifying the wrong row, are caught. An update to a person outside the filter can't be selected through the GUI, so the row-diff fixture checks that it emits nothing. The tester isn't attached to `handles/`' `QListWidget`: its internal model emits `modelReset` from its own destructor, and the tester crashes probing it.

**Circle Drawer** (`handles/` and `reactive/`). The canvas is a `cljn-qt.paint` widget. Input arrives through `qt/on-event!`, the menu is a native `QMenu`, and the diameter dialog is built with `ui/build`. Undo comes from persistent data: [`domain.circles`](domain/circles.jank) keeps the history as a vector of circle vectors. The dialog previews a diameter outside the history and commits once when it closes. The check drags the slider twice and requires a single undo to restore the original circle. Undo and Redo are disabled while a preview is open. The selection is derived from the last pointer position, so leaving the canvas, undo and redo can't leave a removed or distant circle gray. The paint API has no ellipse or fill command, so circles are 48-segment polylines and the selection fill is a thick ring.

**Cells** (`handles.cells` and `reactive.cells`). A `QTableWidget` shows values. Double-click swaps in the formula and opens Qt's editor; Escape restores the value through the delegate's `closeEditor`. On commit, [`domain.cells/edit`](domain/cells.jank) rewires dependencies and returns the cells whose values changed. Only those cells are rewritten, with signals blocked. The domain check shows that its breadth-first propagation is **not glitch-free**: in a diamond, one cell is evaluated twice and sees an old input once. That intermediate value never reaches Qt, because the table receives only the final sheet.

**Cells oracle** ([`checks.cells-oracle`](checks/cells_oracle.jank)). A formula is parsed once when edited and stored under `:parsed`; propagation evaluates the stored expression. `domain.cells/recompute-all` evaluates a whole sheet from formulas alone in dependency order. Forty seeded sequences of 30 edits run in a 3×3 corner, so references, ranges, cycles, errors and `mod`/`div` by zero are frequent. After each edit, `edit` and `edit-ordered` must hold the recomputed values, and `:changed` must be exactly the cells whose value changed. Which cell of a cycle shows `#cycle` depends on edit order. The oracle therefore takes the refused cells from the sheet and requires each one to close a cycle under the formulas in force, and no cycle to remain without a refused cell. The oracle found a real bug: a refused formula stayed refused after its cycle was broken, so `A0 = B0`, `B0 = A0`, `A0 = 5` left B0 as `#cycle` until it was edited again. An edit now rewires refused cells whose cycle it broke. An injected bug that skips cells with two inputs in `edit-ordered` failed at seed 2 and shrank to four edits. Over the 1200 seeded edits, `edit` evaluated 1847 cells in total, while the sheets held 7554 non-empty cells summed over edits. [Bock et al.](literature.md)' minimal cost is that evaluation count, since the formulas have no `IF`.

Full-sheet edit ([`bench.cells`](bench/cells.jank), JIT, best of three; 26×100 formula chains from A0, so all 2600 cells change):

| | Parses per edit | `edit` | `edit-ordered` |
|---|---|---|---|
| Before (re-parse on evaluation) | 2600 | 141 ms | 154 ms |
| After (`:parsed`) | 1 | 36–41 ms | 39–42 ms |
| `recompute-all` (parses every cell) | 2600 | 173–177 ms | |

Parsing all 2599 formulas alone takes about 111 ms. With parsing removed, the two propagation orders are within noise of each other on this chain sheet. A push/pull timing would now compare evaluation strategies rather than parse caching.

## Reactive experiments

Each `reactive.*` namespace reuses the domain and, where possible, the baseline's widgets, so the diff is the propagation strategy. Each check targets the interaction that distinguishes it.

| Task | Baseline | Experiment | What the check shows |
|---|---|---|---|
| Timer | `mounted.timer` | A pure `step` folds timestamped `tick`/`reset`/`duration` inputs. Reset and slider edits sample the clock too, not only timeouts. | A reset between two ticks counts only time after the reset; raising the duration after a pause doesn't charge for the pause. The same inputs replay through `step` and through the controls, without sleeping ([`checks.timer-replay`](checks/timer_replay.jank)). |
| Flight Booker | `mounted.flight` (state) and `handles.flight` (writes) | State is an atom as in `mounted/`, but there is no view function: widgets are built once, as in `handles/`. Each edit derives `flight/status` from one snapshot and writes only the properties whose value changed. Book is an occurrence that samples the snapshot, not a binding. | Switching from a valid return trip to one-way and booking in the same turn books a one-way flight. **All three versions pass this**, so the bindings add nothing to booking correctness; only the bindings variant also counts one booking per click, because only it accepts a submit function. 41 lines against 33 mounted and 31 handles: **no gain** over `mounted.flight`, whose view already derives every property. A property-binding API isn't justified by this task. |
| Circle Drawer | `handles.circles` | Mouse, menu, dialog and button events become commands such as `[:menu x y]` or `[:preview d]`; a pure `step` folds them into the history. Painting, the menu and the dialog stay Qt effects. The dialog is shared with `handles/`. | The menu target is a circle id captured when the menu opens, so hovering another circle before *Adjust* doesn't retarget it. Two previews undo as one step; closing unchanged adds no history. The same command trace runs without Qt. |
| CRUD | `mounted.crud` | The mounted form, with the model reset replaced by `insert!`/`remove!`/`changed!` calls. Rows are matched by person id, so no list order is assumed. If people present before and after swap places, it falls back to a reset, because the model API has no row moves. | Editing a first name emits one `dataChanged` for that row and keeps the selected id. Changing the surname out of the filter emits one removal and clears the selection. No `modelReset` is emitted. A direct check covers unsorted rows, a mixed insert/remove/change and the reorder fallback. The gain is that views keep their selection and scroll position, not speed: each step copies the row vector and emits its own signal, so changing n rows costs O(n²) copying and n notifications, where a reset is one. This hasn't been measured. |
| Cells | `handles.cells` | The same editor with `domain.cells/edit-ordered`: plan the affected cells in dependency order, evaluate a formula only if an input changed, publish after the turn. | On an unequal-path diamond, the join runs once, after both branches; the breadth-first baseline runs it twice. Both reach the same sheet. The ordered pass traverses every reachable edge to plan, even where an unchanged value would stop the baseline early. |

**Skipped on purpose:**

- **Counter.** One input, one output, no derived graph. `mounted.counter` already folds clicks into an atom, and its check shows three clicks before a render count three. A signal version would restate that fold.
- **Temperature Converter as a cycle.** With two fields, `:text-edited` already marks the field the user owns, so a conversion never echoes back and `100.00` stays as typed. Provenance or [RIVar-style](reactive-reading.md#glitches-and-cycles-two-different-problems) cyclic assignment would solve a problem this task doesn't have; it needs an example with three or more mutually constrained values.
- **Another Timer or Cells variant.** The timestamped fold and the ordered pass answer the questions those tasks raise. Distributed glitch freedom has no counterpart in a single-process GUI.
- **Mounted Circle Drawer and Cells.** See [Not implemented yet](#not-implemented-yet).

## What the papers change about the design

See also [Choosing semantics for a reactive 7GUIs variant](reactive-reading.md) for the follow-up reading behind the [reactive experiments](#reactive-experiments). [Literature for the 7GUIs research](literature.md) lists the wider literature scan (multi-way constraints, stateful testing, interaction state machines, live state migration) and what each paper changes in the [research proposal](research-proposal.md).

- **[Kiss, *Comparison of Object-Oriented and Functional Programming for GUI Development*](https://github.com/7guis/7guis/blob/master/thesis.pdf), §§3.3–3.9.** Keep the awkward interactions: a date field must admit invalid text, and a dozen slider moves in Circle Drawer are one undo step. Compare how easily a reader can find a dependency and change it, not just line counts.
- **[Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4.** Decide ownership per *property*, not per widget. Application-owned values are derived: gauge, enabled, styles. Toolkit-owned values are observed: list selection, table edits. For shared properties such as editable text, merge user and application updates by listening to user-originated signals (`:text-edited`, `cellChanged` with blocked writes). Cursor, focus and scroll stay in Qt. Subscriptions live as long as their widgets: timers and menus are parented, models are parented to the window, and `ui/unmount!` destroys the tree.
- **[Salvaneschi, Hintz & Mezini, *REScala*](https://dl.acm.org/doi/epdf/10.1145/2577080.2577083), §§3–5.** A Qt "signal" is a discrete occurrence; a REScala signal is a value that can be sampled. Counter folds occurrences. Book samples the dates *on click* and does not book whenever they change. A changed-cell set drives incremental table writes. REScala's height-ordered propagation prevents glitches, but atom watches plus coalesced renders are not that guarantee. Here, related outputs are computed from one immutable snapshot and effects are published after the transition.

## Findings for cljn-qt

Measured with the examples here. Line counts are non-blank, non-comment lines per file, namespace docstring included, `domain/` and `support/` excluded: Counter 13/17 (handles/mounted), Temperature 15/18, Flight 31/33, Timer 31/33, CRUD 65/80. On these small tasks, the mounted versions are not shorter. Their gain is that derived properties cannot be left stale, while user-owned state at the Qt boundary still needs explicit care.

1. **Fixed: subclass properties shadowed by base declarations.** `(qt/set! dialog :modal true)` threw "read-only": `QWidget` declares a read-only `modal` and `QDialog` redeclares it writable, but reflection kept the first declaration. `core.jank` now keeps the last, as Qt does; `smoke_test` covers it.
2. **Item population is the main gap.** Combo items, list items and table cells all need `native/with` or a `cpp/raw` helper. CRUD's mounted list needs an example-specific watch, a model and a re-entrancy flag. A declarative `:items` prop for combos and lists, plus a table model (`cljn-qt.model` is list-only), would remove most native code here.
3. **Non-QObject handles.** `QTableWidgetItem` is not a `QObject`, so it has no id; Cells needs about 20 lines of C++ to read and write cell text. A table model would avoid items altogether.
4. **Quiet writes.** `qt/set-quiet!` covers properties, but repopulating a list (`clear`, `addItems`, `setCurrentRow`) needs a `blockSignals` around several native calls. A `(qt/quietly id f)` would make the intent explicit.
5. **Effects beside a mount.** Mounted Timer and CRUD attach a `QTimer` or model to `ui/root` themselves, outside the view. A mount option for owned effects with cleanup, or keyed non-widget children, would make the ownership explicit.
6. **Painting.** Circle Drawer needs ellipses and fills; polylines approximate them.
7. **Slots.** Starting a `QTimer` needs `native/with` and `cpp/.start`. Reflection reaches properties and signals, not slots. A `qt/invoke!` for slots and `Q_INVOKABLE`s would cover the remaining common no-argument calls (`start`, `close`, `selectAll`).
8. **Testing.** User-level input helpers ([`checks/user.jank`](checks/user.jank)) belong in the library's test support. Qt 6 delegates commit on Return through a queued call, so a synchronous check must process events after the key press. `type!` replaces a field's text in one edit; `keys!` sends one key press per character at the cursor, which the Temperature check uses to show that a mounted render keeps the cursor and that every prefix (`-`, `-4`) is handled.

## Not implemented yet

- **Mounted Circle Drawer and Cells.** In both, most of the state is in a non-child Qt object: the canvas painting and menu, or table items. A mounted version would mostly duplicate `handles/` around a `ui/mount!` shell without better table-item and mount-owned effect support (the existing list model does not cover either task) (findings 2, 3 and 5).
- **A general signals/events library.** The `reactive/` experiments are deliberately separate and example-local. None needed `hold`/`snapshot` adapters, and none of them shrank the wiring enough to justify one. The likeliest API candidates are a fold-commands pattern for windows with modal sub-interactions, and a row-move operation for `cljn-qt.model` (insert/remove/change notifications already exist; see #4). Representing the count with an atom does not require REScala.
- `defclass :generated` widgets, `:moc` objects and the `:runtime` backend are alternatives for virtual overrides and Qt-visible properties. None of the tasks needs them yet.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
