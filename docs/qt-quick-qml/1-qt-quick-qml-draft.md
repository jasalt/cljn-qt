# Qt Quick / QML integration with ClojureNative

I think **QML would be a particularly good fit for ClojureNative and the current `cljn-qt` architecture**. More so than it might initially appear.

Having reviewed `../kemai/` and the current state of `../cljn-qt/`, most of the difficult infrastructure needed to expose ClojureNative application logic to QML already exists.

The missing piece is primarily the QML engine integration, not another application framework.

I would approach it as an **alternative presentation backend for `cljn-qt`**, alongside Qt Widgets, rather than a replacement for the existing wrapper.

---

## 1. The big picture

Currently, `jktt` uses ClojureNative for everything, including describing and manipulating the widget tree.

### Current architecture

```text
┌──────────────────────────────────────────────┐
│             ClojureNative                    │
│                                              │
│  jktt.qt                                     │
│  jktt.settings                               │
│  jktt.projects                               │
│  jktt.statistics                             │
│                                              │
│  Hiccup-like UI descriptions                 │
│  Widget event handlers                       │
│  Explicit rendering and reconciliation       │
├──────────────────────────────────────────────┤
│  cljn-qt.ui                                  │
│  cljn-qt.core                                │
│  cljn-qt.native                              │
├──────────────────────────────────────────────┤
│              Qt Widgets                      │
└──────────────────────────────────────────────┘
```

### Proposed QML architecture

```text
┌──────────────────────────────────────────────┐
│                QML                           │
│                                              │
│  Main.qml                                    │
│  TrackerPage.qml                             │
│  SettingsPage.qml                            │
│  ProjectsPage.qml                            │
│  StatisticsPage.qml                          │
│                                              │
│  Layout, styling, bindings, animations        │
├──────────────────────────────────────────────┤
│             Qt Quick                         │
│         QQmlApplicationEngine                │
├──────────────────────────────────────────────┤
│        QObject properties and signals        │
│        Q_INVOKABLE methods                   │
│        QAbstractListModel                    │
├──────────────────────────────────────────────┤
│  cljn-qt.qml                ← new            │
│  cljn-qt.class              ← existing       │
│  cljn-qt.model              ← existing       │
│  cljn-qt.task               ← existing       │
├──────────────────────────────────────────────┤
│             ClojureNative                    │
│                                              │
│  jktt.tracker                                │
│  jktt.view-model                             │
│  jktt.app                                    │
│  jktt.domain                                 │
│  jktt.clockify / jktt.kimai                  │
└──────────────────────────────────────────────┘
```

The important distinction is that **QML would own the presentation tree, while ClojureNative would own the application state and behaviour**.

There would be no need to implement another UI reconciliation engine.

---

## 2. How Kemai does it

Kemai is a useful reference because it already has a reasonably clean separation between Qt Quick presentation and native application logic.

### Application startup

In `../kemai/code/app/main.cpp`, Kemai initializes a regular `QApplication`, not just `QGuiApplication`.

```cpp
QApplication app(argc, argv);
```

Then it creates the QML engine:

```cpp
QQmlApplicationEngine engine;

engine.setInitialProperties({
    {"logJournal", QVariant::fromValue(&logJournal)}
});

engine.loadFromModule("Kemai", "Main");

return QApplication::exec();
```

This is significant for `cljn-qt`: the existing `QApplication` and event loop can remain in place.

There is no need to replace the application runtime, and features such as `QSystemTrayIcon` can continue to work.

### Native application objects

Kemai exposes its controllers to QML through Qt's meta-object system.

For example, `../kemai/code/app/context/kemaiContext.h` contains declarations along these lines:

```cpp
class KemaiContext : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString lastAccountName
               READ lastAccountName
               NOTIFY lastSessionChanged)

    Q_PROPERTY(bool autoLoginPending
               READ autoLoginPending
               NOTIFY autoLoginPendingChanged)

    Q_INVOKABLE void login(
        const QString &host,
        const QString &token,
        bool rememberLogin,
        const QString &profileName = {}
    );

    Q_INVOKABLE void logout();
};
```

The session controller exposes considerably more state:

```cpp
Q_PROPERTY(bool hasActiveTimesheet
           READ hasActiveTimesheet
           NOTIFY activeTimesheetChanged)

Q_PROPERTY(QString activeTimesheetDuration
           READ activeTimesheetDuration
           NOTIFY activeTimesheetChanged)

Q_PROPERTY(bool refreshing
           READ isRefreshing
           NOTIFY refreshingChanged)
```

It also exposes Qt item models for activities, tasks and time entries.

### QML side

QML can then use these objects naturally:

```qml
Label {
    text: session.activeTimesheetDuration
}

Button {
    text: session.hasActiveTimesheet ? "Stop" : "Start"
    enabled: !session.refreshing
}
```

The properties automatically update the controls when their corresponding `NOTIFY` signals are emitted.

Kemai's `Main.qml` also owns the current session reference and reacts to login success.

### Division of responsibilities

| Responsibility | Kemai |
|---|---|
| Application lifecycle | C++ |
| HTTP requests | C++ |
| Authentication | C++ |
| Persistent settings | C++ |
| Domain logic | C++ |
| Session state | C++ QObjects |
| Collections | C++ Qt models |
| UI hierarchy | QML |
| Styling | QML |
| Animations | QML |
| Property bindings | QML |
| Interaction routing | QML and C++ |

