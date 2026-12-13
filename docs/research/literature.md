# Literature for the 7GUIs research

Reading list and findings behind `research-proposal.md` §6. PDFs are not kept in the repository (`*.pdf` is ignored); follow the links.

The research archive has 65 local PDFs: 19 read in full for the initial scan, 38 follow-up acquisitions (26 automated and 12 later) consulted selectively, and [eight additional P1 readings](#eight-later-p1-readings-which-experiments-change), all completed. The table below covers the initial scan; its status column distinguishes:
- **full**: full text read on 2026-12-12; findings below.
- **abstract**: only abstract and takeaway read (consensus.app search results).

## Method

On 2026-12-12 we ran 18 searches through the consensus.app API, starting from the existing sources (thesis, Crossing State Lines, REScala, actor–reactor, glitch-free propagation, Escaping the DAG Dogma, reactive without functions, trampoline variables, Czaplicki's talk). Each search returned up to 20 papers with abstracts. We picked candidates from abstracts, then read 19 papers in full and checked §6 against them.

| Search | Query (year filter) |
|---|---|
| `adapton` | demand-driven incremental computation self-adjusting computation memoization dependency graph (≥ 2009) |
| `async-ui` | asynchronous programming cancellation in event-driven user interfaces structured concurrency (≥ 2012) |
| `dataflow-gui-kit` | binding functional language to object-oriented GUI toolkit retained widget state |
| `effects-ui` | managing side effects in functional user interface architecture Elm architecture commands (≥ 2012) |
| `glitch-recent` | reactive programming glitch freedom dynamic dependency graphs propagation algorithm (≥ 2018) |
| `gui-eval` | comparing GUI programming paradigms usability benchmark tasks cognitive dimensions |
| `lenses` | bidirectional transformations lenses for user interface view state synchronization |
| `liveprog` | live programming hot code reloading preserving program state migration GUI (≥ 2010) |
| `multiway` | multi-way dataflow constraint systems for graphical user interfaces |
| `pbt-gui` | property-based or model-based testing of graphical user interfaces using random event sequences (≥ 2012) |
| `propmodels` | property models declarative user interface command enablement multi-way constraints Järvi |
| `spreadsheet-inc` | incremental recalculation of spreadsheet formulas dependency graph performance |
| `statecharts` | state machines or statecharts for programming direct manipulation interactions |
| `statem` | stateful property-based testing with state machine models and command sequences (≥ 2010) |
| `switching` | higher-order functional reactive programming dynamic switching state lifetime (≥ 2010) |
| `timetravel` | time-travel debugging replay of reactive programs and side effects (≥ 2012) |
| `undo-group` | undo model grouping operations in direct manipulation editors selective undo |
| `vdom` | incremental user interface rendering virtual DOM reconciliation keyed lists efficiency (≥ 2014) |

## Reading list

| Paper | Topic / issue | Status |
|---|---|---|
| Sannella et al., *Multi-way versus one-way constraints in user interfaces* (DeltaBlue), SPE 1993, [doi](https://doi.org/10.1002/spe.4380230507) | multi-way constraints, #5 | abstract |
| Foust, Järvi & Parent, *Generating reactive programs for GUIs from multi-way dataflow constraint systems*, GPCE 2015, [doi](https://doi.org/10.1145/2814204.2814207) | #5 | abstract |
| Haveraaen & Järvi, *Semantics of multiway dataflow constraint systems*, JLAMP 2020, [doi](https://doi.org/10.1016/j.jlamp.2020.100634), [open copy](https://www.utupub.fi/handle/10024/170464) | #5 | full |
| Liland, *Least Surprising Dataflows in Constraint Based GUIs*, MSc thesis, Bergen 2024, [NVA](https://nva.sikt.no) | #5 | full |
| Bueso de Barrio, Fredlund & Herranz, *Makina: A QuickCheck state machine library*, JLAMP 2025, [doi](https://doi.org/10.1016/j.jlamp.2025.101096) | stateful PBT, #1 | abstract |
| Goldstein et al., *Property-Based Testing in Practice*, ICSE 2024, [doi](https://doi.org/10.1145/3597503.3639581) | #1 | abstract |
| Lam et al., *ChimpCheck*, Onward! 2017, [arXiv](https://arxiv.org/abs/1708.08613) | scripted + random UI traces, #1 | full |
| Pérez & Nilsson, *Testing and debugging FRP*, ICFP 2017, [doi](https://doi.org/10.1145/3110246) | temporal assertions, replay, #1/#3 | full |
| Pérez & Nilsson, *Runtime verification of FRP systems*, JFP 2020, [doi](https://doi.org/10.1017/s0956796820000210) | #1 | abstract |
| Blouin & Jézéquel, *Interacto*, TSE 2021, [arXiv](https://arxiv.org/abs/2105.13428) | interactions → undoable commands, #9 | full |
| Appert & Beaudouin-Lafon, *SwingStates*, SPE 2007, [doi](https://doi.org/10.1002/spe.867) | interaction state machines, #9 | full |
| Blanch & Beaudouin-Lafon, *HsmTk*, AVI 2006, [doi](https://doi.org/10.1145/1133265.1133275) | #9 | abstract |
| Beaudoux, Clavreul, Blouin, Yang, Barais & Jézéquel, *Specifying and Running Rich Graphical Components with Loa*, EICS 2012, pp. 169–178, ISBN 978-1-4503-1168-7 (local copy; DOI not checked) | identified fragments, `cljn-qt-cpl.2` | full |
| Motara, *A software pattern for complex interruptible interactions*, 2026, [doi](https://doi.org/10.2139/ssrn.7592570) | #9 | abstract |
| Grolaux, Nguyen & Vanderdonckt, *Async/await is an Effective Paradigm for Event Management of User Interfaces*, 2026, [doi](https://doi.org/10.1145/3807968.3810928) | #9, skipped | abstract |
| Bock et al., *Concrete and Abstract Cost Semantics for Spreadsheets*, ITU TR-2018-203, [pdf](https://vbn.aau.dk/ws/files/302792485/ITU_TR_2018_203_1_.pdf) | recalculation cost, #2 | full |
| Hammer et al., *Adapton*, PLDI 2014, [doi](https://doi.org/10.1145/2594291.2594324) | demand-driven incremental computation, #2 | full |
| Liu, *Incremental Computation: What Is the Essence?*, PEPM 2024; local copy is the [expanded 2025 preprint, v2](https://arxiv.org/abs/2312.07946v2) | #2 | original scan: abstract; expanded version consulted on caching |
| Bendre et al., *Anti-Freeze*, SIGMOD 2019, [doi](https://doi.org/10.1145/3299869.3319876) | async recalculation, #2, parked | abstract |
| Fowler, *Model-View-Update-Communicate*, ECOOP 2020, [doi](https://doi.org/10.4230/lipics.ecoop.2020.14) | Elm commands, #3 | full |
| Wunder et al., *Willow: temporal dependency analysis of render-based reactive programs*, 2026, [arXiv](https://arxiv.org/abs/2607.27074) | handler lifecycles, races, #3 | full |
| Madsen et al., *A semantics for the essence of React*, ECOOP 2020, [doi](https://doi.org/10.4230/lipics.ecoop.2020.12) | reconciliation, `mount!` | full |
| Burckhardt et al., *It's alive!*, PLDI 2013, [doi](https://doi.org/10.1145/2491956.2462170) | live UI programming, #6 | full |
| Bärenz, *The essence of live coding*, REBLS 2020, [doi](https://doi.org/10.1145/3427763.3428312) | automatic state migration, #6 | full |
| Tesone, Polito & Fabresse, *PTm: State-aware Transactional Live Programming*, 2018 | #6 | abstract |
| Edwards et al., *Schema Evolution in Interactive Programming Systems*, Programming 2025, [doi](https://doi.org/10.22152/programming-journal.org/2025/9/2) | #6 | full |
| Huang, Guo & Lerner, *UNFOLD: live programming for debugging GUI applications*, VL/HCC 2024, [doi](https://doi.org/10.1109/vl/hcc60511.2024.00041) | #6, #7 | original scan: abstract; replay design consulted in follow-up |
| Winograd-Cort & Hudak, *Settable and non-interfering signal functions*, ICFP 2014, [doi](https://doi.org/10.1145/2628136.2628140) | switching, #10 | full |
| Krishnaswami, *Higher-order FRP without spacetime leaks*, ICFP 2013, [doi](https://doi.org/10.1145/2544174.2500588) | #10 | abstract |
| Pérez & Nilsson, *Bridging the GUI gap with reactive values and relations*, Haskell 2015, [doi](https://doi.org/10.1145/2804302.2804316) | prior design (handles) | full |
| Knoble & Popa, *GUI Easy*, FUNARCH 2023, [arXiv](https://arxiv.org/abs/2308.16024) | prior design (mounted) | full |
| Sperber & Schlegel, *Evolution of Functional UI Paradigms*, FUNARCH 2025, [doi](https://doi.org/10.1145/3759163.3760429) | MVU modularity, testing | full |
| Green & Petre, *Cognitive Dimensions*, JVLC 1996, [doi](https://doi.org/10.1006/jvlc.1996.0009) | evaluation method | known |
| Jakubovic et al., *Technical Dimensions of Programming Systems*, Programming 2023, [arXiv](https://arxiv.org/abs/2302.10003) | system direction (self-sustainability, workbench, #7); not a variant-comparison method | full |

## Full-text findings

## Corrections to the abstract-based scan

1. **Fowler 2020 does not formalize subscriptions.** The paper formalizes commands (`cmdSpawn`) and says subscriptions "can be added" in the extended version (arXiv 1910.11108). `research-proposal.md` §6 first said "commands and subscriptions".
2. **Haveraaen & Järvi 2020 is not a planner paper.** It gives semantics, specification and module reuse for multi-way constraints (institutions, substitution). The planner is QuickPlan (Vander Zanden 1996) with *stay constraints* ordered by touch recency. HotDrink uses this; Liland's description confirms it.
3. **`price × quantity = total` does not show the surprising case.** A single constraint behaves the same with or without Liland's fix. The surprise needs two constraints sharing a variable, with a dataflow forced against priority order (Liland Fig. 3.1; RGB/HSL/Hex plus alpha, Fig. 6.1). Liland also notes the surprise is *invisible when methods are exact inverses*, so Temperature can't show it either.
4. **Interacto's experiment is mixed.** Undo/redo correctness was significantly better (odds +230 %), as was one other task (T2, +163 %). Two of three tasks showed no significant difference, and drag-and-drop was *harder* with Interacto ("entrance barrier"). §6 first cited "44 students" without the qualification.
5. **Technical Dimensions is not a method for comparing task variants.** It evaluates whole programming systems (Dark is the worked example), not variants of one task, so Cognitive Dimensions (viscosity) plus change scenarios remain the method here. It does frame the cljn-qt *system* direction: *self-sustainability* (how far a system's inner workings can be changed from within, without stepping down to the implementation level; Smalltalk and Lisp rank high) and *notational structure* (several notations over one system). A cljn-qt workbench, with inspectors, trace scrubbers and constraint views built with cljn-qt itself, would raise both. Live reload (#6) touches feedback loops. The workbench is parked in #7. A replay-only debugger pilot needs #1 traces; effect and constraint panels need #3 and #5 respectively.

### Per paper

### #5 Multi-way constraints

**Liland 2024** (MSc thesis, Bergen).
- *Planner:* HotDrink gives each variable a stay constraint, and touching a variable gives it the highest priority. QuickPlan then retracts the lowest-priority stays; it is O(n²) worst case, linear in practice.
- *Problem:* when one constraint's dataflow is forced against its priorities by another constraint, a later touch elsewhere can flip it. The result is a change neither upstream nor downstream of the touched variable.
- *Fix ("priority fudging", from Foust):* after each solve, reorder priorities topologically along the current solution graph. This is stable: re-planning gives the same plan. Overhead in a 1–1000 constraint benchmark was ≤10 %.
- *Well-formedness rules WF-1…4:* every method mentions all variables of its constraint; every method has ≥1 output; no two constraints share the same variable set; no method's outputs are a subset of another's. These are cheap checks.
- *For #5:*
  - Implement recency planning in `domain/`, with and without priority fudging.
  - Check with Liland's two-constraint scenario: touching v4 and then v3 must not change C1's method.
  - Assert WF-1…4 at construction.

**Haveraaen & Järvi 2020.**
- A dataflow constraint is ⟨variables, predicate, methods⟩. It is *sound* if every method establishes the predicate, which they propose checking by random testing over value assignments.
- Constraints are reused by renaming variables: one `v_a = ⌊v_i · v_r⌋` constraint is instantiated for both width and height.
- The **image-resize dialog** (Fig. 1–2) is the best 7GUIs-scale test case for #5:
  - initial, relative and absolute width/height (6 fields);
  - a "keep aspect ratio" checkbox that enables or disables the constraint `w_r = h_r`.

  It has several constraints sharing variables, a constraint toggled at run time, and float/int rounding.
- *For #5:*
  - A per-method soundness property: random inputs, then apply the method, then the predicate holds.
  - Use the resize dialog instead of `price × quantity`.

### #1 Testing

**Pérez & Nilsson 2017.**
- *Monitoring:* run-time assertions must be **causal**, using past-time operators: `history` (always so far) and `ever`. Future operators (`always`, `eventually`) can only be decided at the end of a trace.
- *Replay:* record inputs *and sampling times*.
- *Generators:* QuickCheck's first counterexamples used unrealistic time deltas, so generators need bounded deltas.
- *Future work the authors name:* record **high-level actions instead of clicks**, because UI changes invalidate low-level traces. Shrinking traces is unsolved ("yet to explore further shrinking strategies").
- *For #1/#3:*
  - Write invariants as past-time checks run after every step.
  - Give Timer traces bounded `dt` (e.g. 0 < dt ≤ 0.2 s).
  - Record traces at the domain-command level, replaying them through the GUI driver.
  - Shrinking by dropping commands is our own addition, not taken from this paper.

**ChimpCheck 2017.**
- *Trace language:* `:>>` (sequence), `<+>` (choice), `*>>` (sequence with random *interrupts* inserted), `G preserves P` (P holds across any run of G), `monkey n`, `gorilla n G` (script interleaved with random events).
- *Outcomes:* `succ | crash | fail P | block u`. **Blocked** means the event wasn't enabled, which is distinct from failure.
- *Example property:* `isClickable(play) ⇒ ¬playing`, which is the same shape as our enablement invariants.
- *For #1:*
  - Treat clicks on disabled widgets as *blocked*, not as failures and not as no-ops to ignore.
  - Desktop interrupts: Escape, focus loss/`leave`, closing and reopening the window.
  - `preserves` is the natural check for #10 (switching) and #6 (reload): "P before = P after".

### #9 Interactions

**Interacto 2021.**
- *Binding lifecycle:* `first` / `then` / `end` / `cancel`, guarded by a `when` predicate.
- *Two execution modes:*
  - command executed only at the end;
  - **continuous**: executed on every update, then *undone on cancel*.

  In both, the command enters history only on `end`.
- *Drawback in their large case study (LaTeXDraw):* complex binders need temporary variables shared across routines. Interacto complements data binding rather than replacing it.
- *For #9:* this names the design choice. Circle Drawer's existing preview kept outside history is the "end-only" mode; continuous plus undo-on-cancel is the alternative. Compare the two on the cancel check. Interacto binders attach to arbitrary widgets; cljn-qt's event filter allows the same, so run the machine on a stock widget as well as on the canvas.

**Loa 2012.**
- *Templates become fragments.* A template class (e.g. `Stamp`) is instantiated into a DOM fragment, and its anchors are bound to observable containers. Adding to a collection container instantiates one child fragment per element.
- *Collection projection and reverse mapping.* `c.stamps ::= … .teachings.map(T2S)` binds a domain collection to fragments. `s.rmap(T2S)` maps a picked fragment back to the domain object it came from. Its `Hand` interactor picks a `Stamp`, raises it (`calendar.stamps += s`, "put s on the top"), and edits the teaching through `rmap`.
- *How it differs from Interacto:* the interactor lifecycle (Begin/Do/End/Abort, undo data) is Malai's and close to Interacto's, which #9 already covers. What Loa adds is the identified projection, so picking returns a domain object rather than a position.
- *For `cljn-qt-cpl.2`:* the projection here is a pure function from state to a fragment vector, not bound containers. `:target` plays the part of `rmap`. Raise-on-drag is taken from `Hand` and committed with the move. Nested anchors and SVG templates are out of scope.

**SwingStates 2007.**
- *Worked example:* press-drag-release that moves a shape if pressed on one, otherwise pans. Adding a Shift-constrained move means one new state, against changes to three handlers plus a global variable.
- *State explosion:* this appears when *combining* interactions, so they use several communicating state machines rather than statecharts (statecharts were "hard to learn").
- *For #9:*
  - Keep drag and diameter-dialog as separate machines of the same shape.
  - "Add Shift-constrained drag" is a ready-made **change scenario** for the evaluation method.

### #2 Cells

**Bock et al. 2018.**
- `fullcost` = Σ cost over all cells. `minimalcost` = Σ cost over `dirty(c)`, the transitive dependents of the edited cell plus volatile cells.
- `dirty` over-approximates when formulas contain `IF`. 7GUIs Cells has no conditionals, so our `:evaluated` set is exact.
- The paper targets parallel load-balancing and says nothing about parsing.
- *For #2:* report `|evaluated|` against the number of non-empty cells (minimal vs full). Parse counting is our own measure.

**Adapton 2014.**
- Writes dirty dependents eagerly; recomputation waits until a value is *forced*.
- *Motivating example:* a hidden sheet needs no recomputation until shown.
- *Cost:* 1.5–3.5× slower than eager in some cases, but no 4–500× slowdowns on "switching"/"swapping" edits as with classic incremental computation.
- *Discipline:* mutation only at the outer layer, the same rule as "render must not write state".
- *For #2:* the measurable pull benefit at 26×100 is the **viewport**. Edit a cell whose dependents are all scrolled out of view: 0 evaluations until they scroll in. Measure reuse on edit–revert separately: historical memoization is not required for pull.

### #3 Effects

**Willow 2026.**
- *Phases:* render (variables immutable) and housekeeping (setters queued and applied between renders). This matches the mounted design.
- *Analyses are static:* a type-and-effect system infers the temporal dependency graph. It doesn't model mount/unmount yet. The analyses cover render cascades, inter-render loops, expensive handlers bound to high-frequency events, stale-handler cleanup, first-render timing.
- *Worked bugs:* a stuck loading state, a **request race condition**, an update loop in a signup form.
- *For #3:*
  - Add a **stale-response check**: start two async effects; the older one finishing later must not overwrite the newer one. The Flight booker with a simulated lookup is the place.
  - Also count handler work on high-frequency events (drag `:move`, Timer ticks).

**Madsen et al. 2020.** Reconciliation terminates if each component's `render` returns only components of strictly smaller rank. `setState` from listeners triggers reconciliation. It confirms the termination condition for mounted render and adds nothing else.

**Fowler 2020.**
- Commands are values returned from `update`; spawned work comes back as a message.
- Subscriptions: see correction 1.
- Linearity can't be enforced in ClojureNative, but *model transitions* (separate model types instead of a sum type with impossible cases) fit the async booking state machine in #3, and an interpreter-owned endpoint used once is checkable at run time (corrected after `research-proposal-2.md` review).

### #6 Live programming

**Burckhardt et al. 2013.**
- Render code may read but not write global state. Event and init code may write state but produce no boxes.
- On a code update, the display and event queue are emptied. Function values are banned from global state, so **no stale closures** survive.
- Arbitrary code changes are allowed, with a type-directed state fix-up.
- *For #6:* add the check "no fns in the app-state atom" so reload leaves no stale handlers.

**Bärenz 2020.**
- Automatic migration via generic programming over *record field names*: keep same-name, same-type fields; take new fields from the new initial state; drop removed ones. A user-supplied conversion (`userMigrate`) handles type changes.
- Insight: automatic migration of the Timer seconds → milliseconds change would **keep the old numbers under the same key, silently wrong**.
- *For #6:*
  - Show both: an automatic `merge`/`select-keys` migration for *Add Kelvin* (new field);
  - an explicit conversion for seconds → ms (same key, new meaning), or rename the key so automatic migration drops it.

**Edwards et al. 2024.**
- Challenge 1 (live state type evolution) gives a table of primitive changes and their handling:
  - add/remove event case;
  - add/remove state field;
  - modify state structure.
- Changing a bool to optional-timestamp needs a user mapping *and* a view change.
- *For #6:* use the table as the scenario list:
  - Kelvin = add field;
  - Timer ms = modify;
  - CRUD column = add field to list items.

### #10 Switching

**Winograd-Cort & Hudak 2014.** *Non-interfering choice* pauses a branch: no effects from the inactive branch. *Settable* means state can be saved, restored or reset (`Event (Maybe s)`: `Nothing` resets, `Just s` sets). The three #10 policies map exactly:
- fresh (0) = **reset**;
- paused (5) = **non-interfering choice**;
- full history (10) = the switched-out branch **keeps running**.

Use these names in the checks.

### Prior designs (`reactive-reading.md`)

**Pérez & Nilsson 2015 (Keera Hails).**
- *Design:* reactive values over widget attributes, `=:=` bidirectional relations, and `<$$>` lifting with an inverse.
- *Loop handling:* propagation loops are broken by an equality check on set. This needs **true inverses or convergence to a fixed point**; they explicitly trade consistency for responsiveness.
- *Scaling:* "protected models" carry a change-identifying type for field-level notification. There was an experimental **Qt** layer.
- *For README:* Temperature with rounding is the direct comparison. f→c→f under formatting isn't an exact inverse, so their equality check would need convergence. Our handles variant avoids this by separating `:text-edited` from programmatic updates.

**GUI Easy 2023.**
- *API:* observables (`@`, update `<~`, derived `~>` which can't be updated, `obs-peek`).
- *`view<%>` lifecycle:* `dependencies` / `create` / `update` / `destroy`, essentially the mounted design.
- *Lessons:*
  - "data down, actions up": callbacks rather than writable observables, since inputs might be derived;
  - local state inside reusable views is allowed;
  - mixins as an escape hatch to the imperative toolkit.
- Frosthaven Manager is ~5000 LOC; the authors admit the result "feels far more imperative" than the views suggest.
- *For README:* compare mounted's state passing against DDAU. The "fresh" #10 policy is GUI Easy's view-local state.

**Sperber & Schlegel 2025.**
- *Three remaining MVU modularity problems:* global state update, UI-local state, global dispatch.
- *reacl-c's answers:* items with state, `focus` via lenses (parent → child is get, child → parent is putback), and `local-state` / `isolate-state`. Plus a *functional view model* separating domain state from UI state such as emphasis.
- *Testing:* Lehman's S/A split. Test specifiable (S) parts automatically, check visual (A) parts manually, and keep UI code small.
- *For README/checks:*
  - It supports the `domain/` split, and suggests lens-style focus for CRUD row editing.
  - Checks should assert domain-observable facts, not styling.

### Follow-up: checks that distinguish the variants

The second search batch and later acquisitions added 38 local PDFs to the original 19. The following are targeted checks against the relevant papers, not a second batch of 38 full reviews. Each proposed oracle below is ours, not a result reported for cljn-qt.

- **#1 — resolve the target at replay time.** [Wuttke, libpqq](https://doi.org/10.5334/jors.739), §2.3, addresses commands to registered widgets by name. [Canny, Palanque & Navarre](https://doi.org/10.1109/ICSTW50294.2020.00029) separate script instantiation from generation for dynamic widgets. Our CRUD rows are records, not widgets: trace `select B` by domain id, resolve its current visible row, then drive the actual list. Delete a preceding record and replay the selection; then delete B itself and require a blocked outcome with no selection of its successor. Compare with the pure domain after each step.
- **#2 — separate demand, sharing and history.** libpqq §§2.1–2.2 remake visible widgets and record cache reads; `Cached<T>` holds one value, validated by revision. After parse caching and the full-recompute oracle, use one current value per cell as the pull baseline. Edit an input with only hidden dependents; count zero evaluations of those dependents until visible. Demand both sides of a diamond in one revision; the shared upstream computation runs once. Finally demand A, B and A again across edits: report historical hits separately, checking all values against full recomputation. Merely reverting before B was demanded would not test historical reuse.
- **#3 — specify what each event ordering may change.** [Adamsen et al.](https://doi.org/10.1145/3236024.3236038) compare normal and adverse AJAX schedules for observable differences. [Desai et al.](https://doi.org/10.1145/2786805.2786861) budget scheduler delays; [Jensen et al.](https://doi.org/10.1145/2814270.2814282) bound conflict reversals. Neither requires us to enumerate the Qt event loop. Keep the named pairs: old/new completion must not overwrite a newer booking; a tick on opposite sides of Reset *may* change elapsed time; close-before-completion must suppress delivery. Compare both UI state and the effect journal against the oracle for that order. Revisit bounded search if these pairs miss a concrete race.
- **#5 — test removal, not just establishment.** [Stokke, Barash & Järvi](https://doi.org/10.1016/j.cola.2022.101175) implement structural operations by unestablishing and establishing relations. After reorder or removal, inspect the obsolete adjacency: it must neither stay subscribed nor fire; checking only the final values can mask a stale callback. [Järvi, Foust & Haveraaen](https://doi.org/10.1145/2658761.2658762) specialize the *planner* into a DFA for fixed constraints and changing priorities, not just the code for one plan. They report faster planning on their workloads. Keep specialization parked until separate measurements of planner construction/rebuild, planning per edit, and method execution show a break-even point at our edit-to-topology-change ratio.
- **#6 — validity is not a migration policy.** [Tikhonova & Stoel](https://doi.org/10.1145/3276604.3276611) separate constraints on valid runtime states from rules and preferences for selecting a migration. [Tesone et al. 2020](https://doi.org/10.1016/j.future.2020.04.010) discuss state corruption in surviving instances during refactoring; this is distinct from their 2018 PTm work and is not evidence for migrating a QObject in place. First pilot: reload mid-drag, cancel to the pre-drag state, keep history unchanged and reject a late callback from the old owner. Test the migrated copy before swapping. Continuing a converted preview would be a different policy, not another way to pass this check.
- **#7 — a replay debugger before a workbench.** [UNFOLD](https://doi.org/10.1109/VL.HCC60511.2024.00041) replays an interaction sequence after code edits. Once #1 yields a reproducible failure, replay the same trace after a fix and locate the first changed observation; compare time and steps with logs plus the REPL. This pilot needs neither #3 effects nor #5 graphs. Under [Jakubovic's self-sustainability criterion](https://doi.org/10.22024/unikent/01.02.105537), viewing the trace alone is not changing the tool from within.

**Limits.** [Matsuda et al.](https://arxiv.org/abs/2601.04573) model partially specified *update intentions* and their possibly incompatible merges, not parsing transient input such as `-`; keep raw edit text and last valid value. Their two-view task scenario is implemented, outside 7GUIs, in [`examples/experimental/partial-state`](../../examples/experimental/partial-state/README.md) (beads `cljn-qt-cpl.3`): explicit intentions against sequential commands and projected-state diffs. [DBSP](https://doi.org/10.14778/3587136.3587137) maintains query results from deltas; [Horn, Perera & Cheney](https://doi.org/10.1145/3236769) also propagate view edits back to source relations. Neither is ordinary lazy cell evaluation: revisit for a costly CRUD projection with sparse edits. [CCA normalization](https://doi.org/10.1017/S0956796811000153) supports a lowering benchmark, not a Qt speed claim; [Bock's partitioning](https://doi.org/10.1007/978-3-030-05998-9_14) targets parallel spreadsheets, not a requirement for async Cells.

### Eight later P1 readings: which experiments change?

**Undo (#1, #9).** [Berlage 1994](https://doi.org/10.1145/196699.196721) interprets an old command in the *current* state, if meaningful. Whether a move recorded a displacement or a destination matters; rolling back to a snapshot is not the same operation. [Myers et al. 2015](https://doi.org/10.1145/2702123.2702543) instead explore the *script* model for bitmap painting: disable an operation and replay the retained ones. They capture the pasted content rather than rereading the global clipboard during replay. Circle Drawer is object-based and requires linear undo. Keep its snapshot stack. If selective undo is investigated, first specify the distinguishing trace: resize A from 10 to 20, then to 30. Omitting the first **absolute** resize leaves 30 under script replay; blindly restoring 10 loses the later edit. Test an independent edit to B as a control and specify what happens when the target no longer exists. Neither paper makes replay of external effects safe.

**Cancellation (#3).** [Leijen 2017, §3.4](https://doi.org/10.1145/3122975.3122977) derives timeout from scoped cancellation and `firstof`; a primitive wait may need to release its timer as well as prevent resumption. For async Flight, distinguish **suppressed delivery** from **stopped work**. `task/cancel!` can silence results even when a worker ignores cancellation; `:on-finished` is still allowed. Run two requests with distinct owners, cancel one, and assert no result/error reaches that owner while the other completes. Count terminal cleanup separately. Do not promise forced termination or introduce algebraic effects to run the check.

**CRUD (#1, #4).** [Riffle](https://doi.org/10.1145/3586183.3606801) puts UI state as well as domain data in reactive relations. Its music-library case distinguishes maintaining expensive joins in SKDB from rerunning queries in its earlier SQLite prototype. That is a workload for a later benchmark, not evidence to add a database to 7GUIs. [Domoszlai, Lijnse & Plasmeijer](https://doi.org/10.1145/2746325.2746333) distinguish *consistent* invalidation (never miss a changed focus) from *accurate* invalidation (avoid false notifications). Apply that distinction now: compute the ordered `(id, displayed value)` projection before and after each CRUD command. A changed visible projection must be covered by model notifications; record unnecessary notifications separately from wrong values or invalid Qt model signals. Include a surname edit that enters/leaves a filter and an edit outside it. This tests the existing model without a lens API.

**Dynamic structure (#5).** [Stokke, Barash & Järvi 2023](https://doi.org/10.1145/3618305.3623611) is a two-page work-in-progress: list and grid generation, including a grade grid with per-assignment averages; tree generation is proposed. It supports the earlier choice to test relations on structural changes. It does not show that the agenda needs a reusable container library. If a second topology is needed, insert/delete a grid row and check all affected column aggregates against recomputation.

**Workbench (#7, parked).** [Gobert & Beaudouin-Lafon's Lorgnette](https://doi.org/10.1145/3586183.3606817) lets programmers define and reuse projections. Of 62 collected designs, 60% could use a table, graph or form; this is a design inventory, not a debugging-speed result. Only after the replay pilot helps: can a programmer adapt its projection (e.g. filter a trace by owner) without changing the recorder? [Ziegler, Lubin & Chasins](https://doi.org/10.1145/3729278) pair a **source patch** with a direct **output update**, proving agreement with forward execution for their geospatial language. Their 2.92× median interface-latency speedup is for that workload, not Qt. If an editor panel ever writes an effect spec, compare its incremental preview with evaluating the patched spec from scratch. A read-only trace scrubber needs neither patching nor reconciliation.

### Plan changes from the initial scan, by issue

| Issue | Change |
|---|---|
| #1 | Past-time invariants checked every step; blocked vs failed outcomes; bounded `dt` for Timer; command-level traces; interrupts (Escape, `leave`, close/reopen) |
| #2 | Viewport-demand check for the pull variant; report evaluated vs full cell counts |
| #3 | Stale-response race check (Flight with simulated async lookup); handler cost on high-frequency events |
| #5 | Image-resize dialog instead of `price × quantity`; recency planner with and without priority fudging; Liland's two-constraint check; WF-1…4; per-method soundness property |
| #6 | No fns in app state; automatic migration for added fields, explicit for seconds → ms; Edwards' table as scenario list |
| #9 | End-only vs continuous-with-undo-on-cancel; separate machines for drag and dialog; Shift-constrained drag as a change scenario; the same gesture machine attached to a stock widget through an event filter |
| #10 | Name the policies reset / pause / keep running; test with a `preserves` check |
| Evaluation | Technical Dimensions frames the workbench (#7), not variant comparison; keep viscosity plus change scenarios (Shift drag, Kelvin, seconds → ms, and a feature added without editing the task, e.g. a CRUD change log, after Pérez & Nilsson's choreographies) |
