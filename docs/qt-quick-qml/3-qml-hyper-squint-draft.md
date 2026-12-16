Hyper is a particularly good reference for this. I've reviewed its [`defc` implementation](https://github.com/dynamic-alpha/hyper/blob/main/src/hyper/component.clj) and [example components](https://github.com/dynamic-alpha/hyper/blob/main/example/example/app.clj).

The key idea worth adopting is **multiple execution environments expressed within a single Clojure namespace**, with macros determining which compiler handles which forms.

| | Hyper | Proposed `cljn-qt` |
|---|---|---|
| Host language | JVM Clojure | ClojureNative |
| Component definition | `h/defc` | `qml/defc` |
| Presentation | HTML/Hiccup | QML/Hiccup |
| Client logic | Squint → JavaScript | Squint → QML JavaScript |
| Client runtime | Browser | Qt QML engine |
| Host–client boundary | Attributes and events | QObject properties and signals |
| Reactivity | Hyper runtime | Native QML bindings |

## 1. What it could look like

A single `src/jktt/quick/tracker.jank` namespace:

```clojure
(ns jktt.quick.tracker
  (:require [cljn-qt.qml :as qml]
            [jktt.tracker :as tracker]
            [jktt.chrono :as chrono]))

;; Ordinary ClojureNative

(defn presentation [state now]
  {:running (some? (get-in state [:snapshot :running]))
   :busy (:busy state)
   :elapsed (chrono/format-clock (:elapsed state))})

(defn toggle! [ctx]
  (tracker/toggle! ctx))

;; QML component

(qml/defc TimerDisplay
  [{:keys [elapsed running]}]

  (render
    [:Label
     {:text elapsed
      :color (if running "#2e9e5b" "#888888")
      :font.pixelSize 36
      :font.bold true}]))

(qml/defc TrackerPage
  [{:keys [tracker]}]

  (event ::toggle []
    (.toggle tracker))

  (render
    [:Page
     [:ColumnLayout
      {:anchors.fill parent
       :anchors.margins 16
       :spacing 12}

      [TimerDisplay
       {:elapsed (.-elapsed tracker)
        :running (.-running tracker)}]

      [:Button
       {:text (if (.-running tracker) "Stop" "Start")
        :enabled (not (.-busy tracker))
        :on {:clicked ::toggle}}]

      [:BusyIndicator
       {:running (.-busy tracker)
        :visible running}]]]))
```

Everything outside `qml/defc` is compiled normally by ClojureNative.

Inside `qml/defc`, structural forms are compiled to QML and expressions to JavaScript.

## 2. Generated output

### `TimerDisplay.qml`

```qml
import QtQuick
import QtQuick.Controls

Label {
    required property string elapsed
    required property bool running

    text: elapsed
    color: running ? "#2e9e5b" : "#888888"

    font.pixelSize: 36
    font.bold: true
}
```

### `TrackerPage.qml`

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: root

    required property QtObject tracker

    function toggle() {
        root.tracker.toggle();
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        TimerDisplay {
            elapsed: root.tracker.elapsed
            running: root.tracker.running
        }

        Button {
            text: root.tracker.running ? "Stop" : "Start"
            enabled: !root.tracker.busy

            onClicked: root.toggle()
        }

        BusyIndicator {
            running: root.tracker.busy
            visible: running
        }
    }
}
```

The generated output is illustrative and assumes property type declarations or inference and simplified JavaScript emission.

## 3. Component segments

Hyper's segmented component definitions translate nicely to QML.

```clojure
(qml/defc AccountCard
  [{:keys [account]}]

  (state editing false)
  (state show-token false)

  (computed connected
    (and (.-configured account)
         (not (.-connecting account))))

  (event ::edit []
    (set! editing true))

  (event ::cancel []
    (set! editing false)
    (set! (.-text token) ""))

  (event ::verify []
    (.verify account
             (.-text server)
             (.-text token)))

  (mount []
    (js/console.log "Account card created"))

  (render
    [:GroupBox
     {:title (.-providerName account)}

     [:ColumnLayout

      [:Label
       {:text (.-accountName account)
        :visible connected}]

      [:TextField
       {:id server
        :visible editing
        :placeholderText "Server URL"}]

      [:TextField
       {:id token
        :visible editing
        :echoMode (if show-token
                    TextInput.Normal
                    TextInput.Password)}]

      [:Button
       {:text "Test connection"
        :visible editing
        :on {:clicked ::verify}}]

      [:Button
       {:text "Edit"
        :visible (not editing)
        :on {:clicked ::edit}}]]]))
