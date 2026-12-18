# List and table models

`cljn-qt.model` implements the virtual methods of a native `QAbstractListModel`
or `QAbstractTableModel` in ClojureNative. It uses public Qt APIs: no moc, private headers, or dynamic metadata.
Run `./dev model-demo` (REPL) or `./run model-demo` (AOT).

```clojure
(require '[cljn-qt.core :as qt] '[cljn-qt.model :as model])
(defn rows [id] (count (qt/state id :items [])))
(defn cell [id {:keys [row]} role]
  (when (= role :display) (nth (qt/state id :items []) row)))
;; Inside Qt setup:
(let [w (qt/make :QWidget {:layout :vbox})
      v (qt/make :QListView {} w)
      m (model/make {:row-count #'rows :data #'cell} w)]
  (qt/assoc-state! m :items ["One" "Two"])
  (model/attach! v m)
  (qt/show! w))
```

Handlers receive the model handle. Indexes are **snapshots** `{:row :column
:model id}`, not persistent references; invalid indexes convert to nil.
Standard roles are keywords (`:display`, `:edit`, `:tool-tip`, etc.). Custom
roles are integers >=256, declared as `:roles {256 "priority"}`. Data uses
kernel QVariant conversion. Arbitrary Qt decoration/font/brush types aren't
supported by that converter yet. Other ClojureNative values (records, functions,
atoms) pass through a custom role unchanged, for ClojureNative code reading the
model; Qt's views can't display them.

Optional `:set-data` takes `[id index role value]` and returns truthy on
success; the wrapper then emits `dataChanged` for all roles. Optional `:flags`
returns a set such as `#{:enabled :selectable :editable}` or an integer mask.
Without explicit flags, models with `:set-data` are editable. Pass vars for
live REPL redefinition. Handlers and backing data live in object state and
are released on destruction. Reserve `:model-handlers` in that state.

## Incremental loading

Optional `:can-fetch-more (fn [id])` and `:fetch-more (fn [id])`, always
given together, implement Qt's `canFetchMore`/`fetchMore` for a model whose
rows arrive in pages. A view calls `fetchMore` when it needs rows past the
last one, for example when scrolled to the end, and the wrapper calls
`:fetch-more` only while `:can-fetch-more` is truthy. Both work for list and
table models. Only the top level is fetched: these models are flat.

- `:can-fetch-more` is called often, from painting and scrolling. Keep it
  cheap and side-effect-free, and return false while a page is loading and
  after a failure. Otherwise the view asks again at once. A throwing
  `:can-fetch-more` is reported and counts as false.
- `:fetch-more` adds rows with `insert!` now, or starts a task and returns.
  Make the model the task's `:owner`, so destroying the model cancels the
  load.
- A page that arrives after a reset, filter or account change belongs to
  old data. Keep a generation counter in the state and drop a page whose
  generation is stale.

```clojure
(defn can-fetch? [_] (let [{:keys [loading failed more?]} @state]
                       (and more? (not loading) (not failed))))
(defn fetch! [id]
  (let [{:keys [items generation]} @state]
    (swap! state assoc :loading true)
    (task/start! (fn [_] (load-page (count items)))
                 {:owner id
                  :on-done (fn [{:keys [rows more?]}]
                             (when (= generation (:generation @state))
                               (let [n (count (:items @state))]
                                 (when (seq rows)
                                   (model/insert! id n (+ n (count rows) -1)
                                                  #(swap! state update :items into rows)))
                                 (swap! state assoc :more? more?))))
                  :on-error (fn [_] (when (= generation (:generation @state))
                                      (swap! state assoc :failed true)))
                  :on-finished (fn [_] (when (= generation (:generation @state))
                                         (swap! state assoc :loading false)))})))
(model/make {:row-count #'rows :data #'cell :can-fetch-more #'can-fetch? :fetch-more #'fetch!})
```

`QAbstractItemModelTester` calls `fetchMore` from its own `rowsInserted`
handler. Inserting synchronously from `:fetch-more` nests the inserts there,
which the tester rejects. A model that loads through a task passes.

## Notifications

- `(model/reset! id f)` wraps `(f)` in reset notifications.
- `(model/insert! id first last f)` / `(model/remove! ...)` wrap backing-data
  changes in Qt's inclusive row-range notifications.
- `(model/changed! id first last)` notifies all roles after data changes;
  optionally pass a vector of role keywords/numbers.
