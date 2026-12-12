# Research proposal 2: gaps beyond the literature scan

Design review, not a second implementation queue. See the [current handoff](README.md#implementation-handoff) for the next change and its acceptance checks.

> **Review status (2026-12-12).** An external review of `research-proposal.md` §6 and [literature.md](literature.md). Each paper claim below was checked against the full text (paths in [literature.md](literature.md)), and each cljn-qt claim against the code and `docs/qt-api/`. Notes marked **Review** give the result. Summary: the paper readings are mostly accurate, and several correct our earlier summary. Most proposals fold into existing issues as checks rather than new tracks. Native specialization, lowering, static analysis and the workbench conflict with "evidence before API" at 7GUIs scale and are parked with [#7](https://github.com/jasalt/cljn-qt/issues/7).

Yes. The current plan is strong on **individual UI semantics**—propagation, models, constraints, gestures, effects, and reload—but the full papers suggest several larger gaps: **incremental computation beyond Cells, non-atomic evolution, composition, and the programming system itself**.

I would keep issues #1, #2, and #9 unchanged. These are additional tracks rather than replacements.

> **Review:** we agree #1, #2 and #9 stay. We disagree on separate tracks; see the closing note.

## 1. Demand-driven incremental UI, not only demand-driven Cells

Issue #2 treats Adapton primarily as a way to avoid offscreen spreadsheet calculations. The full paper has a broader point: reusable computations support **sharing, switching, and swapping**, with an outer layer determining demand.

That could apply to `ui/mount!` itself:

- CRUD filtering and sorting are incremental projections.
- Circle drawing commands are demanded by paint events.
- Mounted subtrees can remain dormant until visible.
- A code revision is another input invalidating projections, alongside user state.
- Conditional formulas introduce dependencies that change at runtime, not just the static dependency graph currently used by Cells.

A concrete variant would compare:

1. Whole-atom render.
2. Dependency-ordered eager projection.
3. Adapton-style memoized projection, with Qt models and painting supplying demand.

The checks should go beyond “offscreen cells cost zero” and cover:

- Two views sharing an expensive derived value.
- Reordering siblings without recomputing their contents.
- Switching between two tabs and back.
- Edit-then-revert reusing old results.
- An `IF` formula whose actual dependency set changes.
- Weak-cache cleanup and native object identity.

The distinctive cljn-qt opportunity is that **Qt’s virtual pull APIs can demand ClojureNative thunks directly**: `QAbstractItemModel::data`, painting, size hints, and potentially layout queries. C++ could own the weak memoization graph while live ClojureNative vars supply computations. This is not another FRP design; it is incremental computation driven by native consumers.

Bock et al. additionally motivate recording **actual versus speculative work**, and their future work suggests critical-path/span analysis. That could later guide a native C++ scheduler, but the reuse semantics are the more immediate experiment.

> **Review: partly accepted, into [#2](https://github.com/jasalt/cljn-qt/issues/2).**
> - *Paper claims:* accurate. Adapton motivates its design with sharing, switching and swapping, and Bock's conclusion names span/critical path as future work for parallel evaluation.
> - *"Qt's pull APIs can demand ClojureNative thunks directly":* this already exists. `model/make` takes `:data` as a ClojureNative fn that `QAbstractItemModel::data` calls, and `:paint-event` is called from `paintEvent`. A pull variant needs no new native machinery.
> - *A C++-owned weak memo graph* would be a public cljn-qt API with no measurement behind it. Parked.
> - *CRUD/Circle projections:* at 7GUIs scale (a few rows, a few circles) whole-atom render costs too little to tell variants apart, so the comparison isn't measurable.
> - *What we take for #2's pull variant:* Cells already has every case. Sharing is the diamond (two dependents of one cell), switching is the viewport (scroll away and back), and edit–revert can test historical reuse if the intermediate value was demanded. Compare with libpqq's single-value cache; demand and sharing need no historical cache.
> - *`IF` formulas:* adding one changes the 7GUIs task. Keep it as an optional extension; the abstract-based scan noted that `IF` is exactly where Bock's dirty set over-approximates, so it would be a real test of dynamic dependencies.

## 2. Dynamically changing constraint topology, with native plan specialization

Issue #5 currently uses the static image-resize dialog. Haveraaen–Järvi’s agenda example is more ambitious: constraints are reusable modules composed by substitution, and items can be **added, removed, and reordered** while a global invariant is preserved.

An agenda task would have:

- Per-item `end = start + duration`.
- Adjacency `previous.end = next.start`.
- Global `start + Σ durations = end`.
- Dynamic insertion, deletion, and reordering.

That opens three implementations worth comparing:

1. A generic interpreter over constraint data.
2. A specialized planner generated for the current topology.
3. Mounted per-item components with an independently maintained global projection.

The second is especially suited to cljn-qt: the topology is data, and when it changes, ClojureNative can generate a specialized native plan or C++ transition. Runtime formula compilation would be a poor trade for individual cell edits, but **topology-specialized compilation may make sense because structural edits are less frequent and affect an entire plan**.

Checks should include invariant preservation under every structural edit, method soundness, stale native object cleanup, and whether a new topology preserves or invalidates prior plan state. This is a substantial difference from merely comparing recency heuristics on a fixed constraint graph.

> **Review: the agenda is accepted as #5 stage 2; native plans are parked.**
> - *Paper claim:* accurate. Haveraaen & Järvi give the agenda (`e_i = s_i + d_i`, `e_i = s_{i+1}`, `s_0 = S`, `e_n = E`) implemented in HotDrink with add, remove and reorder.
> - *Order:* the image-resize dialog stays first. It is smaller, and its aspect-ratio checkbox already exercises a run-time topology change. The agenda follows once a pure planner exists, checking invariant preservation under every structural edit.
> - *Topology-specialized native plans:* [Järvi, Foust & Haveraaen](https://doi.org/10.1145/2658761.2658762) report faster planning with a DFA specialized to fixed constraints. This specializes the planner across many edits, not one method sequence. Park until a profile separates construction on topology change, planning on priority change and method execution; compare at the agenda's measured edit mix.

## 3. Bidirectional transformations at the toolkit boundary

The plan discusses lenses only as a way to focus component state. A different use is largely unexplored: **bidirectional conversion between domain state and widget state**.

Examples include:

- Text ↔ parsed number ↔ validated value.
- Incomplete edit text ↔ last valid value.
- Domain selection ID ↔ native row/index.
- Formula text ↔ parsed AST ↔ display value.
- Old schema ↔ new schema during live evolution.

A boundary adapter could carry:

```clojure
{:read-domain ...
 :write-domain ...
 :read-widget ...
 :write-widget ...
 :preserve #{:edit-text :focus :scroll}}
```

Then test appropriate GetPut/PutGet properties, while acknowledging that validation and lossy formatting weaken the usual lens laws. Compare this with both provenance scopes and multi-way constraints; they solve different problems.

Direct C++ interop could lower stable adapters into typed conversion code while retaining the pure definitions as the oracle. This would be a useful alternative to generating a general binding abstraction from scattered special cases.

> **Review: mostly declined.**
> - *Existing coverage:* text ↔ value ↔ last-valid value is already handled by separating `:text-edited` from programmatic writes (Temperature, Flight). Domain id ↔ row index is the CRUD diffing model ([#4](https://github.com/jasalt/cljn-qt/issues/4)). The generic adapter map is the "binding abstraction" the reactive Flight experiment found negative.
> - *Cheap part, into [#1](https://github.com/jasalt/cljn-qt/issues/1)/[#5](https://github.com/jasalt/cljn-qt/issues/5):* state the lens laws as properties of the existing pure conversions. For example, `parse ∘ fmt` (PutGet-like) holds within rounding for Temperature, while `fmt ∘ parse` (GetPut-like) fails on `"100.0"`. The proposal admits this lossiness. The properties document where the laws hold without new API.
> - *Lowering adapters to C++:* parked with [#7](https://github.com/jasalt/cljn-qt/issues/7).

## 4. Non-atomic live evolution and coexisting schema versions

Issue #6 assumes a single running program is reloaded and migrated atomically. Edwards et al. show a richer case: **old and new schemas coexist, and edits must travel in both directions**.

cljn-qt is unusually well positioned for this experiment because its runtime backend already supports versioned classes and old instances.

A concrete variant could run old and new Timer windows simultaneously:

- Seconds in one, milliseconds in the other.
- Each remains a real native instance of its respective class version.
- Edits propagate through explicit forward and backward transformations.
- The experiment compares migration at reload with ongoing compatibility synchronization.

It should also expose ambiguous cases where backward migration must decide whether to preserve or discard information invisible to the older schema. There is no universally correct lens; the policy must be explicit and tested.

Two more missing scenarios come directly from the full paper:

- **Reload during an active drag or dialog**, migrating the interaction’s current state rather than only application data.
- **Pending events whose types changed**, with a deliberate drop, transform, defer, or reject policy.

These make live revision a temporal and interaction problem, not just a record-field migration problem.

> **Review: partly accepted, into [#6](https://github.com/jasalt/cljn-qt/issues/6).**
> - *Paper and code claims:* accurate. Edwards §6 ("Divergence Control") covers coexisting versions and bidirectional migration, and `docs/qt-api/class.md` confirms that old `:runtime` class versions stay allocated and their instances aren't migrated.
> - *Coexisting versions:* Edwards' motivation is that schema, code and data *can't* be updated atomically (separate machines, zero-downtime deploys). A single cljn-qt process can update atomically, so running old and new Timer windows side by side tests a problem the system doesn't have. Parked.
> - *Accepted:*
>   - **reload during an active drag or dialog** (after [#9](https://github.com/jasalt/cljn-qt/issues/9) exists);
>   - an explicit **pending-event policy** (drop, transform, defer, reject). Burckhardt et al. pick *drop*: the event queue is emptied on update.

## 5. Systematic exploration of multi-channel schedules

The testing plan currently centers domain commands. ChimpCheck’s later sections generalize reification to multiple input domains, while Pérez–Nilsson explicitly explore alternative futures through generated streams.

A unified trace could contain:

- User commands.
- Timer wakeups.
- Async completions and failures.
- Native object destruction.
- Code revisions and migrations.
- Repaints and render flushes.

Rather than only generating random traces, enumerate bounded interleavings:

- Old async result before versus after the new request.
- Timer tick before versus after Reset.
- Reload before versus after pointer release.
- Window destruction before versus after effect completion.
- User edit before versus after a schema migration.

C++ instrumentation can capture the actual order at the Qt boundary and replay a chosen schedule. This would subsume the stale-response, live-revision, and owner-destruction checks without requiring a separate bespoke scenario for each.

It also enables **schedule shrinking**: remove commands, swap adjacent independent events, or shorten delays while preserving the failure. This is a structural improvement to the experiment harness rather than another UI framework.

> **Review: accepted as the trace design for [#1](https://github.com/jasalt/cljn-qt/issues/1), not a separate track.** This is the strongest proposal.
> - *Paper claims:*
>   - ChimpCheck §7.2 does propose reifying input domains beyond UI traces, but as a vision.
>   - "Pérez–Nilsson explore alternative futures" overstates it: they generate input streams with QuickCheck and record/replay, with no branching exploration.
> - *Design decision for #1:* the trace format must carry non-user events from the start:
>   - timer wakeups with `dt`;
>   - async completions and failures;
>   - destruction, and later revisions.
>
>   The CRUD tester only emits user commands, but Timer, Flight and #3 then reuse the same format. `checks/timer_replay.jank` already replays wakeups as data.
> - *Bounded interleavings* of named pairs (old async result vs new request, tick vs Reset, close vs completion) subsume the stale-response and owner checks in [#3](https://github.com/jasalt/cljn-qt/issues/3). Start with an explicit list of pairs, not general enumeration.
> - *"Swap adjacent independent events"* needs an independence relation (partial-order reduction); defer it.
> - *C++ capture at the Qt boundary* is unnecessary while checks drive the event loop themselves offscreen.

## 6. Interaction and feature composition, not just one undoable drag

Issue #9 establishes one gesture. Interacto adds two useful forms of composition that are not yet covered:

- The same interaction data, such as `FromToData`, can produce move, scale, delete, or pan commands.
- One interaction can be replaced by another exposing the same data without changing the command binding.

SwingStates adds stacked machines and parallel features. Pérez–Nilsson’s choreographies suggest a related experiment: add logging, autosave, accessibility reporting, or remote synchronization as an orthogonal relation without modifying the original task.

Possible variants:

- One drag state machine driving move and diameter adjustment.
- The same move command triggered by mouse, keyboard, and a REPL/D-Bus command.
- Dynamic per-object binders whose subscriptions are removed exactly once when objects disappear.
- A non-domain feature such as event logging added without editing the Circle Drawer implementation.

This measures whether interaction and feature composition actually reduce coupling. It is different from checking that one preview commits one undo step.

Interacto also suggests generic command oracles worth reusing: `can-do`, `cannot-do`, `do`, `undo`, and `redo`, including sequences and selective histories.

> **Review: partly accepted, into [#9](https://github.com/jasalt/cljn-qt/issues/9) and [#1](https://github.com/jasalt/cljn-qt/issues/1).**
> - *Paper claims:* accurate. Interacto has `FromToData` shared by drag-and-drop and drag-lock, user-interaction substitution, and generated *can do / cannot do / do / undo / redo* test oracles.
> - *Taken:*
>   - substitution as a #9 change scenario: replace press-drag-release with drag-lock (click, move, click) or keyboard nudges, without touching the move command;
>   - the five oracles as generic #1 properties for Circle Drawer and any undoable command.
> - *Not taken:*
>   - per-object binders: Circle Drawer has no per-circle widgets.
> - *Revised after reviewing the thinking trace behind this proposal:*
>   - logging/autosave composition is taken as exactly one change scenario, a feature added without editing the task. It measures coupling, which the other scenarios don't (see research-proposal.md §6, evaluation method);
>   - attaching the gesture machine to a stock widget through an event filter (cljn-qt already installs one, `_jqt_event_hook` in `kernel.hpp`) is taken into #9. It shows that the gesture is a value independent of the widget.

## 7. First-order settable components with native lowering

Issue #10 currently tests reset/pause/keep-running. Winograd-Cort–Hudak’s fuller result is more specific to implementation strategy: when component types are statically known, a dynamic collection can be represented as **static component structure plus dynamic component state**.

That supports:

- Freezing and resuming a component.
- Duplicating a drawing pane from its current state.
- Resetting an instance without replacing its native class.
- Static normalization or fusion that would be unavailable with arbitrary higher-order switching.

A Circle Drawer variant could duplicate panes from persistent state, while one native component implementation is reused with different saved states.

The particularly relevant cljn-qt question is whether a first-order component description can be lowered into a fused C++ transition, rather than interpreted through generic signal connections or reconciliation. This gives staged native lowering a semantic justification beyond the modest property-write speedups in issue #7.

> **Review: duplication accepted into [#10](https://github.com/jasalt/cljn-qt/issues/10); lowering stays parked.**
> - *Paper claims:* accurate. Winograd-Cort & Hudak's running example duplicates a drawing pane from saved state, and they note that first-order structure enables optimization.
> - *Duplication:* in this design state is already a value, so "duplicate pane" is cheap. Add it to #10 as a fourth policy check: copy, then diverge.
> - *Fused C++ transitions:* a semantic justification isn't a measured win, and [#7](https://github.com/jasalt/cljn-qt/issues/7) recorded only modest gains from lowering property writes. Parked.

## 8. Compile-time temporal analysis instead of only runtime checks

Willow is currently used to justify dynamic checks for render cascades, stale responses, and handler lifetimes. Its more distinctive contribution is that those properties are **inferred statically as effects**.

A limited cljn-qt analyzer could inspect mounted view forms, effect descriptions, and Qt metadata before native compilation and report:

- Render/write cycles.
- Handlers attached to high-frequency signals without throttling.
- Conditional subscriptions without cleanup paths.
- Async requests sharing an unversioned result channel.
- First-render effects that are accidentally repeated.
- Effects whose owners cannot outlive their deliveries.

This need not implement Willow’s complete type system. Even a restricted temporal dependency graph over declared effects would be useful, with runtime traces acting as validation.

Madsen et al.’s mounted-component shape maps also suggest where dynamic identity could enter the analysis: component paths and QObject identities are available to cljn-qt even though Willow leaves dynamic mounting as future work.

Fowler’s model transitions offer a complementary protocol-level experiment: describe an async protocol as data, generate its reducer transitions and native signal signatures, and version completions so stale ones are discarded. The effect interpreter owns the linear native endpoint, so ClojureNative itself need not become linearly typed. That is a more interesting use of session-typed communication here than the summary’s “not relevant” classification implies.

> **Review: the static analyzer is parked; the Fowler correction is accepted.**
> - *Willow:* the proposal is right that Willow's contribution is a *static* type-and-effect system. literature.md undersold this. Willow also doesn't model mount/unmount (related work, §8), as the proposal says.
> - *Why parked:* an analyzer needs effects as data, which [#3](https://github.com/jasalt/cljn-qt/issues/3) hasn't produced yet. Mounted views are ordinary fns, so there is nothing declarative to analyze. Revisit as a lint over #3's effect descriptions.
> - *Fowler correction:* "not relevant" was too strong. Linearity can't be enforced in ClojureNative, but a runtime used-once endpoint owned by the interpreter is checkable. Fowler's *model transitions* (separate model types instead of a sum type with impossible cases) apply directly to the async booking state machine in #3, and versioned completions are the stale-response check. literature.md is updated.

## 9. A self-sustainable live UI workbench

The largest unconsidered direction is not another application architecture. It is to make the experimental environment itself malleable.

Several papers point this way:

- Burckhardt et al.: bidirectional navigation between rendered boxes and their creating code.
- SwingStates: live state-machine visualization.
- Liland: interactive solution-graph and priority-history inspection.
- Bärenz: testing the migrated program before adopting it.
- Jakubovic et al.: self-sustainability combined with notational diversity.

A cljn-qt workbench could provide, through its own UI:

- Native QObject and mounted-tree inspection.
- Mapping a widget back to its view form and source location.
- Live interaction-state and constraint-graph visualization.
- Trace scrubbing and schedule selection.
- Editing a gesture or constraint while it is active.
- Previewing old/new revisions side by side.
- Running migration and property checks in a shadow instance before committing the revision.

Direct manipulation could update pure data descriptions, effect plans, or source forms, followed by native re-execution. This uses the unique combination of live vars, runtime class versions, data-oriented views, and direct C++ access as a **programming system**, not just an application binding.

It also creates a natural way to dogfood the other experiments: the trace explorer, constraint editor, and migration preview can all be built with cljn-qt.

> **Review: parked in [#7](https://github.com/jasalt/cljn-qt/issues/7#issuecomment-7659564627), except one item for [#6](https://github.com/jasalt/cljn-qt/issues/6).**
> - *Paper claims:* accurate.
>   - Burckhardt et al. navigate between boxes and code.
>   - SwingStates has a state-machine visualizer.
>   - Liland's Ch. 4 visualizes the constraint graph and priority history.
>   - Jakubovic et al. define self-sustainability and notational structure, the dimensions a workbench would raise. literature.md correction 5 now says so instead of dropping the paper.
> - *Replay-only pilot:* after #1, replay a failing trace across a code edit and locate the first changed observation versus logs plus REPL (UNFOLD). #3 and #5 are prerequisites only for their respective panels. A debugger is not evidence that the tool itself can be changed from within.
> - *Scope:* a workbench is a separate project outside the 7GUIs comparison. Widget → source navigation needs source metadata on view forms, which would be new API.
> - *Taken for #6:* Bärenz's **migration tests before reload**. Run the migration and the #1 properties on a copy of the live state, and swap only if they pass. It is cheap and directly testable.

## Recommended expansion

I would add these as separate tracks rather than enlarge #5 or #6:

1. **Multi-channel schedule recording and bounded interleaving**, since it strengthens all existing issues.
2. **Adapton-style projections outside Cells**, testing sharing, switching, swapping, and dynamic dependencies.
3. **The dynamic agenda constraint task**, optionally with topology-specialized native plans.
4. **Coexisting schema versions and reload-during-interaction**, including stale-event policy.
5. **A small self-hosted workbench pilot**, initially widget-to-source navigation and trace scrubbing.

Interaction substitution, settable native components, and static temporal analysis are then worthwhile second-stage experiments. The main missed opportunity is not another propagation mechanism; it is treating **computation demand, evolution, composition, and tooling as first-class parts of the functional/native boundary**.

> **Review: closing.** We disagree with separate tracks. Each accepted item is a check or a stage inside an existing issue, and new tracks would dilute the P1 work:
> - [#1](https://github.com/jasalt/cljn-qt/issues/1): multi-channel trace format; command oracles; lens-law properties.
> - [#2](https://github.com/jasalt/cljn-qt/issues/2): sharing, switching and swapping in the pull variant.
> - [#3](https://github.com/jasalt/cljn-qt/issues/3): named interleaving pairs; model transitions for async booking.
> - [#5](https://github.com/jasalt/cljn-qt/issues/5): agenda as stage 2.
> - [#6](https://github.com/jasalt/cljn-qt/issues/6): reload mid-interaction; pending-event policy; migration tests before reload.
> - [#9](https://github.com/jasalt/cljn-qt/issues/9): interaction substitution.
> - [#10](https://github.com/jasalt/cljn-qt/issues/10): duplicate pane.
>
> Parked with [#7](https://github.com/jasalt/cljn-qt/issues/7): native memo graph, topology-specialized plans, adapter lowering, coexisting schema versions, fused settable components, static temporal analysis, workbench. The proposal's closing claim, "computation demand, evolution, composition and tooling as first-class parts of the functional/native boundary", matches research-proposal.md's "inspectable functional-to-native boundary". The disagreement is about order and evidence, not direction.
