# ClojureNative gotchas

Behaviour of the ClojureNative version used by this project that differs from Clojure
and has caused real bugs here. Each entry has a reproduction; re-check it when
upgrading ClojureNative (`/nix/store/hm5i5irvlvxb81n32wfzn53k9n6hhgfh-jank-git`).
Minimal Qt-free reproductions and upstream status are in
[clojurenative-issues.md](clojurenative-issues.md).

## `catch :default` does not bind the exception

`catch :default` catches everything, but the binding is always `nil`:

```clojure
(try (throw (ex-info "boom" {:a 1}))
     (catch :default e e))
;; => nil   (Clojure/ClojureScript: the ex-info)
```

The same holds for native C++ exceptions. So handler code that uses the
binding fails *inside* the catch:

```clojure
(catch :default e
  (println (ex-message e))   ; throws: expected exception_info, got nil
  (qt/stop!))                ; never reached
```

In cljn-qt this made a failing test hang: the error escaped the handler before
`qt/stop!`, so the Qt event loop kept running.

**Do:** catch by type when you need the value. ClojureNative values (including
`ex-info`) and C++ exceptions are separate kinds, so handle both:

```clojure
(try (f)
     (catch cpp/jank.runtime.object_ref e   ; ex-info and other thrown ClojureNative values
       (report (or (ex-message e) (pr-str e))))
     (catch cpp/std.exception e             ; C++ exceptions, e.g. from Qt helpers
       (report (cpp/.what e))))
```

`cpp/jank.runtime.object_ref` does **not** catch C++ exceptions. ClojureNative runtime
errors are a third kind (`cpp/jank.error_ref`, no message accessor), as handled
in `src/cljn_qt/core.jank`'s `call-on-gui`.

JVM exception classes do not exist: `(catch Exception e …)`, `Throwable` and
`clojure.lang.ExceptionInfo` fail analysis with
``Unable to find `Exception` within the global namespace``.

`catch :default _` is fine when the exception is ignored, e.g. a `rejects?`
test helper that only returns `true`/`false`.

Reproduction:

```sh
# in a shell where $JANK points at the jank binary
cat > /tmp/gotcha.jank <<'EOF'
(println (pr-str (try (throw (ex-info "boom" {})) (catch :default e e))))
(println (try (throw (ex-info "boom" {})) (catch cpp/jank.runtime.object_ref e (ex-message e))))
EOF
"$JANK" run /tmp/gotcha.jank   # prints: nil, then boom
```

## `format` uses `std::format` syntax, not printf

```clojure
(format "{}-{}" 1 "x") ;; => "1-x"
(format "%d-%s" 1 "x") ;; => "%d-%s"   (no error)
```

A printf string comes back unchanged, which looks plausible and is easy to
miss. Use `{}` placeholders, or `str`.

## Unported functions throw `TODO: port …`

| Call | Error | Use instead |
|------|-------|-------------|
| `(ns-aliases *ns*)` | `TODO: port ns-aliases` | `resolve` the symbol (see vars below) |
| `(class x)` | `TODO: port class` | `(type x)` (returns e.g. `small_integer`) |
| `(flush)` | `TODO: port flesh` (sic) | `(cpp/raw "fflush(stdout);")` if really needed |
| `(rseq v)` | `TODO: port rseq` | `(reverse v)` |

These are runtime errors, so they surface only when the code path runs.

## Timed `deref` returns `nil` even for a delivered promise

`(deref p timeout-ms timeout-val)` is a stub. Plain `@p` works, but has no
deadline. Polling `realized?` with a 1 ms sleep added about 1 ms to each
synchronous worker → GUI call (B2: 109 ms for 100 writes versus 3.6 ms
with a condition wait).

For startup and worker calls, `cljn-qt.core/await` uses `jqt::await_promise`
in `src/cljn_qt/kernel.hpp`. It waits on the same condition variable as
ClojureNative's `promise::deref`, checking readiness under the promise lock
with a monotonic deadline. This depends on runtime internals. Replace the
helper with timed `deref` once it supports promises, keeping the timeout
sentinel so `call-on-gui` can still tell whether its job had started.

## Vars carry no `:ns`/`:name` metadata

```clojure
(def x 1)
(select-keys (meta #'x) [:ns :name]) ;; => {}   (only :jank/source)
(str #'x)                            ;; => "#'user/x"
```

To get a var's qualified symbol, parse its printed form, as
`src/cljn_qt/qobject.jank` does:

