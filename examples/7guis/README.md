# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks](https://eugenkiss.github.io/7guis/tasks), not seven different widget sets. All seven tasks run in the `handles/` style; Counter, Temperature Converter, Flight Booker, Timer and CRUD also run in the `mounted/` style. Five tasks have a `reactive/` experiment that changes one propagation decision in a baseline, and Cells also has a pull-based version.

Examples that aren't one of the seven tasks live in [`examples/experimental`](../experimental/README.md).

## Run

From the repository root, with the `../clojurenative` checkout:

```sh
devenv shell
examples/7guis/run                       # list the runnable namespaces
examples/7guis/run handles.cells
examples/7guis/run mounted.crud
examples/7guis/run checks                # routine regression checks, offscreen
examples/7guis/run checks-all            # every check, offscreen
QT_QPA_PLATFORM=offscreen examples/7guis/run checks.flight-async  # one feature
```

`checks` runs four namespaces: `domain-check` (conversion, booking, timer and CRUD rules), `cells-check` (formula propagation and history), `crud` (Qt model and selection updates in three implementations) and `circles` (mouse input, dialog lifetime and undo). Add the namespace for the feature being changed. `checks-all` runs every check, including seeded traces, live revisions and negative controls; use it after cross-cutting changes. New checks join `checks-all` automatically.

The runner uses JIT and adds this directory to the module path; it doesn't affect the repository's `./run` or `./dev`. Each namespace compiles for some seconds on first start.

## Layout

| Directory | Contents |
|---|---|
| [`domain/`](domain) | Task semantics without Qt. Every style uses it, so styles differ in wiring only. |
| [`handles/`](handles) | Imperative: `qt/make` or `ui/build`, `qt/on!`, `qt/set!`. Widgets, or an atom beside them, hold state. |
| [`mounted/`](mounted) | Reconciled: one atom per window, a view function of it, `ui/mount! … {:watch [state]}`. Handlers only update the atom. |
| [`reactive/`](reactive) | One experiment per task, each a variation of a named baseline. See [reactive experiments](notes/reactive.md). |
| [`pull/`](pull) | `pull.cells`: Cells over a table model that evaluates only what Qt paints. |
| [`live/`](live) | Live-revision hosts for Timer and Circle Drawer, with their revisions. |
| [`support/`](support) | Shared by styles so no style imports another: steady clock, owned effect runner, table model, trace generation and shrinking, Circle Drawer laws. |
| [`bench/`](bench) | Measurements run by hand: Cells edit cost and memo policy. |
| [`checks/`](checks) | Offscreen checks. [`checks.user`](checks/user.jank) re-exports [`cljn-qt.test`](../../docs/qt-api/test.md) and adds the item-model tester. |

| Task | `handles/` | `mounted/` | Variants |
|---|---|---|---|
| Counter | ✓ | ✓ | |
| Temperature Converter | ✓ | ✓ | |
| Flight Booker | ✓ | ✓ | `reactive.flight`, `reactive.flight-async`, `reactive.flight-fade` |
| Timer | ✓ | ✓ | `reactive.timer`, `live.timer` |
| CRUD | ✓ | ✓ | `reactive.crud` |
| Circle Drawer | ✓ | | `reactive.circles`, `reactive.shift-drag`, `reactive.circle-fragments`, `live.circles` |
| Cells | ✓ | | `reactive.cells`, `pull.cells` |

## Notes

Each note records the question, the check that answers it, the measurements and the decision.

| Note | Covers |
|---|---|
| [Per-task notes](notes/tasks.md) | How each task is built, and the Qt boundary issue each one exposes. |
| [Reactive experiments](notes/reactive.md) | What each `reactive.*` variant changes and shows, which tasks are skipped, and what the papers change about the design. |
| [Testing](notes/testing.md) | CRUD traces, Temperature laws, Circle Drawer command properties, interrupts and `preserves`, one trace format (no). |
| [Circle Drawer](notes/circle-drawer.md) | Drag as one undoable gesture, continuous vs end-only, Shift-drag, identified graphical fragments. |
| [Effects](notes/effects.md) | Owned effects, no render triggers a render, handler cost on high-frequency input, the invalid-date fade. |
| [Models and incremental Cells](notes/incremental.md) | Sorted CRUD with moves, the Cells oracle, pull Cells, four memo entries or one value. |
| [Live revisions](notes/live.md) | The revision host, properties before the swap, reload mid-interaction, a ClojureNative reload hazard. |

Background is in [`docs/research/`](../../docs/research/README.md): the literature record, the reactive reading and the two reviewed proposals. "#N" refers to the archived GitHub issues in [`docs/github-issues/`](../../docs/github-issues/README.md); open work is tracked in beads (`bd ready`).

## Findings for cljn-qt

