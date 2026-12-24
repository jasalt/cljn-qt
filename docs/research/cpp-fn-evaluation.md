# `cpp/fn` evaluation (upstream #1068, PR #1271)

Status: PR [#1271](https://github.com/clojurenative/clojurenative/pull/1271)
is open and incomplete ("Related to #1068 but not yet all of it"). Tested
head `5e238bd` (2026-12-17) against base `5756c34`, both built
RelWithDebInfo with the same clang 23 and bdwgc. Bead: `cljn-qt-ra4`.

Tests live in `tmp/cpp-fn/` (`run.sh`, `suite-jit.sh`; logs in `out/`,
`out-main/`, `suite-*`). The PR build is the
`../scratch-cpp-fn-1271` worktree. Run the tests with
`CPPFN_JANK=<jank> nix develop -c tmp/cpp-fn/run.sh t01-basic.jank`. Set
`CPPFN_JANK`, not `JANK`, because the dev shell overrides `JANK`.

## What `cpp/fn` is

`(cpp/fn ret [T1 a T2 b] body...)` compiles to a free C++ function with
those exact types. Its expression type is a plain function pointer
`ret (*)(T1, T2)`. The body is ordinary ClojureNative, so it can call vars,
atoms and `try`. Arguments and returns convert through the usual implicit
conversion rules, including `object_ref`, typed refs, `convert<T>` traits
and `auto`.

## Results (PR build, JIT unless noted)

| Test | Result |
|---|---|
| PR's own 49 `test/jank/cpp/fn` cases | all behave as expected |
| t01 typed params/return, call Clojure fns in body, inside `defn` | works |
| t03 body uses vars/atoms (not captures) | works |
| t04a/b pass as C function pointer (inline and `let`-bound) | works |
| t04d C++ stores the pointer, calls it later, body `swap!`s an atom | works |
| t05 `qsort` comparator with `void const*` params | works |
| t07 `try`/`catch` inside body, so nothing unwinds into C++ | works |
| t08 `QString const&` param, `QString` return | works |
| t11 `QTimer::singleShot(ms, cpp/fn)` + `quit` in running loop | works |
| t12 `qInstallMessageHandler(cpp/fn)` with Qt types | works |
| t13b one macro expansion: generic C++ `connect` helper + `cpp/fn` (int and `QString const&` signals) | works |
| t14d/e signal → `cpp/fn` via generic or non-template helper | works |
| t15 macro inlines a literal key into the body (keyed dispatch without captures) | works |
| t16 Clojure exception thrown by a fn called in the body, through C++ caller, caught in jank | works |
| t17 `(:* QSpinBox)` param, so typed pointer code can be reused in a body | works |
| t18 called from a native `std::thread`, body calls into Clojure | works |
| t19 AOT `compile` + run | works |
| t02/t15b capture a local or fn param | `Not yet implemented: cpp/fn closures.` |
| t04c/t04f pass to `std::function<int(int)>` | C++ compile error (`static_cast<int (*&&)(int)>` of a const lvalue) |
| t06 `(def f (cpp/fn ...))` | no conversion from `int (*)(int)` to `object_ref` |
| t06b `cpp/box` a `cpp/fn` | C++ compile error in `opaque_box` ctor |
| t16b `throw` as tail form of a typed `cpp/fn` | C++ compile error: `from_object` ambiguous |
| t10/t13/t14b `QObject::connect(sender, &T::sig, cpp/fn)` called directly | fails, see regression |

### Regression in the PR (affects existing cljn-qt code)

The PR adds an `is_constructible` check to `determine_implicit_conversion`
for matching/derived types. `Cpp::IsConstructible(T const*, T*)` is false
when `T` is not copyable (all QObjects). The result is that passing a `T*`
where a `T const*` is expected fails with "no implicit conversion from
`T*` to `T*`".

- `r09-noncopy-ptr-to-const.jank` is a minimal repro without Qt. It passes
  on main and fails on the PR. `r07` (copyable struct) passes on both.
- cljn-qt `ui-test` breaks on the PR at
  `(cpp/.indexOf g w)` (`QLayout::indexOf(const QWidget*)`). The other 14
  test namespaces give the same results as main in JIT mode. `smoke-test`
  has the same 2 timing failures on both builds.
- `QObject::connect` from jank (t14a, member-to-member, no `cpp/fn`)
  passes on main and fails on the PR. This also blocks the most direct
  `cpp/fn` use, connecting a signal to it without a helper.

This is a local draft for `docs/clojurenative-issues.md`. Do not report it
upstream (AGENTS.md). Recheck once the PR moves.

## What it would make possible in cljn-qt

Today every C++ → ClojureNative callback goes through a hand-built C++
trampoline: `jqt::typed::handler` / `JQT_SIGNAL_REGISTER` in `typed.hpp`
(a `cpp/raw` per signal, plus a string registry, because a macro can't
declare and use C++ in one expansion), `call_var("dispatch!" ...)`,
`run-job!` and `dispatch-event!` in `kernel.hpp`. With `cpp/fn`:

1. **Typed signal connections without per-signal `cpp/raw`.** t13b showed
   that one macro expansion can produce a typed `cpp/fn` and connect it
   through a single generic template helper. The compiler still checks the
   signal and argument types. `defsignal` and its registry could be
   dropped, and `connect!` could become a macro. To get there:
   - closures, or a literal key (t15), to route to the replaceable handler
     atom;
   - the regression above fixed, if `QObject::connect` is to be called
     directly.
2. **Plain C callback APIs from jank.** `qInstallMessageHandler`,
   `QTimer::singleShot`, `qsort`-style comparators and thread entry
   points work now (t05, t11, t12, t18). An `on-qt-message` hook could
   route Qt warnings to `qt/on-error` without new C++.
3. **Typed native helpers inside one body.** A `cpp/fn` taking
   `(:* QSpinBox)` (t17) partly removes the "native pointers stay inside
   one fn body" gotcha. Code that today needs a macro can be a local typed
   function instead. It still can't be a `def`/var (t06), so it doesn't
   cross namespaces.
4. **Fewer `jqt::guard` copies.** A `try` inside the body works (t07), so
   the error boundary can be written in jank per callback. A tail `throw`
   doesn't compile yet (t16b).

Still blocked (needs the rest of #1068):

- **Closures.** Handlers that capture per-call values (id, key, the fn
  itself) are the normal case in `connect!`, `on!` and `ui`. Without
  closures the only options are literal keys from macros or globals.
- **`std::function`.** Qt's functor overloads (`connect`, `singleShot`,
  `QtConcurrent`) take templates, which work. `std::function` parameters
  (`jqt::object_factory`, `register_class`) fail. Workaround: a C++ helper
  that takes a function pointer.
- **Storing a `cpp/fn` as a value** (`def`, `cpp/box`) fails. Today the
  pointer can only be used where it's created.

Suggested follow-up once closures land and the conversion regression is
fixed: prototype a `cpp/fn`-based `connect!` macro next to
`native/connect!` and compare it with t13b. Until then, keep the existing
`typed.hpp` path.