```clojure
(symbol (subs (str (resolve 'alias/f)) 2)) ;; => fully.qualified/f
```

`resolve` and `ns-resolve` do work, including through aliases.

## Macros see `(meta &form)` as `nil`

```clojure
(defmacro m [] (pr-str (meta &form)))
(m) ;; => "nil"
```

For file-backed calls, inspect a reader-annotated argument instead. Verified
in both JIT and AOT: `(:jank/source (meta bindings))` for a literal binding
vector and `(:jank/source (meta cls))` for a class symbol yield `:file` and
`:start`/`:end` maps with `:line`, `:col` and `:offset`. The location points
to the argument, not the macro name. `cljn-qt.native/with` and `make` use
this for diagnostics. Synthetic forms may lack metadata; `*file*` at
expansion time is a file-only fallback, not a reliable REPL location.

## Disable Qt keyword macros for captured `signals`, `slots` and `emit`

The project runners pass `-D QT_NO_KEYWORDS`. Use the same flag in
[external builds](using-as-a-library.md). Without it, after including Qt
headers (`(:include "QObject")`), a closure capturing a local
named like a Qt macro fails C++ compilation with misleading errors:

```clojure
(defn f [m]
  (let [signals (:a m)]
    (fn [] signals)))
;; error: expected member name or ';' after declaration specifiers
;; (slots/emit: "ISO C++11 does not allow access declarations")
```

Captured locals (including parameters captured by inner `fn`s) become
members of a generated C++ struct. Qt's short macros rewrite those member
names. `QT_NO_KEYWORDS` disables the short forms, so raw C++ must use
`Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT` instead. Those prefixed names are
still macros; avoid them as captured locals.

## A variadic `fn` as the value of a `let` doesn't compile

```clojure
((let [k 1] (fn [& _] k)))
;; error: no viable overloaded '=' ... jit_variadic_closure ... jit_closure
```

This bites view functions that build handlers inline, such as
`{:on {:clicked (let [k @n] (fn [& _] …))}}`. Give the closure a fixed arity
(`(fn [_checked] …)`). [clojurenative-issues.md](clojurenative-issues.md#1-a-variadic-fn-returned-from-let-fails-c-compilation)
has more variants.

## A macro cannot declare native code and use it in the same expansion

```clojure
(defmacro m []
  `(do (cpp/raw "namespace zz { inline int f() { return 7; } }")
       (println (cpp/zz.f))))
(m) ;; error: Unable to find `zz` within the global namespace.
```

The whole `do` is analyzed before the `cpp/raw` is compiled. As separate
top-level forms it works. Emit declarations from one macro and reference them
from later forms, or dispatch at runtime: `defqobject` registers a factory from
inside the `cpp/raw` (a static initializer) and a constructor looks it up by name.

## Downcasting QObject pointers

C++ template syntax in a symbol doesn't work; use the `#cpp` DSL for template
types and member pointers (`#cpp (:&member QComboBox currentIndexChanged)`
works). Downcasts still fail, though, on ClojureNative 2026-12:

```clojure
(cpp/qobject_cast<QComboBox*> o)              ;; Unable to find `qobject_cast<QComboBox*>`
((#cpp (qobject_cast (:* QComboBox))) o)      ;; No matching overload of `qobject_cast`
(cpp/cast (:* QComboBox) o)                   ;; Invalid cast from `QObject*` to `QComboBox*`
(cpp/unsafe-cast (:* QComboBox) o)            ;; Invalid unsafe-cast
```

Wrap the instantiation in a plain C++ function (`jqt::as::QComboBox(id)` in
`src/cljn_qt/native.hpp`) and call that. Pointer types use the `(:* T)` form,
e.g. `(cpp/unbox (:* QComboBox) boxed)`.

## Casting a non-number to a C++ integer is not catchable as a value

```clojure
(cpp/cast cpp/long "x")                  ;; compile error (literal)
(let [s (str "x")] (cpp/cast cpp/long s)) ;; throws jank.error_ref at runtime
```

The runtime error is neither `object_ref` nor `std::exception`, so the usual
two-clause catch misses it. `cljn-qt.native` checks `integer?` first, then
throws `ex-info`. Do the same before any `cpp/cast` of untrusted values.

## Integers have two runtime types

```clojure
(type 1)            ;; => small_integer
(type 100000000000) ;; => integer
```

