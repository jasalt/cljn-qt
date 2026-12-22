# Migrating from 0.1.0 to 0.2.0

0.2.0 replaces class keywords with constructors, as in
[cljn-wxwidgets](https://github.com/jasalt/cljn-wxwidgets) (`wx/Button`).
There is no compatibility mode. Code that needs the old API can use the
`0.1.0` tag.

| 0.1.0 | 0.2.0 |
|---|---|
| `(qt/make :QLabel {:text "x"} win)` | `(qt/Label {:text "x"} win)` |
| `(qt/make :QWidget)` | `(qt/Widget)` |
| `[:QPushButton {:text "OK"}]` in a view | `[qt/PushButton {:text "OK"}]` |
| `(qt/make :Pad {} win)`, a `defclass`, `defwidget` or `defqobject` class | `(Pad {} win)`: the form defines the constructor `Pad` in its namespace |
| `(dynamic/define! "Counter" spec)` returns `:Counter` | returns a constructor: `(Counter props parent)` |

A constructor name is the Qt class name without the leading `Q`. Calling it
creates an object. As the head of a `ui` node vector it describes the node and
creates nothing. `ui/parse` and `ui/build` reject a keyword, symbol or string
head with a message naming the nearest constructors, also for misspellings
(`[:QLable]` suggests `qt/Label`). The names are in the error's
`:suggestions`, and `(qt/nearest-constructors x)` returns them.

## What changed

- `qt/make` is no longer public. Replace `(qt/make :QFoo …)` with `(qt/Foo …)`.
- `ui/create!` takes the parsed node's `:ctor` and calls it. A parsed node has
  both `:ctor` (the constructor) and `:class` (the class keyword, e.g.
  `:QLabel`). Other reconcilers should call the constructor.
- `(qt/constructor-class f)` returns the class keyword of a constructor, or
  nil for any other value. It never calls `f`. `dynamic/instance-of?`,
  `dynamic/superclass` and `dynamic/super` accept a constructor or a class
  keyword. `:extends` in a `:runtime` spec accepts a runtime class name, a
  class keyword or a constructor.
- `defwidget`, `defqobject`, `defclass` and `dynamic/define!` all evaluate to
  the constructor. Before, they returned a string, nil, a keyword or a symbol.
- `(qt/describe qt/Slider)` works the same as `(qt/describe :QSlider)`.
- Each class has exactly one constructor value. Redefining a constructor, or
  defining another var for the same class, reuses it.
- There is no public way to create an object from a class keyword. Pick the
  constructor in code, e.g. `({:label qt/Label :button qt/PushButton} kind)`.
- Property, signal and layout keywords are unchanged: `:window-title`,
  `:clicked`, `:vbox`.
- Serialized views need an application-defined map from data to constructors.
  Don't resolve user data to arbitrary functions.

## Computed classes

Pass the constructor, not a keyword or a string:

```clojure
(doseq [ctor [qt/Label qt/PushButton]] (ctor {:text "x"} win))
(if big? qt/ComboBox qt/ListWidget)
```

To compare, use the class keyword rather than the function:
`(= :QPushButton (qt/constructor-class ctor))`.

## Reloading

Constructors are anonymous functions that keep their identity. Each class has
one, so a constructor value captured before a reload is the same value after
it. See
[`docs/clojurenative-issues.md`](../clojurenative-issues.md) #6 and #15 for why
`defn` values can't be used.

AOT builds keep a module cache in `target/_cache`. It doesn't notice changes to
macros defined in other modules, so delete it after changing `defconstructor`,
`defwidget` or `defqobject`.
