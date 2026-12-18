# What should count as a component in cljn-qt?

Review, 2026-12-17. **Keep the mount as the unit of scheduling. Borrow Reagent's stable bindings before borrowing its reactive runtime.** The most useful idea from Replicant is that an event binding can be inspectable data. Both ideas address the same hot path here. Neither needs another widget, an implicit dependency graph or a global store.

## Evidence and scope

Source snapshots, not a race between frameworks:

- cljn-qt `da43871`, especially [ui.jank](../../src/cljn_qt/ui.jank), [core.jank](../../src/cljn_qt/core.jank), [reconciliation ADR](../adr/2026-12-09-declarative-ui-reconciliation.md), [UI tests](../../test/cljn_qt/ui_test.jank) and [7GUIs](../../examples/7guis/README.md). Siblings `../jank-synth` `3f2bab7` and `../jank-time-tracker` `534de59` are usage evidence, not benchmarks.
- [biowaffeln/7guis-reagent, 677d9d6](https://github.com/biowaffeln/7guis-reagent/tree/677d9d66fb008e07a4abdddc540dbf67868136c9/src/app/seven_guis), React 16.13.0, [Reagent 0.10.0](https://github.com/reagent-project/reagent/tree/v0.10.0/src/reagent) (`impl/component.cljs`, `impl/util.cljs`, `ratom.cljs`, `core.cljs`). This is the class-based path, not an experiment with modern React concurrent rendering.
- [cjohansen/replicant-7uis, 514eb32](https://codeberg.org/cjohansen/replicant-7uis/src/commit/514eb32d7852d0296584d76353fd57e9d98cdad9/src/guis), [Replicant 2026.06.2](https://codeberg.org/cjohansen/replicant/src/tag/v2026.06.2/src/replicant) (`core.cljc`, `dom.cljc`, `alias.cljc`, `hiccup_headers.cljc`). Nexus is **the application's** action/effect layer, not a Replicant requirement.
- Runtime checks below exercise Qt and a subset of pure Replicant-example functions. No browser timing, browser event simulation, audio engine or tracker service run. An example's policy is not a framework limitation.

## Three different boundaries behind similar vectors

| Question | Reagent | Replicant | cljn-qt |
|---|---|---|---|
| What does a nested view mean? | `[row person]` is a React component boundary; `(row person)` calls it in the parent. Form 2 returns a persistent render function; Form 3 can supply lifecycle methods. | Ordinary function calls produce data. A qualified keyword alias can defer expansion (`crud/input`); no per-alias ratom subscription is implied. | `(row person)` expands before reconciliation. `parse-node` expects a keyword class, not a function head. `build` constructs once; `mount!` retains a zero-argument view and a rendered tree. A second mount under a stable host is a real separate update boundary. |
| What invalidates it? | `run-in-reaction` captures reactive derefs during render. Changed dependencies can update a child even when its parent's arguments compare equal. Default `shouldComponentUpdate` compares argument vectors. | The caller supplies the next tree. `guis.core/init` watches a store and calls `r/render` on the body; the DOM renderer also handles reentrant requests. | Explicit `render!` or atom watches, optionally `[atom selector]`. `install-watch!` compares selected old/new values on the writer thread. Coalescing saves GUI jobs, **not** selector executions. The view rereads state later. |
| What is preserved? | Component type and keyed position determine local instance lifetime. `with-let` can retain bindings and finalize them. | `reusable?` compares tag and `:replicant/key`; hooks describe mount/update/unmount and render. DOM state may survive reuse. | Sibling identity is class + window type + explicit `:key`, otherwise occurrence among unkeyed siblings of that kind. `:id` is a tree-wide lookup, not identity. `:on-create` is per new widget. Root, parent or owner death retires watches; deliberate root replacement can preserve the mount but not its widgets. |
| Where do effects go? | Events, lifecycle, reactions, `after-render`; React owns DOM commit. | Functions or data via dispatch; lifecycle hooks may also dispatch. The example injects event values and time in Nexus. | `:on` maps signal names/signatures to callables; `qt/on!` can coexist under other keys. QObject parenting, `ui/subscribe!`, tasks, native models and paint callbacks cover different lifetimes. `qt/later!` is not a commit or paint barrier. |

**A Qt key does not memoize a view.** `render!` calls the view even for an equal result. An equal root skips parsing; a changed root is parsed and validated throughout (including duplicate IDs) before equal child sources are pruned. `:stats :renders` counts attempts that complete, not native writes or paints. A failed partial apply marks the mount dirty for replacement. A memo cache that survives that replacement cannot assume its old IDs are valid.

**Qt owns more than pixels.** Omitted properties are left alone; comparison is against the last description, not every current native property. A user edit can survive an unrelated render. Conversely a rejected edit may need explicit restoration if the desired description never changed. Writes may synchronously emit signals, so stale handlers must be removed before setters run. `:quiet` blocks other listeners too; prefer `:text-edited` where available. Neither React's controlled input convention nor a generic two-way cursor specifies this policy. `cljn-qt.model`, `paint`, `native/with` and QObject subclass facilities are complementary capabilities, not additional kinds of reactive component.

## Comparing the tasks, not just the syntax

Read each row against the corresponding source in the snapshots above and the [Qt task notes](../../examples/7guis/notes/tasks.md). All seven have handles versions; only the first five have mounted versions. Replicant's `core.cljs/views` registers five, **not five complete tasks**.

| Task | Reagent example | Replicant example | Qt and discriminating check |
|---|---|---|---|
| Counter | Form 2 owns a ratom; click increments it. | `[[::inc-number]]` becomes an assoc effect. | Mounted atom and watch. Three clicks before a turn must increment three times even if rendered once. Coalesce renders, not inputs. |
| Temperature | Two ratoms, browser number inputs, `int` on conversion. | Two assoc effects, `:fmt/number` uses `parse-long`; pure converters tested separately. | One transition preserves raw strings and last valid peer. Try `-`, `100.00`, `0.01`. Compare edit traces, not just conversion arithmetic. Two effects are not automatically one observable update. |
| Flight | Native date inputs, string ordering and alert. | `get-form-state` plus receipt; `parse-date` extracts a pattern, not calendar validation. | `domain.flight` checks month lengths/leap years. Mounted combo uses item values, but captures an ID indirectly to read `current-data`. A sender-aware binding could remove that plumbing. Async variant tests stale replies, not part of either web baseline. |
| Timer | `with-let` starts an interval, increments elapsed per callback, clears it in `finally`. | `:on-load-actions`, scheduled ticks guarded by current view, elapsed derived from dates. | Parent-owned QTimer wakes a steady-clock calculation. `reactive.timer/step` charges time before applying the command. Delay a tick, then change duration: lifetime, elapsed time and repaint rate are distinct. |
| CRUD | Local ratoms, keyed options, mutations by ID. Filtering can leave a hidden selection: `disabled` tests empty results or empty selection, not membership. | `defalias input`, sorted filtered people; buttons have no mutation handlers and rows no selection action in this snapshot. | Hidden selection cleared. Mounted model reset vs `reactive.crud` insert/remove/move/change isolates model policy. Compare selected ID under filtering and moves, not widget count. |
| Circle Drawer | Keyed DOM circles, modal via `create-class` and portal, history snapshot on changed close. | Absent. | Paint display list, native menu, dialog preview with one undo on commit. Many pointer events need not be many child nodes or history entries. |
| Cells | Per-cell cursors, active editor draft, formula reads via cursors. `cell` writes derived values during render; parent also reads `@state` for active key. | Absent. | Explicit dependency graph, final table writes; pull variant demands values from `QTableView` model `data()`. Test diamonds, cycles, offscreen demand and editor cancellation separately. Cursor syntax alone guarantees neither glitch freedom nor sparse demand. |

The web examples suggest two different ways to make behavior visible: keep lifetime next to acquisition (Reagent Timer), or inspect view data and transitions without rendering (Replicant tests use `lookup` for list/form output). Qt can do both: keep acquisition near the owner, test transition and `ui/parse` output separately, then test actual focus, signal and model behavior offscreen. A structural assertion cannot prove native semantics.

## What the probes establish

Run from the root with the repository's Nix shell and sibling ClojureNative input:

```sh
devenv shell -- bash -c 'set -e; export QT_QPA_PLATFORM=offscreen
./run ui-test
for ns in bench.components checks.render-cascade checks.cells-pull checks.flight-async; do
  examples/7guis/run "$ns"
done'
```

[Probe source](../../examples/7guis/bench/components.jank). Offscreen JIT, 100 keyed buttons, same view shape and click semantics, five warmups then 20 synchronous `render!` calls per batch, fresh/stable/stable/fresh order. Ranges of batch means across two invocations, milliseconds per call:

| Change per call | Fresh closures | Prebound once per mount |
|---|---:|---:|
| No visible change | 3.58–3.96 | 0.13–0.28 |
| Only window title changes | 3.84–4.10 | 1.16–1.44 |

Re-run 2026-12-18 (one invocation): 4.40–4.51 vs 0.15–0.16, and 4.42–4.65 vs 1.53–1.67. Absolute times vary between runs, but the ratios hold. The saving comes from pruning equal `:source` subtrees (`unchanged?` in `render!`/`reconcile-children!`), not from fewer `qt/on!` calls. In `jank-synth`, `grid` changes only on user input, so the gain there is a few milliseconds per click.

Button 42 retains its native ID in both arms. The registered handler map compares equal only in the stable arm. Both clicks deliver `[42 25]` exactly once: the handler binds the key but reads the latest revision. No claim about frame latency, memory, or speed of an unimplemented `partial`. The first row includes root pruning; the second forces parsing and a native property change. This extends [B7](../../bench/cljn_qt/bench.jank) by comparing the **same buttons** rather than removing handlers. It does not isolate closure allocation from equality, handler registration or reconciliation costs.

Two scheduling observations (diagnostics, not desired-behavior assertions):

1. `initial!`: view reads `"before"`; `:on-create` sets the watched atom to `"after"`. After two settles, **label still `"before"`, renders 1**. Explicit `render!` fixes it. `mount!` installs watches after `create-tree!`; an update between read and registration can be missed. This deterministic witness needs no thread race. It does not demonstrate a worker interleaving. **Fixed (`cljn-qt-zpv`):** the probe now shows `label after, renders 2`. See decision 1.
2. `pending!`: two writes followed by synchronous `render!` show the latest value immediately. Render count including mount is 2, then **3** after settling. Queued work survives manual rendering. This is redundant view evaluation here, not evidence of three paints or a feedback loop.

`ui-test`, `checks.render-cascade`, `checks.cells-pull` and `checks.flight-async` passed. The cascade check saw 0–1 renders per input across the five mounted examples; it does not cover the initial subscription gap. In the Replicant example checkout:

```sh
bb -cp src:test -e '(require (quote guis.temperature-test) (quote guis.timer-test) (quote [guis.flights :as f])) (clojure.test/run-tests (quote guis.temperature-test) (quote guis.timer-test)) (prn (f/parse-date "2026-02-31"))'
```

Four tests, 13 assertions passed; the impossible date was returned as `"2026-02-31"`. This checks the helper, not what a browser permits typing.

## Decisions for the wrapper and its consumers

### 1. Close the initial subscription gap before adding reactive sugar

**Implemented (`cljn-qt-zpv`)** as subscribe-and-recheck. `mount!` records each watch's selected value before calling the view. After it publishes the tree and IDs and installs the watches, all in the same GUI call, it compares the current selections with the recorded ones and queues one render if any differ. A change after installation is picked up by the watch itself, and the shared `:queued` flag deduplicates the two paths. A failed build throws before any watch exists. Covered in `ui-test` (`initial-mount-tests`): a change in `:on-create`, a change outside the selector, and an unchanged startup. Worker writes are covered too. In one test `:on-create` waits for a `future` write, which pins the write inside the window. Another runs 20 mounts while a worker writes 200 times each, and the last value must reach the label. Without the fix, the pinned case fails and 16 of 20 unpinned mounts fail. With it, three runs pass. Snapshots of several atoms are still not atomic.

Original analysis: for the wrapper, consider registering watches before reading the view, recording invalidation during construction and scheduling one catch-up after publishing the tree and IDs. Simply moving registration is insufficient: today's scheduler ignores a nil tree. Roll back registrations on failure; test owner death, a worker write, no-change startup and a change during catch-up. Do not promise atomic snapshots of several atoms. [React's external-store shim](https://github.com/facebook/react/blob/v18.2.0/packages/use-sync-external-store/src/useSyncExternalStoreShimClient.js#L88-L125) checks for interleaved mutations; it is a useful precedent, not a drop-in algorithm for Qt threads.

### 2. Use Form-2-style setup now; prototype equality-aware binding, not a component DSL

A lexical factory outside `view` already gives one allocation per mount:

```clojure
(let [n (atom 0)
      increment! (fn [] (swap! n inc))]
  (ui/mount! nil
    (fn [] [:QPushButton {:text (str @n) :on {:clicked increment!}}])
    {:watch [n]}))
```

That is **mount** state, not per-key child state. A key change won't reset `n`. Reagent's `r/partial` adds equality by function and arguments without requiring an explicit per-key table. Replicant's data handlers separate event description from execution. A Qt experiment (`cljn-qt-ehd`) could use an explicit tagged binding such as `{:ui/call [toggle! row step]}` inside `:on` (proposal only). Compare the description by value, adapt to a callable only at installation, append actual signal arguments, and keep `qt/on!` callable-only. Do not reinterpret arbitrary vectors/maps: `ifn?` already admits callable collections. Validate tags and arity, preserve signature overloads, external handlers and replacement-before-write ordering. A function-containing binding is comparable, **not** serializable; replay needs an action vocabulary and a separate interpreter.

- `../jank-synth/src/jank_synth/ui.jank:471–510`: `seq-view` creates 16 fresh click closures per row. Bind row slot and step once; continue toggling against current `grid` and calling `sync-seq!`. Row position is meaningful here, unlike sorted people. Leave `tick!` and visible-only scope/spectrum sampling out of the mount. The two watches at 678/688 already separate grid and node layout; `:quiet` avoids slider feedback.
- `../jank-time-tracker/src/jktt/qt.jank:259–290`: Continue can bind entry ID and current context. More captures the **entry**; caching by ID alone could open yesterday's menu. Include the relevant version/data or look up the current entry on click. Likewise `range_picker.jank:55–58` reuses day *slots* across months: bind the date, not just `d7`. Changed dates, reordered rows, context replacement and live function redefinition are negative controls. Avoid global memoization retaining windows or obsolete functions; see [live-revision caveats](../../examples/7guis/notes/live.md).

Adopt an API only if it beats simple lexical reuse on dynamic lists after including allocation, retained memory and stale-handler tests. For a changing `:on` map, also compare updating only changed signals against today's reinstall-all path, including two names that resolve to the same signal.

### 3. Separate commit, cancellation and paint

`jktt/qt.jank:340–356,487–489,539–546` splits recent rows by `rows-input`, but manually coalesces the main subscription, checks current context/liveness, renders, then calls `clock!` using the new IDs. `range_picker.jank:109–115` mixes a watch and an immediate render before showing. The pending probe explains a possible extra pass. Reagent's `after-render` suggests a **mount-scoped successful-commit callback**, not another zero-delay timer. Specify initial, equal and replaced renders, publication of IDs before callback, no callback on failure/retirement, and subsequent invalidation rather than recursive rendering. No promise of final layout or pixels. An explicit flush would need generations so an older job cannot consume a newer invalidation. Keep the existing manual path until a tracker variant preserves clock updates, resize behavior and stale-context rejection. Contract proposed in [ADR 2026-12-18](../adr/2026-12-18-mount-after-render.md) (`cljn-qt-2lc`).

Reagent's `with-let`/`finally` and Replicant's unmount hooks reveal a narrower gap: arbitrary non-QObject cleanup paired with keyed setup. A QObject child already dies with its parent; `ui/subscribe!` already handles cancellation. `:on-create` ignores its return, so silently interpreting returned functions as disposers would change behavior. Prefer a separate opt-in facility only with evidence from non-parentable resources. Test move vs replacement, partial construction failure, externally destroyed owners and exactly-once disposal without touching a dying QObject. The [existing effects experiment](../../examples/7guis/notes/effects.md) found checkable lifetime, not less code.

### 4. Defer automatic dependencies and stateful vector heads

A selector is not a writable cursor or a shared lazy `track`. It filters notifications; it doesn't cache derivations, establish dependencies from derefs or prevent a stale selector when a view starts reading another field. The tracker explicitly maintains `rows-input`; the synth intentionally excludes high-rate state. Try a pure projection used for both watch and rendering, and mutate each field independently to test completeness. If a view depends on time or a service, expose that input separately. Measure selector work on writers before adding more watches. ClojureNative `compiler+runtime/src/cpp/jank/runtime/obj/atom.cpp:43–46` holds a read lock while notifying; the wrapper already defers watch removal. Dynamic resubscription inside notification is not a safe mechanical port of `ratom`.

A spelling `[component args]` that merely expands to a widget adds little over a call. A real nested instance needs a key space, ID scope, independent invalidation, disposal on failed construction, and live-reload rules. Try separate mounts and explicit props first. Do not turn native model rows or paint primitives into thousands of mounted components just for uniform syntax.

## Research opportunities with falsifiable outcomes

These are gaps in the **reviewed models and local evidence**, not claims of global novelty. They refine the [literature record](literature.md) and [second proposal](research-proposal-2.md) with native counterexamples and controls.

1. **When is a committed native view current?** [Madsen et al.](https://doi.org/10.4230/LIPIcs.ECOOP.2020.12) model component reconciliation; [React-tRace](https://doi.org/10.1145/3763067) gives operational Hook semantics; [Willow](https://arxiv.org/abs/2607.27074) models temporal dependencies and handler lifecycles. None of those results by itself specifies Qt's synchronous setter signals plus deferred destruction and a writer-thread subscription gap. Record view read, attach, subscription, native write/signal, ID publication, invalidation, retirement and delivery with mount generation. Enumerate short schedules around those boundaries. Oracle: after quiescence selected state agrees with represented props, no retired generation delivers, no input is counted twice. Include an intentionally missed write and a queued callback after replacement. A simple subscribe-and-recheck policy matching the richer protocol would argue against extra machinery.
2. **Can equal event descriptions preserve behavior under changing identity?** Structural equality is not observational equivalence when a handler closes over mutable context. Pair the [live programming work](https://doi.org/10.1145/2491956.2462170) with [FRP trace testing](https://doi.org/10.1145/3110246). Replay identical grid toggles, filtered/reordered entries, month switches and code swaps across fresh closures, lexical binding and value bindings. Compare delivered domain commands and focus/selection first, then handler replacements, allocations, p95 GUI time and retained owners. A single obsolete ID/date or context disproves the optimization for that binding rule. This is stronger than B7 or a screenshot.
3. **Which work should follow demand?** [Adapton](https://doi.org/10.1145/2594291.2594324) motivates demand-driven computation. [Pull Cells](../../examples/7guis/notes/incremental.md) and the [grade grid](../../examples/experimental/grade-grid/README.md) already cover derived values. Missing here is a joint comparison of *subscription*, *view expansion* and *native demand* under visibility changes. Hold the model and edit trace fixed; vary whole mount, explicit projection, separate mounts and visibility-gated projection. Count selector calls, view calls, native reads, paints, hidden work and reveal latency. Require equal first-visible values and preservation of in-progress edits; don't suppress domain updates while hidden. If saved work merely shifts to a slow reveal, keep the simpler policy.

The strongest showcase is the first: an executable stale-view witness **despite** passing no-cascade checks, followed by a schedule-tested repair. That distinguishes eventual correctness from the absence of redundant renders.
