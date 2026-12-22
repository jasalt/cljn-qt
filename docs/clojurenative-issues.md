# ClojureNative issues found in cljn-qt

Bugs and gaps in ClojureNative itself, each with a minimal reproduction that needs no
Qt. They are candidates for upstream reports. [clojurenative-gotchas.md](clojurenative-gotchas.md)
has the workarounds used in this project.

**Status labels:**

- **not verified**: no matching issue found on the
  [ClojureNative tracker](https://github.com/clojurenative/clojurenative/issues) (searched
  2026-12-09). It may still be reported under other words.
- **reported**: links the upstream issue.

Checked with ClojureNative from `/nix/store/hm5i5irvlvxb81n32wfzn53k9n6hhgfh-jank-git`. Run a
repro with:

```sh
mkdir -p /tmp/jr && cat > /tmp/jr/i.jank   # paste the repro, then Ctrl-D
"$JANK" --module-path /tmp/jr run-main i
```

## 1. A variadic `fn` returned from `let` fails C++ compilation

**Status:** not verified. Related but different (both closed): `if` with a
closed-over local, [#1179](https://github.com/clojurenative/clojurenative/issues/1179);
`case` with an else branch, [#984](https://github.com/clojurenative/clojurenative/issues/984).

```clojure
(ns i)
(defn -main [& _]
  (println ((let [k 1] (fn [& _] k)))))
```

Expected `1`. Actual, in JIT and AOT:

```
error: no viable overloaded '='
  v11 = std::move(G__1160);
note: ... no known conversion from 'oref<jank::runtime::obj::jit_variadic_closure>'
      to 'const oref<jank::runtime::obj::jit_closure>'
```

| Variant | Result |
|---|---|
| `(let [k 1] ((fn [& _] k)))`, closure called inside the `let` | works |
| `(let [k 1] (fn [& _] k))` as the value of the `let` | fails |
| `(let [k 1] (fn [_] k))`, fixed arity | works |
| `(let [k 1] (fn [] k))` | works |

The `let`'s result variable seems to be typed as `oref<jit_closure>`, which
can't hold the `jit_variadic_closure` a `& args` fn produces.

Seen in cljn-qt as `{:on {:clicked (let [k @n] (fn [& _] …))}}` in a view
function. **Workaround:** give the closure a fixed arity, or bind the `fn` to a
local before returning it.

## 2. `catch :default` binds `nil`

**Status:** not verified.

```clojure
(ns i)
(defn -main [& _]
  (println (pr-str (try (throw (ex-info "boom" {})) (catch :default e e)))))
```

Expected the ex-info (as in ClojureScript). Actual: `nil`. Catching
`cpp/jank.runtime.object_ref` binds the value.

## 3. Vars have no `:ns` or `:name` metadata

**Status:** not verified. [PR #745](https://github.com/clojurenative/clojurenative/pull/745)
(merged) fixed `use-fixtures`, which read `(:ns (meta var))`, without adding
the keys.

```clojure
(ns i)
(def x 1)
(defn -main [& _]
  (println (pr-str (select-keys (meta #'x) [:ns :name]))))
```

Expected `{:ns #namespace[i], :name x}`. Actual: `{}`.

## 4. Macros see `(meta &form)` as `nil`

**Status:** not verified.

```clojure
(ns i)
(defmacro m [] (pr-str (meta &form)))
(defn -main [& _] (println (m)))
```

Expected `{:line 3, :column …}`. Actual: `nil`, so macro errors can't point at
the user's source line.

## 5. `class`, `flush` and `rseq` are unported

**Status:** not verified.

```clojure
(ns i)
(defn -main [& _]
  (println (try (class 1) (catch cpp/jank.runtime.object_ref e (ex-message e))))
  (println (try (flush) (catch cpp/jank.runtime.object_ref e (ex-message e))))
  (println (try (rseq [1 2]) (catch cpp/jank.runtime.object_ref e (ex-message e)))))
```

Actual: `TODO: port class`, `TODO: port flesh` and `TODO: port rseq`. The
second message also has a typo (`flesh`). `rseq` may be covered by the
umbrella issue [#635](https://github.com/clojurenative/clojurenative/issues/635)
("[clojure-test-suite] Pending port", open), which doesn't list it by name.

## 6. Calling a fn value captured before a redefinition reverts the var

**Status:** not verified (tracker searched 2026-12-13 for "redefine",
"reload", "deferred_cpp_function", "bind_root"). Different from
[#947](https://github.com/clojurenative/clojurenative/issues/947) (closed),
which is a segfault when a running loop and its callee are redefined together.

```clojure
(ns i)
(defn f [] :v1)
(defn -main [& _]
  (let [old f]
    (binding [*ns* (find-ns 'i)] (eval '(defn f [] :v2)))
    (println "through var:" ((var f)))
    (println "old value:  " (old))
    (println "through var:" ((var f)))))
```

Expected `:v2`, `:v1`, `:v2`. Actual, in JIT:

```
through var: :v2
old value:   :v1
through var: :v1
```

After the old value is called, every caller that goes through the var runs
the old code again. A var call written as `(f)` inside another fn behaves the
same way. The change happens silently and stays.

| Variant | Var afterwards |
|---|---|
| `old` called once *before* the redefinition | `:v2` (correct) |
| `old` never called before the redefinition, called after | `:v1` (reverted) |
| `(defn g [] (f))`, then redefine `f`, call `old`, call `g` | `g` returns `:v1` |

**Cause.** Since deferred function compilation
([PR #669](https://github.com/clojurenative/clojurenative/pull/669)), `defn`
creates a `deferred_cpp_function` that compiles on first call. In
`deferred_cpp_function::realize`
(`compiler+runtime/src/cpp/jank/runtime/obj/deferred_cpp_function.cpp`,
unchanged on `main` at `ea349dd1b`), the deferred function compiles itself
and then calls `var->bind_root(compiled_fn)` on the var it was created
for. It doesn't check whether the var's root is still itself. The comment
there expects a captured value to be called late ("we just proxy the args").
The rebind ignores that a redefinition may have happened in between.

**Suggested fix:** rebind only if the root is unchanged, for example
`if(var->deref() == this) var->bind_root(compiled_fn);`, or a
compare-and-set on the root.

**Where it bites.** Live reloading: any callback registered as a fn value
(a Qt signal handler, a `add-watch` fn, a timer callback) that fires for the
first time after its namespace is reloaded puts the old code back. cljn-qt's
live-revision pilot (`examples/7guis/live/timer.jank`) holds revision
namespaces as symbols and resolves vars on each call, so it doesn't hold
such values. **Workaround:** register `#'f` (a var) rather than `f`, or
resolve the var at call time. Don't keep fn values that haven't been called
yet across a reload.

## 7. Nested loops that bind the same name don't compile

**Status:** not verified.

```clojure
(ns i)
(defn f []
  (loop [i 0]
    (when (< i 2)
      (loop [i 0] (when (< i 3) (recur (inc i))))
      (recur (inc i)))))
(defn -main [& _] (f) (println "ok"))
```

Actual, in JIT and AOT: clang `error: use of undeclared identifier 's19'`
(the number varies). Expected: `ok`; the inner `i` shadows the outer one.
Renaming either binding compiles. The common form is nested
`(dotimes [_ n] ...)`: `dotimes` expands to `loop`, so
`(dotimes [_ 2] (dotimes [_ 3] (str "g")))` fails the same way, at
`core.jank:2709`.

## 8. `remove-watch` or `add-watch` inside a watch deadlocks

**Status:** not verified. The full draft, with Qt-free repros and the cause,
is in Time Tracker:
[`docs/upstream-issues/2026-12-14-jank-remove-watch-in-watch`](../../jank-time-tracker/docs/upstream-issues/2026-12-14-jank-remove-watch-in-watch/README.md).
It predates the rename, so it still says jank and `jank-lang/jank`.

```clojure
(ns i)
(defn -main [& _]
  (let [a (atom 0)]
    (add-watch a :once (fn [k r _ _] (remove-watch r k) (println "removed")))
    (swap! a inc)
    (println "done")))
```

Actual: hangs with no output. Expected: `removed`, then `done`.
`notify_watches` in `atom.cpp` holds the watches read lock while calling
each watch, and `remove_watch`/`add_watch` wait for the write lock on the
same thread. The code is unchanged in the checkout at `48fe7cb`.

**Where it bites.** `ui/mount!` ends a mount when its root, parent or
`:owner` is destroyed, and that can happen inside a watch on one of the
mount's atoms. **Workaround:** while the event loop runs, the mount removes
its watches on the next turn through `qt/later!`. Call `ui/unmount!` from
such a watch the same way.

## 9. PR #1271 (`cpp/fn`): `T*` no longer converts to `T const*` for non-copyable `T`

**Status:** not verified. This affects only the unmerged PR
[#1271](https://github.com/clojurenative/clojurenative/pull/1271) at `5e238bd`.
The base `5756c34` is fine. Details are in
[research/cpp-fn-evaluation.md](research/cpp-fn-evaluation.md).

```clojure
(cpp/raw "namespace r09 { struct obj { obj() = default; obj(obj const &) = delete; int v{ 7 }; };
  inline int cval(obj const *o) { return o->v; } }")
(let [o (cpp/new cpp/r09.obj)]
  (println (cpp/r09.cval o)))
```

Actual: `There is no implicit conversion from r09::obj* to r09::obj*.`
Expected: `7`. The PR adds a `cpp_util::is_constructible(expected, expr)`
guard in `determine_implicit_conversion` for same/derived types, and
`Cpp::IsConstructible` returns false for this pointer pair. The repro passes
with a copyable `obj`.

**Where it bites.** Every QObject is non-copyable. In `ui-test`,
`(cpp/.indexOf g w)` (`QLayout::indexOf(const QWidget*)`) fails, and so does
`QObject::connect` called from jank.

## 10. `future` threads are not registered with the GC on macOS (aarch64-darwin)

**Status:** Reported https://github.com/clojurenative/clojurenative/issues/1276

Found while validating cljn-qt on macOS 26.7 (arm64),
ClojureNative `5756c34`, nixpkgs `1e69be93` (LLVM/clang 23.1.6, bdwgc `327ef1f`).

`jank/runtime/core.cpp` skips `GC_register_my_thread` on macOS with the comment
that BDWGC attaches threads itself. On this platform it does not hold: a
future thread performing its first allocations aborts the process with
`Collecting from unknown thread` from `GC_push_all_stacks` (`darwin_stop_world.c`),
SIGABRT. Reproduction:

```clojure
(ns i)
(defn -main [& _]
  (deref (future (apply str (repeat 100 "x")))))
```

Expected: the future's result. Actual: abort during the thread's first GC.

This blocks every cljn-qt suite that spawns futures (`resource-test`, `task-test`,
`start-test`); all three pass after registering the thread explicitly (only
unregistering what registration reported as newly registered, so an existing
BDWGC attachment is left alone). The local patch lives in the working copy
(`compiler+runtime/src/cpp/jank/runtime/core.cpp`) until it can be raised
upstream; it must be kept when pulling.

## 11. AOT link: `-l` with a path is rejected by Apple's ld

**Status:** Reported https://github.com/clojurenative/clojurenative/issues/1275

`aot/processor.cpp` links dynamic libraries as `-l<original token>`. On macOS, frameworks are passed as `-l<dir>/X.framework/X` so the JIT can dlopen them (`--framework` alone links but never loads the dylib into the process), and Apple's ld rejects `-l` values containing a slash: `library not found for -l/nix/store/.../QtWidgets.framework/QtWidgets`.

The working copy passes resolved paths containing `/` as direct link inputs (what the static-lib branch already does). Reproduction needs any macOS framework passed via `-l` to `jank compile`.

## 12. Pinned nixpkgs (2026-09) fails to build LLVM 23 on aarch64-darwin

**Status:** Reported https://github.com/clojurenative/clojurenative/issues/1273

not a ClojureNative bug; recorded because it blocks the pinned
toolchain. `llvmPackages_23` at `02f5696b` runs LLVM's test suite and
`tools/dsymutil/codesign.test` fails (sigtool cannot sign bundles); newer
nixpkgs removes that test for LLVM 23. Both this repo and the ClojureNative
checkout pin `1e69be93` (2026-12-17) where the fix exists, and llvm/clang 23.1.6
substitutes from cache.nixos.org instead of building from source.

## 13. `str/lower-case` and `str/upper-case` construct a locale per call (Windows: about 30 ms)

**Status:** not verified

`jank::util::to_lowercase` and `to_uppercase` build `std::locale{""}` on every call. On Windows (MSYS2 CLANG64, `5756c34b4`) each call takes about 30 ms, so per-character use is very slow. Reproduction: time `(dotimes [_ 100] (clojure.string/lower-case "A"))`, which takes about 3 s on Windows and is near-instant on Linux. Caching the locale once would fix it. cljn-qt avoids the call for ASCII Qt names (`convert.jank`).

## 14. AOT binaries can segfault at exit after resolving a stack trace (Windows)

**Status:** not verified. Reproducible draft: [`docs/upstream-issues/2026-12-21-cpptrace-exit-segfault`](upstream-issues/2026-12-21-cpptrace-exit-segfault/README.md).

With cpptrace's default `cache_mode::prioritize_speed`, the libdwarf resolvers are kept in a function-local static map (`get_resolver`'s `resolver_map`). On Windows, its exit-time destructor intermittently crashes in `dwarf_dealloc_die`, from `die_object::release` in `~compile_unit` in `~dwarf_resolver`. The process exits with 139 and buffered stdout is lost. Reproduction: an AOT `-main` that calls `(count (:trace (ex-map (ex-info "probe" {}))))` and prints `done`. 4 of 20 runs exited 139; without the `ex-map` call, 0 of 20 did. `cpptrace::experimental::set_cache_mode(cache_mode::hybrid)` before any trace avoids the crash (0/30). But then every `ex-info` trace repeats dbghelp `SymInitialize`, which serializes threads that throw: cljn-qt's `resource-test` went from about 10 s to over 300 s. `jank.exe` doesn't export cpptrace symbols, so JIT code can't call `set_cache_mode`.

## 15. Function values can't hold metadata, and change identity on first call

**Status:** not verified (tracker not searched). Observed 2026-12-22 with the
`devenv` ClojureNative build. Related to the cause of #6.

```clojure
(ns i)
(defn f [x] x)
(defn -main [& _]
  (let [before f]
    (f 1)
    (println (meta f) (identical? before f))
    (println (try (with-meta f {:k 1}) (catch cpp/jank.runtime.object_ref e :error)))))
```

Expected (Clojure): `{…} true`, then a function with metadata. Actual:
`nil false`, then `deferred_cpp_function can't hold any metadata`. A
`defn` value isn't stable: the first call rebinds the var to the compiled
function, so a map keyed by the value before the call misses the value after
it. **Workaround:** keep identifying data in var metadata (`(meta #'f)`), which
survives redefinition, and don't key maps by function values.

## 16. `count` of rest args hangs after `doseq` over them (more than 10 args)

**Status:** not verified (tracker not searched). Observed 2026-12-22 in JIT
mode with the Nix ClojureNative build; AOT not tried.

```clojure
(ns i)
(defn f [& xs] (doseq [x xs] nil) (println (count xs)))
(defn -main [& _] (apply f (vec (range 11))))
```

Expected: `11`. Actual: `count` never returns and keeps a core busy, in
`jank::runtime::sequence_length`. With 10 arguments it prints `10`. `count`
without the `doseq`, or after a `loop`/`next` walk, works, and so does the
same `doseq` over a sequence passed as an ordinary argument. **Workaround:**
count before the `doseq`, or copy the arguments first with `(vec xs)`.

## Already reported

- Integer arithmetic wraps silently: `(+ 2147483647 1)` is `-2147483648`.
  [#1208](https://github.com/clojurenative/clojurenative/issues/1208) (open). See
  [threads.md](qt-api/threads.md).

## Not bugs

- `format` uses `std::format` syntax (`"{}-{}"`), not printf
  ([PR #831](https://github.com/clojurenative/clojurenative/pull/831)). A printf string such
  as `"%d"` comes back unchanged, with no error.