For `jktt`, ClojureNative would replace most of Kemai's application-specific C++.

---

## 3. What `cljn-qt` already provides

This is where the current architecture becomes interesting.

The `cljn-qt` README explicitly says there is no QML support. However, the wrapper already implements most of the underlying abstractions QML needs.

| Capability | Existing implementation | QML relevance |
|---|---|---|
| QApplication lifecycle | `cljn-qt.core` | Reuse directly |
| GUI thread dispatch | `cljn-qt.core` | Reuse directly |
| QObject identity and lifetime | `kernel.hpp` | Reuse directly |
| Signal connections | `cljn-qt.core` | Reuse directly |
| Native signal bindings | `cljn-qt.native` | Reuse directly |
| QObject class definitions | `cljn-qt.class` | Expose application controllers |
| Generated Qt metadata | `cljn-qt.moc` | Properties, signals, invokables |
| Runtime Qt metadata | `cljn-qt.dynamic` | Interactive controller definitions |
| QVariant conversion | `cljn-qt.convert` | Native/QML value exchange |
| QAbstractListModel | `cljn-qt.model` | QML ListView models |
| Background tasks | `cljn-qt.task` | Asynchronous controller actions |
| Resource handling | `cljn-qt.resource` | QML and asset packaging |
| QML engine management | **Missing** | New integration |
| QML type registration | **Missing** | Later integration |
| QQuickItem support | **Missing** | Later integration |

In other words, the wrapper has already solved much of the harder problem: **making objects implemented in ClojureNative look like ordinary Qt objects**.

QML does not fundamentally care whether a QObject's behaviour is implemented in C++, Python, Rust or ClojureNative. It interacts with Qt's meta-object system.

---

## 4. The most promising existing abstraction: `defclass`

Consider the existing API documented in:

```text
../cljn-qt/docs/qt-api/class.md
```

It supports three class implementation backends:

| Backend | Implementation | Relevant use |
|---|---|---|
| `:generated` | Generated native subclass | Custom widgets and models |
| `:moc` | Qt moc-generated metadata | Stable QML-facing controllers |
| `:runtime` | Dynamic QMetaObject | REPL-defined QML-facing controllers |

The `:moc` backend already supports:

- QObject subclasses.
- Properties.
- Property notification signals.
- Signals.
- Slots.
- `Q_INVOKABLE` methods.

That is almost precisely the API Kemai's controllers expose.

### Hypothetical tracker controller

Using the existing `defclass` style, a tracker adapter could look like this:

```clojure
(ns jktt.quick.tracker
  (:require [cljn-qt.core :as qt]
            [cljn-qt.class :as cls]
            [cljn-qt.moc]
            [jktt.tracker :as tracker]))

(defn toggle! [self]
  (tracker/toggle! (context-for self)))

(defn refresh! [self]
  (tracker/load! (context-for self)))

(defn pause! [self]
  (tracker/pause! (context-for self)))

(cls/defclass TrackerController
  {:backend :moc
   :extends :QObject

   :properties
   [{:name "running"
     :type :bool
     :default false
     :notify "runningChanged"}

    {:name "busy"
     :type :bool
     :default false
     :notify "busyChanged"}

    {:name "elapsed"
     :type :string
     :default "00:00:00"
     :notify "elapsedChanged"}

    {:name "status"
     :type :string
     :default ""
     :notify "statusChanged"}]

   :methods
   [{:name "toggle"
     :params []
     :handler #'toggle!}

    {:name "refresh"
     :params []
     :handler #'refresh!}

    {:name "pause"
     :params []
     :handler #'pause!}]})
```

This is illustrative code based on the existing class API; `context-for` represents application-specific context lookup.

Conceptually it generates the equivalent of:

```cpp
class TrackerController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running ... NOTIFY runningChanged)
    Q_PROPERTY(bool busy ... NOTIFY busyChanged)
    Q_PROPERTY(QString elapsed ... NOTIFY elapsedChanged)
    Q_PROPERTY(QString status ... NOTIFY statusChanged)

public:
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void pause();
};
```

The implementation of each method dispatches back to ClojureNative.

There is no need for application-specific C++ controller files.

---

## 5. What the QML would look like

Given that controller, the tracker page becomes relatively straightforward.

