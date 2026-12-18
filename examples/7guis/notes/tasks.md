# Per-task notes

How each of the seven tasks is built in each style, and the Qt boundary issue each one exposes.

## Counter

`handles/` writes the field in the click handler. `mounted/` only increments; three clicks before a render yield `3` in **one** render because each occurrence is folded into the atom. A boolean or "latest event" signal would miss clicks. This is REScala's `fold` over an event.

## Temperature Converter: who owns the text?

In `handles/`, Qt owns both strings. A `:text-edited` handler converts valid input and sets **only the other field**. It doesn't listen to `:text-changed`: a programmatic write must not become a fresh edit and round-trip the user's `100.00` to `100`. In `mounted/`, an edit updates one atom containing both strings. [`domain.temperature/edit`](../domain/temperature.jank) keeps incomplete text such as `-`, and the other field retains its last good value. Converted values show up to six decimals without trailing zeros: one decimal turned 0.01 °C into `32` °F and back into `0`, while six keep `0.01` and hide floating-point noise.

## Flight Booker

`handles/` has no state outside the widgets. A `refresh!` reads the three inputs back into a domain map and reapplies `flight/status`. Every signal path must remember to call it. `mounted/` derives `:enabled` and the invalid style in the view, so it cannot forget one. `handles/` populates the combo with `qt/set-items!`; `mounted/` declares `:items` and `:current-value` and reads the selected kind with `qt/current-data`.

## Timer

A `QTimer` timeout is a wakeup, not a measured interval. All versions sample `std::chrono::steady_clock` (not `jank.runtime.current_time`, which is the adjustable system clock on libstdc++), so the gauge stays correct under a busy event loop. (Compilation delayed the first tick by over 3 s in the check.) The timer is parented to the window, so destroying the window stops it. In `mounted/` the timer is an effect *beside* the view, not a node in it: a `QTimer` child in a layout description would not mean anything.

## CRUD

The selection is a person id, not a row index. The check uses two people with the same surname under a filter to catch row/id confusion. Filtering the selected person away clears the selection, so Update/Delete can't act on an invisible row. `handles/` lays out once with `ui/build`, then refills a `QListWidget`. Repopulating needs `blockSignals`, or Qt's own `currentRowChanged` reads as a user selection. `mounted/` uses a `QListView` and `cljn-qt.model`. So the two CRUD versions differ in more than one factor (widget kind as well as style); `reactive.crud` against `mounted.crud` is the comparison that changes one thing. Item views are not reconciled children, so an atom watch resets the model and restores the current row. A `syncing` flag separates that from a user selection: the same issue, in a different place.

## Circle Drawer

Variants: `handles.circles` and `reactive.circles`.

The canvas is a `cljn-qt.paint` widget. Input arrives through `qt/on-event!`, the menu is a native `QMenu`, and the diameter dialog is built with `ui/build`. Undo comes from persistent data: [`domain.circles`](../domain/circles.jank) keeps the history as a vector of circle vectors. The dialog previews a diameter outside the history and commits once when it closes. The check drags the slider twice and requires a single undo to restore the original circle. Undo and Redo are disabled while a preview is open. The selection is derived from the last pointer position, so leaving the canvas, undo and redo can't leave a removed or distant circle gray. The paint API has no ellipse or fill command, so circles are 48-segment polylines and the selection fill is a thick ring.

## Cells

Variants: `handles.cells` and `reactive.cells`.

A `QTableWidget` shows values. Double-click swaps in the formula and opens Qt's editor; Escape restores the value through the delegate's `closeEditor`. On commit, [`domain.cells/edit`](../domain/cells.jank) rewires dependencies and returns the cells whose values changed. Only those cells are rewritten, with signals blocked. The domain check shows that its breadth-first propagation is **not glitch-free**: in a diamond, one cell is evaluated twice and sees an old input once. That intermediate value never reaches Qt, because the table receives only the final sheet.
