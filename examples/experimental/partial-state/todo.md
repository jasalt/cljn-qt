# Implementation prompt: partial-state update intentions across two editable views

Implement a small, self-contained cljn-qt example demonstrating the central idea of Matsuda, Nguyen & Wang, *Lenses for Partially-Specified States* (2026): multiple views share one source, their users submit update intentions in one logical batch, and the system preserves compatible intentions or rejects conflicts explicitly.

This is an experimental application, **not** a 7GUIs variant and **not** an implementation of the paper's general lens framework. Keep it under `examples/experimental/partial-state/`. Do not modify 7GUIs task semantics or turn this into a reusable public API.

Work in small atomic commits: pure domain semantics, pure checks, Qt integration, then documentation. Run checks at each stage. Report commits, commands, results, and remaining limitations. Leave unrelated files unchanged.

## Required references

Read these before designing the implementation:

1. **Primary paper:** [Matsuda et al., *Lenses for Partially-Specified States*](../../../../research/papers/matsuda-et-al-2026-lenses-partially-specified-states.pdf), also [arXiv:2601.04573](https://arxiv.org/abs/2601.04573).
   - §§1–2.4: shared-source problem; ongoing/today task views; update intentions; simultaneous insertion, deletion and renaming.
   - §2.4: completion/postponement versus deletion in a filtered view.
   - §§3.4–3.5: preservation, acceptability/no-op and stability.
   - §4: concrete task intentions and `dup`/`filter` composition.
   - §7: scope and future GUI connection.
2. **Existing CRUD command/oracle design:** [7GUIs CRUD traces](../../7guis/README.md#task-notes), [`domain/crud.jank`](../../7guis/domain/crud.jank), and [`checks/crud_trace.jank`](../../7guis/checks/crud_trace.jank).
   - Reuse the lessons of stable domain ids, domain-owned commands, per-step oracles, blocked outcomes, and notification coverage. Do not import 7GUIs implementation files into this example.
3. **Model support:** [`docs/qt-api/model.md`](../../../docs/qt-api/model.md), [`src/cljn_qt/model.jank`](../../../src/cljn_qt/model.jank), and existing model tests.
4. **Qt test support:** [`examples/7guis/checks/user.jank`](../../7guis/checks/user.jank) and [`examples/7guis/run`](../../7guis/run) are references for offscreen testing and launching. Build a small local runner/check setup rather than coupling this experiment to the 7GUIs runner.
5. **Boundary with the Loa work:** [`examples/7guis/todo-loa.md`](../../7guis/todo-loa.md). Fragment identity/reverse picking belongs there; simultaneous intention merging belongs here.

Optional conceptual background, not required implementation dependencies:

- [Diskin et al., *From State- to Delta-Based Bidirectional Model Transformations*](../../../../research/papers/diskin-2011-asymmetric-delta-lenses.pdf), on explicit deltas and update composition.
- [Horn, Perera & Cheney, *Incremental Relational Lenses*](../../../../research/papers/horn-2018-incremental-relational-lenses.pdf), on relational views. Do not add a database or incremental view-maintenance system.

## Research question

> Can two filtered, editable Qt views submit explicit update intentions against one immutable source value, merge compatible intentions without losing either user's edit, reject incompatible intentions atomically, and then refresh both views with valid model notifications?

The important comparison is **explicit intentions versus inferring operations from before/after projected view states**. Do not replace the explicit-intention design with a generic bidirectional widget binding or state diff.

## Scope and non-goals

Implement only:

- one immutable source collection of tasks;
- two projections, **Ongoing** and **Today**;
- explicit insertion/upsert, field-update and deletion intentions;
- deterministic merge with explicit conflicts;
- atomic application to the source;
- preservation/no-op/stability checks;
- two editable Qt list views and a deliberate **Apply batch** action;
- valid Qt model transitions for both projections.

Do **not** implement:

- general partial-state lenses, `i-poset`s, `dup`, `init`, or lens combinators as a library;
- CRDTs, distributed replicas, networking, collaborative conflict resolution, or last-writer-wins merging;
- incremental computation, databases, schema evolution, native lowering, or a workbench;
- parsing partially entered numbers as partial states;
- undo/redo, selective undo, async tasks, or live code migration;
- a macro DSL when maps and functions suffice.

## Suggested organization

Adjust file names only for a clear repository convention:

```text
examples/experimental/partial-state/
  todo.md                    ; this prompt
  README.md                  ; implemented semantics, usage, results and limits
  run                        ; local JIT/offscreen launcher
  domain/
    tasks.jank               ; source, projections, task operations
    intentions.jank          ; intention merge/apply and preservation checks
  reactive/
    tasks.jank               ; source atom, pending intentions, two Qt views
  checks/
    intentions.jank          ; pure properties and negative controls
    tasks.jank               ; offscreen Qt integration
```

Keep domain namespaces Qt-free. Keep view/pending UI state separate from source state.

## Stage 1: source and projections

Use a small deterministic task model, for example:

```clojure
{:id 3
 :name "Jog"
 :done false
 :due-day 1}
```

An integer `due-day` and a fixed `today` are sufficient; date parsing is not part of the experiment. Require stable unique ids and valid task records at the domain boundary.

Represent the source deterministically, such as a map keyed by id plus a defined display order. Define pure projections equivalent to:

```clojure
(ongoing source today) ; incomplete tasks only
(due-today source today) ; tasks whose due-day equals today, including completed ones
(views source today) ; both, with stable ids and deterministic ordering
```

Include tasks that make the distinctions observable:

- an incomplete task due today, visible in both views;
- an incomplete task due another day, visible only in Ongoing;
- a completed task due today, visible only in Today;
- a completed task due another day, visible in neither.

Document whether projections show all fields or a subset. If fields are hidden, test that updates through a view do not discard hidden source information.

## Stage 2: explicit update intentions

Use ordinary persistent data. One possible representation is:

```clojure
{:inserts {4 {:id 4 :name "Buy egg" :done false :due-day 1}}
 :updates {3 {:name "Stretch"}}
 :deletes #{2}}
```

Empty intention:

```clojure
{:inserts {} :updates {} :deletes #{}}
```

This exact schema is not mandatory, but it must distinguish insertion/upsert, changing fields on an existing task, and deletion. It must not infer these operations merely because a row disappeared from a filtered projection.

Provide pure operations for:

- constructing intentions from task-level actions such as insert, rename, complete, postpone and delete;
- merging intentions from the two views;
- validating an intention against the original source;
- applying a merged intention in one source transition;
- checking whether an accepted intention is preserved in refreshed views.

### Merge semantics to specify and test

At minimum:

1. Empty is an identity for merge and application.
2. Identical intentions are idempotent.
3. Independent changes to different tasks merge.
4. Updates to disjoint fields of the same existing task merge, if supported by the representation.
5. Identical updates to the same field are idempotent.
6. Different values for the same field are a conflict.
7. Delete combined with another update to the same task is a conflict unless a different explicit policy is documented and tested.
8. Inserting an id that already exists is either an explicitly defined upsert or a conflict; do not accidentally overwrite through map merge.
9. Conflicts identify the task/field and the contributing views sufficiently to diagnose the problem.
10. A conflict returns no new source value and causes no partial source or Qt update.

Where intentions commute, test commutativity. Where merge is associative, test that too. Do not claim these properties for cases deliberately rejected as conflicts.

Return structured outcomes such as `{:ok new-source}` or `{:error conflict-data}` rather than relying on partial mutation followed by exceptions.

## Stage 3: preservation, acceptability and stability properties

Translate the paper's ideas into concrete application properties without recreating its formalism.

### Preservation

After a successful batch and reprojection:

- every inserted task has the requested id and values;
- every requested field update has its requested value;
- every deleted id is absent;
- unrelated tasks and hidden fields are unchanged;
- each view retains the evidence of its own accepted intention even when the other view's changes also propagate through the source.

Include the paper-inspired simultaneous batch:

- Ongoing inserts task 004, “Buy egg”, due today;
- Today deletes task 002;
- Today renames task 003 to “Stretch”;
- all three intentions survive in the source and appropriate refreshed views.

### Filter ambiguity

Demonstrate separately that:

- completing a task removes it from Ongoing but is not deletion;
- postponing a task removes it from Today but is not deletion;
- deleting it removes it from the source and every view;
- an update crossing a filter boundary produces the required model notifications in both views.

These checks are a core reason for the example.

### Acceptability/no-op

An empty batch returns the identical source value and emits no model notifications. Submitting an intention that requests exactly current values should either be normalized to empty or have its notification behavior explicitly documented and counted.

### Stability

After applying a batch and refreshing both views, constructing empty intentions from unchanged views and applying them must leave the source and views unchanged. No repeated round trip should continue changing values.

### Atomic conflicts

For incompatible edits, assert that source value, both projected models, selection, and displayed task data remain unchanged. Specify whether pending intentions remain available for correction; keeping them is preferable to silently discarding user input.

Add mutation/negative controls for at least:

- last-writer-wins map merging of a same-field conflict;
- treating completion as deletion;
- applying one view's intention before discovering a conflict in the other;
- losing hidden fields during projection/update;
- forgetting to notify a view when an item enters or leaves its filter.

## Stage 4: Qt integration

Build one window with two list panels, **Ongoing** and **Today**, backed by the same source atom but separate projections/models.

Provide enough controls to insert, rename, complete, postpone and delete tasks. Edits from each view should accumulate as **pending intentions tagged by origin view**. A deliberate **Apply batch** action must:

1. capture both pending intentions and the same original source snapshot;
2. validate and merge them;
3. on conflict, change neither source nor models and display actionable conflict information;
4. on success, swap the source once and update both models from their new projections;
5. clear only successfully applied pending intentions;
6. retain a command/intention log sufficient to diagnose the batch.

Do not let one panel's edit update the source immediately; that would reduce the experiment to sequential commands and avoid the paper's central problem.

A small status/error label is enough for conflicts. No elaborate form layout or editing delegate is needed if simple controls can generate the required intentions.

Use `cljn-qt.model` and valid begin/end notifications. A model reset is acceptable as an initial correctness baseline, but count it as redundant invalidation when compared with precise changes. Do not start a diffing optimization unless correctness is established and the extra work is reported separately.

Attach `QAbstractItemModelTester` in fatal mode to both models if the local runner can link Qt6Test using the established 7GUIs approach. After each successful or rejected batch, compare both actual views with the pure projection oracle: visible ordered ids, displayed fields, selection behavior and relevant control enablement.

## Stage 5: checks and runner

Provide local commands along these lines, adapting the repository's JIT/devenv setup:

```sh
devenv shell
examples/experimental/partial-state/run checks.intentions
examples/experimental/partial-state/run checks.tasks
```

The pure check must run without Qt. The GUI check must run offscreen without sleeps where deterministic event processing is sufficient.

The pure checks should include fixed distinguishing traces first. Seeded generation is optional; if added, reuse the *style* of `examples/7guis/support/trace.jank` without creating a cross-example dependency, and print enough seed/intention information to reproduce failures.

Run existing cljn-qt model tests if shared library code is touched. Shared library changes are not expected and need separate justification and commits.

## Documentation and acceptance

Write `README.md` containing:

- the shared-source problem and why this is outside 7GUIs;
- source/projection/intention schemas;
- exact merge, conflict, pending-edit and selection policies;
- a worked simultaneous batch and a conflicting batch;
- the distinction between explicit intentions and projected state diffs;
- preservation/no-op/stability results and negative controls;
- Qt model notification behavior, including resets or redundant invalidation;
- explicit limitations: synchronous local batching, no general lens framework, no CRDT/distributed semantics, no incremental view maintenance.

Add a short entry to `examples/7guis/literature.md` only if it helps connect the existing Matsuda limitation note to this new experimental example. Do not mark the broader reading task complete merely because this example uses the paper.

The experiment succeeds if it demonstrates intention preservation and atomic conflict handling through two real Qt projections with a small amount of understandable code. It does **not** need to produce a reusable lens or merge API. A clear negative result about UI complexity or limited usefulness at this scale is acceptable and should be recorded rather than hidden behind additional abstraction.
