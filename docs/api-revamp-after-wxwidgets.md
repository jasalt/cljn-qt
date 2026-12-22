# 0.2.0 implementation plan: Qt constructors after cljn-wxwidgets

`0.1.0` tags `b9e9948`, the last baseline with `qt/make` and keyword-headed views. Development after that tag targets **0.2.0**. Tag `0.2.0` only after the migration passes the release checks below. Implementation tracking: `cljn-qt-g0e` in Beads.

## Public contract

Use `[cljn-qt.core :as Q]` and `[cljn-qt.ui :as ui]`. `Q` is an ordinary namespace alias. As in `cljn-wxwidgets`, calling a constructor creates an object immediately; putting the same function at the head of a vector describes a node without creating anything.

| 0.1.0 | 0.2.0 |
| --- | --- |
| `(qt/make :QWidget)` | `(Q/Widget)` |
| `(qt/make :QLabel {:text "Ready"} win)` | `(Q/Label {:text "Ready"} win)` |
| `[:QPushButton {:text "Save"}]` | `[Q/PushButton {:text "Save"}]` |
| `(qt/make cls props parent)` | `(ctor props parent)` with a constructor value |

```clojure
(def win (Q/Widget {:window-title "Counter" :layout :vbox}))
(def button (Q/PushButton {:text "+1"} win))
(Q/on! button :clicked #(swap! n inc))
```

The equivalent view, given the same counter atom `n`:

```clojure
(defn view []
  [Q/Widget {:window-title "Counter" :layout :vbox}
   [Q/PushButton {:text "+1" :on {:clicked #(swap! n inc)}}]])
```

Remove public `core/make` and reject keyword heads. Do not add a compatibility mode. Serialized views now need an application-defined mapping from data to approved constructors. Property names, signals, layout values, class metadata and internal class keys remain keywords. Keep `:layout :vbox` and `:layout [:grid opts]` in this release. Nested layout constructors are a separate design, not a prerequisite.

### No compatibility for other renderers

Any public var outside the new constructor contract may change or disappear. That includes `ui/create!`, the private `ui/update-props!` that other code reaches through `@#'…`, `ui/parse` node shapes and the child-placement helpers. Don't keep keyword entry points or shims for external callers. The downstream pin covers them until they migrate.

## Downstream pin

These sibling checkouts load `../cljn-qt/src` directly. Until each is migrated in a separate change, they must build against `0.1.0`:

| Repository | Override |
| --- | --- |
| `jank-time-tracker` | `CLJN_QT` (checkout root) |
| `jank-synth` | `CLJN_QT_SRC` (`src` directory) |
| `kmetia` (`hikap` Qt backend) | first argument of `hikap/test/run_qt.sh` (checkout root) |

Provide a read-only `0.1.0` checkout with `git worktree add --detach ../cljn-qt-0.1.0 0.1.0`. In each repository, change only the default path or environment setting to use it, as a separate atomic commit. Before the first breaking change lands in `cljn-qt`, build each project against the pinned checkout. The migrations themselves are out of scope for 0.2.0 and should be tracked in Beads. The pin uses a local path, so pushing the `0.1.0` tag isn't required.

## Constructor identity

The renderer needs to map a vector head to a class key without creating an object. The local ClojureNative build (2026-12-22, `/tmp` probes) behaves as follows; see `docs/clojurenative-issues.md` #6 and #15:

- `defn` values can't hold metadata, and `with-meta` on them throws.
- The `defn` value is replaced on first call, when the var is rebound to compiled code. After that call, it stays stable until redefinition.
- Redefinition creates a new value. Old values remain callable.
- Var metadata such as `(meta #'Label)` survives redefinition, but vars have no `:ns` or `:name` metadata.
- `deftype` and `reify` are unavailable.