Measured with the examples here. Line counts are non-blank, non-comment lines per file, namespace docstring included, `domain/` and `support/` excluded: Counter 13/17 (handles/mounted), Temperature 15/18, Flight 31/33, Timer 31/33, CRUD 65/80. On these small tasks, the mounted versions are not shorter. Their gain is that derived properties cannot be left stale, while user-owned state at the Qt boundary still needs explicit care.

1. **Fixed: subclass properties shadowed by base declarations.** `(qt/set! dialog :modal true)` threw "read-only": `QWidget` declares a read-only `modal` and `QDialog` redeclares it writable, but reflection kept the first declaration. `core.jank` now keeps the last, as Qt does; `smoke_test` covers it.
2. **Item population was the main gap.** Combo items, list items and table cells all needed `native/with` or a `cpp/raw` helper. **Added:** a `ui` `:items` prop and `qt/set-items!` for `QComboBox`/`QListWidget` texts (`cljn-qt-sas.2`). The flight variants, the agenda, workbench and replay viewer (now in `examples/experimental`) and handles CRUD no longer touch `QComboBox`/`QListWidget` natively. Tables remain. CRUD's mounted list needs an example-specific watch, a model and a re-entrancy flag. A declarative `:items` prop for combos and lists, plus a table model (`cljn-qt.model` is list-only), would remove most native code here. The example-local [`support.table-model`](support/table_model.jank) (about 60 lines of C++) is enough for `pull.cells`. It takes a fixed size and two roles. A library version would need `cljn-qt.model`'s row operations for both axes before a second user justifies it.
3. **Non-QObject handles.** `QTableWidgetItem` is not a `QObject`, so it has no id; Cells needs about 20 lines of C++ to read and write cell text. A table model avoids items altogether, as `pull.cells` shows.
4. **Quiet writes.** `qt/set-quiet!` covers properties, but repopulating a list (`clear`, `addItems`, `setCurrentRow`) needs a `blockSignals` around several native calls. **Added:** `(qt/quietly id f)` (`cljn-qt-sas.2`); handles CRUD's `fill-list!` is now `set-items!` and a `:current-row` write inside it.
5. **Effects beside a mount.** Mounted Timer and CRUD attach a `QTimer` or model to `ui/root` themselves, outside the view. A mount option for owned effects with cleanup, or keyed non-widget children, would make the ownership explicit. The example-local [`support.effects`](support/effects.jank) (#3) does this for three consumers. It made their lifetimes checkable but did not shorten them, so it stays out of the library for now (see [Owned effects](notes/effects.md#owned-effects)).
6. **Painting.** Circle Drawer needs ellipses and fills; polylines approximate them.
7. **Slots.** Starting a `QTimer` needed `native/with` and `cpp/.start`, because reflection reached properties and signals, not slots. **Added:** `qt/invoke!` calls public slots and `Q_INVOKABLE`s by keyword or signature, with argument conversion and overload choice by value (`cljn-qt-sas.1`). Every Timer, the effect runner, search and the fade start their `QTimer` or animation with `(qt/invoke! t :start)`. Non-slot member functions such as `QComboBox::addItems` still need `native/with`.
8. **Testing.** User-level input helpers belonged in the library's test support. **Added:** [`cljn-qt.test`](../../docs/qt-api/test.md) (`cljn-qt-sas.3`). [`checks/user.jank`](checks/user.jank) now re-exports it and keeps only the item-model tester (Qt6Test) and run helpers. Keys go by `Qt::Key` name with modifiers, and mouse events take modifiers. Qt 6 delegates commit on Return through a queued call, so a synchronous check must process events after the key press. `type!` replaces a field's text in one edit; `keys!` sends one key press per character at the cursor, which the Temperature check uses to show that a mounted render keeps the cursor and that every prefix (`-`, `-4`) is handled.
9. **Provenance.** Spin boxes, sliders and check boxes have no user-only signal. `qt/set-quiet!` hides writes from every listener, so it is wrong when anything else observes the widget. `mount!` writes with `qt/set!` and can't mark its writes. In mounted views, comparing each signal with the rendered value worked for both widget kinds in [Resize](../experimental/constraints/README.md), with no library change.

## Not implemented yet

- **Mounted Circle Drawer and Cells.** In both, most of the state is in a non-child Qt object: the canvas painting and menu, or table items. A mounted version would mostly duplicate `handles/` around a `ui/mount!` shell without better table-item and mount-owned effect support (the existing list model does not cover either task) (findings 2, 3 and 5).
- **A general signals/events library.** The `reactive/` experiments are deliberately separate and example-local. None needed `hold`/`snapshot` adapters, and none of them shrank the wiring enough to justify one. The likeliest API candidate is a fold-commands pattern for windows with modal sub-interactions. The row-move operation for `cljn-qt.model` is now `model/move!` (#4). Representing the count with an atom does not require REScala.
- `defclass :generated` widgets, `:moc` objects and the `:runtime` backend are alternatives for virtual overrides and Qt-visible properties. None of the tasks needs them yet.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
