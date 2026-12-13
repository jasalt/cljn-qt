# Constraints: Resize, QuickPlan and Agenda (#5)

Multi-way dataflow constraints, outside 7GUIs: the image-resize dialog of Haveraaen & Järvi in `handles/` and `mounted/` styles, a weakest-stay planner checked on Liland's scenario, and a day agenda whose constraint system changes shape. The Agenda also carries the second consumer of the identified graphical fragments experiment (`reactive.agenda-fragments`; the Circle Drawer half and the shared notes stay in [7GUIs](../../7guis/README.md#task-notes)). Moved out of `examples/7guis` because none of it is one of the seven tasks.

```sh
devenv shell
examples/experimental/constraints/run checks          # every check, offscreen
examples/experimental/constraints/run handles.resize
examples/experimental/constraints/run mounted.resize
examples/experimental/constraints/run reactive.agenda-fragments
```

Shared code is copied, not imported, so the experiment doesn't depend on 7GUIs: `support.trace` (seeded traces and shrinking) is a copy of the 7GUIs version, and `support.user` holds the run/step helpers. User input comes from `cljn-qt.test`.

**Resize: constraints and provenance** (#5; [`domain.constraints`](domain/constraints.jank), [`domain.resize`](domain/resize.jank), [`handles.resize`](handles/resize.jank), [`mounted.resize`](mounted/resize.jank)). This is not a 7GUIs task. It is the image-resize dialog of Haveraaen & Järvi. It has initial (fixed), relative (%) and absolute (px) width and height, constraints `wa = ⌊wi·wr/100⌋` and `ha = ⌊hi·hr/100⌋`, and a "keep aspect ratio" checkbox that enables `wr = hr`. Each variable has a stay, and touching it moves it to the top of the priority list. The planner picks one method per enabled constraint (single writer, acyclic) and keeps the strongest stays, lexicographically. These systems are tiny, so it enumerates the plans instead of implementing QuickPlan. Priority fudging (re-rank topologically along the chosen plan) is optional. Toggling the checkbox re-plans without touching anything, so the field edited last keeps its value.

Telling the program's writes from the user's: `QSpinBox` and `QDoubleSpinBox` have only `valueChanged`, which also fires for `setValue`. The handles version takes the mechanism as an argument. In [`checks.resize`](checks/resize.jank), an extra `valueChanged` listener on absolute height plays an unrelated observer. The edits are: absolute width 320, then relative width 33.33 %.

| | Planner runs (first edit / rounding edit) | Observer sees the 240 px write | After 33.33 % |
|---|---|---|---|
| handles, no guard | 3 / 11 | yes | 33.28 %, 213 px: the echo of 213 px replaced the user's value |
| handles, `qt/set-quiet!` (`QSignalBlocker`) | 1 / 1 | **no** | 33.33 %, 213 px |
| handles, provenance flag around own writes | 1 / 1 | yes | 33.33 %, 213 px |
| mounted, no guard | 4 / 7 | yes | 33.13 %, 212 px: echoes drift |
| mounted, ignore a value equal to the rendered one | 1 / 1 | yes | 33.33 %, 213 px |

So the issue's "done when" is met. Quiet writes and provenance give the same values, but quiet writes hide the change from every other listener. `mount!` offers no hook for a provenance flag, so the mounted version compares each `valueChanged` with the value its state renders (`domain.resize/shown`, rounded as the box rounds). An echo carries exactly that value; a user edit differs from it. This is a cheaper provenance that needs no flag. It fails only if the user enters the value already shown, which is a no-op anyway.

Planner checks:
- *Well-formedness.* Ours checks that every method writes one variable of its constraint and reads the rest. That covers Liland's WF-1 and WF-2; WF-3 and WF-4 can't fail with single-output methods over distinct constraints. One malformed method is caught.
- *Soundness.* Each method satisfies its predicate on 500 seeded random assignments. The 1e-9 in the floor absorbs float error, e.g. 640 × 37.5 / 100.
- *Fixed scenarios.* Absolute width with aspect writes `wr hr ha`. Unchecking aspect and then editing height leaves width alone. Re-checking keeps the last-edited height.
- *Traces.* 40 seeded edit/toggle traces of 30 steps, with and without fudging, check that the constraints hold, the edited field keeps its value, and nothing flips surprisingly.

Removing the touch fails the toggle check, and ignoring the provenance flag fails the edit count.

**Weakest-stay retraction on Liland's scenario (`checks.quickplan`, `cljn-qt-hk1`).** The single-output QuickPlan experiment peels a method whose output is free, discards orphan stays, and retracts the weakest remaining stay only when stuck. It rebuilds from scratch. Starting strongest-first at v1,v2,v3,v4, the selected C1/C2 outputs are (v3,v4), then (v2,v3) after touching v4, then (v2,v4) after touching v3. Touching v4 forces C2 to write v3, so C1 writes v2; touching v3 frees v4 for C2 without changing which of v1 and v2 has the weaker stay. C1 therefore does not flip. Fudging gives the same three plans. This is a result for the specified priorities, single-output methods and tie order, not a result about incremental repair or multi-output systems.

**A negative result on fudging.** `domain.constraints/surprises` reports a constraint whose method changed although its output isn't downstream of the touched variable. A fixed case checks that it does report such a flip. Exhaustive touch sequences on the resize system (with and without aspect, and with editable initial sizes), small hand-built shapes, and 242 random well-formed systems of three equality or sum constraints over five variables (40 priority and touch traces each) gave **no** surprising flip, with or without fudging. Liland's Fig. 3.1 scenario (`v1 + v2 = v3`, `v3 = v4`, touch v4 then v3) didn't flip either. We haven't established why. Possible reasons:
- This planner takes the global lexicographic optimum over all plans, so with a total priority order it may already be order-consistent in a way that QuickPlan's retraction is not.
- Our definition of "surprising" may be narrower than Liland's.

So fudging stays implemented and checked for stability (planning again changes nothing), but it isn't needed by anything here. A QuickPlan implementation that could show the flip is left for later.

**Agenda** (#5 stage 2; [`domain.agenda`](domain/agenda.jank), [`checks.agenda`](checks/agenda.jank)). Items have start, duration and end. The constraints are `e = s + d` per item, `e = s'` for adjacent items, and `S` and `E` at the ends. Add, remove and move rebuild the constraint system from the item order, so an old adjacency's constraint is gone rather than disabled. With n items there are 2n+1 constraints, too many to enumerate plans, so `domain.constraints/best-greedy` plans them.

Why the greedy planner gives the same output set as the enumerating one:
- The output sets of valid plans are bases of a transversal matroid: variables matched to distinct constraints that can write them.
- Keeping the strongest stays lexicographically then means taking variables greedily from the weakest up, testing each with an augmenting-path matching.
- This is exact whenever the resulting plan is acyclic, which always holds for the agenda's tree. On a cycle, the planner falls back to enumeration.

The check compares the two planners' output sets on 399 random systems (359 solvable) and on a 5-item agenda. It also checks every method's soundness, plus fixed scenarios:
- moving E keeps S;
- after a move, editing an old neighbour's end no longer moves the moved item;
- removing an item closes the gap.

Then 40 seeded traces of 40 steps (771 edits, 302 adds, 261 removes, 266 moves) check after every step that all constraints hold and that the edited variable keeps its value. They also check Stokke et al.'s removal property: no obsolete adjacency is still in the system or ran in the plan. Two injected bugs were caught: adjacencies built from sorted ids instead of the item order, and greedy selection from the strong end.

**Ownership as data, recorded rather than built** (the addendum). Each widget needed the following:
- `QSpinBox`/`QDoubleSpinBox` emit `valueChanged` only, so every programmatic write needs provenance. The value must be compared after the box's own rounding (two decimals, whole pixels).
- `QCheckBox` `toggled` also fires for programmatic writes. It was guarded the same way (ignore if equal to state).
- `QLineEdit` (Temperature) needed nothing, because of `textEdited`.
- No view state needed preserving; Qt keeps the spin box's own cursor when the value is unchanged.

The need repeats, but it is one bit per widget ("has a user-only signal") plus one rule ("ignore an echo of what was rendered"), so no data description is warranted yet.