| Option | Assessment |
| --- | --- |
| A. Registry keyed by function value (cljn-wxwidgets) | Misses after the deferred-to-compiled swap unless something rebuilds the key. wx's `(:name (meta f))` fallback is always `nil` here. |
| B. Var-headed views, `[#'Q/Label …]` | Stable, but makes the public syntax worse. |
| C. Ask the head through a private sentinel argument | Works with deferred, compiled and old values. Parsing would call arbitrary functions, and calling an unrealized old value can revert the var (#6). |
| D. Index the current var roots on each lookup | Doesn't call unknown functions, but misses a value captured before the swap. |
| E. Constructor objects instead of functions | Requires a callable type, which isn't available. |
| F. Realize at definition time, then use an accumulating identity index | First design, replaced. Forcing the `defn` value to compile before registering it worked, but correctness depended on that call. Without it the lookup test failed under JIT (it passed in the AOT build). A variant of the macro that called the private factory through its var also failed with `Invalid call to var_unbound_root` in `widget-test` (cause not isolated), so it was dropped for the simpler form. |
| **G. Anonymous `fn` values in an accumulating identity index** | Implemented. |

Implemented as option G. A probe (2026-12-22) showed that an anonymous `fn` keeps its identity across calls, unlike a `defn` value, which the first call replaces. So the private `constructor-for` creates one anonymous `fn` per class key on first request, records it in a map from function to class key, and returns the same value after that. `qt/defconstructor` is `(def Name (constructor-for :QName))` with `:cljn-qt/class`, `:doc` and `:arglists` metadata on the var. `qt/constructor-class` is one map lookup and never calls its argument.

- Redefinition returns the same value, so values held by mounted trees stay valid and the map doesn't grow. A same-named var in another namespace for another class is independent.
- No public function creates an object from a class keyword. The class isn't checked when the constructor is defined, because an AOT `defqobject` class is registered by a static initializer that may run later. Calling a constructor of an unknown class throws.
- Runtime classes (`dynamic/define!`) use `constructor-for` directly; the open question about anonymous functions is resolved by the same probe.
- Unknown heads are rejected with the offending value and, for keywords, the constructor to use.

`test/cljn_qt/constructor_test.jank` covers lookup before and after first use, redefinition (old and new values), a non-constructor head that is never called, and coverage against the native class list.

## Implementation sequence

Each stage is an atomic commit with focused tests. Stage 0 precedes any breaking commit.

### 0. Pin downstream

Create the worktree and pin commits described above. Verify that each downstream project builds and runs its smoke test against `../cljn-qt-0.1.0`. Open a Beads issue for each project's migration.

### 1. Establish one construction path

Inventory the factory tables and special cases in `src/cljn_qt/kernel.hpp` (`JQT_CLASSES`: 36 classes). Distinguish public constructible classes from abstract bases, introspection-only types and private helpers. For each supported Qt class, drop exactly the leading `Q` (`QWidget` → `Widget`, `QTimer` → `Timer`). The current inventory doesn't collide with existing `core` vars. Recheck it as classes are added.

In `src/cljn_qt/core.jank`, extract the body of `make` into a private factory. Generate documented constructor vars through the macro and identity index defined in **Constructor identity**, with `[]`, `[props]` and `[props parent]` arities. Delegate to the same factory so GUI dispatch, parent ownership, placement, window flags, property ordering and cleanup on failure stay unchanged. Do not generate a native wrapper per class. Verify public vars, arglists and docstrings in the REPL and check constructor coverage against the native inventory.

### 2. Cover extensions before removing generic construction

Audit `class.jank`, `moc.jank`, `dynamic.jank` and `widget.jank` under `src/cljn_qt/`. Split this stage into one commit per namespace. Make named class definitions expose a constructor in the defining namespace through the same macro (for example `app/Canvas`). Give runtime definitions a registered constructor value. Preserve class keys where needed for inheritance, reflection and dispatch. Test both runtime and moc-backed classes, including redefinition and same-named vars in different namespaces.

Migrate `model.jank` and `paint.jank` through internal constructors for their helper classes. Preserve specialized APIs such as `model/make`, `paint/make` and `native/make`; they are not aliases for `core/make`. Ensure cross-namespace callers never need access to a private var.

### 3. Switch the renderer

In `src/cljn_qt/ui.jank`, change `parse-node` to resolve the head through the identity index before any allocation. Report the offending head and expected constructor for keywords, unknown functions and malformed vectors. Retain the constructor for creation and the canonical `:class` for validation and reconciliation. Replace the `qt/make` call with a constructor call, preserving the existing filtering of renderer-only props and staged placement. Compare class keys, not function identity, when deciding whether to reuse a widget.

Migrate declarative examples and fixtures in the same commit. The parsed-node shape and `ui/create!` may change freely. Test `build` and `mount!`, omitted props, generated children, keyed reordering, handler replacement, class changes and disposal. Confirm that parsing never invokes a head and invalid trees allocate no widgets.

### 4. Remove the old API and publish migration examples

Convert remaining imperative calls in `src/`, `examples/`, `test/`, `bench/` and `dev/`. For computed classes, pass constructors rather than constructing symbols from strings. Remove the public generic factory. Update `README.md`, `docs/qt-api/`, namespace examples and the REPL tour. Keep historical records intact. Review remaining `:Q…` occurrences by purpose rather than globally replacing class keys.

## Status (2026-12-22)

Stages 0 to 4 and the review follow-ups are committed on `master` after `0.1.0`.

| Release check | Result |
| --- | --- |
| `./run-tests` (offscreen, clean `target/_cache`) | passes |
| `./run counter` | builds, launches, stays up |
| REPL reload (`scripts/reload-check.sh`, JIT) | passes. A mounted counter updates once per click after `require :reload`. A props change keeps widget IDs. A class change replaces only that widget, and a root class change replaces the tree. A keyword head is rejected with guidance and the tree is kept. Breaking `:on` handler replacement makes it fail. |
| `core/make` not public, `[:QLabel]` rejected with guidance | covered by `constructor-test`, `ui-test` and the reload check |
| 7GUIs checks | same results as `0.1.0` (`checks.flight-fade` fails on both: `cljn-qt-6ux`) |
| Downstream projects build against `../cljn-qt-0.1.0` | not run: `cljn-qt-go9` |

The opt-in `dynamic-test` fails on `0.1.0` too (`cljn-qt-52x`). Under JIT, `qt/start!` from `-main` segfaults on `0.1.0` too (`cljn-qt-ove`), so the reload check uses `qt/run!`. Windows and macOS were not rerun after the migration. The downstream migrations are `cljn-qt-e10`, `cljn-qt-igu` and `cljn-qt-0jm`. The `0.1.0` tag and the commits are local and unpushed.

## Release checks

Use the Nix/Devenv environment with `../clojurenative`. Run `nix develop -c ./run-tests` offscreen, build and launch `nix develop -c ./run counter`, and exercise reload in the REPL tour. Verify that clicks update the mounted counter exactly once after reload, changing props preserves the widget ID, and changing class replaces it. Check that `core/make` is no longer public and `ui/parse` rejects `[:QLabel]` with actionable guidance. Confirm that the pinned downstream projects still build against `../cljn-qt-0.1.0`. Record platform-specific gaps in Beads before proposing the `0.2.0` release tag.