### `qml/TrackerPage.qml`

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: root

    required property QtObject tracker

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            text: root.tracker.elapsed

            font.pixelSize: 36
            font.weight: Font.Medium

            Layout.alignment: Qt.AlignHCenter
        }

        TextField {
            id: description

            placeholderText: "What are you working on?"

            Layout.fillWidth: true
            enabled: !root.tracker.busy
        }

        RowLayout {
            Layout.fillWidth: true

            Button {
                text: root.tracker.running
                      ? "Stop"
                      : "Start"

                enabled: !root.tracker.busy

                onClicked: root.tracker.toggle()

                Layout.fillWidth: true
            }

            Button {
                text: "Pause"

                visible: root.tracker.running
                enabled: !root.tracker.busy

                onClicked: root.tracker.pause()
            }
        }

        BusyIndicator {
            running: root.tracker.busy
            visible: running

            Layout.alignment: Qt.AlignHCenter
        }

        Label {
            text: root.tracker.status

            visible: text.length > 0
            wrapMode: Text.Wrap
            textFormat: Text.PlainText

            Layout.fillWidth: true
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
```

This example omits draft synchronization, projects and time entries to illustrate the boundary.

Notice what disappears compared to the current Widgets implementation:

- Explicit widget IDs for accessing controls from application code.
- Explicit calls to set label text.
- Explicit enabled-state updates.
- Explicit visibility management.
- Most rendering synchronization.
- Manual creation and destruction of conditional controls.

QML's property binding engine handles those.

---

## 6. Bridging Clojure atoms and QML properties

This is probably the most important design question.

The existing `jktt` application uses immutable Clojure maps held in atoms.

```clojure
{:snapshot {:running ...
            :entries [...]
            :projects [...]}

 :busy false
 :status ""
 :form {:description "Implement checkout"
        :project-id "p1"
        :task-id "t2"
        :billable true}}
```

I would **keep that state model**.

I would not migrate application state into dozens of independent mutable QObject properties.

Instead, expose a projection of the Clojure state through a QObject.

```text
                        User interaction
                               │
                               ▼
                         QML control
                               │
                       Q_INVOKABLE
                               │
                               ▼
                   ClojureNative action
                               │
                               ▼
                         swap! state
                               │
                           add-watch
                               │
                               ▼
                       Pure projection
                               │
                       Changed properties
                               │
                               ▼
                          QObject
                               │
                        NOTIFY signals
                               │
                               ▼
                         QML bindings
```

### Pure presentation function

```clojure
(defn tracker-properties
  [{:keys [snapshot busy status paused]}]

  {:running (some? (:running snapshot))
   :paused (some? paused)
   :busy (boolean busy)
   :status (or status "")})
```

This belongs naturally in the existing `jktt.view-model` namespace.

### Synchronization adapter

A simplified implementation:

```clojure
(defn sync-properties! [controller old new]
  (let [before (tracker-properties old)
        after  (tracker-properties new)]

    (doseq [[property value] after
            :when (not= value (get before property))]

      (qt/set! controller property value))))
```

Install it as a watch:

```clojure
(add-watch state ::qml
  (fn [_ _ old new]
    (qt/later!
      #(sync-properties! controller old new))))
```

The actual implementation should also coalesce updates, handle ownership and avoid delivering stale queued changes after destruction.

The important point is that `qt/set!` updates a real QObject property. Its `NOTIFY` signal causes QML to reevaluate dependent bindings.

### A general-purpose wrapper abstraction

I think this deserves a generic abstraction in `cljn-qt`, independent of the tracker.

For example, a hypothetical API:

```clojure
(binding/bind!
  controller
  state
  tracker-properties)
```

Or:

```clojure
(binding/bind!
  controller
  {:source state
   :project tracker-properties
   :owner owner
   :coalesce true})
```

That could also benefit existing Qt Widgets applications.

It would turn a considerable amount of application-specific watch/render boilerplate into a reusable primitive.

### Why not expose the atom directly?

QML needs to know which property changed and when.

A Clojure atom does not provide Qt metadata or property-level notification signals.

Passing it directly to QML would bypass the binding engine and require an additional interoperability mechanism.

The QObject projection makes the boundary explicit and testable.

---

## 7. Collections: `QAbstractListModel` is already available

This is one of the strongest arguments for trying QML with `cljn-qt`.

The existing:

```text
../cljn-qt/src/cljn_qt/model.jank
```

already implements a ClojureNative-backed `QAbstractListModel`, including custom role names.

The documentation even describes these as:

```clojure
:roles {role-number "qmlName"}
```

### ClojureNative side

An illustrative recent-entry model:

```clojure
(def entry-roles
  {256 "entryId"
   257 "description"
   258 "projectName"
   259 "duration"
   260 "running"})
```

```clojure
(defn make-entry-model [rows owner]
  (model/make
    {:roles entry-roles

     :row-count
     (fn [_]
       (count @rows))

     :data
     (fn [_ {:keys [row]} role]
       (let [entry (nth @rows row)]
         (case role
           256 (:id entry)
           257 (:description entry)
           258 (:project-name entry)
           259 (:duration entry)
           260 (:running entry)
           nil)))}

    owner))
```

### QML side

```qml
ListView {
    id: entries

    required property var entryModel

    model: entryModel

    clip: true
    reuseItems: true

    delegate: ItemDelegate {
        required property string entryId
        required property string description
        required property string projectName
        required property string duration

        width: ListView.view.width

        contentItem: RowLayout {
            ColumnLayout {
                Layout.fillWidth: true

                Label {
                    text: description
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Label {
                    text: projectName
                    opacity: 0.65
                }
            }

            Label {
                text: duration
            }
        }
    }
}
```

QML handles delegate creation and recycling.

This would be particularly attractive for `jktt`'s recent-entry history, which currently has custom row construction, scrolling and rendering logic.

### Model update strategy

The existing model API supports operations such as:

- Model reset.
- Row insertion.
- Row removal.
- Data change notification.

I would start with model resets on snapshot changes, then introduce incremental updates if profiling shows they are necessary.

For example:

```clojure
(model/reset! entry-model
  #(reset! rows new-rows))
```

One thing to benchmark is the number of QML → Qt → ClojureNative calls to retrieve individual roles. A large list can produce many synchronous model callbacks.

If that becomes expensive, an optional native `QVariant`-backed row cache could be introduced later.

---

## 8. The missing `cljn-qt.qml` namespace

I would implement this upstream as an optional extension.

```text
cljn-qt/
└── src/
    └── cljn_qt/
        ├── core.jank
        ├── class.jank
        ├── model.jank
        ├── task.jank
        ├── ...
        ├── qml.jank          ← new
        └── qml.hpp           ← new
```

### Proposed minimal API

All APIs in this section are hypothetical.

```clojure
(require '[cljn-qt.qml :as qml])
```

#### Create an engine

```clojure
(def engine (qml/engine))
```

#### Load a QML document

```clojure
(qml/load! engine "qml/Main.qml")
```

#### Load with initial properties

```clojure
(qml/load! engine "qml/Main.qml"
  {:properties
   {"tracker" (qml/object controller)
    "entries" (qml/object entry-model)}})
```

#### Load a packaged module

```clojure
(qml/load-module! engine "Jktt" "Main")
```

#### Retrieve the root object

```clojure
(qml/root engine)
```

#### Destroy an engine

```clojure
(qml/destroy! engine)
```

#### Inspect errors

```clojure
(qml/on-warnings! engine
  (fn [warnings]
    (doseq [warning warnings]
      (println warning))))
```

#### Add import paths

```clojure
(qml/add-import-path! engine "resources/qml")
```

### Why `qml/object`?

`cljn-qt` represents Qt objects on the ClojureNative side through numeric object IDs.

This creates a subtle conversion problem.

For example:

```clojure
{"count" 42
 "controller" 87}
```

The wrapper cannot infer whether `87` represents an integer or a QObject handle.

An explicit reference wrapper solves this:

```clojure
{"count" 42
 "controller" (qml/object 87)}
```

The implementation resolves the object ID and supplies a real QObject pointer through `QVariant`.

That distinction belongs in the wrapper, not in application code.

---

## 9. Native integration could initially be quite small

The native part would be responsible for QML-specific operations that are inconvenient or ambiguous through the existing generic API.

Conceptually:

```cpp
namespace jqt::qml
{
    using Engine = QQmlApplicationEngine;

    inline Engine *create_engine(QObject *parent)
    {
        return new Engine(parent);
    }

    inline void load_file(
        Engine *engine,
        QString const &path,
        QVariantMap const &properties)
    {
        engine->setInitialProperties(properties);

        engine->load(
            QUrl::fromLocalFile(path)
        );
    }

    inline QObject *root(Engine *engine)
    {
        auto const roots = engine->rootObjects();

        return roots.isEmpty()
            ? nullptr
            : roots.first();
    }
}
```

The actual implementation would integrate with:

- `jqt::id_of`.
- Existing object registries.
- Destruction hooks.
- QVariant conversion.
- GUI thread enforcement.
- Structured error reporting.

It should also handle the fact that QML component creation can be asynchronous and that an engine may own multiple root objects.

### Initial dependencies

For the existing Nix environment, the main additional dependency would be Qt Declarative.

Conceptually:

```nix
packages = [
  qt.qtbase
  qt.qtwayland
  qt.qtdeclarative
];
```

With build flags for:

```text
Qt6Qml
Qt6Quick
Qt6QuickControls2
```

And optionally:

```text
Qt6QuickWidgets
```

The Nix environment also needs the QML module import paths configured correctly, not just the Qt platform plugin path.

I would keep these dependencies optional so ordinary Widgets applications do not pay the additional build and deployment cost.

---

## 10. QML type registration: avoid solving the hardest problem first

The existing `cljn-qt` documentation identifies QML registration as a difficult open problem.

From:

```text
../cljn-qt/docs/pyside-parity.md
```

> `QmlElement`-style registration of runtime types needs private QML registration and an engine setup.

That is a real limitation.

However, **QML type registration and exposing QObject instances to QML are different problems**.

There are three integration levels.

### Level 1 — Inject existing QObject instances

```clojure
(def controller
  (qt/make :TrackerController {} owner))

(qml/load! engine "qml/Main.qml"
  {:properties
   {"tracker" (qml/object controller)}})
```

```qml
ApplicationWindow {
    required property QtObject tracker

    visible: true

    TrackerPage {
        tracker: parent.tracker
    }
}
```

Advantages:

- Public Qt APIs.
- No QML type registration required.
- Compatible in principle with existing moc and runtime QObjects.
- ClojureNative controls object creation.
- Explicit lifetimes.
- Excellent starting point for REPL development.

Disadvantages:

- Limited static type information in QML.
- Reduced IDE completion and `qmllint` assistance.
- Some QML compiler optimizations unavailable.

**This is where I would start.**

### Level 2 — Expose registered singleton instances

Eventually:

```clojure
(qml/register-singleton!
  "Jktt"
  1 0
  "Tracker"
  controller)
```

Allowing:

```qml
import Jktt 1.0

Label {
    text: Tracker.elapsed
}
```

This is convenient for truly application-global services, such as preferences or logging.

However, singleton registration has restrictions around engine instances, thread affinity and ownership. It is less attractive for account-specific or window-specific state.

### Level 3 — Register instantiable QML types

The Kemai-style approach:

```qml
import Jktt

TrackerController {
    id: tracker
}
```

Or:

```qml
AccountsController {
    id: accounts

    onLoginSucceeded: ...
}
```

Hypothetical wrapper API:

```clojure
(qml/register-type!
  :TrackerController
  {:uri "Jktt"
   :version [1 0]
   :name "TrackerController"})
```

This requires considerably more infrastructure.

For moc-generated native classes, a generated registration path using public Qt templates should be feasible, subject to the generated class constructors and build pipeline.

For runtime-generated meta-objects, registration is more complicated and potentially dependent on private Qt APIs.

I would defer it until Level 1 is working and its limitations have been demonstrated.

### Comparison

| Feature | Instance injection | Singleton | Registered type |
|---|---|---|---|
| QML can read properties | Yes | Yes | Yes |
| QML can call methods | Yes | Yes | Yes |
| QML can observe signals | Yes | Yes | Yes |
| QML can instantiate controller | No | No | Yes |
| Explicit Clojure ownership | Excellent | Good | More complex |
| REPL friendliness | Excellent | Moderate | More complex |
| Static QML tooling | Limited | Depends | Best with type metadata |
| Implementation effort | Low | Medium | High |

For `jktt`, Level 1 might actually be sufficient indefinitely.

---

## 11. How this would change the current `jktt` architecture

I would retain most of the application.

### Reusable largely unchanged

```text
src/jktt/
├── app.jank
├── domain.jank
├── chrono.jank
├── config.jank
├── clockify.jank
├── kimai.jank
├── curl.jank
├── http.jank
├── jsonx.jank
├── log.jank
└── view_model.jank
```

### Reusable with some refactoring

```text
tracker.jank
tray.jank
accounts.jank
reports.jank
```

For example, the account verification logic recently added in `app/verify-account` is already independent of the presentation toolkit.

The widget-specific parts of `accounts.jank` would be replaced by QML, but credential validation, discovery and configuration storage would remain.

### New frontend

```text
src/jktt/
└── quick/
    ├── main.jank
    ├── session.jank
    ├── tracker.jank
    ├── accounts.jank
    ├── entries.jank
    ├── projects.jank
    └── statistics.jank

qml/
├── Main.qml
├── Theme.qml
├── pages/
│   ├── TrackerPage.qml
│   ├── ProjectsPage.qml
│   ├── StatisticsPage.qml
│   └── SettingsPage.qml
├── components/
│   ├── AccountCard.qml
│   ├── EntryDelegate.qml
│   ├── TimerDisplay.qml
│   ├── ProjectSelector.qml
│   └── DurationChart.qml
└── dialogs/
    ├── EditEntryDialog.qml
    └── ConfirmStopDialog.qml
```

And retain:

```text
src/jktt/qt.jank
```

during the experimental phase.

Potentially providing two executables:

```text
jktt-qt        Qt Widgets
jktt-quick     Qt Quick
```

Both would share the same application use cases and configuration.

This allows direct comparison without destabilizing the existing application.

---

## 12. Settings and accounts as an example

The newly implemented Settings account management is an excellent candidate for showing the difference.

Currently, the implementation needs explicit operations to:

- Show and hide account editors.
- Show and hide buttons.
- Enable and disable controls during connection.
- Clear verification state.
- Update status labels.
- Populate workspace choices.

A QML-facing account controller could expose:

```clojure
{:configured true
 :active false
 :editing false
 :connecting false
 :verified false
 :account-name "Alice"
 :server-url "https://kimai.example.com"
 :message ""}
```

And methods:

```text
edit()
cancel()
verify(server, token)
save()
activate()
remove()
```

The QML becomes declarative:

```qml
GroupBox {
    id: root

    required property QtObject account

    title: account.providerName

    ColumnLayout {
        anchors.fill: parent

        Label {
            text: account.accountName
            visible: account.configured
        }

        Label {
            text: account.active ? "Active" : "Saved"
            visible: account.configured
        }

        TextField {
            id: server

            visible: account.editing && account.requiresServer
            placeholderText: "https://kimai.example.com"

            Layout.fillWidth: true
        }

        TextField {
            id: token

            visible: account.editing
            echoMode: TextInput.Password
            placeholderText: "API token"

            Layout.fillWidth: true
        }

        Button {
            text: "Test connection"

            visible: account.editing
            enabled: !account.connecting

            onClicked: account.verify(server.text, token.text)
        }

        BusyIndicator {
            running: account.connecting
            visible: running
        }

        Label {
            text: account.message
            textFormat: Text.PlainText
            visible: text.length > 0
        }

        Button {
            text: "Use account"

            visible: account.configured && !account.active

            onClicked: account.activate()
        }
    }
}
```

The QML owns the visibility expressions.

ClojureNative only needs to report the meaningful state.

This is similar to Kemai's profile handling, but with immutable Clojure data underneath.

I would keep credentials out of readable QML controller properties. Pass entered credentials into an action and clear the input after successful saving, rather than exposing the saved secret back to QML.

---

## 13. REPL development could be particularly good

This is where ClojureNative could offer a better development experience than a conventional C++/QML application.

Currently, changing the Widgets UI often requires:

```clojure
(require 'jktt.qt :reload)

(jktt.qt/rebuild!)
```

Whereas a QML application could potentially support two independent reload mechanisms.

### Reload application logic

```clojure
(require 'jktt.quick.tracker :reload)
```

When handlers are dispatched through Clojure vars, existing controllers can use the new implementations without being reconstructed, provided the QObject shape has not changed.

### Reload presentation

Hypothetical API:

```clojure
(qml/reload! engine)
```

The implementation could:

1. Preserve the application service.
2. Preserve controller QObjects.
3. Preserve the tracker state atom.
4. Destroy the old QML presentation objects.
5. Clear the appropriate component cache or recreate the engine.
6. Reload the QML document.
7. Inject the existing controllers again.

```text
Before reload                  After reload

Clojure state ───────────────► Clojure state
      │                              │
Controller ──────────────────► Controller
      │                              │
Old QML tree                   New QML tree
      ✕
```

This could preserve the active account, server state, timer, project data and any drafts explicitly kept in Clojure state.

QML-local state, such as focus, open menus and scroll positions, would not automatically survive.

### File watching

Eventually:

```clojure
(qml/watch! engine
  {:paths ["qml"]
   :debounce-ms 150})
```

Then the workflow could be:

```text
Edit QML file
     ↓
Save
     ↓
Automatic view reload
     ↓
Existing application state reused
```

This would be a compelling development environment when combined with the existing nREPL workflow.

For reliable reload, controller ownership must be independent of the disposable QML engine or root tree. I would make controller objects explicitly C++-owned from QML's perspective.

---

## 14. Runtime `defclass` could be especially interesting

The experimental runtime meta-object backend in `cljn-qt` is unusually relevant here.

It allows the construction of Qt metadata at runtime without running moc for every class definition.

Hypothetically:

```clojure
(cls/defclass TimerController
  {:backend :runtime

   :properties
   [{:name "elapsed"
     :type :string
     :default "00:00:00"
     :notify "elapsedChanged"}]

   :methods
   [{:name "toggle"
     :params []
     :handler #'toggle!}]})
```

Combined with QObject instance injection, this could allow:

```text
REPL defines controller
          ↓
Runtime QMetaObject constructed
          ↓
Controller injected into QML
          ↓
QML binds to properties
          ↓
REPL changes controller behaviour
```

This would avoid the need for QML type registration for many development scenarios.

### Important limitation

QML caches property and method metadata.

Changing the structure of an already-exposed runtime QObject is different from changing the implementation of an existing method.

For example:

```clojure
;; Adding a new property
{:name "dailyTotal"
 :type :string
 :notify "dailyTotalChanged"}
```

I would expect this to require:

- Creating a new version of the class.
- Creating a new QObject instance.
- Rebinding or recreating the affected QML components.

The existing runtime class versioning support is a promising foundation, but it would need to be tested against QML's metadata caches.

I would not assume this works safely until demonstrated.

### Suggested starting approach

Use the `:moc` backend for the first QML prototype.

Then repeat the same test with `:runtime`.

That separates QML integration problems from experimental runtime meta-object problems.

---

## 15. What about writing QML in Clojure instead?

There are two possible directions.

### Option A — Native `.qml` files

```qml
Button {
    text: tracker.running ? "Stop" : "Start"

    onClicked: tracker.toggle()
}
```

### Option B — Clojure DSL generating QML

Hypothetically:

```clojure
[:Button
 {:text (qml/expr "tracker.running ? 'Stop' : 'Start'")
  :on-clicked (qml/expr "tracker.toggle()")}]
```

Or a more ambitious DSL:

```clojure
[:Button
 {:text (bind
          (if (.running tracker)
            "Stop"
            "Start"))

  :on-clicked (call tracker :toggle)}]
```

I would **strongly prefer Option A**, at least initially.

Native QML files provide:

- Qt Creator support.
- QML language server.
- `qmllint`.
- QML formatting.
- QML profiling.
- Native binding syntax.
- Designer tooling.
- Standard component libraries.
- Existing ecosystem examples.
- Easier comparison against Kemai.

Generating QML introduces another language implementation problem:

- Expression translation.
- Identifier resolution.
- JavaScript semantics.
- Property bindings.
- Compilation errors.
- Source locations.
- Debugging generated code.

There is little reason to take that on when native QML already provides a declarative language specifically designed for Qt Quick.

ClojureNative is more valuable on the application side of the boundary.

---

## 16. Qt Quick's rendering model and threading

This is an important architectural consideration.

Qt Widgets and Qt Quick have fundamentally different rendering architectures.

### Qt Widgets

```text
GUI thread
    │
    ├── Events
    ├── Widget layout
    ├── ClojureNative callbacks
    └── QPainter operations
```

### Qt Quick

Depending on the platform and selected render loop:

```text
GUI thread                       Render thread
    │                                  │
    ├── QML bindings                   │
    ├── JavaScript                     │
    ├── QObject properties             │
    ├── ClojureNative callbacks        │
    │                                  │
    └── Scene synchronization ────────►│
                                       ├── Scene graph
                                       ├── Batching
                                       ├── GPU rendering
                                       └── Presentation
```

The existing `cljn-qt` research proposal already recognizes this limitation:

```text
../cljn-qt/docs/research/research-proposal.md
```

It notes that Qt Quick scene-graph ownership and render-thread execution introduce constraints beyond the current paint widget.

I agree with that assessment.

### Recommended rule

**Keep ClojureNative application callbacks on the GUI thread or explicitly managed application workers.**

Do not initially implement ClojureNative callbacks for:

- `QQuickItem::updatePaintNode()`.
- Render-thread scene graph operations.
- Custom GPU rendering.
- Per-frame synchronization callbacks.

None of those are necessary for the basic QML integration.

Ordinary QML properties, invokable methods, signals and item models are enough to build the majority of a desktop application.

---

## 17. Statistics and custom drawing

`jktt.chart` currently has custom QPainter-based rendering.

There are several ways to move that to Qt Quick.

| Approach | Advantages | Disadvantages |
|---|---|---|
| QML `Rectangle` delegates | Simple, GPU-friendly, declarative | Many objects for large datasets |
| Qt Quick Shapes | Vector graphics, flexible paths | Additional rendering considerations |
| QML Canvas | Familiar drawing API | JavaScript and texture upload costs |
| `QQuickPaintedItem` | Reuse QPainter techniques | New native integration and rendering overhead |
| Custom scene-graph item | Maximum control | Considerably more complex |

For the existing stacked daily duration chart, I would probably start with ordinary QML items.

For example:

```qml
Rectangle {
    width: 24
    height: hours * pixelsPerHour

    color: projectColor

    Behavior on height {
        NumberAnimation {
            duration: 180
            easing.type: Easing.OutCubic
        }
    }
}
```

The calculation of durations, groups, ranges and segment positions remains in ClojureNative.

QML handles presentation and transitions.

That avoids introducing a custom render-thread integration just to display a modest number of chart bars.

The existing `QPainter` implementation can remain for tray icons and the Widgets frontend.

---

## 18. Can Widgets and QML coexist?

Yes. There are several integration options.

### Option A — Separate QML frontend

```text
QApplication
    │
    ├── QQmlApplicationEngine
    │       └── ApplicationWindow
    │
    └── QSystemTrayIcon
```

This is closest to Kemai.

**My preferred long-term architecture.**

### Option B — Embed QML in the existing Widgets application

Using `QQuickWidget`:

```text
QApplication
    │
    └── QWidget
          │
          └── QStackedWidget
                ├── Tracker      QWidget
                ├── Reports      QWidget
                ├── Projects     QWidget
                └── Settings     QQuickWidget
```

This would allow migrating one page at a time.

For example, the account settings could be implemented in QML without replacing the tracker window.

Advantages:

- Gradual experimentation.
- Existing window lifecycle remains.
- Existing tracker and tray code remain.
- Direct comparison between two implementations.

Disadvantages:

- Two styling systems.
- More complicated focus handling.
- Additional rendering overhead.
- `QQuickWidget` disables Qt Quick's threaded render loop.
- More complicated sizing and ownership.

I would consider it a useful experimental bridge rather than the desired final architecture.

### Option C — Embed a `QQuickView`

Using `QWidget::createWindowContainer()`.

This gives a native Quick window inside the Widgets hierarchy, with its own stacking, focus and platform constraints.

I would avoid it unless `QQuickWidget` performance becomes a demonstrated problem.

---

## 19. KDE Plasma integration

One area where QML has a particularly interesting advantage is KDE.

Qt Quick applications can use:

- Qt Quick Controls.
- Qt Quick Layouts.
- KDE Kirigami.
- Plasma-compatible control styles.
- System palettes.
- Native theme integration where supported.

For example:

```qml
import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    pageStack.initialPage: TrackerPage {}
}
```

Kirigami would offer:

- Adaptive layouts.
- Navigation.
- Standard settings components.
- Inline messages.
- Responsive desktop/mobile presentation.
- KDE appearance conventions.

However, I would not introduce Kirigami as a dependency in the initial `cljn-qt` integration.

The wrapper should remain independent of KDE Frameworks.

Applications could opt into Kirigami through ordinary QML imports and packaging dependencies.

Kemai itself is also evidence that a polished Qt Quick application does not inherently require Kirigami.

---

## 20. Testing implications

The existing pure Clojure tests remain valuable and largely unchanged.

The GUI tests, however, need a Quick-specific automation layer.

Currently, much of `jktt.automation` assumes Widgets:

```clojure
(qt/find owner "start-stop")
```

QML objects also have `objectName`:

```qml
Button {
    objectName: "start-stop"

    onClicked: tracker.toggle()
}
```

An equivalent lookup may work through QObject traversal for many objects, although the QML visual tree and QObject ownership tree are not always identical.

I would introduce:

```clojure
(require '[cljn-qt.quick-test :as quick-test])
```

With an API such as:

```clojure
(quick-test/find! root "start-stop")

(quick-test/click! root "start-stop")

(quick-test/type! root "description" "Task")

(quick-test/text root "elapsed-time")
```

For headless tests:

```bash
QT_QPA_PLATFORM=offscreen
QT_QUICK_BACKEND=software
```

The initial smoke suite should validate the bridge itself:

1. Load a QML document.
2. Inject a ClojureNative QObject.
3. Read a property in QML.
4. Update the property from ClojureNative.
5. Verify the binding updates.
6. Invoke a ClojureNative method from QML.
7. Deliver a signal to QML.
8. Populate a ListView from `cljn-qt.model`.
9. Destroy and reload the presentation.
10. Verify controller lifetime and cleanup.

Only after those pass would I start migrating substantial application UI.

---

## 21. Suggested upstream roadmap for `cljn-qt`

I would implement this in small, independently useful stages.

### Phase 1 — QML engine bootstrap

```text
cljn-qt.qml
```

- Optional Qt Declarative dependency.
- `QQmlApplicationEngine` creation.
- Load local `.qml` files.
- Root object access.
- Structured load errors.
- Engine destruction.
- Offscreen smoke tests.

**Goal:** A ClojureNative application can open a QML window.

### Phase 2 — Existing QObject integration

- Explicit QObject references.
- Initial property injection.
- `defclass :moc` controller.
- Property notifications.
- QML → ClojureNative method calls.
- ClojureNative → QML signals.
- Lifetime management.

**Goal:** A QML counter whose application state lives in a Clojure atom.

### Phase 3 — Models

- Verify `cljn-qt.model` with QML ListView.
- Custom role names.
- Model resets and incremental changes.
- Delegate lifecycle.
- Benchmark synchronous data callbacks.

**Goal:** A QML list backed by ClojureNative data.

### Phase 4 — REPL workflow

- Preserve controllers across QML reload.
- Component cache management.
- Optional file watching.
- Runtime `defclass` interoperability.
- Error recovery without restarting the application.

**Goal:** Edit both QML and ClojureNative interactively.

### Phase 5 — QML modules and packaging

- Resource-based document loading.
- Import path management.
- Module loading.
- AOT executable integration.
- Optional QML compilation and tooling support.

**Goal:** Ship a self-contained application rather than depend on source-tree QML files.

### Phase 6 — Advanced integration

Only when required:

- Singleton registration.
- Instantiable native QML types.
- Generated type metadata for tooling.
- `QQuickWidget`.
- Custom `QQuickItem` subclasses.
- Scene graph extensions.

---

## 22. Suggested first example application

Rather than starting with the time tracker, I would add a small example to `cljn-qt`.

```text
examples/
└── quick_counter/
    ├── main.jank
    └── Main.qml
```

### `main.jank`

Illustrative end-state API:

```clojure
(ns quick-counter.main
  (:require [cljn-qt.core :as qt]
            [cljn-qt.class :as cls]
            [cljn-qt.moc]
            [cljn-qt.qml :as qml]))

(defonce counter (atom 0))

(defn increment! [self]
  (swap! counter inc))

(defn decrement! [self]
  (swap! counter dec))

(cls/defclass Counter
  {:backend :moc
   :extends :QObject

   :properties
   [{:name "count"
     :type :int
     :default 0
     :notify "countChanged"}]

   :methods
   [{:name "increment"
     :params []
     :handler #'increment!}

    {:name "decrement"
     :params []
     :handler #'decrement!}]})

(defn -main [& _]
  (qt/run!
    (fn []
      (let [engine (qml/engine)
            controller (qt/make :Counter {})]

        (qt/set! controller :count @counter)

        (add-watch counter ::render
          (fn [_ _ _ value]
            (qt/set! controller :count value)))

        (qml/load! engine "Main.qml"
          {:properties
           {"counter" (qml/object controller)}})))))
```

For brevity this omits cleanup and assumes GUI-thread mutations.

### `Main.qml`

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    required property QtObject counter

    width: 360
    height: 240

    visible: true
    title: "ClojureNative + Qt Quick"

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 20

        Label {
            text: window.counter.count

            font.pixelSize: 64

            Layout.alignment: Qt.AlignHCenter
        }

        RowLayout {
            Button {
                text: "−"

                onClicked: window.counter.decrement()
            }

            Button {
                text: "+"

                onClicked: window.counter.increment()
            }
        }
    }
}
```

Then, from the nREPL:

```clojure
(reset! quick-counter.main/counter 42)
```

The QML window updates automatically.

That small example would demonstrate the complete bidirectional architecture:

```text
QML button
    ↓
QObject invokable
    ↓
ClojureNative function
    ↓
Atom
    ↓
QObject property
    ↓
Qt NOTIFY signal
    ↓
QML label
```

Once this works reliably, the rest is largely application engineering.

---

## 23. Widgets versus QML for `jktt`

| Aspect | Current Qt Widgets | Proposed Qt Quick |
|---|---|---|
| UI language | ClojureNative hiccup | QML |
| Application language | ClojureNative | ClojureNative |
| Declarative UI | Wrapper-provided | Native |
| Reactive bindings | Explicit reconciliation | Native property bindings |
| Styling | Palette, QSS, custom painting | QML components and themes |
| Animations | More manual | First-class |
| Responsive layouts | Explicit handling | Declarative layouts and states |
| Large lists | Models or widget management | Virtualized delegates |
| Traditional desktop controls | Excellent | Good, style-dependent |
| Native desktop appearance | Strong | Platform/style-dependent |
| REPL development | Already working | Potentially excellent |
| Build complexity | Lower | Higher |
| Deployment size | Smaller | Larger |
| Runtime maturity in `cljn-qt` | Established | Not implemented |
| Separation of presentation | Moderate | Strong |
| Pure ClojureNative codebase | Yes | No |

I would not assume Qt Quick is automatically faster. The relevant performance measurements would be startup time, memory usage, model callback overhead, frame latency and behaviour under the current JIT and AOT environments.

Its strongest advantage here is architectural and presentational, rather than guaranteed performance.

---

## My recommendation

I would pursue Qt Quick integration upstream in `cljn-qt`, with five guiding principles:

1. **Use native QML files.** Do not implement a Clojure-to-QML compiler.
2. **Reuse existing QObject infrastructure.** `defclass`, `defqobject`, `model` and `task` are the foundation.
3. **Start with QObject instance injection.** Avoid runtime QML type registration initially.
4. **Keep immutable application state in ClojureNative.** QObject properties are reactive projections, not the primary source of truth.
5. **Keep Qt Quick optional.** Preserve the existing Qt Widgets backend and its lightweight dependency set.

For `jktt`, I would then build a parallel experimental Quick frontend starting with the tracker page and account settings.

The most attractive end result would be:

> **ClojureNative for application logic, immutable state, concurrency and native integration; QML for declarative presentation, layout, styling and animation; Qt's meta-object system as the bridge between them.**

That is essentially the architecture Kemai demonstrates with C++, but with the additional advantages of Clojure's data-oriented programming model and interactive REPL development.

No repository changes made in this review.