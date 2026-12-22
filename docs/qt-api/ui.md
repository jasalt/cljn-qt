# Declarative UI

`cljn-qt.ui` builds widget trees from data and keeps them in sync with a view
function. The design and its rules are in the
[ADR](../adr/2026-12-09-declarative-ui-reconciliation.md).

```clojure
(require '[cljn-qt.core :as qt] '[cljn-qt.ui :as ui])
```

## `build`: data to widgets, once

```clojure
(let [{:keys [root ids]}
      (ui/build
        [qt/Widget {:layout [:vbox {:spacing 6 :margins 8}] :window-title "Login"}
         [qt/Label {:text "Name"}]
         [qt/LineEdit {:id :name :on {:return-pressed #(submit!)}}]
         [qt/Widget {:layout :grid}
          [qt/Label {:text "Remember" :cell [0 0]}]
          [qt/CheckBox {:id :remember :cell [0 1]}]
          [qt/PushButton {:text "OK" :cell [1 0 1 2] :on {:clicked #(submit!)}}]]])]
  (qt/show! root)
  (qt/get (:name ids) :text))
```

| Key | Meaning |
|---|---|
| any property | as `qt/set!` (`:text`, `:enabled`, `:window-title`, …) |
| `:id` | the object id is returned in `:ids` under this keyword |
| `:key` | identity among siblings, for `mount!` |
| `:layout` | `:vbox`, `:hbox`, `:grid`, `:flow`, or `[kind {:spacing n :margins n-or-[l t r b]}]` |
| `:on` | `{signal handler}`, connected with `qt/on!`. A keyword picks the overload with the fewest arguments (`:clicked` gets none); a signature string picks one exactly (`"clicked(bool)"` gets the checked state) |
| `:quiet` | set of property keywords to write with signals blocked during reconciliation, e.g. `#{:value}` |
| `:on-create` | `(fn [id] ...)` for one-time setup of a new widget in `build` or `mount!` |
| `:cell` | `[row col]` or `[row col rows cols]` in a parent grid |
| `:stretch` | stretch factor in a parent box layout or flow row |
| `:tab-title` | string label for a page of a `QTabWidget` (default `""`) |
| `:window-type` | construction-only `:window`, `:dialog`, `:tool`, `:popup`, or `:tooltip`; changing it replaces the node |
| `:items` | strings or [item descriptors](core.md#item-values-and-roles) for `QComboBox` or `QListWidget`; applied before other props with signals blocked |
| `:current-value` | select by an item's `:value`; `nil` or a missing value clears selection. Use instead of `:current-index`, `:current-row`, or `:current-text` |

`:flow` arranges visible children at their size hints from left to right and wraps
onto additional rows as the available width narrows. After wrapping, each row
shares its spare width in proportion to positive `:stretch` factors. Children
without stretch keep their preferred width. To keep related controls
together, put them in a child widget with its own layout.

Props may be omitted (`[qt/Label]`). Children can be seqs (`(for …)`) and
`nil`s, which are skipped, so `(when show? [qt/Label …])` works.
`(ui/build node parent)` builds into an existing widget. Layouts, items,
ordinary Qt properties and placement share the [constructors'](core.md) path.
Tree identity and lifecycle keys such as `:id`, `:key`, and `:on-create`
are specific to `cljn-qt.ui`.

A bad class, property, value or node shape throws. Everything already created
for that build is destroyed first.

## Controlled widgets

```clojure
[qt/SpinBox {:minimum 30 :maximum 300 :value bpm
            :quiet #{:value}
            :on {:value-changed set-bpm!}}]
```

When `bpm` changes, the render updates the spin box without calling
`set-bpm!` again. User edits and explicit `qt/set!` calls still signal.
By default, property changes emit signals as usual.

`:quiet` lists **properties**, not signals. Each listed write blocks all
signals from that widget, including those connected with `qt/on!`, only for
that write. Other writes keep their usual order and behavior. For example,
changing `:minimum` can clamp the value and signal even with `:quiet #{:value}`;
include `:minimum` in the set to silence that write too.

## One-time setup

```clojure
[qt/PushButton {:text "Continue" :on-create #(icons/install! % :continue)}]
```

`:on-create` runs on the GUI thread after the widget has its properties,
handlers and children and is attached to its immediate parent (if any).
An ancestor may still be under construction. The return value is ignored.
If the hook throws, creation fails and the new subtree is destroyed.

New and replacement widgets run the hook. Reusing or moving a widget does
not, even if the view supplies a different function. Use ordinary props for
values that need to change on later renders.

## Containers

`QScrollArea`, `QStackedWidget`, `QTabWidget` and `QSplitter` manage their
own children. Put `:layout` on the content widget, not the container.

```clojure
(ui/build [qt/TabWidget {:current-index 1}
           [qt/ScrollArea {:tab-title "Entries" :widget-resizable true}
            [qt/Widget {:layout :vbox} [qt/Label {:text "First entry"}]]]
           [qt/Splitter {:tab-title "Details"} [qt/ListWidget] [qt/TextEdit]]])

;; Or mount an independently reactive tree in an existing empty scroll area:
(ui/mount! area #'entries-view {:watch [entries]})
```

A scroll area accepts zero or one content widget. Mounting over unrelated
content throws. Root replacement builds the new subtree before swapping it
in, so a failed build leaves the old content attached. `unmount!` frees the
slot immediately, even when widget deletion is deferred.

Stack pages, tabs and splitter panes follow description order. Use `:key`
to preserve identity when reordering. On stacks and tabs, `:current-index`
is applied after the pages exist and reapplied when page membership or order
changes. Omit it to let Qt track the selected page. Native Qt signals can
fire during structural updates.

A `QDialog`, `QMenu`, or node with `:window-type` is owned by its parent
without occupying a layout position or container slot. This works for roots
passed a parent through `ui/build` or `ui/mount!`, and for nested nodes.

### Child placement for other reconcilers

These work for layouts and containers alike, so a reconciler outside
`mount!` doesn't need to know which kind a parent is:

| Function | Meaning |
|---|---|
| `(ui/places-children? id)` | `id` has a layout or is a container |
| `(ui/child-index parent child)` | position among placed children (layout order, page, tab or pane), or `-1` |
| `(ui/move-child! parent child i)` | move to position `i`; `false` where order isn't positional (grid, scroll area) |
| `(ui/remove-child! parent child)` | take out of the layout or slot, hide and delete in one step |

`remove-child!` has no keep-alive variant. A splitter pane can only leave
its splitter by losing its parent, so detaching without deleting would
leave it as a stray top-level window.

## `mount!`: keep a tree in sync

```clojure
(defonce state (atom {:title "Todo" :next-id 2
                      :items [{:id 0 :text "milk"} {:id 1 :text "eggs"}]}))
(defonce app (atom nil))

(defn add-item! [text]
  (swap! state (fn [{:keys [next-id] :as s}]
                 (-> s (update :items conj {:id next-id :text text})
                       (update :next-id inc)))))

(defn view []
  (let [{:keys [title items]} @state]
    [qt/Widget {:layout :vbox :window-title title}
     [qt/LineEdit {:id :input
                  :on {:return-pressed
                       #(let [input (:input (ui/ids @app))]
                          (add-item! (qt/get input :text))
                          (qt/set! input :text ""))}}]
     (for [{:keys [id text]} items]
       [qt/Label {:key id :text text}])]))

(reset! app (ui/mount! nil view {:watch [state] :show true}))
```

- `:show true` shows each window the view creates: the first root, one that
  appears after `nil`, and one replacing a root of another class or `:key`.
  Other renders don't reopen a window the user closed. Without `:show`, call
  `(qt/show! (ui/root m))`.
- The view may return `nil`, at first or later. Its widgets are destroyed,
  `ui/root` is `nil` and `ui/ids` is `{}`, but the mount stays and renders
  again on the next change, creating new widgets. A window that exists only
  while there is something to show:

  ```clojure
  (ui/mount! nil
             #(when-let [job (:job @state)]
                [qt/Dialog {:window-title (:name job) :layout :vbox}
                 [qt/ProgressBar {:value (:percent job)}]])
             {:watch [[state :job]] :show true :owner main-window})
  ```

  Destroying the last visible window this way can end the event loop, like
  closing it. Set `:quit-on-last-window-closed false` on `(qt/app)` if the
  application should keep running without windows.

- Each `:watch` entry is an atom or `[atom selector]` (also accepted by
  [`ui/subscribe!`](#owner-bound-subscriptions)). For example,
  `{:watch [grid [state :layout]]}` schedules a render when `grid` changes
  or when `(:layout @state)` changes, not when only `:note` changes.
  A selector can also be a function, e.g. `[state #(select-keys % [:rows :busy])]`.
  It runs on the thread changing the atom, on the old and new values. Keep it
  pure and cheap. Equal results (`=`) skip scheduling entirely, so the view
  doesn't run. Include every input the view reads from that atom.
- Several changes in one turn cause one render on the GUI thread, even
  when multiple selectors on the same atom change.
- A selected value that changes while `mount!` builds the first tree (in
  `:on-create`, or from another thread before the watches exist) queues one
  catch-up render. No catch-up render is queued when nothing selected changed.
- `(ui/render! m)` renders now. `(ui/ids m)`, `(ui/root m)` and
  `(ui/stats m)` (renders, created, destroyed, moved) inspect the mount.
  `(ui/unmount! m)` destroys the tree.
- A mount ends by itself when its root or parent is destroyed, or the
  object passed as `{:owner id}` is. Ending removes its watches, so
  long-lived atoms stop scheduling renders for dead widgets, and a render
  already queued does nothing. A separate owner also deletes the tree:

  ```clojure
  (ui/mount! nil #'inspector-view {:owner editor-window :watch [synth/state]})
  ```

  `ui/root` is then `nil`, and `unmount!` is a no-op. A dead owner or
  parent makes `mount!` throw. Watches are silenced immediately and removed
  asynchronously. From a background watch, post `unmount!` with `qt/later!`
  rather than waiting synchronously for the GUI thread.
- The view still runs on every render. An unchanged description skips parsing
  and reconciliation unless the mount needs recovery. For a changed root,
  the whole description is validated, but equal branches reuse their widgets
  and IDs without reconciling descendants. Skipped renders still count in
  `ui/stats` and emit a `:render` occurrence when observed.
- Matched widgets are kept. Only props whose *described* value changed are
  written, so typed text, selection, scroll and focus survive renders.
  `qt/set!` also skips a write when Qt already holds an equal value, so a
  controlled input (`:text @s` with `:text-edited #(reset! s %)`) keeps its
  cursor and undo history.
- Give list children a `:key`. Reordering then moves widgets instead of
  recreating them. Keys must be unique among siblings (a duplicate throws), so
  use a stable id rather than display text.
- An omitted prop is left as it is; `nil` resets it to Qt's default.
- Reconciliation removes stale `:on` handlers and installs new ones before
  writing that widget's properties, so synchronous signals reach the new
  handlers. Changed handlers replace previous handlers, never stack. A fresh
  closure makes its branch unequal even when other props are unchanged; see
  [stable handlers](#stable-handlers).
  Handlers added with `qt/on!` under your own keys are left alone.
- A throwing view goes to `qt/on-error` with `:phase :render`, and the tree
  keeps its last good state. Invalid duplicate IDs or sibling keys are also
  rejected before mutation. If applying a valid description fails after Qt
  was modified, the next successful render replaces the root. Re-read
  `ui/root` and `ui/ids`; Qt-local state is not preserved on that recovery.
  A mount inside a parent layout is re-added at the end of that layout.
- `:cell` applies only to children of a `:grid` layout; elsewhere it is
  ignored.
- `:items` is written only when the described list changes, with signals
  blocked. The current item stays selected by value (or by text for items
  without a value), otherwise the old index is clamped. If `:current-value`
  is supplied, it is applied after items on creation and whenever the
  described items or value change. Add it to `:quiet` to suppress selection
  signals for that write.
- For widget-owned background work, pass `{:owner id}` to `task/start!`. The
  task is cancelled when a render removes the widget.

Redefining `view` at the REPL takes effect on the next render. Pass the var
(`#'view`) to `mount!` so the newest definition is always used.

## After a render

Work that needs the committed widgets, rather than the description, goes in
`:after-render`:

```clojure
(ui/mount! nil #(tracker-view ctx)
           {:watch [[state tracker-input]]
            :after-render (fn [m {:keys [initial? replaced? changed?]}]
                            (update-ticker! (ui/ids m)))})
```

- `(f m info)` runs on the GUI thread after every render of `m` that
  commits. This includes the first render in `mount!`, explicit `render!`
  calls, renders queued by watches, and renders skipped because the
  description was equal (`:changed? false`). `(ui/ids m)` and `(ui/root m)`
  already refer to the new tree. `:replaced? true` means the root, and
  therefore every id, is new.
- It is not called when the view or the update fails, or when the mount
  ended during the render, for example because a handler fired by a
  property write unmounted it.
- Changing watched state inside it queues one more render, as anywhere else.
  Calling `ui/render!` on the same mount from inside it throws, so a
  callback cannot recurse into its own mount.
- If it throws, the error goes to `qt/on-error` with
  `:phase :after-render`. The render stays committed.
- Qt hasn't laid out or painted yet. Size hints are current, but geometry
  may not be. Use `qt/on-event!` with `:resize` or `:show` for final
  geometry.

The design is in the [ADR](../adr/2026-12-18-mount-after-render.md).

## Stable handlers

An `#(...)` or `(fn ...)` written inside the view is a new object on every
render and never compares equal to the previous one. Its whole branch is
then reconciled and its handlers reinstalled, even when nothing visible
changed. Create handlers once, outside the view, so that equal descriptions
are skipped:

```clojure
(let [n (atom 0)
      increment! (fn [] (swap! n inc))]
  (ui/mount! nil
    (fn [] [qt/PushButton {:text (str @n) :on {:clicked increment!}}])
    {:watch [n]}))
```

For list items, keep one handler per item key for the life of the mount,
and pass the lookup to the view:

```clojure
(defn- toggle-step! [r st]
  (swap! grid update-in [:rows r :on] #(if (% st) (disj % st) (conj % st))))

(defn seq-view [step-handler]
  (let [{:keys [rows]} @grid]
    [qt/Widget {:layout :vbox}
     (for [[r {:keys [on]}] (map-indexed vector rows)]
       [qt/Widget {:key r :layout :hbox}
        (for [st (range 16)]
          [qt/PushButton {:key st :checkable true :checked (contains? on st)
                         :on {:clicked (step-handler r st)}}])])]))

(let [step-handler (memoize (fn [r st] (fn [] (toggle-step! r st))))]
  (ui/mount! win #(seq-view step-handler) {:watch [grid]}))
```

Rules for a reused handler:

- **Capture only what identifies the action.** Use the row and step, the
  entry ID, or the date. Read everything else from current state when the
  signal fires. A handler that captures a whole entry, cached by ID alone,
  acts on old data after that entry changes.
- **Key it by what it represents, not by where it is shown.** A calendar
  that reuses day cells across months needs the date in the key, not the
  cell index.
- **Keep the cache with the mount.** A `let` around `mount!` is released
  with the mount. A global `defonce` cache retains every key and everything
  the closures capture.
- **Bound the key space.** `memoize` never evicts. That is fine for 16 steps
  per row, but not for keys that grow without limit, such as record IDs
  from a long session.

Calling a top-level function from the hoisted closure, like `toggle-step!`
above, still picks up REPL redefinitions, because the var is looked up on
each call. Redefining the closure's own body, however, needs a new mount.

In the [component probe](../research/components.md#what-the-probes-establish),
rendering 100 keyed buttons took about 4 ms with fresh closures. With
hoisted handlers it took 0.15 ms when nothing changed, and about 1.5 ms when
only the window title changed. Hoisting matters most for frequently
rendered lists. For a view that renders once per click, write handlers
wherever they read most clearly.

## Owner-bound subscriptions

Use `ui/subscribe!` for atom-driven side effects that should stop when a Qt
object is destroyed, without mounting a view:

```clojure
(def cancel-status!
  (ui/subscribe! window [state :status]
    (fn [_ message] (log/record! message))))

(cancel-status!) ; optional early cancellation; safe to repeat
```

Pass a live Qt object id and an atom or `[atom selector]`. There is no initial
callback. When the selected value changes by `=`, `(f old new)` receives the
selected values synchronously on the atom's updating thread. For a bare atom,
it receives the entire old and new values. Post widget work with `qt/later!`
and check that the owner is still live before using it. Unlike mount renders,
subscriptions do not coalesce changes or cancel work the callback already
queued.

Cancellation can be called from within a watch. It and owner destruction
silence further delivery immediately; an in-flight callback may finish. The
underlying watch is removed on a worker so ClojureNative's atom watch lock
cannot block the GUI thread during cleanup, even when no event loop is running.
Hiding a window does not destroy it or end its subscriptions.

## Limits

- A node's layout kind can't change in place; give it a new `:key` to replace
  it.
- Moving a widget to another parent recreates it.
- Items are not children. Use `:items` for `QComboBox` and `QListWidget`,
  or a [model](model.md) for model-driven views such as `QListView` and `QTableView`.
- In a closure that is the value of a `let` in a view, write
  `(fn [] …)` instead of `(fn [& _] …)`. A ClojureNative bug rejects variadic closures
  there ([ClojureNative issues](../clojurenative-issues.md)).
