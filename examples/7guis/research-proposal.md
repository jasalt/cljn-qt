# Research proposal and review

For implementation, start at the [current handoff](README.md#implementation-handoff) and [reviewed order](#suggested-order). The original proposal below is retained alongside its review notes.

Generated with kimi-3.1-pro

> "Read examples/7guis/ current implementations and the related research. Don't focus on code review but structural improvement ideas of the experiment setting or worthwhile new variants that the cljn-qt binding development could make possible to produce in this unique setting with direct interop with C++ from functional language. Consider full implementation a draft and imagine plausible new approaches for UI development that could be suitable here."

Full transcript https://gist.github.com/jasalt/7079a23736c45c387b896ca02fa988f8 (551Kib)

> **Review status (2026-12-12).** Each claim below was checked against the code, Qt 6.11.2 headers and small probes; notes marked **Review** record the result. The prioritized path is tracked in [#8](https://github.com/jasalt/cljn-qt/issues/8). Variants G and H and the addenda come from topics in the working notes behind this proposal that the first version left out.

## Overall direction

The current suite already answers a useful question well: **which propagation decision changes observable behavior?** The shared `domain/` namespaces, the timestamped Timer replay, the Cells evaluation traces, and the CRUD notification checks are stronger than line-count comparisons. The negative Flight Booker result is also worth preserving.

The next step should not be “more FRP styles.” It should be:

> **Treat the functional program as a producer of states, change descriptions, and effect plans; treat C++/Qt as an execution and observation backend. Then experiment with where that boundary is placed.**

That is where cljn-qt can explore designs that are difficult in Python or JVM bindings.

## 1. Make the experimental factors orthogonal

At present, some variants change more than one factor. CRUD is the clearest example:

- `handles.crud`: widget state, `QListWidget`, complete repopulation.
- `mounted.crud`: atom state, `QListView`, native model, model reset.
- `reactive.crud`: atom state, same model, incremental row notifications.

That is a good progression, but it cannot attribute every difference to “handles versus mounted versus reactive.” Widget choice, state ownership, scheduling, and model update strategy are separate variables.

I would describe each variant with a small manifest:

| Axis | Possible choices |
|---|---|
| State owner | Qt widgets, Clojure atom, native `QObject` properties |
| Evaluation | Event-driven writes, whole-view projection, ordered dependency propagation, pull-based evaluation |
| Commit strategy | Property writes, reconciled properties, model notifications, scene patches |
| Scheduling | Immediate, coalesced render, asynchronous/latest-wins |
| Native lowering | Reflection, typed `native/with`, generated C++ |
| Presentation backend | Widget items, item model, `QPainter`, `QGraphicsScene`, eventually Qt Quick |

Only instantiate combinations that answer a specific question. The current example-local reactive variants are a good precedent for avoiding a full cross-product.

For the core handles/mounted comparison, use the **same presentation backend**. Add model-reset, row-diff, and native-renderer variants separately.

> **Review:** the README's reactive table already states each variant's baseline, the one factor changed and its distinguishing check, so a manifest would mostly restate it. The CRUD widget difference deserves a one-line README caveat, not a framework. Parked in [#7](https://github.com/jasalt/cljn-qt/issues/7).

## 2. Introduce a shared transition result, not a shared reactive framework

A promising experiment-local contract is:

```clojure
{:state   new-state
 :changes [{:kind :person-updated :id 7}
           {:kind :selection-cleared}]
 :effects [{:kind :open-dialog :key :adjust-diameter}
           {:kind :restart-timer :owner :window}]}
```

The three fields have different purposes:

- **`:state`** supports persistence, undo, replay, and alternative projections.
- **`:changes`** preserves intent that is expensive or impossible to infer from two snapshots.
- **`:effects`** describes native work without performing it inside propagation.

This would directly extend ideas already present:

- Cells already returns changed and evaluated cells.
- Reactive CRUD currently reconstructs row operations by diffing old and new rows.
- Circle Drawer already folds commands but performs dialogs and menus in handlers.
- Timer has a pure step but constructs its `QTimer` beside the mount.

For CRUD, an `:update-person` operation could become an exact `dataChanged`; creation and deletion become exact insert/remove operations; sorting becomes an explicit move. A correctness oracle can verify that applying `:changes` to the old projection produces the new projection, so the change plan cannot silently drift from the state transition.

For effects, try a keyed interpreter with explicit ownership:

- Timer start/stop/restart.
- Diameter dialog open/update/close.
- Circle menu lifetime.
- Async booking start/cancel.
- Animation start/cancel.
- Cleanup when a window, row, or dialog disappears.

This would be a practical local interpretation of the actor–reactor research: **pure transitions decide; native effect owners act**. It need not become a general effects library unless Timer, Circle Drawer, and an asynchronous task all benefit.

**Replay must not repeat external effects.** Once a step function can be redefined and the history replayed (§5, time-travel debugging), or a booking becomes a real external call, re-running transitions must not re-send effects. Classify each effect as *replayable* (timer, dialog: re-derive freely) or *external* (a booking request). External effects carry an id derived from the command that caused them, and the runner journals them and skips ids it has already run. Claim "at most once per application journal", not distributed exactly-once.

> **Review:** `:changes` adds little now. Cells already returns `{:sheet :changed :evaluated}`, and `QAbstractItemModelTester` accepts every transition of the diffing CRUD model. The only gap is reorders, and that is blocked on a model move API ([#4](https://github.com/jasalt/cljn-qt/issues/4)), not on intent. `:effects` addresses README finding 5 and is tracked with replay safety in [#3](https://github.com/jasalt/cljn-qt/issues/3).

## 3. Strengthen the harness with native traces and multiple schedules

The Cells check demonstrates why final widget text is an insufficient oracle. I would generalize that approach into machine-readable traces:

- Semantic input commands.
- State transitions and change plans.
- Qt property writes.
- Model notifications.
- Paint requests and drawing work.
- Effect start/cancel/finish.
- Native object creation/destruction.
- Evaluation counts and GUI-thread latency.

Direct C++ interop makes Qt’s own instrumentation available:

- `QSignalSpy` for native notification traces.
- `QAbstractItemModelTester` for model-contract violations.
- `QImage` comparisons for rendering backends.
- Native event filters for recording actual Qt input and delivery order.
- Model and paint call counters at the virtual-function boundary.

Use two replay levels:

1. **Deterministic semantic replay:** commands plus synthetic monotonic time, suitable for comparing every implementation.
2. **Native Qt replay:** mouse/key/model activity, suitable for testing a particular backend where focus, coordinates, delegates, and queued calls matter.

Also run scenarios under different schedules:

- Flush after every input.
- Burst several inputs before flushing.
- Interleave timer wakeups and user edits.
- Deliver an async completion after its owner disappeared.
- Repaint after several changes without an explicit `ui/render!`.

Define equivalence explicitly: final state, settled-turn state, notification sequence, or complete occurrence history may legitimately differ. Counter clicks must not be coalesced away; display frames may be.

> **Review:** a probe attached a fatal `QAbstractItemModelTester` (in `Qt6Test`, already in the devenv) to a `cljn-qt.model` list model. It drove `reactive.crud/update-rows!` through insert, remove, mixed, reorder-reset and empty transitions, and **passed**. This is the cheapest high-value step: [#1](https://github.com/jasalt/cljn-qt/issues/1), together with seeded random CRUD traces. A `QSignalSpy` adds little where checks already record model signals with `qt/on!`. ClojureNative has no `test.check` and seeds `rand` from `std::random_device`, so traces need a small seeded generator.

## 4. Highest-value new variants

### A. Pull-based Cells over a native table model

This is probably the best next variant.

The current implementations are push-based: an edit propagates through the dependency graph and writes changed cells. Qt item models naturally support the opposite model:

- Implement `QAbstractTableModel`.
- Let `data()` request evaluation for cells Qt actually queries.
- Cache results by sheet revision and dependencies.
- Keep the ordered push implementation as the semantic oracle.
- Use a native delegate to separate displayed value from formula editing.

This explores **push versus pull evaluation**, not merely another propagation ordering. A large sparse sheet would make the distinction meaningful: scrolling may demand cells that an eager affected-region calculation would not prioritize, while editing may eagerly compute cells nobody views.

Measure:

- Formula evaluations and cache hits.
- `data()` calls and Clojure/C++ crossings.
- Edit and scroll latency.
- Evaluation on unequal-path diamonds.
- Behavior when formulas introduce cycles or errors.

Do not assume Qt requests exactly the visible cells; record its actual access pattern.

A native table model also removes the experimental dependence on `QTableWidgetItem`, but that should be treated as a separate presentation-backend improvement, not evidence that pull evaluation is inherently superior.

No custom delegate is needed to separate value from formula: a table model's roles do it (`DisplayRole` → value, `EditRole` → formula text, `setData` commits). That replaces `handles.cells`'s double-click swap.

Compiling each formula to C++ through the JIT is not worth trying, since formulas are typed at runtime. The realistic version is to parse once on edit and store the tree or a closure built from it.

> **Review:** measured on a 26×100 sheet of chained formulas, editing `A0`, which changes all 2600 cells:
> - parsing 2600 formulas takes ~105 ms warm;
> - breadth-first `edit` takes ~190 ms;
> - ordered `edit-ordered` takes ~260–285 ms.
>
> `recompute` re-parses on every evaluation, so about **half of an edit is parsing**, and a push/pull timing would measure parse caching. At 7GUIs size the difference needs an explicit larger benchmark. `cljn-qt.model` is list-only (`defwidget` bases are `:QWidget` and `:QAbstractListModel`), so a table model is a library decision. Prerequisites are tracked in [#2](https://github.com/jasalt/cljn-qt/issues/2) (parse caching and a full-recompute oracle) and [#4](https://github.com/jasalt/cljn-qt/issues/4) (table model).

### B. Provenance-aware shared properties, using a three-way converter

Temperature Converter deliberately does not justify cyclic reactive machinery. A Celsius/Fahrenheit/Kelvin editor would.

The interesting requirement is not solving equations to a fixed point. It is:

- One user edit owns its textual representation.
- Other fields derive from one settled value.
- Programmatic writes do not return as fresh user edits.
- Typing `100.00` is not reformatted by its own echo.
- A later user occurrence with the same numeric value is still a new edit.
- Other native observers still see programmatic property changes.

Compare three mechanisms:

1. Existing user-originated signals.
2. Quiet writes with `QSignalBlocker`.
3. A native **provenance scope** around application writes.

The third is particularly suited to C++ interop: an RAII scope on the GUI thread can tag synchronous notifications caused by an application commit. The binding adapter ignores its own echo without suppressing unrelated observers. Queued work would need explicit provenance IDs rather than relying on dynamic extent.

After establishing those semantics, compare:

- Previous-description reconciliation.
- An immediate-mode projection that reads/writes live Qt properties according to an ownership schema.
- Optionally, Qt 6 `QProperty`/`QBindable` bindings.

That would turn *Crossing State Lines* and *Escaping the DAG Dogma* into a concrete boundary experiment rather than a signal-library demonstration.

Describing ownership as data (`:app`/`:toolkit`/`:shared`, the user-edit signal, which view state to preserve) is a possible *outcome*: record what each widget needed and decide only if the needs repeat.

> **Review:** on `QLineEdit` a Kelvin field adds no provenance problem. `textEdited` is already user-only, and `setText` still emits `textChanged` for other observers, so the three mechanisms would behave identically. `QProperty` doesn't apply: Qt 6.11's QtWidgets headers declare **0** `BINDABLE` properties. The question is real on `QSpinBox`/`QDoubleSpinBox` and sliders, which have no user-only value signal. Retargeted in [#5](https://github.com/jasalt/cljn-qt/issues/5).

### C. Functional scene descriptions with multiple native backends

Circle Drawer can become a rendering-architecture benchmark while retaining exactly the same domain and command trace:

1. Current immediate `QPainter` display list.
2. Cached native `QPicture` generated from scene data.
3. Retained `QGraphicsScene` items keyed by circle ID.
4. Much later, a custom Qt Quick scene-graph item.

The retained variant is especially interesting: persistent Clojure data describes the scene, while stable IDs map to long-lived native items. Adding a circle need not recreate the scene; changing a diameter becomes a targeted native patch; native hit-testing can be compared with domain hit-testing.

Add workloads involving:

- Hundreds or thousands of circles.
- Hover-only changes.
- Drag gestures with one undo step.
- Zoom and pan.
- Frequent repaints without domain changes.

This separates domain updates, native scene updates, paint cost, and Clojure/C++ conversion cost. Qt Quick should remain a later experiment because render-thread execution and scene-graph ownership introduce constraints beyond the current paint widget; ClojureNative code should not simply be moved onto that thread.

> **Review:** this needs workloads beyond the 7GUIs spec. The actionable part is README finding 6 (no ellipse or fill in `cljn-qt.paint`). Bench B5 already compares a ClojureNative display list with C++ (490 vs 430 ms for 10k polylines). Parked in [#7](https://github.com/jasalt/cljn-qt/issues/7); pursue it as a `bench/` case.

### D. Staged or fused native UI lowering

This is the most distinctly ClojureNative-specific UI experiment.

For a literal view description, compare:

1. Runtime reflective `ui/build`/reconciliation.
2. Macro-generated typed native construction and property calls.
3. A fused C++ apply operation for a static widget skeleton and batch of dynamic properties.

Only the static skeleton and hot commit path need native generation. Dynamic children can retain the interpreter, and behavior should remain in live ClojureNative vars. ClojureNative’s existing declaration/use staging rules would need to be respected.

The research question is:

> Can a functional, data-oriented UI description retain its REPL-friendly behavior while compile-time lowering removes reflection and boundary overhead?

Use the seven tasks for semantic equivalence, but add a generated large-form or gallery workload for performance; Counter is too small to say anything useful. Measure compile time, startup, property application, allocation, crossings, and render latency—not just runtime speed.

> **Review:** bench B1 shows a reflective `qt/set!` at ~20 µs against ~0.15 µs typed; B7 shows a 1k-node render at 5–9 ms. A 7GUIs window has a few dozen widgets, so no task can show a gain. This is a library and compiler track with B1/B7 as the workload. Parked in [#7](https://github.com/jasalt/cljn-qt/issues/7).

### E. Identity-preserving CRUD with sorting and moves

Extend the incremental CRUD experiment where it currently falls back to reset:

- Add sorting and explicit reordering.
- Emit native row moves with correct begin/end transactions.
- Preserve persistent indexes and selection where Qt permits.
- Compare application-owned selection by person ID with toolkit-owned persistent selection.
- Validate every transition using `QAbstractItemModelTester`.

A further topology variant could give visible rows their own editor/controller subscriptions. Removing or filtering a row should dispose those resources exactly once. That is a manageable local analogue of Stella’s deployment/topology distinction, without inventing an actor per widget.

> **Review:** `cljn-qt.model` has no move, and `beginMoveRows` is protected in `QAbstractItemModel`. Adding `model/move!` is a small library change ([#4](https://github.com/jasalt/cljn-qt/issues/4)).

### F. Asynchronous native effects and backpressure

Add an asynchronous Flight Booker or a streaming CRUD/Cells workload rather than another local signal graph.

Useful variants include:

- Every booking command is preserved versus duplicate recomputation is suppressed.
- Latest search result wins.
- Display samples are coalesced while edits remain lossless.
- Bounded producer buffering.
- Owner destruction cancels delivery.
- A pure C++ worker computes and returns immutable snapshots to the GUI thread.

This directly exercises the actor–reactor and Haai concerns about effects, long-running computation, and backpressure. It also gives `task/latest`, `task/worker`, native D-Bus/QProcess integration, and effect ownership a common experiment.

ClojureNative code on `QThreadPool` should remain out of scope until the documented GC question is settled; native C++ workers are already a useful comparison.

Animation could be an optional consumer of the same effect runner. Kiss lists timeline animations among the topics his study left out, and `QAbstractAnimation::currentTime` is writable, so a check can drive an animation with a fake clock.

> **Review:** `cljn-qt.task` already cancels a task when its `:owner` object is destroyed. An async booking fits as the third consumer in [#3](https://github.com/jasalt/cljn-qt/issues/3).

### G. Circle drag as one undoable gesture

Kiss's thesis uses exactly this change to compare how hard each implementation is to modify (§ Viscosity: drag-and-drop circles must be undoable). It is the original study's own evolution test, and no variant has it.

- Model pointer press, drag, release and cancel as a pure gesture.
- Keep the drag preview outside the history, like the diameter dialog, and commit one undo step on release.
- Replay the same commands through `reactive.circles/step` without Qt.

Checks:
- several moves produce one undo step;
- a click without a move adds no history;
- Escape or leaving the canvas cancels the drag;
- Undo and Redo are disabled mid-gesture.

Record the lines changed per variant: that is the thesis's viscosity measure, more telling than total line counts. Qt drag-and-drop (`QDrag::exec`, a nested event loop) is a separate question.

> **Review:** feasible with no library change. `qt/on-event!` reports press, move and release with coordinates; `checks.user/mouse!` sends all three; `domain.circles` already has the preview-then-commit pattern. Tracked in [#9](https://github.com/jasalt/cljn-qt/issues/9), P1–P2.

### H. Switchable counters: fresh, paused or full history

Czaplicki's switching example, set out in `reactive-reading.md`: count five clicks, switch the counter out, click five more, switch back. **0**, **5** or **10** are three different specifications. In cljn-qt the answer depends on where the state lives, not on reactive machinery:
- **fresh (0):** a per-instance atom created on mount;
- **paused (5):** app state keyed by counter id;
- **full history (10):** every click occurrence routed to the counter while it is hidden.

The check runs the script against all three, and verifies that the hidden counter's widget is destroyed in each.

> **Review:** mounted views already add and remove children through `(when show? …)` and `:key`. Small. Tracked in [#10](https://github.com/jasalt/cljn-qt/issues/10), P2.

## 5. Add live-evolution scenarios, not only finished implementations

The REPL and three class backends make **change over time** a first-class experiment.

Script revisions such as:

- Add Kelvin to Temperature Converter while incomplete text and focus are preserved.
- Migrate Timer state from seconds to milliseconds without charging elapsed time incorrectly.
- Add dragging to Circle Drawer while retaining undo history.
- Add a CRUD column without resetting selection.
- Replace a paint or model handler while native objects remain alive.
- Change a runtime class shape and observe old versus new instances.

For each revision, record:

- State reset, preserved, or explicitly migrated.
- Native object identity and connection survival.
- Focus, selection, scroll, and undo history.
- Pending effect behavior.
- Recompilation or restart requirement.
- Number and location of source changes.

This connects Czaplicki’s hot-swapping and switching questions, trampoline-style previous-turn state, and Kiss’s viscosity/progressive-evaluation dimensions. It is also much harder to reproduce meaningfully in a binding without live native class generation and live vars.

Replaying recorded history through a revised step function (Elm-style hot swap) depends on the replay-safe external effects in §2.

> **Review:** state can't survive a reload today. Every mounted and reactive example binds its atom inside `open!` with `let`, and handlers passed as fn values keep old code. A pilot on `mounted.timer` with a `defonce` state should come first. Tracked in [#6](https://github.com/jasalt/cljn-qt/issues/6), P3.

## 6. Literature scan: gaps and directions

Done on 2026-12-12 with 18 [consensus.app](https://consensus.app) searches, starting from the sources above. Topics already covered by the current reading list (glitch freedom, actor–reactor, distributed propagation) turned up nothing that changes the plan. The gaps below do; each lists the papers, what they add and where it goes.

> **Review (full text, 2026-12-12):** 19 of the cited papers were read in full; [literature.md](literature.md) has the reading list, the queries and per-paper findings. The notes below correct claims that came from abstracts.

**Multi-way dataflow constraints: the main gap.** The plan treats bidirectional edits only as a provenance problem (*Escaping the DAG Dogma*, §4B). The established GUI answer is multi-way constraints:
- DeltaBlue: [Sannella et al. 1993](https://doi.org/10.1002/spe.4380230507);
- HotDrink and property models: [Foust et al. 2015](https://doi.org/10.1145/2814204.2814207), [Haveraaen & Järvi 2020](https://doi.org/10.1016/j.jlamp.2020.100634);
- [Liland 2024](https://consensus.app/papers/least-surprising-dataflows-in-constraint-based-graphical-liland/w:3edc7015-24ae-4fdf-9d4c-01483da059a8/) on picking the "least surprising" dataflow.

A planner picks *which* variable to overwrite, usually the one the user edited least recently. Temperature is the trivial case; the case that needs a planner is an under-determined one, such as `price × quantity = total`, where editing `total` must change one of the other two. Add this to [#5](https://github.com/jasalt/cljn-qt/issues/5) as a pure domain planner over edit recency, compared with provenance tags on the same spin boxes. It stays example-local; HotDrink is a reference, not a dependency.

> **Review:** the planner is QuickPlan (Vander Zanden 1996) over *stay constraints* ranked by touch recency; Haveraaen & Järvi give semantics and module reuse, not the planner. `price × quantity = total` can't show the surprising case: a single constraint behaves the same either way. The surprise needs two constraints sharing a variable, with one dataflow forced against priority order (Liland, Fig. 3.1). Use the image-resize dialog from Haveraaen & Järvi (six width/height fields, a "keep aspect ratio" checkbox that toggles `w_r = h_r`). Compare recency planning with and without Liland's *priority fudging* (re-rank priorities topologically after each solve), check WF-1…4 at construction, and test each method's soundness on random inputs.

**Stateful property-based testing.**
- In QuickCheck-style state machine testing ([Makina 2025](https://doi.org/10.1016/j.jlamp.2025.101096); [Goldstein et al. 2024](https://doi.org/10.1145/3597503.3639581)), a pure model predicts each command's result and failing traces are shrunk. In 7GUIs, `domain/` already is that model, so the GUI variants are the systems under test.
- [ChimpCheck 2017](https://doi.org/10.1145/3133850.3133853) mixes scripted prefixes with random suffixes.
- [Pérez & Nilsson 2017](https://doi.org/10.1145/3110246) / [2020](https://doi.org/10.1017/s0956796820000210) add temporal-logic assertions over recorded FRP runs. Examples: "Undo is disabled while a preview is open"; "every click occurrence is counted".

Folded into [#1](https://github.com/jasalt/cljn-qt/issues/1): model = domain step, a seeded generator, minimal shrinking (drop commands), and invariants checked at every step rather than only at the end.

> **Review:** Pérez & Nilsson monitor only *causal* (past-time) properties at run time, record inputs with time deltas, and name command-level traces and shrinking as open problems, so command-dropping shrinking is our own addition. ChimpCheck adds a *blocked* outcome (event not enabled) distinct from failure, interrupt insertion, and `G preserves P`. For Timer traces, bound `dt`: unbounded deltas gave QuickCheck unrealistic counterexamples.

**Interactions as first-class state machines.** [SwingStates 2007](https://doi.org/10.1002/spe.867), [HsmTk 2006](https://doi.org/10.1145/1133265.1133275) and [Interacto 2021](https://doi.org/10.1109/tse.2021.3083321) model each interaction as an explicit state machine that emits commands with undo support. Interacto reports a controlled experiment with 44 students. [Motara 2026](https://doi.org/10.2139/ssrn.7592570) gives an MVU pattern for interactions that can be interrupted and resumed, such as a drag interrupted by the diameter dialog. This supports [#9](https://github.com/jasalt/cljn-qt/issues/9): the gesture should be a reified value (start, update, commit or cancel) that produces one command. That makes the diameter dialog and the drag two instances of the same pattern, which counts as the second use the README asks for before promoting anything. An async/await alternative ([Grolaux et al. 2026](https://doi.org/10.1145/3807968.3810928)) would need continuations ClojureNative lacks, so it is skipped.

> **Review:** Interacto's experiment is mixed: undo/redo correctness and one task improved significantly; two of three tasks didn't, and drag-and-drop was harder with Interacto. The useful part is its two execution modes: command run once at the end, or *continuous* (run on every update, undone on cancel). Circle Drawer's preview is the first mode; #9 should compare both on the cancel check. SwingStates supplies a change scenario: adding Shift-constrained drag is one new state.

**Spreadsheet cost and demand-driven evaluation.**
- [Bock et al. 2018](https://consensus.app/papers/concrete-and-abstract-cost-semantics-for-spreadsheets-bock-bgholm/w:01d5718c-d93b-4916-a1de-78c5251c49fc/) define cost semantics for full versus minimal recalculation. Counting evaluations and parses, not milliseconds, makes the #2 oracle comparison independent of machine noise.
- [Adapton 2014](https://doi.org/10.1145/2594291.2594324) is the reference for demand-driven reuse: dirty marks propagate eagerly, but recomputation waits for a read. This is the pull variant in §4A.
- [Liu 2024](https://doi.org/10.1145/3635800.3637447) surveys incrementalization generally.
- Asynchronous recalculation ([Bendre et al. 2019](https://doi.org/10.1145/3299869.3319876)) only pays off far beyond 26×100, so it is parked.

Folded into [#2](https://github.com/jasalt/cljn-qt/issues/2).

> **Review:** Bock et al.'s `minimalcost` sums over the transitive dependents of the edit; it says nothing about parsing, so the parse count is our own measure. Without `IF`, our `:evaluated` set is exact. Adapton's benefit at 7GUIs scale is the viewport: dependents scrolled out of view should cost nothing until shown.

**Effect and handler lifetimes.**
- [Fowler 2019](https://doi.org/10.4230/lipics.ecoop.2020.14) formalizes Elm's commands and subscriptions.
- [Willow 2026](https://doi.org/10.48550/arxiv.2607.27074) tracks event-handler lifecycles (registered, fired, cancelled, removed) and treats render cascades as cycles in a temporal dependency graph.
- [Madsen et al. 2020](https://doi.org/10.4230/lipics.ecoop.2020.12) give a semantics for React reconciliation and lifecycle hooks.

Together they give a checklist for [#3](https://github.com/jasalt/cljn-qt/issues/3): every effect has an owner, no event is delivered after its owner closes, and no re-render triggers a further render. That last rule turns the mounted "render must not write state" convention into a check.

> **Review:** Fowler formalizes commands only; subscriptions are left to the extended version. Willow's worked bugs include a request race; add a stale-response check (an older async result must not overwrite a newer one, e.g. Flight with a simulated lookup) and count handler work on high-frequency events (drag `:move`, Timer ticks).

**Live programming.** [Burckhardt et al. 2013](https://doi.org/10.1145/2491956.2462170) separate rendering from non-rendering code so a code change refreshes the display without restarting. That is exactly what a mounted view plus `defonce` state allows, and it is the shape of the [#6](https://github.com/jasalt/cljn-qt/issues/6) pilot. For changes to state shape, the field has three answers:
- generic automatic migration: [Bärenz 2020](https://doi.org/10.1145/3427763.3428312);
- transactional class changes with existing instances: [PTm 2018](https://consensus.app/papers/ptm-stateaware-transactional-live-programming-tesone-polito/w:a230e1f9-25bf-4b3f-bfc5-32dba8cc09ae/);
- schema evolution as a versioned edit: [Edwards et al. 2024](https://doi.org/10.22152/programming-journal.org/2025/9/2).

#6 should start with an explicit migration function (seconds → milliseconds) and measure what survives (state, widget identity, focus). A timeline of UI states ([UNFOLD 2024](https://doi.org/10.1109/vl/hcc60511.2024.00041)) is a cheap debugging aid once traces exist.

> **Review:** Burckhardt et al. ban function values from global state so no stale closures survive a code update; add the check "no fns in the app-state atom". Bärenz's automatic migration matches record fields by name and type, so seconds → milliseconds under the same key would survive *silently wrong*: use automatic migration for added fields (Kelvin) and an explicit conversion or a renamed key for unit changes. Edwards et al.'s table of primitive state changes (add, remove, modify) is the scenario list.

**Switching semantics.** [Winograd-Cort & Hudak 2014](https://doi.org/10.1145/2628136.2628140) show that a first-order switch with *settable* signal functions covers the reset and resume cases, and [Krishnaswami 2013](https://doi.org/10.1145/2544174.2500588) bounds the space cost of history. For [#10](https://github.com/jasalt/cljn-qt/issues/10), "paused" is a settable state kept outside the view, and "full history" carries the memory cost Czaplicki warns about.

> **Review:** the paper's terms map exactly onto #10: fresh (0) = *reset*, paused (5) = *non-interfering choice* (the inactive branch has no effects), full history (10) = the switched-out branch keeps running.

**Closest prior work, missing from the reading notes.**
- [Pérez & Nilsson 2015](https://doi.org/10.1145/2804302.2804316): reactive values and relations bridging a functional language to an existing toolkit. This is the closest prior design to the handles plus provenance approach.
- [GUI Easy, Knoble & Popa 2023](https://doi.org/10.1145/3609025.3609478): observables over Racket's imperative toolkit, close to the mounted approach, with reported patterns.
- [Sperber & Schlegel 2025](https://doi.org/10.1145/3759163.3760429): a survey of functional UI designs and their modularity problems.

These belong in `reactive-reading.md` as the comparison set for README findings.

> **Review:** Pérez & Nilsson break propagation loops with an equality check on set, which needs exact inverses or convergence; Temperature's rounding is the direct comparison with our `:text-edited` separation. GUI Easy's `view<%>` lifecycle matches mounted, and its "data down, actions up" rule is the comparison for mounted state passing. Sperber & Schlegel's S/A split supports asserting domain facts, not styling, in checks.

**Evaluation method.** The thesis uses Cognitive Dimensions ([Green & Petre 1996](https://doi.org/10.1006/jvlc.1996.0009)); [Technical Dimensions of Programming Systems 2023](https://doi.org/10.22152/programming-journal.org/2023/7/13) extends it to live, stateful systems. The gap is that the README measures finished code (line counts). Change scenarios, starting with drag (#9) and then the Kelvin and seconds → milliseconds revisions in §5, would measure viscosity directly: lines touched per variant for the same requirement.

> **Review:** Technical Dimensions evaluates whole programming systems, not variants of one task, so it is not the method for comparing variants. Its self-sustainability and notational-structure dimensions instead frame the parked workbench direction ([#7](https://github.com/jasalt/cljn-qt/issues/7)). Keep viscosity measured by change scenarios: Shift-constrained drag, Kelvin, seconds → milliseconds. Add one scenario that measures coupling rather than editing effort: a feature added *without editing the task*, e.g. a change log or autosave for CRUD as a separate relation (Pérez & Nilsson 2015's choreographies). Count lines touched in the task's own files; the target is zero.

## Suggested order

> **Review (follow-up papers):** Order unchanged. Start [#1](https://github.com/jasalt/cljn-qt/issues/1) by resolving stable record ids at replay time. After the parse-cache oracle, compare [#2](https://github.com/jasalt/cljn-qt/issues/2) pull against one current cached value, not mandatory historical reuse. Specify per-order observations for #3; test removed relations and amortized planning cost for #5; specify a migration policy as well as an invariant for #6. Only the replay-debugger pilot in #7 can start from #1 alone. See the [checks and paper evidence](literature.md#follow-up-checks-that-distinguish-the-variants).

> **Review (eight later P1 readings):** Two checks change; priority and API scope do not. See the [paper comparisons and distinguishing traces](literature.md#eight-later-p1-readings-which-experiments-change).
>
> - [#1](https://github.com/jasalt/cljn-qt/issues/1) / [#4](https://github.com/jasalt/cljn-qt/issues/4): for each CRUD command compare the ordered visible `(id, displayed value)` pairs with the domain oracle and check that model notifications cover the change. Exercise a surname crossing the filter boundary and an edit outside the filter. Fail on missed updates or invalid Qt signals; count redundant but valid refreshes separately. Reserve Riffle-style query maintenance for a demonstrated costly projection.
> - [#3](https://github.com/jasalt/cljn-qt/issues/3): start requests under two owners; cancel one while its worker ignores cancellation. Assert no result/error reaches that owner, its terminal cleanup runs once, and the other request completes normally. This tests delivery and cleanup, not forced worker termination.
> - [#9](https://github.com/jasalt/cljn-qt/issues/9): keep one gesture as one linear undo step. Selective undo would require choosing between applying an inverse now and replaying history with a command omitted.
> - [#5](https://github.com/jasalt/cljn-qt/issues/5): keep resize then agenda. Only if reuse across topologies becomes the question, add a grade grid and compare column averages after row insertion/removal with full recomputation.
> - [#7](https://github.com/jasalt/cljn-qt/issues/7): keep the first replay pilot read-only. If useful, test adapting a trace projection without changing the recorder. Only a later panel that edits a spec needs to check incremental preview against fresh evaluation of the patched spec.

The original order was manifests and traces, transition results, pull Cells, the three-way converter, scene backends and UI lowering, then async and collaborative variants. After review, it is reordered by cost and by what can be measured at 7GUIs scale ([#8](https://github.com/jasalt/cljn-qt/issues/8)):

| P | Step | Issue |
|---|---|---|
| P1 | Model-contract tester and seeded CRUD traces | [#1](https://github.com/jasalt/cljn-qt/issues/1) |
| P1 | Cells parse caching and full-recompute oracle (before pull Cells) | [#2](https://github.com/jasalt/cljn-qt/issues/2) |
| P1–P2 | Circle drag gesture (G) | [#9](https://github.com/jasalt/cljn-qt/issues/9) |
| P2 | Owned effects with replay safety: Timer, dialog, async booking | [#3](https://github.com/jasalt/cljn-qt/issues/3) |
| P2 | `model/move!` and table model (library decision) | [#4](https://github.com/jasalt/cljn-qt/issues/4) |
| P2 | Provenance vs a multi-way constraint planner (image-resize dialog, retargeted B, §6) | [#5](https://github.com/jasalt/cljn-qt/issues/5) |
| P2 | Switchable counters (H) | [#10](https://github.com/jasalt/cljn-qt/issues/10) |
| P3 | Live-revision pilot | [#6](https://github.com/jasalt/cljn-qt/issues/6) |
| park | Manifests, scene backends, UI lowering, D-Bus collaboration, lazy million-row models, accessibility oracle | [#7](https://github.com/jasalt/cljn-qt/issues/7) |

I would not prioritize mounted versions of every remaining task, another generic signal API, or more Counter/Flight binding variants. The strongest unique direction is an **inspectable functional-to-native boundary**: persistent values and pure transitions on one side, Qt’s pull models, native identity, scoped lifetimes, rendering backends, and generated hot paths on the other.