Both are `integer?` in ClojureNative. Native code that switches on
`object_type` must handle `object_type::small_integer` and
`object_type::integer` (likewise `small_real`/`real`); prefer helpers like
`jank::runtime::is_integer` / `to_int` and `is_number` / `to_real()`.

## `convert<T>` specializations must be visible before first use

ClojureNative converts a C++ type implicitly only when
`jank::runtime::convert<T>` is specialized. Each module compiles its own C++,
so a module that calls a function taking `QString` needs the specialization
in its own includes:

```clojure
(ns app (:include "QWidget"))                  ;; error: undefined template convert<QString>
(ns app (:include "cljn_qt/native.hpp" ...))   ;; ok: includes kernel.hpp -> convert.hpp
```

A specialization is global to the process, so define each one in exactly one
header. cljn-qt owns those in `src/cljn_qt/convert.hpp`.

## String literals skip `convert<T>`

```clojure
(cpp/same-color "nope")        ;; QColor(const char *): invalid, no error
(cpp/same-color (str "nope"))  ;; convert<QColor>: throws jqt::convert_error
```

The analyzer passes a literal as `const char *` to the C++ overload set
instead of using the trait. Use a runtime value or `cpp/cast` when the
conversion's checking matters.

## `cpp/new` allocates on the GC heap

`(cpp/new cpp/QToolBar)` returns memory from Boehm's heap
(`GC_is_heap_ptr` is true). Freeing it with `cpp/delete` works, but anything
Qt owns is freed with plain `delete`: parented children, `deleteLater`,
`qt/destroy!`. That aborts with `free(): invalid size`. Construct objects
that Qt will own with `native/defctor` and `native/make`, which allocate
with C++ `new` on the GUI thread, or use a `qt/` constructor.

## Enums need one `convert<T>` specialization each

ClojureNative converts every enum to an integer through a partial specialization
constrained on `std::is_enum_v`. A second generic one (say, for all Qt
enums) is ambiguous with it, so keyword conversion needs a full
specialization per enum: `JQT_ENUM(T)` or `native/defenum`. `QFlags<E>` is a
class template, so one partial specialization covers all registered flags.
A bare integer literal is a native `int` and doesn't convert to an enum;
pass `(identity 2)`. `QtPrivate::IsQEnumHelper<T>::Value` is an enumerator,
not a `bool`, so a `requires` clause must cast it.

## Don't hold uncalled fn values across a reload

A `defn` compiles lazily on first call and then rebinds its var to the
compiled code. If a fn value captured before a redefinition is called for
the first time *after* it, the var reverts to the old code for every caller
([issue 6](clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var)).
For anything meant to survive a reload, register vars (`#'handler`) or
resolve them at call time, as `examples/7guis/live/timer.jank` does.

## A string literal bound in `let` is a native array

`(let [f "x"] ...)` gives `f` the C++ type `const char[N]`. A closure that
uses it, including the one `native/with` and `qt/gui` expand to, can't
capture it: `analyze/invalid-cpp-capture`. Bind the converted value inside
the body (`(cpp/cast cpp/QString (str "x"))`), or inline the literal.

## Out-parameters and `QVariant` results in the DSL

Pass a native local by reference with `cpp/&`:
`(let [r (cpp/int 0)] (cpp/.getItemPosition g i (cpp/& r) ...) r)`. The
local converts to a number when returned; `cpp/box` is only for pointers.
A `QVariant` result has no implicit conversion back, so wrap it in
`cpp/jqt.to_jank`.

## Native pointers stay inside one fn body

A pointer bound by `native/with` can't be an argument to a `defn`: fn
parameters are `object_ref`, so `(cpp/.model v)` inside the callee fails
with `invalid-cpp-member-call`. Factor repeated pointer code into a macro
(as `checks.cells-view/index` does) or pass the id and open a new
`native/with`. `(= cpp/nullptr p)` and returning `p` both convert the
pointer to an object, which works for QObject pointers (they become ids)
but not for others: `QTableWidgetItem*` has no conversion, so read
through the model (`cpp/.data`) instead. `cpp/&&` doesn't exist; use
`and`.

## Nested loops need distinct binding names

`(dotimes [_ 2] (dotimes [_ 3] ...))` fails in clang with `use of
undeclared identifier 's24'`, pointing at `dotimes` in `core.jank`
([issue 7](clojurenative-issues.md#7-nested-loops-that-bind-the-same-name-dont-compile)).
Any nested `loop` that rebinds the same name does. Give each loop its
own name (`(dotimes [i 2] (dotimes [j 3] ...))`).
