# Generated overrides: `defwidget`

`cljn-qt.widget/defwidget` generates a C++ subclass whose virtual functions
call ClojureNative. It uses only public Qt headers and works in both JIT and AOT builds.
`cljn-qt.paint` and `cljn-qt.model` are built on it.

```clojure
(require '[cljn-qt.core :as qt] '[cljn-qt.widget :as w])

(defn press! [id e] (println "pressed at" (:x e) (:y e)) true)

(w/defwidget Pad :QWidget
  {:mouse-press-event #'press!
   :size-hint (fn [_] {:width 200 :height 100})
   :close-event (fn [id _] (not (qt/state id :dirty)))})   ; false vetoes

(def pad (Pad {:window-title "pad"}))
```

`defwidget` defines the constructor `Pad` in the current namespace and
evaluates to it.

## Supported overrides

The set is curated. Each entry in `w/overrides` has a C++ signature, rules
for converting arguments and results, and a fallback. `(w/doc-overrides)`
prints them.

| Key | Bases | Handler | Fallback |
|-----|-------|---------|----------|
| `:paint-event` | QWidget | `(fn [id w h])`; draw with `cljn-qt.paint` primitives | base |
| `:mouse-press-event`, `:mouse-release-event`, `:mouse-move-event`, `:key-press-event` | QWidget | `(fn [id event])` | base |
| `:resize-event` | QWidget | `(fn [id event])`; the base runs first | — |
| `:close-event` | QWidget | `(fn [id event])`; `false` vetoes | base |
| `:size-hint`, `:minimum-size-hint` | QWidget | `(fn [id])` → `{:width :height}` | base |
| `:row-count` (required) | QAbstractListModel, QAbstractTableModel | `(fn [id])` → integer | `0` |
| `:column-count` (required) | QAbstractTableModel | `(fn [id])` → integer | `0` |
| `:data` (required) | QAbstractListModel, QAbstractTableModel | `(fn [id index role-number])` | invalid QVariant |
| `:set-data` | QAbstractListModel, QAbstractTableModel | `(fn [id index role-number value])` → truthy when changed | `false` |
| `:flags` | QAbstractListModel, QAbstractTableModel | `(fn [id index])` → integer mask | enabled, selectable |
| `:header-data` | QAbstractTableModel | `(fn [id orientation section role-number])`; orientation is `:horizontal` or `:vertical`; `nil` for none | base (section number from 1) |
| `:can-fetch-more` | QAbstractListModel, QAbstractTableModel | `(fn [id])` → truthy when more top-level rows can be fetched | `false` |
| `:fetch-more` | QAbstractListModel, QAbstractTableModel | `(fn [id])`; only called while `:can-fetch-more` is truthy | nothing |
| `:role-names` | QAbstractListModel, QAbstractTableModel | `(fn [id])` → `{"name" role}` | Qt's standard roles |

Event maps have the same shape as in `qt/on-event!`. Model indexes are
`{:row :column :model id}`. An event handler that returns anything except
`:default` or `false` accepts the event. For list and table
models, use `cljn-qt.model`'s notification functions (`insert!`, `changed!`,
`changed-cells!`, …); they work with any generated model.

## Fallback policy

The fallback is used, and ClojureNative is not called, when:

- the object is still being constructed. Virtual functions called from a
  constructor are skipped this way. Only the constructor marks the object ready, so
  a class instantiated directly in C++ always uses the fallback;
- the handler returns `:default`, or `nil` for value overrides;
- the handler throws, or its result does not convert. The error goes to
  `qt/on-error` with `:phase :override` and `:override :size-hint` (for
  example).

## Live code and limits

- Handlers are looked up on every call, so pass vars to make redefinition
  live. `(w/set-handlers! 'Pad {...})` swaps handlers for declared overrides.
- The set of overridden functions is fixed when the class compiles. Class
  names are global C++ names. Re-evaluating a `defwidget` (REPL,
  `require :reload`) with the same base and override keys only replaces the
  handlers. A different base or key set throws an ex-info naming the compiled
  shape: use a new name or restart.
- `defwidget` compiles C++, so it must be a top-level form ahead of the first
  a constructor such as `Pad`.
- A generated class has no `Q_OBJECT`, so it can't add signals, slots or
  properties. Use `qt/state` for data, and a separate `defqobject` or runtime
  object for new signals (plan phase 3b).
- Adding a virtual means adding a registry entry in `widget.jank`, with a
  trampoline in `widget.hpp` if it needs a new conversion.
