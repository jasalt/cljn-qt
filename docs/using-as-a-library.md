# Using cljn-qt from another project

cljn-qt has no package; projects load it from source. Put this repository,
[ClojureNative](https://github.com/clojurenative/clojurenative) and your
project side by side:

```sh
git clone --recurse-submodules https://github.com/clojurenative/clojurenative.git
git clone https://github.com/jasalt/cljn-qt.git
mkdir my-app && cd my-app
```

## Nix flake (recommended)

Use ClojureNative from Nix and take Qt from the **same nixpkgs revision** that ClojureNative is
built with. ClojureNative and Qt then share one C library, and ClojureNative's JIT loads Qt
directly. This is a reduced, Linux-only version of this repository's own
[`flake.nix`](../flake.nix); on macOS, start from that file instead, since Qt's
frameworks need the extra include setup in its `shellHook`.

`flake.nix`:

```nix
{
  inputs = {
    # Same nixpkgs revision as ../clojurenative/flake.lock; update both together.
    nixpkgs.url = "github:NixOS/nixpkgs/02f5696b0e6097e589076d886b317b83ff0437d7";
    jank.url = "git+file:../clojurenative?submodules=1";
  };

  outputs = { nixpkgs, jank, ... }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      qt = pkgs.qt6;
      pluginPrefix = qt.qtbase.qtPluginPrefix;
      jankPkg = jank.packages.${system}.default;
    in
    {
      devShells.${system}.default = pkgs.mkShell {
        packages = [ jankPkg qt.qtbase qt.qtwayland pkgs.gcc pkgs.pkg-config ];
        JANK = "${jankPkg}/bin/jank";
        QT_PLUGIN_PATH = "${qt.qtbase}/${pluginPrefix}:${qt.qtwayland}/${pluginPrefix}";
        FONTCONFIG_FILE = pkgs.makeFontsConf { fontDirectories = [ pkgs.dejavu_fonts ]; };
      };
    };
}
```

In a Git repository, `git add flake.nix` first: Nix ignores untracked files.
The first `nix develop` builds ClojureNative, which takes a long time.

## Running

Add cljn-qt's `src` to both ClojureNative's module path (for the `.jank` namespaces)
and include path (for the C++ headers they include), plus the Qt flags from
`pkg-config`. ClojureNative takes `-I`, `-D` and `-L` with a separate argument, hence
the splitting loop. Pass `-D QT_NO_KEYWORDS` before loading any Qt headers
in both JIT and AOT builds. This lets ClojureNative closures capture locals
named `signals`, `slots` and `emit`. In existing `cpp/raw`, `moc/raw` and
included C++ headers, replace `signals:` with `Q_SIGNALS:`, `public slots:`
with `public Q_SLOTS:` and `emit` with `Q_EMIT`. Qt's signal and slot
behavior is unchanged. Restart existing REPL sessions with the new flags.

Save as `run.sh`:

```sh
#!/usr/bin/env bash
set -euo pipefail
qt_src=${CLJN_QT_SRC:-../cljn-qt/src}
flags=(-D QT_NO_KEYWORDS)
for f in $(pkg-config --cflags --libs Qt6Widgets); do   # add Qt6DBus etc. as needed
  case $f in
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    -l*) flags+=("$f") ;;
  esac
done
JANK=${JANK:-jank}
case ${1:-jit} in
  jit) exec "$JANK" "${flags[@]}" -I src -I "$qt_src" \
         --module-path "src:$qt_src" run-main my-app.main ;;
  aot) "$JANK" -O2 "${flags[@]}" -I src -I "$qt_src" \
         --module-path "src:$qt_src" compile my-app.main --name my-app
       exec target/my-app ;;
esac
```

`src/my_app/main.jank`:

```clojure
(ns my-app.main
  (:require [cljn-qt.core :as qt]))

(defn -main [& _]
  (qt/run! (fn []
             (let [w (qt/Widget {:window-title "my-app" :layout :vbox})]
               (qt/Label {:text "Hello"} w)
               (qt/show! w)))))
```

```sh
nix develop -c bash run.sh        # JIT
nix develop -c bash run.sh aot    # AOT binary in target/my-app
```

`QT_QPA_PLATFORM=offscreen` runs without a display, e.g. in tests.

## Notes

- **Without the Nix shell:** a Nix-built ClojureNative and a host Qt use different glibcs.
  Use the host-loader workaround in this repository's `build.sh`, or a
  non-Nix ClojureNative.
- **nREPL:** only available in JIT mode. Before `run!`, set
  `(reset! qt/nrepl-start jank.nrepl.server.core/background-main)` and pass
  `{:nrepl? true}`, as `examples/cljn_qt/dev_counter.jank` does.
- **moc:** `cljn-qt.moc` (`defqobject`, `moc/raw`) runs Qt's `moc` while
  macros expand. It is found through `QLibraryInfo` (the Nix Qt has it);
  override with `JQT_MOC`. See [moc](qt-api/moc.md).
- **Runtime classes:** `cljn-qt.dynamic` additionally needs Qt's private
  headers on the include path; see [runtime classes](qt-api/dynamic.md).
- **Header changes:** ClojureNative caches compiled modules in `target/_cache`. After
  updating cljn-qt, delete it if any `.hpp` changed.
- **Headers in your namespaces:** a namespace that uses
  `cljn-qt.native/with` or other `cpp/` interop with Qt types must `:include`
  the headers it needs, e.g. `(:include "cljn_qt/native.hpp" "QComboBox")`.

[jank-synth](https://github.com/jasalt/jank-synth) uses cljn-qt this way
(`devenv.nix`, `scripts/env.sh`).
