# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks in 7GUIs](https://eugenkiss.github.io/7guis/tasks) with ClojureNative and QT. All run in the `handles/` style; Counter, Temperature Converter, Flight Booker, Timer and CRUD also run in the `mounted/` style. Five tasks have `reactive/` experiments, Cells also has a pull-based version, and Timer and Circle Drawer have live-revision versions. [Styles](#styles) shows how each one handles state.

<img width="1540" height="1895" alt="7guis-cljn-qt" src="https://github.com/user-attachments/assets/412e8c3c-7bcc-4ec6-98b7-61e5433f5511" />


Some supplemental examples that aren't part of the seven tasks live in [`examples/experimental`](../experimental/README.md), and also earlier simple examples at [`examples/cljn_qt`](../cljn_qt/).

## Shared domain logic

`examples/7guis/domain/` is manually synchronized with the same directory in `cljn-wxwidgets`. Apply domain changes to both copies and compare them before comparing toolkit results. From the parent of both checkouts:

```sh
diff -ru cljn-qt/examples/7guis/domain cljn-wxwidgets/examples/7guis/domain
```

## Styles

Every style uses the same Qt-free rules in [`domain/`](domain). The styles differ in where state lives and how a change reaches the widgets.

**`handles/`: the handler writes the widget.** State is in the widgets, or in an atom beside them. Each handler updates both the state and every widget that shows it ([`handles.counter`](handles/counter.jank)):

```clojure
(qt/on! button :clicked #(qt/set! field :text (str (swap! n inc))))
```

It's short and direct. But every handler has to know every widget its change affects.

**`mounted/`: the handler changes data; a view function derives the widgets.** There is one atom per window. `ui/mount!` re-renders when the atom changes and writes only the properties that differ ([`mounted.counter`](mounted/counter.jank)):

```clojure
(defn view [n]
  [qt/Widget {:layout :hbox}
   [qt/LineEdit {:text (str @n) :read-only true}]
   [qt/PushButton {:text "Count" :on {:clicked #(swap! n inc)}}]])

(ui/mount! nil #(view n) {:watch [n]})
```

No handler mentions the field, so derived properties can't go stale.

**`reactive/`: one propagation decision changed per experiment.** Each variant starts from a `handles/` or `mounted/` baseline and changes one thing. For example, [`reactive.timer`](reactive/timer.jank) turns ticks, resets and slider moves into timestamped inputs folded by a pure `step`:

```clojure
(defn step [state [at kind value]]
  (let [s (assoc (timer/tick state (- at (:at state))) :at at)]   ; charge elapsed time first
    (case kind :tick s :reset (timer/reset s) :duration (timer/set-duration s value))))

(swap! state step [(clock) :reset nil])                           ; what every handler does
```

This makes the order of inputs explicit, and a check can replay inputs without Qt or sleeping. [Reactive experiments](notes/reactive.md) lists each variant and its result.

**`pull/`: Qt asks for values; an edit only marks cells dirty.** [`pull.cells`](pull/cells.jank) puts a table model in front of the sheet. `data()` evaluates a cell only when Qt paints it (simplified):

```clojure
:data     (fn [row col role] (demand! [col row]))            ; evaluate on read
:set-data (fn [row col text] (swap! st p/edit [col row] text) ; mark dirty, nothing more
            (tm/changed! model from to) true)                 ; Qt repaints what it shows
```

A cell scrolled out of view isn't evaluated until it is shown.

**`live/`: state outlives the code.** [`live.timer`](live/timer.jank) keeps plain data in a `defonce` atom and calls the view through the *name* of the current revision namespace. Loading a new revision migrates the state, checks it, and switches both state and revision together, with the window left open:

```clojure
(defonce state (atom nil))
(defonce revision (atom 'live.timer.r1))
(ui/mount! nil #((rev 'view) state) {:watch [state]})   ; rev resolves in @revision each call
```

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

`checks` runs four namespaces: `domain-check` (conversion, booking, timer and CRUD rules), `cells-check` (formula propagation and history), `crud` (Qt model and selection updates in three implementations) and `circles` (mouse input, dialog lifetime and undo). Add the namespace for the feature being changed. `checks-all` runs every check, including seeded traces, live revisions and negative controls; use it after cross-cutting changes. New checks join `checks-all` automatically. Both run every check even after a failure, then list the failed ones and exit non-zero. `./run-tests` includes `checks-all`.

The runner uses JIT and adds this directory to the module path; it doesn't affect the repository's `./run` or `./dev`. Each namespace compiles for some seconds on first start.

