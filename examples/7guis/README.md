# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks](https://eugenkiss.github.io/7guis/tasks), not seven different widget sets. **Temperature Converter is runnable in two styles.** The other tasks below are implementation plans; `domain/` contains Qt-independent prototypes, not finished GUIs.

From the repository root, with the `../clojurenative` checkout:

```sh
devenv shell
examples/7guis/run handles.temperature
examples/7guis/run mounted.temperature
QT_QPA_PLATFORM=offscreen examples/7guis/run checks.temperature
examples/7guis/run checks.domain-check
examples/7guis/run checks.cells-check
```

The local runner uses JIT and adds this directory to the module path. It doesn't change the repository's `./run` AOT or `./dev` nREPL launchers.

## First comparison: who owns the text?

In [`handles/temperature.jank`](handles/temperature.jank), Qt owns both strings. A `:text-edited` handler converts valid user input and sets **only the other field**. It doesn't listen to `:text-changed`: a programmatic write must not become a fresh edit and round-trip the user's `100.00` back to `100`.

In [`mounted/temperature.jank`](mounted/temperature.jank), a user edit updates one atom containing both strings. [`domain.temperature/edit`](domain/temperature.jank) keeps even incomplete text such as `-`; the other field retains its last good value. `ui/mount!` reconciles the two properties from that snapshot. The handler never looks up the other widget. The offscreen check uses the same edit sequence on both windows.

## What the papers change about the design

- **[Kiss, *Comparison of Object-Oriented and Functional Programming for GUI Development*](https://github.com/7guis/7guis/blob/master/thesis.pdf), §§3.3–3.9.** Keep the awkward interactions: a date field must admit invalid text, and a dozen slider moves in Circle Drawer can be just one undo step. Compare how easily a reader can find a dependency and change it, not just line counts. Share arithmetic and formula parsing; don't hide differences in update wiring behind a common controller.
- **[Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4.** Decide ownership per *property*, not per widget. Derive application-owned values (Timer gauge); observe toolkit-owned values when needed (canvas size); merge user and application updates for shared properties (editable text). Leave cursor and focus in Qt unless a task actually requires controlling them. Creation-only choices, such as a mounted node's layout kind, are not reactive properties. Keep subscriptions alive exactly as long as their widgets: parent timers, disconnect independent listeners and `ui/unmount!` watched trees.
- **[Salvaneschi, Hintz & Mezini, *REScala*](https://dl.acm.org/doi/epdf/10.1145/2577080.2577083), §§3–5.** Qt's “signal” is a discrete occurrence; a REScala signal is a value one can sample. Count clicks by folding *every* occurrence, not by watching a boolean; Book samples the current dates *on click*, not whenever the dates change. Conversely a changed set of cells can drive incremental Qt model notifications. REScala's topological scheduling prevents a dependent from observing a mix of old and new inputs. Atom watches plus coalesced renders are **not** that guarantee. For now compute related outputs from one immutable snapshot; publish effects only after the transition. A future graph experiment needs a diamond-dependency test before claiming glitch freedom.

## Implementation sequence

| Task | Baseline and comparison | Interaction to check |
|---|---|---|
| Counter | Start with the [existing core example](../cljn_qt/counter.jank); compare a mounted label derived from the count. | Three clicks in one event-loop turn mean +3 even if only one render runs. |
| Temperature Converter | `handles/` vs `mounted/`, above. | Invalid or partial input must not overwrite the peer; edit in either direction. |
| Flight Booker | `QComboBox` plus two `QLineEdit`s. Populate options once via `native/with` and `addItems`, not fictitious child nodes. Compare explicit refresh with deriving enabled/style from `domain.flight/status`. | One-way ignores the disabled return date. Equal dates are valid for return; an earlier return disables Book. Confirm only on submit. |
| Timer | Parent a `QTimer` to the window. A timeout is a wakeup, not proof that exactly one interval elapsed: sample a monotonic clock and pass the delta to `domain.timer/tick`. Compare direct property writes with a watched snapshot. | Drag changes fill before release. At the limit stop accumulating; raising duration resumes without counting paused time. Reset while running. |
| CRUD | First build a fixed layout with `ui/build` and use the returned IDs. Compare rebuilding list items with `QListView` and `cljn-qt.model` row notifications. Keep selected person ID distinct from filtered row index. | Filter two people with the same surname, then update/delete the selected ID. Clear selection if it disappears. Give the list the spare space. |
| Circle Drawer | Event filters + `paint/make` for the canvas; the current command set can approximate a circle with polylines. Compare this with an ellipse primitive or a generated widget only if the approximation is inadequate. A menu/action needs typed Qt access. | Hover selects the closest containing circle. Snapshot its ID when opening the menu; preview diameter live, commit once at dialog close. New commits discard redo. |
| Cells | Start with a generic editable Qt table via typed interop; keep raw formula and display value separate. Compare with a `QTableView` + table model adapter only if implementing the missing table-model virtuals is justified (`cljn-qt.model` is list-only). | A–Z × 0–99, double-click to edit formula. Rewire references on edit; update affected dependents, not all 2,600 cells. Test branch/diamond dependencies, malformed input and cycles before shipping. |

## How to use the comparisons

Put each variant in its own approach directory with matching task names. Use `handles/` for the imperative baseline, `mounted/` for reconciled views, and try a `built/` variant where layout is static but effects dominate. Reserve `reactive/` for a **separate experiment**: try event-to-value (`hold`/`fold`) and value-to-effect adapters on Timer before proposing any public API. Representing the count with an atom does not require implementing REScala.

Typed interop, painting and models can complement any of these approaches. Keep escape hatches beside their first caller so their cost is visible. A `defclass :generated` widget buys a virtual override; `:moc` buys Qt-visible properties/signals at compile time; `:runtime` buys dynamic metadata but requires private Qt headers and is not a widget override mechanism. Don't make any of those prerequisites for a two-field example. For each new variant, run the same interaction checks and record what code disappears, what state is duplicated, and what must be disposed before promoting a helper into `src/`.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