```

| DSL segment | Generated QML |
|---|---|
| Component arguments | `required property` |
| `state` | Mutable `property` |
| `computed` | `readonly property` binding |
| `event` | JavaScript function / signal handler |
| `mount` | `Component.onCompleted` |
| `unmount` | `Component.onDestruction` |
| `render` | Declarative QML object tree |
| `signal` | QML signal declaration |
| `effect` | Explicit signal/change handler |

Unlike Hyper, `render` would not produce a new virtual tree on every update. It would produce a **static QML component definition containing reactive bindings**.

That is an important simplification.

## 4. Explicit native and QML execution boundaries

I'd borrow another idea from Hyper: explicitly distinguish host-side execution from client-side execution.

For example, a hypothetical higher-level component:

```clojure
(qml/defc Counter
  [{:keys [count]}]

  ;; ClojureNative
  (action ::increment [ctx]
    (swap! (:state ctx) update :count inc))

  ;; QML JavaScript
  (event ::clicked []
    (js/console.log "Clicked")
    (dispatch ::increment))

  ;; QML structure
  (render
    [:Button
     {:text (str "Count: " count)
      :on {:clicked ::clicked}}]))
```

The macro could generate both:

- A native QObject controller with an invokable `increment` method.
- A QML component invoking that controller.

```text
              qml/defc
                  │
        ┌─────────┴─────────┐
        ▼                   ▼
 ClojureNative             QML
        │                   │
 Native actions         UI structure
 State projections      Squint expressions
 QObject metadata       Local UI state
        │                   │
        └── Qt meta-object ─┘
```

This could eventually remove much of the explicit controller boilerplate described in the previous proposal.

## 5. Where Squint fits

Instead of implementing our own Clojure-expression-to-JavaScript compiler, delegate that part to Squint.

```clojure
(let [percentage (* 100 (/ elapsed target))]
  (if (> percentage 100)
    "#d9534f"
    "#2e9e5b"))
```

Squint could produce the JavaScript equivalent of:

```javascript
{
    const percentage = 100 * (elapsed / target);

    return percentage > 100
        ? "#d9534f"
        : "#2e9e5b";
}
```

The QML emitter places it into a binding:

```qml
color: {
    const percentage = 100 * (elapsed / target);

    return percentage > 100
        ? "#d9534f"
        : "#2e9e5b";
}
```

This offers considerably more expressive power than maintaining a custom expression translation table.

### Important compatibility considerations

Hyper embeds Squint's JVM compiler and provides its JavaScript core library to the browser. ClojureNative cannot directly reuse that JVM integration.

Also, Qt's QML JavaScript environment is not a browser or Node.js runtime.

The integration would need to investigate:

- Squint-generated JavaScript compatibility with Qt's JavaScript engine.
- Eliminating automatic ES module imports where inappropriate.
- Providing a QML-compatible subset of Squint's core library.
- Preserving QML property dependency tracking.
- Symbol resolution and identifier munging.
- Avoiding unnecessary runtime library calls for simple property bindings.
- Differences between JavaScript truthiness and Clojure semantics.

I would prototype this before committing to Squint as a dependency.

## 6. Build architecture

Initially, I'd keep Squint entirely outside the deployed application.

```text
src/jktt/quick/tracker.jank
              │
       Read namespace forms
              │
       Extract qml/defc
              │
        Component AST
              │
      ┌───────┴────────┐
      ▼                ▼
 QML emitter      Squint compiler
      │                │
      └───────┬────────┘
              ▼
   target/qml/TrackerPage.qml
              │
         Qt QML engine
```

A JVM Clojure build helper could reuse Squint directly, as Hyper does. Alternatively, a persistent Node-based Squint compiler process could provide compilation services during development.

Meanwhile, ClojureNative's `qml/defc` macro would expand into native component descriptors and action registrations.

Following Hyper's implementation, compilation can happen during the build, but **component registration must survive AOT compilation** rather than relying solely on macro-expansion side effects.

## 7. REPL experience

The ideal workflow:

```clojure
(require 'jktt.quick.tracker :reload)
```

```clojure
(qml/reload! TrackerPage)
```

```clojure
(qml/source TrackerPage)
;; => generated QML
```

```clojure
(qml/preview! TimerDisplay
  {:elapsed "01:25:43"
   :running true})
```

That last capability would be especially nice: previewing individual components with ordinary Clojure data, without launching the complete tracker.

## Recommendation

I'd adopt Hyper's **component authoring model**, but not its rendering architecture.

- **ClojureNative** — application state, business logic and native actions.
- **Hiccup** — declarative QML structure.
- **Squint** — local JavaScript expressions and event handlers.
- **QML** — native reactive bindings, layout, animation and rendering.
- **`cljn-qt`** — QObject bridge, models and lifecycle.

The particularly compelling result is that an application could be authored almost entirely in `.jank` namespaces, with neither application-specific C++ nor separate `.qml` source files required, while still producing standard QML consumed by Qt Quick.