## Layout

| Directory | Contents |
|---|---|
| [`domain/`](domain) | Task semantics without Qt. Every style uses it, so styles differ in wiring only. |
| [`handles/`](handles), [`mounted/`](mounted), [`reactive/`](reactive), [`pull/`](pull), [`live/`](live) | The [styles](#styles) above. `live/` also holds each host's revision namespaces. |
| [`support/`](support) | Shared by styles so no style imports another: steady clock, owned effect runner, table model, trace generation and shrinking, Circle Drawer laws. |
| [`bench/`](bench) | Measurements run by hand: Cells edit cost and memo policy. |
| [`checks/`](checks) | Offscreen checks. [`checks.user`](checks/user.jank) re-exports [`cljn-qt.test`](../../docs/qt-api/test.md) and [`cljn-qt.model-tester`](../../docs/qt-api/test.md#item-model-contract-cljn-qtmodel-tester). |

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

**Slop warning below this point - clunky LLM text ahead**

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

## What 7GUIs changed in cljn-qt

Line counts (non-blank, non-comment, namespace docstring included, `domain/` and `support/` excluded), handles/mounted: Counter 13/17, Temperature 15/18, Flight 31/33, Timer 31/33, CRUD 65/80. On these small tasks the mounted versions are not shorter; their gain is that derived properties can't go stale. User-owned state at the Qt boundary still needs explicit care.

Added or fixed in the library because a task needed it:

| Need | Change |
|---|---|
| `(qt/set! dialog :modal true)` threw "read-only": reflection kept `QWidget`'s read-only `modal` over `QDialog`'s writable one. | Properties keep the last declaration, as Qt does. |
| Combo and list items needed `native/with` or `cpp/raw`. | `ui` `:items` prop and `qt/set-items!` (`cljn-qt-sas.2`). |
| Repopulating a list needed `blockSignals` around several native calls. | `(qt/quietly id f)` (`cljn-qt-sas.2`). |
| Starting a `QTimer` needed `native/with`: reflection reached properties and signals, not slots. | `qt/invoke!` for public slots and `Q_INVOKABLE`s (`cljn-qt-sas.1`). |
| Every check reimplemented user input. | [`cljn-qt.test`](../../docs/qt-api/test.md) (`cljn-qt-sas.3`). |
| Four checks copied a C++ helper to sample rendered pixels, and two copied the item-model tester. | `t/pixel` and [`cljn-qt.model-tester`](../../docs/qt-api/test.md#item-model-contract-cljn-qtmodel-tester). |
| Event maps cost about 0.3 ms per event, against about 3 µs of Circle Drawer domain work ([handler cost](notes/effects.md#handler-cost-on-high-frequency-input)). | Cached type and key keywords: a no-op handler costs about 7 µs (`cljn-qt-sas.4`). |
| A `qt/later!` still pending when the loop stopped crashed at exit ([owned effects](notes/effects.md#owned-effects)). | Delayed jobs use a self-deleting, unparented `QTimer`. |
| CRUD needed to move rows, not reset the model (#4). | `model/move!`. |

Open gaps, each waiting for a second user:

- **Tables.** `QTableWidgetItem` isn't a `QObject`, so Cells reads and writes cell text through the table's model inside `native/with`. A table model avoids items: `pull.cells` uses `cljn-qt.model/make-table`.
- **Effects beside a mount.** Mounted Timer and CRUD attach a `QTimer` or model to `ui/root` outside the view. The example-local [`support.effects`](support/effects.jank) makes three lifetimes checkable but doesn't shorten them.
- **Provenance.** Spin boxes, sliders and check boxes have no user-only signal, and `qt/set-quiet!` hides writes from every listener. Comparing each signal with the rendered value works in mounted views ([constraints](../experimental/constraints/README.md)).
- **Painting.** No ellipses or fills; Circle Drawer approximates them with polylines.
- **Non-slot member functions** such as `QComboBox::addItems` still need `native/with`.

## Not implemented yet

- **Mounted Circle Drawer and Cells.** Most of their state is in a non-child Qt object (canvas and menu, or table items), so a mounted version would mostly wrap `handles/` until tables and mount-owned effects exist.
- **A general signals/events library.** None of the `reactive/` experiments needed `hold`/`snapshot` adapters or shrank enough to justify one. The likeliest candidate is a fold-commands pattern for windows with modal sub-interactions.
- **Class backends** (`defclass :generated`, `:moc`, `:runtime`): no task needs virtual overrides or Qt-visible properties yet.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
