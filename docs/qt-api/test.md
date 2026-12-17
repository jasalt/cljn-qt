# Simulated user input: `cljn-qt.test`

Offscreen tests should drive a UI the way a user does. Typing, clicking,
dragging and pointer events reach the application's handlers through the
same path as real input, so the test exercises the wiring and not just the
domain function behind it. Writing the property the application reads would
skip that path.

```clojure
(require '[cljn-qt.core :as qt] '[cljn-qt.test :as t])

(let [edit (t/find! root "celsius")]
  (t/type! edit "100")                        ; one edit, like a paste
  (assert (= "212" (qt/get (t/find! root "fahrenheit") :text))))
```

Run tests with `QT_QPA_PLATFORM=offscreen`. Every helper runs on the GUI
thread and returns nil. A wrong widget class or a dead id throws `ex-info`
with `:helper` and `:id`.

| helper | sends |
|---|---|
| `(t/find! root "name")` | the descendant with that `objectName`; throws when there is none |
| `(t/type! edit text)` | `QLineEdit` select-all then insert: one `textEdited` |
| `(t/keys! edit text)`, `(t/keys! edit text f)` | one key press per character at the cursor; `(f)` after each, e.g. a render |
| `(t/key! id k)`, `(t/key! id k {:modifiers #{:control} :text "a"})` | key press and release, then `settle!`. `k` is a `Qt::Key` name without `Key_` in kebab case (`:return`, `:escape`, `:page-up`, `:f1`, `:a`) or an integer |
| `(t/click! button)` | `QAbstractButton::click`: pressed, released, clicked, toggled |
| `(t/drag! slider v)` | slider down, position `v`, slider up: `valueChanged` while down |
| `(t/choose! combo i)` | `QComboBox` current index |
| `(t/choose-value! combo v)` | the `QComboBox` or `QListWidget` entry whose `:value` is `v` (see `qt/set-items!`); throws when none matches |
| `(t/mouse! id kind x y button)`, `… {:modifiers #{:shift}}` | one mouse event. `kind` is `:press` `:release` `:double-click` or `:move`; `button` is `:none` `:left` `:right` or `:middle` and is what handlers read as `:button`, also for moves |
| `(t/press! id x y button)` | move, press, release at one point |
| `(t/leave! id)` | the pointer leaves the widget |
| `(t/settle!)` | process pending events now |
| `(t/pixel id x y)` | not input: the `"#rrggbb"` colour the widget paints at `x, y`, from rendering it into an image now. Throws outside the widget |

Notes:

- Key events go to the widget with `QApplication::sendEvent`, so its event
  filters see them. Item delegates' editors are such filters.
- Qt 6 item delegates commit on Return through a queued call. `key!` settles
  after the key so a synchronous test sees the commit.
- Qt delivers `:move` without a held button only to widgets with
  `:mouse-tracking true`, as for a real pointer.
- `type!` and `keys!` differ in what handlers see. `type!` produces one
  `textEdited` with the final text. `keys!` produces one per prefix
  (`-`, `-4`), and a mounted render between keys must keep the cursor.

## Item-model contract: `cljn-qt.model-tester`

`(mt/attach! model)` attaches Qt's `QAbstractItemModelTester` in fatal mode
to item model `model` and returns it. Every later transition is checked
against the item-model contract; a violation aborts the process (qFatal).
Set `QT_FORCE_STDERR_LOGGING=1` to see the reason when stderr is redirected.
Don't attach it to `QListWidget`'s internal model.

It is a separate namespace because it needs Qt6Test, which `build.sh`
doesn't link: add `pkg-config --libs Qt6Test` where it is required, as the
7GUIs and experimental `run` scripts do.
