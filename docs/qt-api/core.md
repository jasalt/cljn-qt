# Core API (`cljn-qt.core`)

The kernel: integer object handles, kebab-case properties and signals, plain
values, replaceable handlers and synchronous GUI-thread calls.

```clojure
(require '[cljn-qt.core :as qt])
(def win (qt/Widget {:window-title "Hello" :layout :vbox}))
(def label (qt/Label {:text "Hello"} win))
(qt/show! win)
(qt/set! label :text "Updated from the REPL")
```

`examples/cljn_qt/repl_tour.jank` walks through the API form by form.

## Functions

- Lifecycle: `start!`, `run!`, `stop!`/`quit!`, `running?`.
- Application: `(qt/app)` returns the `QApplication`'s object id, so `get` and `set!` reach its properties, e.g. `(qt/set! (qt/app) {:quit-on-last-window-closed false :desktop-file-name "org.example.App" :application-name "Example"})`. Keep a tray application running with no visible window, and let Wayland compositors match the window to its desktop entry.
- Objects: the constructors (`Widget`, `Label`, `PushButton`, …), `add!`, `show!`, `destroy!`, `alive?`, `info`, `tree`, `find`, `children`.
- Properties: `get`, `set!`, `set-quiet!`, `props`, `describe`.
- Items: `items`, `set-items!`, `item-data`, `current-data`, `select-value!` for `QComboBox` and `QListWidget`. See [item values and roles](#item-values-and-roles).
- Quiet sections: `(qt/quietly id f)` runs `f` on the GUI thread with `id`'s signals blocked and restores the previous state, even when `f` throws. Use it for several writes that are not user input, e.g. `(qt/quietly list #(do (qt/set-items! list labels) (qt/set! list :current-row row)))`. Other objects still emit.
- Methods: `(qt/invoke! id :start)`, `(qt/invoke! timer :start 250)`, `(qt/invoke! combo :item-text 1)` call a public slot or `Q_INVOKABLE` method on the GUI thread and return its result (nil for void). Method names are kebab-case keywords (`:select-all`, `:set-current-index`), or an exact signature string (`"start(int)"`). A keyword picks the overloads that take this many arguments and tries them in declaration order until one accepts the values, so `(qt/invoke! label :set-num 3)` calls `setNum(int)` and `2.5` calls `setNum(double)`. Arguments convert as for `set!`, plus registered enums and flags as keywords and `QModelIndex` as `{:row :column :model}`. Enum results come back as keywords, as `get` reads enum properties. `describe` lists methods under `:methods`. Unknown names throw with `:suggestions`, a wrong argument count with `:signatures`, and values no overload accepts with `:phase :convert`. Plain C++ member functions that are not slots (`QComboBox::addItems`, `QWidget::update(QRect)`) are not reachable by reflection; use [`native/with`](native.md). `invoke!` calls are not reported to `observe!`, but signals and property changes they cause through handlers are.
- Events: `(on-event! id :mouse-button-press f)` handles any QEvent type (kebab-case name) on any object through an event filter, before the object sees it. `f` gets a map (`:type`, plus `:x :y :button :modifiers` for mouse, `:key :text :auto-repeat :modifiers` for keys, `:width :height` for resize, `:delta-x :delta-y` for wheel); returning exactly `true` consumes the event, and `:ignore` consumes it and marks it ignored, which vetoes a `:close` (`(on-event! win :close (fn [_] (hide-to-tray!) :ignore))`). `off-event!` removes it. This replaces common PySide `mousePressEvent`/`keyPressEvent`/`closeEvent` overrides. To draw, use [`cljn-qt.paint`](paint.md); for other virtual overrides, [`defwidget`](widget.md).
- Object state: `(qt/assoc-state! id :k v)`, `(qt/swap-state! id f & args)`, `(qt/state id)` / `(qt/state id :k)` attach arbitrary ClojureNative data to any live object (like PySide's `self.attr`). Nothing is stored in Qt; state is dropped when the object is destroyed, and reading a dead object's state throws.
- Signals: `on!`, `off!`, `handlers`. `(on! id signal f)` replaces the signal's default handler; `(on! id signal key f)` adds a handler under `key` alongside others, and `(off! id signal key)` removes just that one. Handlers run in connection order; a throwing handler is reported and the rest still run. `handlers` returns keyword keys for default (fewest-argument) overloads and exact signature strings for other overloads, so none are hidden. These keys can be passed directly to `off!`.
- Scheduling: `later!`, `gui`, `*gui-timeout-ms*`, `on-error`.
- Observation: `(qt/observe! key f)` calls `f` on the GUI thread with one map per property write made through `set!`/`set-quiet!`, per signal or event delivered to cljn-qt handlers, and per `ui/mount!` render. Every map has `:kind` (`:write`, `:signal`, `:event`, `:render`), a process-wide increasing `:seq` and `:t-ns`. Writes add `:id :prop :value :old :new :quiet`, where `:old`/`:new` are read back from Qt. Signals add `:id :signal :args :handlers` and events add `:id :event :consumed`. Renders add `:root :replaced :stats`, the counts this render added. Re-registering a key replaces that observer in place; `(qt/unobserve! key)` removes one and `(qt/unobserve!)` removes all. Nothing is built while no observer is registered. Writes or signals caused by an observer are not observed, and a throwing observer is reported through `on-error` with `:phase :observer` without stopping the occurrence or other observers. Libraries can report their own occurrences with `(when (qt/observing) (qt/emit! {:kind ...}))`. Qt's own internal changes, and writes made through `cpp/` interop, are not seen. See the [ADR](../adr/2026-12-13-observation-hook.md).
- Batching: `(qt/batch! [[:set! a {:text "x"}] [:show! w]])` runs several `set!`, `set-quiet!`, `show!`, `destroy!`, `add!` and `assoc-state!` operations in one GUI-thread call. Ops are checked first, then run in order; a failure throws with `:index` and `:op`.

Each built-in class has a constructor named after it without the leading `Q`:
`(qt/Label)`, `(qt/Label props)` and `(qt/Label props parent)` create a
`QLabel`. `[qt/Label props]` describes the same node in a [`ui`](ui.md) tree
without creating anything. `(qt/describe qt/Label)` lists its properties,
signals and methods. `(qt/nearest-constructors :QLable)` returns the names of
the closest constructors (`["qt/Label"]`), as `ui` error messages do. Constructors accept the same construction options as
`ui/build`:

```clojure
(def bar (qt/Widget {:layout [:hbox {:margins 0 :spacing 4}]} win))
(qt/ComboBox {:items ["Sine" "Square" "Saw"] :current-text "Saw"} bar)
```

`:layout` accepts `:vbox`, `:hbox`, `:grid`, or `:flow` (a wrapping row),
optionally paired with a map of `:spacing` and `:margins` (one integer or
`[left top right bottom]`). `:items` populates a `QComboBox` or `QListWidget`
before Qt properties are written, so initial selection can refer to an item.

A constructor places ordinary child widgets through the parent's layout or container. Pass
`:stretch` for a box or flow layout, or `:cell [row column]` (optionally with
row and column spans) for a grid. For an existing child, `place!` accepts
those same placement options; `add!` accepts `{:stretch n}` or
`{:row r :column c}`.

For `QStackedWidget`, `QTabWidget` and `QSplitter`, a constructor and `add!` append a page or pane instead. Supply a tab label with `(qt/Widget {:tab-title "Tasks"} tabs)` or `(add! tabs page {:tab-title "Tasks"})`. Set `:current-index` after adding pages. A `QScrollArea` takes one content widget; adding a different widget while occupied throws. Non-widget objects such as timers still use ordinary parent ownership with their constructors.

Windows such as `QDialog`, `QMenu`, and `QMainWindow` keep their window
behavior when given a parent. The parent owns them, but they do not consume a
layout position or a container slot. To create a window from an ordinary
widget class, use the construction-only `:window-type` option (`:window`,
`:dialog`, `:tool`, `:popup`, or `:tooltip`):

```clojure
(qt/Frame {:window-type :popup :layout :vbox} win)
```

This does not show, position, or make the new window modal.

A keyword signal selects the overload with fewest arguments, so `:clicked` selects `clicked()`. Use an exact signature such as `"clicked(bool)"` to select another overload. Handlers receive signal arguments positionally.

`destroy!` defers deletion to the event loop; once the loop has stopped it deletes immediately.

## Names and values

| Qt | ClojureNative |
|---|---|
| `windowTitle`, `valueChanged` | `:window-title`, `:value-changed` |
| `Qt::Horizontal` | `:horizontal` |
| `Qt::AlignLeft \| Qt::AlignTop` | `#{:align-left :align-top}` |
| bool, integer, double, `QString` | boolean, integer, floating-point number, string |
| `QSize` | `{:width w :height h}` |
| `QPoint` | `{:x x :y y}` |
| `QRect` | `{:x x :y y :width w :height h}` |
| `QPointF`, `QSizeF`, `QRectF` | the same maps, with doubles |
| `QColor` | `"#rrggbb"` (`"#aarrggbb"` when translucent); writes also take names and keywords such as `:dark-blue` |
| `QStringList`, `QUrl` | vector of strings, string |
| `QModelIndex` | `{:row r :column c :model id}`, or `nil` |
| unsupported readable value | its string, or `nil` |

Read-only properties (`describe` reports them as `:read-only`) read with the same conversions and throw on write. Writing `nil` resets a resettable property and otherwise throws. `set!` preserves Qt signal behavior and skips the write when Qt already holds an equal value (setters such as `QLineEdit::setText` would otherwise reset the cursor); `set-quiet!` uses `QSignalBlocker`. Writes from a map occur in key order. Unknown properties and invalid values throw `ex-info` with `:class`, `:prop`, and `:suggestions`.

## Item values and roles

```clojure
(qt/ComboBox
  {:items [{:text "Studio" :value :north :roles {:tool-tip "North entrance"}}
           {:text "Studio" :value :south}]
   :current-value :south})
```

`qt/items` still returns the text labels. `qt/set-items!` accepts strings and
item maps in the same list. It keeps the selection by stable value, or by
text when the old item has no value. If there is no match, it clamps the old
index to the new list size. It blocks selection signals and returns `false`
without rebuilding when text and data are unchanged.

`:value` is stored in Qt's `UserRole` and round-trips as a ClojureNative value;
use unique non-`nil` values for items you want to distinguish. `:roles` takes
Qt role keywords (such as `:tool-tip`) or non-negative integer role IDs. Role
payloads use the normal `QVariant` conversions. Use `:text` for display/edit
roles and `:value` for `:user-role`, rather than putting them in `:roles`.

`(qt/item-data id index)` and `(qt/current-data id)` read `:value`; add a role
argument to read other data. Missing rows, selections and data return `nil`.
`(qt/select-value! id value)` selects the first match, or clears selection for
`nil` or a missing value. It returns whether an item matched and emits normal
selection signals unless the widget is quieted.

## Threading and REPL rules

Object operations (the constructors, `get`, `set!`, `on!`, `gui`, …) may be called from any thread while the event loop runs: calls from outside the GUI thread are queued and waited on, up to `*gui-timeout-ms*` (default 5000). Before an application exists they run inline; once the loop has stopped, calls from other threads throw `"cljn-qt: GUI event loop is stopped"`. Lifecycle functions have their own thread rules (see [below](#lifecycle-and-nrepl)): `run!` must be called on the application thread. Handlers and `later!` jobs run on the GUI thread. Do long work in a `future`, then update widgets with normal API calls or `later!`; a busy GUI thread causes callers to receive a `"GUI thread busy"` exception, whose `:started?` says whether the work may still take effect. `cljn-qt.task` runs background work with progress, cancellation and results delivered on the GUI thread. See [threads.md](threads.md).

Re-evaluating `on!` replaces that signal's handler (or the handler under the same key). Pass a var (`#'on-click`) when redefinition should take effect immediately. Use `defonce` for windows you do not want to recreate on every evaluation.

Callback exceptions go to `(@on-error e ctx)` and do not terminate the app by default; `ctx` has `:kind`, `:phase` (`:handler`, `:override` or `:call`; `ui` adds `:render` and `:after-render`) and `:id` with `:signal` (`:override` for native overrides) or `:context`. When one of a signal's handlers throws, the others still run. An `on-error` that itself throws is reported and the app keeps running. `run!` with `{:on-error :quit}` exits and rethrows. If `run!`'s setup function throws, `run!` always stops and rethrows.

## Lifecycle and nREPL

- `start!` runs Qt on a `future` (Linux REPL mode) and requires a fresh process; it cannot be restarted after stopping. Use `run!` on the main thread for portable applications.
- `run!` may be called again only on the original application thread. After the loop stops, calls from other threads fail rather than touching Qt objects on the wrong thread.
- Only one `QApplication` and one active event loop are supported.
- AOT nREPL is not available in the tested ClojureNative runtime, so standalone `{:nrepl? true}` is a no-op unless `qt/nrepl-start` has been set. `./dev` runs in JIT mode and installs the nREPL starter.

## Limits

The class whitelist is the `JQT_CLASSES` X-macro in `src/cljn_qt/kernel.hpp`; adding a class takes one entry and a rebuild. Classes defined with [`defqobject`](defqobject.md), [`defwidget`](widget.md) or [`dynamic/define!`](dynamic.md) are added through a runtime factory registry. There is no QML support. C++ header changes require recompilation and are not REPL-redefinable (`build.sh` clears the affected module cache).

## Platform notes

Tested on Linux x86-64, Fedora 44, Qt 6.11.2, with `QT_QPA_PLATFORM=offscreen`:

- **S1:** `start!` created the application and event loop on a `future`; a label was created, shown offscreen, read and written.
- **S2:** AOT nREPL failed to link because the ClojureNative static runtime lacks native server/JIT symbols. `./dev` therefore uses `run-main` JIT mode; AOT applications and tests do not link nREPL.
- **S3:** 1,000 cross-thread queued property writes/reads completed (`start-test`). The smoke suite separately verifies a short-timeout error while the GUI thread sleeps.