- `(model/move! id first last to f)` moves rows `[first,last]` before row
  `to` of the order before the move (Qt's `destinationChild`), so moving row
  0 below row 2 is `(model/move! id 0 0 3)`. Views keep the selection,
  current index and persistent indexes on the moved rows. A `to` inside
  `[first, last+1]` is no move: `f` runs without a notification.
- `layout-changed!` currently uses a reset, invalidating selection. It does
  **not** implement persistent-index remapping. For a reorder, prefer one
  `move!` per out-of-place row; `examples/7guis/reactive/crud.jank` computes
  the fewest moves from old and new row ids.

Mutation callbacks must succeed and change exactly the announced rows.
`finally` balances notification pairs, but cannot roll back external data
or repair an incorrect row count. Never mutate the model recursively from
its notification handlers. All API operations run on the GUI thread;
virtuals must return promptly and must not wait on workers needing Qt.

`attach!` accepts an item view, not a combo box, and does not transfer model
ownership. Parent the model to the window or explicitly destroy it.
`current-index`, `set-current!`, and `edit!` operate on the view.

### Table models

`(model/make-table handlers)` creates a `QAbstractTableModel` for
`QTableView`, with `make`'s handlers plus a required `:column-count (fn [id])`
and an optional `:header-data (fn [id orientation section role])`.
Handlers receive the cell as `{:row :column :model id}`. Without
`:header-data` Qt numbers sections from 1. The notification functions
(`reset!`, `insert!`, `remove!`, `move!`) work on rows; `changed!` covers whole
rows, `(model/changed-cells! id [row col] [row col] roles)` a rectangle.
Qt asks for each role of each visible cell, so answer only the roles with
data and return `nil` for the others.

```clojure
(def table
  (model/make-table
   {:row-count (fn [_] 3) :column-count (fn [_] 2)
    :data (fn [_ {:keys [row column]} role]
            (when (#{:display :edit} role) (str row "," column)))
    :header-data (fn [_ orientation section role]
                   (when (= role :display)
                     (if (= orientation :horizontal) (str "Col " section) (str section))))}))
(model/attach! table-view table)
```

Trees are not supported yet.

### Selection

`(model/on-current! view f)` calls `(f row)` when the view's current row
changes (`row` is `nil` when cleared). A view that mirrors state needs no
"syncing" flag: `(model/set-current! view row {:quiet true})` moves the row
without calling those handlers, and `(model/quietly view f)` runs `f` with
them suppressed. Wrap the whole update in `quietly` when it also resets or
edits the model, because Qt moves the current row itself when rows are
removed or the model is reset, and that is not the user choosing. It nests,
and handlers resume when the outermost call ends, also if `f` throws. Qt
reports current-row changes synchronously, so the quiet window is the call.

`on-current!` takes an optional key, `(model/on-current! view key f)`, so
several handlers can coexist; the same key replaces its handler. Call it
after `attach!`.

### Cells of any view

These read and write through a view's model, whatever its type (cljn-qt
models, `QTableWidget`, `QStandardItemModel`, custom models). `qt/items` and
`qt/item-data` cover only combo boxes and `QListWidget`.

| Call | Result |
|---|---|
| `(model/size view)` | `{:rows n :columns n}` |
| `(model/text view row)`, `(model/text view row col)` | display text, `""` when the cell has none, `nil` outside the model |
| `(model/texts view)`, `(model/texts view col)` | display texts of one column, all rows |
| `(model/cell view row col role)` | data for a role (`:display` default, `:edit`, `:tool-tip`, `:user-role`, or an integer) as a value, `nil` outside the model |
| `(model/set-cells! view [[row col value] ...])` | writes with the edit role through `setData`; returns the count. Throws for a cell outside the model or one that refuses the value; earlier cells in the batch stay written |
| `(model/set-cells! view cells {:quiet true})` | the same with the view's signals blocked for the batch, so a `QTableWidget` emits no `cellChanged` for programmatic writes |
| `(model/visible? view row col)` | the cell's rectangle intersects the viewport |
| `(model/scroll-to! view row col)` | scroll the cell to the top of the viewport |

The inherited model signals work with `qt/on!`. Its keyword form selects
the shortest overload: `:data-changed` supplies two indexes. Use the exact
Qt signature when needing a different overload (not all Qt container types
have kernel converters).

The model class is generated with [`defwidget`](widget.md); use it
directly for a list model with its own overrides. This is a list-model base
only, not runtime inheritance. Tree models, drag/drop, sorting proxies and
persistent-index APIs remain outside this implementation.
