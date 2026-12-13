# Implementation prompt: Loa-style identified graphical fragments

> Done. The Agenda half now lives in [`examples/experimental/constraints`](../experimental/constraints/README.md); paths below are as they were when this prompt was written.

Implement a focused, example-local experiment based on Beaudoux et al., *Specifying and Running Rich Graphical Components with Loa* (EICS 2012), using Circle Drawer first and Agenda as a possible second consumer. This is a 7GUIs experiment, not a port of Loa and not a new public cljn-qt API.

Work in small atomic commits. Keep unrelated files and existing baseline behavior unchanged. Run the relevant checks after each stage. At the end, report commits, commands and results, measured differences, and anything deliberately left out.

## Read first

- `../research/papers/beaudoux-et-al-2012-graphical-components-loa.pdf`, especially Steps 3–6 and the `Hand` interactor.
- `examples/7guis/literature.md`: Interacto and SwingStates findings.
- `examples/7guis/README.md`: architecture, Circle drag, continuous drag vs end-only, Circle command properties, Agenda, and evidence-before-API findings.
- `examples/7guis/domain/circles.jank`, `handles/circles.jank`, `reactive/circles.jank`.
- `examples/7guis/checks/circles.jank` and `checks/circles_commands.jank`.
- `examples/7guis/domain/agenda.jank`, `domain/constraints.jank`, and `checks/agenda.jank`.
- `examples/7guis/run` and `checks/user.jank` for namespace naming and offscreen GUI checks.

The current Circle implementation already covers Loa/Malai's `Begin`/`Do`/`End`/`Abort` lifecycle, continuous updates with reversal on cancellation, `canDo`-style enablement, and undo/redo properties. Do not reimplement those as another interaction framework.

The new question is narrower:

> Can a pure projection produce identified graphical fragments whose hit targets map back to stable domain ids, so that painting and picking share one view description and interactions remain correct across z-order and structural changes?

## Scope and non-goals

Build inside `examples/7guis/`; do not create a top-level `loa/` project.

Use ordinary Clojure functions, persistent maps/vectors, and EDN-like fragment data. Do not add a macro DSL unless a concrete duplication remains after both consumers work. Do not port Loa's mutable observable containers, global undo stack, SVG/DOM implementation, automatic reverse bindings, or active-operation library.

Do not add QObjects or graphics items per circle/teaching. Continue using `cljn-qt.paint` and immediate-mode painting unless a measured limitation prevents the experiment.

Do not combine the first Circle experiment with incremental computation, a scene backend, native lowering, a general interactor DSL, or constraint-planner changes. Keep Agenda's existing constraint semantics authoritative.

## Stage 1: Circle Drawer fragment variant

Create a separate variant rather than replacing `handles.circles` or `reactive.circles`. Suggested namespaces (adjust names only if the repository has a better established convention):

- `domain/circle_fragments.jank`: pure projection and picking metadata.
- `reactive/circle_fragments.jank`: Qt event and paint wiring, reusing existing Circle widgets/domain behavior.
- `checks/circle_fragments.jank`: pure and offscreen GUI checks.

### Fragment representation

Project the existing `domain.circles` state into fragments. Keep these concepts distinct:

- `:fragment/id`: identity of this visual occurrence, stable for a domain object where practical;
- `:domain/id`: the circle id used by domain commands;
- `:target`: a value suitable for interaction dispatch, or nil for non-interactive decoration;
- geometry/hit information;
- z-order or deterministic draw order;
- paint commands, or data from which paint commands are derived.

A minimal shape could be:

```clojure
{:fragment/id [:circle 42]
 :domain/id 42
 :target {:kind :circle :id 42}
 :center [x y]
 :radius r
 :z 0
 :paint [...]}
```

Treat this as guidance, not a requirement to reproduce exact keys. Background and selection decoration may be separate fragments. Avoid duplicating mutable domain state in fragments.

Provide pure operations equivalent to:

```clojure
(project history)             ; state -> fragment scene/projection
(paint-commands projection)   ; the exact commands used by Qt
(fragment-at projection x y)  ; topmost interactive hit, or nil
(domain-target fragment)      ; stable domain dispatch target
```

Define overlapping-hit behavior explicitly: visual topmost and picked topmost must agree. Empty space must produce no stale target.

### Qt integration

Both painting and input must consume the same current projection. Do not maintain one geometric model for painting and an independent, potentially divergent model for picking.

Translate a picked fragment into the existing stable-id domain command/target. Preserve current press/release, menu-target, diameter-dialog, drag cancellation, continuous/end-only behavior, and Undo/Redo restrictions. Reuse `domain.circles` rather than copying its history implementation.

If a small adapter in `reactive.circles` avoids duplicating Qt wiring, make that refactor in its own commit and run all existing Circle checks first. Do not alter baseline semantics merely to make the new variant look smaller.

### Z-order scenario

Add the Loa `Hand`-inspired case as an explicit variant behavior: pressing/dragging a circle may raise it above overlapping circles. Specify whether raising occurs at press or release and whether it is committed as part of the same undo entry.

At minimum check:

