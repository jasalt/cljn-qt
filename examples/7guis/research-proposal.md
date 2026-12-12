Generated with kimi-3.1-pro

> "Read examples/7guis/ current implementations and the related research. Don't focus on code review but structural improvement ideas of the experiment setting or worthwhile new variants that the cljn-qt binding development could make possible to produce in this unique setting with direct interop with C++ from functional language. Consider full implementation a draft and imagine plausible new approaches for UI development that could be suitable here."

Full transcript https://gist.github.com/jasalt/7079a23736c45c387b896ca02fa988f8 (551Kib)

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

### E. Identity-preserving CRUD with sorting and moves

Extend the incremental CRUD experiment where it currently falls back to reset:

- Add sorting and explicit reordering.
- Emit native row moves with correct begin/end transactions.
- Preserve persistent indexes and selection where Qt permits.
- Compare application-owned selection by person ID with toolkit-owned persistent selection.
- Validate every transition using `QAbstractItemModelTester`.

A further topology variant could give visible rows their own editor/controller subscriptions. Removing or filtering a row should dispose those resources exactly once. That is a manageable local analogue of Stella’s deployment/topology distinction, without inventing an actor per widget.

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

## Suggested order

1. **Variant manifests, common traces, and burst/flush schedules.**
2. **Transition results with change plans and owned effects**, tried locally on Timer, Circle Drawer, and CRUD.
3. **Pull-based native Cells**, with evaluation and model traces.
4. **Three-way provenance converter**, followed by the immediate-mode/property-binding comparison.
5. **Native scene backends and staged UI lowering**, with larger performance workloads.
6. **Async, topology, and eventually multi-process collaborative variants.**

I would not prioritize mounted versions of every remaining task, another generic signal API, or more Counter/Flight binding variants. The strongest unique direction is an **inspectable functional-to-native boundary**: persistent values and pure transitions on one side, Qt’s pull models, native identity, scoped lifetimes, rendering backends, and generated hot paths on the other.