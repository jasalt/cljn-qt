# Suggested supplemental examples

> **Tracked in beads:** epic `cljn-qt-cpl` (children `.1`–`.8`; parked ones deferred with their gates). This document keeps the rationale; status lives in `bd`.

The most valuable new examples are ones that introduce a **new experimental variable** missing from 7GUIs: overlapping asynchronous work, multiple editable projections, rich graphical identity, debugging across revisions, or enough scale to make incremental/native designs measurable.

Another Counter, Timer, or binding variant would add little.

## Selection criteria

Each candidate was ranked by whether it:

- **discriminates between approaches at scale**, rather than confirming the mounted-atom-plus-explicit-commands design again;
- has a **baseline, a measurable oracle, and a change scenario**, as the 7GUIs variants do;
- gives an existing example-local design or library function a **second consumer**, the evidence required before any public API;
- exercises something **specific to the native side** (threads, Qt models, painting, native identity) that a browser framework would not test.

Candidates failing these are listed under parked items or measurements, with the condition that would change that.

## Recommended examples

### 1. Search-as-you-type with overlapping native work

**Highest-value next application example.**

A search field starts a native lookup per accepted query, with results, errors, cancellation, and progress. Unlike async Flight, which refuses a second request while one is in flight, several requests can be outstanding for one owner. No current example has more than one task per owner.

Workload:

- a simulated native dictionary search (tens of thousands of words, cost proportional to query and dictionary size), with configurable latency and failure rate;
- typing at 10–20 keystrokes per second, scripted through `checks.user/keys!`;
- a worker variant that ignores cancellation and finishes anyway;
- a short debounce timer in front of the request, so one owner holds a timer and several requests at once.

Compare three wirings:

- direct `task/start!` with `:owner`, one task per query;
- `cljn-qt.task/latest` + `task/run!`, which already cancels the previous task (its only user today is `task_test`; this example would be its first consumer, which is evidence for keeping, changing, or removing it);
- the example-local owned-effect runner (`support.effects`), with the requests derived from state.

And two delivery policies, stated per check:

- **latest only:** a reply is shown only if its query is still current;
- **every result:** each reply is shown in query order (for example, a results history), so cancellation cannot be used to hide a race.

Decisive checks:

- older success and error responses cannot overwrite a newer query;
- closing the window suppresses all deliveries and runs cleanup once per task;
- cancelling one request does not affect another owner;
- workers that ignore cancellation still terminate cleanly;
- queue/work stays bounded under rapid typing, separating what `cljn-qt.task` already guarantees (progress coalescing, the `worker` `:max-buffered` bound, `:owner` cancellation) from what the example must prove (stale results, policy per query, debounce interaction);
- debounce timer and request races: an edit during the debounce, an edit after the request started, closing during either;
- report handler work, native work started, dropped replies, paints, and visible latency.

A combined Flight + Timer + reload task was considered for multi-channel scheduling and rejected as artificial; the debounce timer gives a natural timer + async pair in one owner instead.

**Why it matters:** it tests whether owned effects are useful beyond the current one-request Flight case and provides a real workload for Leijen (structured asynchrony), Ahman (asynchronous effects), Willow (temporal dependencies), Adamsen et al. (AJAX races), Elm commands, and actor/reactor designs. Whether promises that can be flushed or awaited deterministically help testing is an open question this workload can answer. It could also justify revisiting coalescing or a static lint over effect descriptions.

**Location:** a new 7GUIs-style variant set under `examples/7guis/` (domain, three wirings, checks), so it reuses the runner, `checks.user`, `support.effects`, and `support.trace`. (Built there, then moved to [`search`](search/README.md) with copies of that support.)

---

### 2. Loa Circle, followed by the graphical Agenda

