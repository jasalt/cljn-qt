# cljn-qt

Qt 6 Widgets for [ClojureNative](https://jank-lang.org) (formerly jank),
built for the REPL. Objects are integer handles, properties and signals are
kebab-case keywords, values are plain data, handlers can be replaced, and
object calls made from other threads run on the GUI thread while its event
loop runs. Optional layers on top add declarative UI, custom painting, list
models, class definitions and typed C++ access.

Version 0.2.0 replaces class keywords with constructors (`qt/Label` for `QLabel`);
see the [migration guide](docs/qt-api/migrating-to-0.2.md).

Formerly jank-qt: namespaces are now `cljn-qt.*` and headers `cljn_qt/*.hpp`.
The tooling and sources still use the `jank` binary and `.jank` files, which
ClojureNative keeps supporting during its
[rename](https://jank-lang.org/blog/2026-12-11-clojurenative/).

```clojure
(require '[cljn-qt.core :as qt] '[cljn-qt.ui :as ui])

(def win (qt/Widget {:window-title "Hello" :layout :vbox}))
(def label (qt/Label {:text "Hello"} win))
(qt/show! win)
(qt/set! label :text "Updated from the REPL")

;; Or declaratively, re-rendered when the atom changes:
(defonce n (atom 0))
(defn view []
  [qt/Widget {:layout :vbox}
   [qt/Label {:text (str "Count: " @n)}]
   [qt/PushButton {:text "+1" :on {:clicked #(swap! n inc)}}]])
(def app (ui/mount! nil #'view {:watch [n] :show true}))
```

## Handles or mounted views

The same constructors serve two styles. Mounted views build on handles, and
one app can use both.

| | Handles (`cljn-qt.core`) | Mounted (`cljn-qt.ui`) |
|---|---|---|
| Create | `(qt/Label opts parent)` | `[qt/Label opts]` in a view function |
| Arrange | `:layout` on the parent, then create children in it | `:layout` on the parent, children nested in its vector |
| Listen | `(qt/on! id :clicked f)`, `qt/off!` | `:on {:clicked f}` |
| Update | The handler writes every affected widget with `qt/set!` | The handler changes an atom; the view derives the widgets |
| Find a widget | Keep the returned id, or `(qt/find parent "name")` | `:id :input` in the view, then `(:input (ui/ids app))` |
| Show a window | `(qt/show! win)` | `:show true`, or `(qt/show! (ui/root app))` |
| Dispose | `(qt/destroy! win)` | `(ui/unmount! app)`, or return `nil` to remove only the widgets |

The [7GUIs examples](examples/7guis/README.md) implement the same tasks in
both styles.

### State ownership

Decide for each property who owns it:

- **Application:** derived from state, such as labels, enabled flags and
  progress. Describe it in the view and don't also write it with `qt/set!`.
- **Qt:** caret, focus, scroll position and selection during interaction.
  Leave it out of the view; it survives renders because widgets are kept.
- **Shared:** editable values such as text. The user edits them and the
  application may replace them. Store each edit in state:

  ```clojure
  [qt/LineEdit {:text (:name @state)
                :on {:text-edited #(swap! state assoc :name %)}}]
  ```

A render writes a property only when its *described* value changed since the
last render, and skips the write if Qt already holds that value. So a `:text`
that ignores edits leaves typed text alone until the described text changes,
which then replaces it. A property the view stops passing keeps its value;
pass `nil` to reset it.

`:text-edited` fires only for user edits. `:text-changed` and `:value-changed`
also fire when a render writes the value; list the property in
[`:quiet`](docs/qt-api/ui.md#controlled-widgets) to prevent that.

## Project affiliation

cljn-qt is an independent community project. It is not affiliated with ClojureNative or Clojure.

## Getting started

Requires a Unix system (tested on Linux x86-64, Fedora 44, Qt 6.11.2; and macOS 26,
Apple Silicon, Qt 6.12.1, where the full `./run-tests` suite passes offscreen).
The recommended setup uses Nix with a
[ClojureNative](https://github.com/clojurenative/clojurenative) checkout next
to this one (`../clojurenative`, submodules initialized). The flake provides
ClojureNative, Qt 6, a C++ toolchain and `pkg-config` from one pinned
nixpkgs revision. [devenv](https://devenv.sh) also works (`devenv.nix` mirrors
the flake) but its bootstrap is incompatible with the nono sandbox; plain
`nix develop` is the supported path there.

```sh
git clone --recurse-submodules https://github.com/clojurenative/clojurenative.git
git clone https://github.com/jasalt/cljn-qt.git
cd cljn-qt
nix develop -c ./dev        # first run builds ClojureNative
```

### Running under nono on macOS

Under nono's default macOS seatbelt policy, GraalVM native-image binaries
(including Babashka and the `jank` compiler) abort at startup because POSIX
semaphores are denied; allowing them needs `security.ipc_mode: "full"`
(seatbelt's `(allow ipc-posix-sem)`). Drawing a Qt window on the display
session also fails, for example with:

```text
qt.qpa.backingstore.iosurface: Failed to lock QIOSurfaceGraphicsBuffer(..., size=QSize(2160, 1280), ...) -536870206
```

Qt's macOS backing store needs `IOSurfaceRootUserClient`, which requires an
unsafe seatbelt rule. GPU access is optional. A profile that allows the
GraalVM runtime and Qt display drawing looks like this
(`~/.config/nono/profile-drafts/pi-graalvm-iosurface-test.json`):

```json
{
  "$schema": "https://nono.sh/schemas/nono-profile.schema.json",
  "extends": "nolabs-ai/pi",
  "meta": {
    "name": "pi-graalvm",
    "version": "1.0.0",
    "description": "Pi profile with POSIX semaphores allowed so GraalVM native-image binaries (babashka, clojure CLI native builds, etc.) can start. Equivalent to (allow ipc-posix-sem) in a raw seatbelt profile."
  },
  "unsafe_macos_seatbelt_rules": [
    "(allow iokit-open (iokit-user-client-class \"IOSurfaceRootUserClient\"))"
  ],
  "allow_gpu": true,
  "security": {
    "ipc_mode": "full"
  }
}
```

Start Pi (or the Qt app itself) with that profile:

```sh
nix shell 'nixpkgs#pi-coding-agent' --command nono run -v --allow-gpu --profile ~/.config/nono/profile-drafts/pi-graalvm-iosurface-test.json -- pi
```

`allow_gpu` / `--allow-gpu` is optional; the `unsafe_macos_seatbelt_rules`
entry is the part needed for Qt to draw on the display session.

`./dev [example]` runs an example in JIT mode with nREPL (default: `counter`).
Connect your editor to the printed port, open
[`examples/cljn_qt/repl_tour.jank`](examples/cljn_qt/repl_tour.jank) and
evaluate its forms in order (skip `qt/start!` when the app is already
running). `./run <example>` builds and runs an AOT binary, and `./run-tests`
(or `nix develop -c ./run-tests`) runs the headless test suite: the AOT tests,
then three JIT checks that also run on their own (skipped on Windows):

- `scripts/reload-check.sh`: a mounted view keeps working while its namespace,
  and then cljn-qt itself, is reloaded with `require :reload`.
- `scripts/smoke-examples.sh`: each example opens a window. Examples needing a
  session bus or Qt's private headers are left out.
- `examples/7guis/run checks-all`: the 7GUIs checks.

Without Nix, install ClojureNative, Qt 6 Widgets development files, `pkg-config`, a
C++ toolchain and, for a Nix ClojureNative on a non-Nix host, `patchelf`.

To use cljn-qt from your own project, see
[using it as a library](docs/using-as-a-library.md).
[jank-synth](https://github.com/jasalt/jank-synth), a live-coded synthesizer
with a cljn-qt patch editor, is a complete example (`devenv.nix`,
`scripts/env.sh`).

## Examples

| `./dev …` | Shows |
|---|---|
| `counter` | The minimal app ([source](examples/cljn_qt/counter.jank)) |
| `model-demo` | Editable `QListView` backed by a ClojureNative list model |
| `qobject-demo`, `qobject-events` | QObject classes with properties, signals and slots via `defqobject` |
| `moc-demo` | The same through raw C++ and moc, run during macro expansion |
| `dynamic-demo` | Runtime-defined classes without moc (needs Qt private headers) |
| `pyside-style-demo` | Sketch recorder: event hooks, keyed handlers, object state, painting (needs Qt private headers) |
| `dbus-monitor` | Live D-Bus signal viewer ([guide](docs/dbus-monitor.md)) |

Sources are in [`examples/cljn_qt`](examples/cljn_qt); every example also
runs standalone with `./run`.

Larger research examples, with offscreen checks and notes:
[7GUIs](examples/7guis/README.md) compares styles on the seven 7GUIs
tasks, and [experimental](examples/experimental/README.md) holds
single-question experiments beyond them.

### Set an example window icon on Linux/Wayland

On native Wayland, the desktop shell finds the window icon through a `.desktop` file whose name matches the window's app ID. Unless `desktopFileName` is set, Qt normally uses the executable name. For the standalone `target/counter` binary, install the bundled [Qt logo](assets/README.md) with a `counter.desktop` entry.

From the repository root on the machine running the desktop session:

```sh
nix develop -c ./run counter --build-only

data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
install -Dm644 assets/Qt_logo_neon_2022.svg \
  "$data_home/icons/hicolor/scalable/apps/cljn-qt.svg"

mkdir -p "$data_home/applications"
printf '%s\n' \
  '[Desktop Entry]' \
  'Type=Application' \
  'Name=cljn-qt Counter' \
  "Exec=\"$PWD/target/counter\"" \
  'Icon=cljn-qt' \
  'Terminal=false' \
  > "$data_home/applications/counter.desktop"
```

Close and reopen the example. For a different example or a JIT run, check its actual app ID (shown here for Counter):

```sh
nix develop -c env WAYLAND_DEBUG=1 QT_QPA_PLATFORM=wayland ./target/counter 2>&1 | grep set_app_id
```

Match the `.desktop` filename to the reported ID, with `.desktop` appended. To give your own app a stable ID, call `(qt/set! (qt/app) :desktop-file-name "org.example.App")` before showing its first window, and install `org.example.App.desktop`.

## Documentation

API guides in [`docs/qt-api`](docs/qt-api):

- [Migrating from 0.1.0](docs/qt-api/migrating-to-0.2.md): constructors replace `qt/make` and class keywords
- [Core](docs/qt-api/core.md): objects, properties, signals, events, values, threading and error rules
- [Declarative UI](docs/qt-api/ui.md): `ui/build` and `ui/mount!`
- [Simulated user input](docs/qt-api/test.md): `cljn-qt.test` for offscreen tests
- [Threads and tasks](docs/qt-api/threads.md): Qt's threading rules and `cljn-qt.task`
- [Paint widgets](docs/qt-api/paint.md) and [list models](docs/qt-api/model.md)
- [Native Qt API](docs/qt-api/native.md) through `cpp/` interop, and [native resources](docs/qt-api/resource.md) (images, byte arrays)
- Defining classes: [`defclass`](docs/qt-api/class.md) (choose a backend), [`defwidget`](docs/qt-api/widget.md) (virtual overrides), [`defqobject`](docs/qt-api/defqobject.md), [raw moc](docs/qt-api/moc.md), [runtime classes](docs/qt-api/dynamic.md)

Background:

- [ClojureNative gotchas](docs/clojurenative-gotchas.md) and [ClojureNative issues](docs/clojurenative-issues.md): read before writing ClojureNative code against this library
- [PySide parity](docs/pyside-parity.md) and [beyond PySide](docs/pyside-improvement.md) (design plan, benchmarks)
- [Design decisions](docs/adr) and [Qt signals vs reactive signals](docs/concepts/qt-signals-vs-datastar.md)
- [Research background](docs/research/README.md) for the example experiments, and the archived [GitHub issues](docs/github-issues/README.md)

## Known issues

### Windows

An AOT binary that has resolved a stack trace (for example with `ex-map`) can
exit with code 139 and drop buffered output, about once in five runs. In
`./run-tests` this appears as a test that `exited non-zero` with no output
(usually `native-test`), and rerunning passes. The crash is in ClojureNative's
cpptrace dependency at process exit, not in Qt. See the
[reproducible draft](docs/upstream-issues/2026-12-21-cpptrace-exit-segfault/README.md)
and [ClojureNative issues](docs/clojurenative-issues.md) #14.

## Limits

Widgets classes are a whitelist (`JQT_CLASSES` in
[`src/cljn_qt/kernel.hpp`](src/cljn_qt/kernel.hpp)), extended by the class
definition macros. No QML. One `QApplication` per process. C++ header changes
need a rebuild. AOT binaries have no nREPL. Details in the
[core guide](docs/qt-api/core.md#limits).

## License

MIT. The C++ interop and error/lifecycle patterns are adapted from
[glimmer-qt](https://github.com/jasalt/jankyard/tree/master/glimmer-qt); see
[`LICENSE`](LICENSE).