1. With overlapping circles, the visually topmost circle is the one picked.
2. A raise changes only the intended circle/order and retains its domain id.
3. Position and z-order commit as one linear undo step if the raise is committed.
4. Escape/leave restores both pre-drag position and pre-drag z-order.
5. Continuous and end-only modes have the same displayed result after commit/cancel.
6. A zero-length drag does not add history unless raising is deliberately specified as an edit; document and test that choice.
7. Undo/redo restores both geometry and order, and picking follows the restored order.

Prefer adding an explicit policy to shared domain code over maintaining a second history engine. If z-order would confound the initial fragment comparison, land projection/picking first, then z-order in a separate commit.

### Checks and negative controls

Include pure checks plus at least one real Qt check proving paint and pointer input use the same projection. Cover:

- empty canvas and empty-space hits;
- non-overlapping and overlapping circles;
- hit boundary behavior consistent with the current circle hit rule;
- stable ids after create/delete/undo/redo;
- no retargeting when the original target disappears;
- menu target captured from the picked fragment;
- both drag modes and cancellation;
- projection from the same state is deterministic.

Add focused mutants, for example:

- paint order and hit-test order reversed relative to each other;
- hit testing returns the bottom rather than top fragment;
- cancel restores position but not z-order;
- target resolution falls back to row/vector position instead of domain id.

Record which existing or new check catches each mutant. Do not claim a distinguishing experiment if both the old and new implementations pass exactly the same meaningful traces without a documented difference.

## Stage 2: shared support extraction

Only after Circle works, identify operations that are genuinely independent of Circle. If shared support is warranted, extract a small `support.fragments` containing only demonstrated common operations such as fragment indexing, deterministic hit testing, and domain-target resolution.

Do not put Circle geometry, Agenda time layout, gestures, history, constraints, painting policy, or Qt objects in this namespace.

If no substantial common code exists, skip extraction and explain why. Two consumers are an opportunity to evaluate reuse, not a requirement to manufacture it.

## Stage 3: Agenda as the second consumer

After the Circle variant and its checks pass, add an Agenda fragment UI using the existing `domain.agenda` unchanged except for necessary, separately justified interaction transitions.

Suggested namespaces:

- `domain/agenda_view.jank`: pure agenda state + layout -> identified fragments.
- `reactive/agenda_fragments.jank`: atom/commands, Qt controls, canvas, painting and input.
- `checks/agenda_fragments.jank`: pure projection/picking and offscreen integration.

### Responsibilities

`domain.agenda` remains the sole owner of:

- item ids and order;
- start/duration/end values;
- add/remove/move operations;
- adjacency reconstruction;
- constraint solving and priorities.

The view projection must not solve constraints again or keep a second agenda model.

Project at least:

- non-interactive background/day/time guides;
- interactive empty slots with targets such as `{:kind :empty-slot :day ... :slot ...}`;
- teaching/item fragments with stable domain ids and geometry derived from solved start/duration;
- deterministic z-order where items overlap.

Use a simple fixed layout initially. Loa's planner is the conceptual example; importing SVG or reproducing its complete calendar is out of scope.

Standard Qt controls may handle add/remove, Undo/Redo if present, and week/day selection. The canvas handles teaching and empty-slot picking. Input should become explicit domain commands, followed by the existing constraint-aware transition and a fresh view projection.

### Agenda checks

Retain all existing Agenda checks and add:

1. Fragment geometry agrees with the constraint-solved start/duration/end values.
2. Painting and hit-testing use identical geometry.
3. Picking resolves the correct item after insertion, removal and reorder.
4. Empty-slot picking names the correct day/time and cannot resolve to a stale item.
5. Removing an item during its interaction cancels or blocks according to a documented policy, never retargeting another item.
6. Switching week/day during a drag follows the same documented cancellation policy.
7. Every structural edit still satisfies `domain.agenda/holds?` and the existing obsolete-adjacency checks.
8. A fragment's visual order and picking order agree for overlapping items.
9. A fresh projection from current agenda state is the correctness oracle for any cached/indexed view data.

Add negative controls for stale target lookup and disagreement between painted and picked geometry.

Do not add incremental projection yet. If later optimization is needed, compare it against fresh projection in a separate experiment.

## Documentation and acceptance

Update `examples/7guis/README.md` with:

- the baseline and single main experimental factor;
- fragment/domain/target identity definitions;
- z-order and target-removal policies;
- what differs observably from geometric-only Circle picking;
- code/size cost and whether shared support actually reduced duplication;
- negative results and remaining limitations.

Add a short Loa entry to `examples/7guis/literature.md` distinguishing its new contribution—identified graphical templates/fragments, collection projection and `rmap`-style reverse mapping—from the Interacto lifecycle already covered. Link the local paper by bibliographic citation/DOI as appropriate; PDFs are not committed.

Run at minimum:

```sh
devenv shell
examples/7guis/run checks.circles
examples/7guis/run checks.circles-commands
examples/7guis/run checks.live-circles
examples/7guis/run checks.agenda
examples/7guis/run checks.circle-fragments
examples/7guis/run checks.agenda-fragments
examples/7guis/run checks-all
```

Use actual runnable namespace names if they differ. Do not treat a failing unrelated pre-existing check as caused by this work without evidence; identify and report it separately.

The work is acceptable without a reusable library. A negative reuse result, with two clear consumers and no premature abstraction, is preferable to a broad Loa-inspired framework.