The Loa example ([notes](../7guis/notes/circle-drawer.md#identified-graphical-fragments)) targets a real gap: **identified graphical projections and reverse mapping**, rather than another gesture machine.

Compare:

- current geometric painting and picking;
- pure domain → identified fragments → painting/picking;
- later, shared fragment support across Circle and Agenda.

Decisive checks:

- painting and picking cannot disagree;
- overlapping objects resolve the visually topmost domain id;
- z-order and position cancel/commit together;
- target removal never retargets another object;
- Agenda geometry remains consistent with constraint-solved values;
- changing week/day or removing an item follows an explicit interaction-cancellation policy.

**Why it matters:** it evaluates immediate-mode graphics, retained component descriptions, and stable view/domain identity. Agenda then provides evidence for or against reuse without requiring a scene framework.

---

### 3. Two-view partial-state task editor

The proposed [partial-state example](partial-state/README.md) introduces something current CRUD deliberately does not: **simultaneous edits to multiple projections**.

Compare:

- sequential domain commands;
- atomic batches of explicit update intentions;
- optionally, projected-state diffing as a negative baseline.

Decisive checks:

- independent edits from Ongoing and Today both survive;
- same-field conflicts reject the whole batch;
- completion/postponement is not mistaken for deletion;
- hidden fields survive projection updates;
- empty batches emit no notifications;
- refreshed views preserve all accepted intentions.

**Why it matters:** it validates when explicit commands and deltas are preferable to bidirectional bindings, and gives Matsuda, Diskin, and relational-lens readings a concrete test. It should remain small; no general lens framework is needed.

---

### 4. Read-only replay debugger

This is the **first parked item now worth unpausing**. Its one prerequisite, a reproducible failing trace (#1: seeded traces and shrinking), now exists. As the #7 discussion notes, the pilot needs neither the #3 effect runner nor the #5 constraint graphs; effect journals and live revisions only matter for later panels.

Build a minimal viewer that:

- loads a failing CRUD, Circle, or async trace;
- replays it before and after a code fix;
- shows the first changed observation;
- filters events without modifying the recorder.

Compare against logs plus the REPL using the same seeded failure:

- steps to locate the fault;
- time to locate it;
- whether the first divergence is identified correctly.

Faults: reuse the injected bugs the checks already catch—the six Circle Drawer command mutants (including bounded undo and Escape committing a preview), the CRUD trace mutant, the cells-pull negative control, and the stale async replies in `checks.flight-async`. Each has a known first divergent observation, recorded in advance, so the measurement does not depend on whoever debugs already knowing the answer. Present the faults in a random order and record, per fault and method, the first observation identified and the steps taken.

**Why it matters:** it directly tests UNFOLD’s replay idea and the project’s distinctive inspectable functional/native boundary. If it does not beat logs plus REPL, keep the larger workbench parked. Do not begin with source editing, patch reconciliation, or self-hosting.

---

### 5. Large sparse grade grid or analytical dashboard

Use thousands of students/assignments or records, sparse edits, row insertions and removals, column aggregates, two projections (per-student and per-assignment), and a viewport. This supplies the scale that CRUD and Cells lack, covers most of the costly-CRUD case, and is a more informative workload than a generic million-row model (parked in #7).

Design the workload around the #2 memo benchmark (`bench.cells-memo`), whose timings were inconclusive for two reasons:

- **formulas must cost something:** with single-`add` formulas, saving evaluations did not show in time. Use weighted averages, letter-grade thresholds, and per-row statistics, with a cost knob;
- **some edits must not change downstream values:** a clamped or rounded grade, or a score below a threshold, so early cutoff (verification without evaluation) actually fires. Every edit in the #2 chain changed everything downstream, so verifications were always 0.

Compare:

- full recomputation;
- eager dependency invalidation;
- demand-driven projection with one current value;
- optional historical reuse.

Decisive checks:

- row insertion/removal and aggregate correctness against fresh recomputation;
- shared derived values evaluated once;
- hidden dependents cost nothing until demanded;
- dynamic dependencies, such as conditional formulas, remain correct;
- report evaluations, Qt reads, memory, and latency separately.

**Why it matters:** it provides a legitimate workload for Adapton, PixieDust, Liu, Riffle, DBSP, differential execution, and dynamic constraint structures. The grid's dependency topology could also serve as a second topology for the constraint work, but as a separate factor, not in the same comparison. It also avoids manufacturing a performance case from tiny 7GUIs windows.

Keep query maintenance, native memo graphs, and parallel scheduling out until this workload demonstrates a need.

## Parked examples worth reconsidering only with their missing workload

### Retained native scene editor

After the small Loa fragment model works, a whiteboard with **thousands of shapes, zoom/pan, overlap, and frequent drags** could compare:

- immediate `cljn-qt.paint` display lists;
- retained `QGraphicsScene` items with stable native identity.

Measure frame time, picking, updates, and memory. This would finally give the parked scene-backend question a suitable workload. A few dozen circles cannot. The existing bench B5 (ClojureNative display list vs C++, 10k polylines) is the starting point; stage it after the Loa fragments, and with Loa's identified fragments as the data both backends render.

**Gate:** the Loa fragment model exists, and a profile of a large fragment scene shows painting or picking as the cost.

### Two-process, version-skewed editor

A genuinely distributed example could run old and new clients as separate processes with non-atomic deployment:

- seconds versus milliseconds, or old/new task schemas;
- forward/backward transformations;
- hidden-information policies;
- concurrent updates and message ordering.

This would make Baseline, Herrmann, Horn, Matsuda, and distributed-glitch readings applicable. **Two windows in one process are not enough**—that parked objection still stands. Build this only if multi-process evolution is an actual project goal.

**Gate:** multi-process deployment becomes an explicit goal; then compare whole-state migration (#6) against coexisting versions on the same skew scenarios. D-Bus (cljn-qt has support in `src/cljn_qt/dbus.hpp`) orders messages per sender only, which is the case the glitch papers address.

### Accessibility oracle

Not a new example. First check whether Qt's accessibility interfaces (`QAccessible`) report usable names, roles, and states under the offscreen platform. If they do, an accessibility check can run over the existing 7GUIs windows; if not, it needs a real platform and stays parked.

## Items that need measurements, not new examples

- **QuickPlan/Liland:** continue with Resize and the known two-constraint case.
- **Native constraint-plan specialization:** profile Agenda construction, planning, and method execution first.
- **UI or adapter lowering:** use existing B1/B7-style benchmarks; another small GUI will not help.
- **Bounded schedule exploration:** revisit only if the search example (with its debounce timer) exposes a race missed by named interleavings.
- **Static temporal analysis:** use the current effect descriptions and the proposed multi-request search workload.
- **General signal APIs and more mounted variants:** still not justified.

## Suggested order and gates

1. **Search-as-you-type** — strongest new asynchronous/effect workload.
2. **Loa Circle → Agenda** — graphical identity and reuse.
3. **Partial-state dual-view editor** — simultaneous update semantics.
4. **Replay debugger** — conditional unparking of #7 with a measured usability test.
5. **Large grade grid/dashboard** — performance and incremental-computation evidence.
6. Scene backend or two-process schema evolution only when their larger workload is explicitly wanted.

The first three are independent and touch separate code, but run at most two at a time. Each later item has an entry gate and a stop condition:

| Item | Start when | Stop or park if |
|---|---|---|
| Replay debugger | any of 1–3 is done, or now: it needs only the existing traces | it does not beat logs plus the REPL on the recorded faults |
| Grade grid | the workload has a cost knob and cutoff-producing edits | whole recomputation stays within noise at the target scale |
| Scene backend | Loa fragments exist and profiling shows paint/picking cost | B5-style measurements show no difference at thousands of shapes |
| Two-process skew | multi-process deployment is a goal | it stays a single-process project |

This sequence validates different **approaches**, rather than accumulating examples that all confirm the same mounted-atom-plus-explicit-commands design.