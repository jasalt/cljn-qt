# Constraints: Resize, QuickPlan and Agenda

GitHub #5: multi-way dataflow constraints.

## Question

Two parts:
- In Haveraaen & Järvi's image-resize dialog, can the program's own writes be told apart from the user's, so constraint solving doesn't fight echoes?
- Does a stay-based planner behave as Liland describes, and does it scale to a constraint system whose shape changes (a day agenda)?

## Run

```sh
devenv shell
examples/experimental/constraints/run handles.resize
examples/experimental/constraints/run mounted.resize
examples/experimental/constraints/run reactive.agenda-fragments
examples/experimental/constraints/run checks          # offscreen
```

Code: [`domain.constraints`](domain/constraints.jank) (planner), [`domain.resize`](domain/resize.jank), [`domain.quickplan`](domain/quickplan.jank), [`domain.agenda`](domain/agenda.jank), [`domain.agenda-view`](domain/agenda_view.jank). `support.trace` is a copy of the 7GUIs version.

## Result

**Resize.** Width and height each have initial, relative (%) and absolute (px) values, with `wa = ⌊wi·wr/100⌋`, and "keep aspect" enables `wr = hr`. Touching a variable makes its stay strongest. The planner picks one method per constraint and keeps the strongest stays lexicographically, enumerating plans since the system is tiny. Spin boxes have only `valueChanged`, which also fires for `setValue`. Edits: width 320 px, then 33.33 %, with an unrelated observer on height ([`checks.resize`](checks/resize.jank)):

| Variant | Planner runs | Observer sees write | After 33.33 % |
|---|---|---|---|
| handles, no guard | 3 / 11 | yes | 33.28 %: the echo replaced the user's value |
| handles, `qt/set-quiet!` | 1 / 1 | **no** | 33.33 % |
| handles, provenance flag | 1 / 1 | yes | 33.33 % |
| mounted, no guard | 4 / 7 | yes | 33.13 %: echoes drift |
| mounted, ignore value equal to rendered | 1 / 1 | yes | 33.33 % |

The mounted guard is a cheaper provenance check that needs no flag: an echo carries exactly the rendered value. Planner well-formedness and soundness hold, and 40 seeded edit/toggle traces keep every constraint and the edited value.

**QuickPlan on Liland's scenario** ([`checks.quickplan`](checks/quickplan.jank), `cljn-qt-hk1`). A single-output planner with weakest-stay retraction selects (v3,v4), then (v2,v3) after touching v4, then (v2,v4) after touching v3. C1 doesn't flip.

**Fudging: a negative result.** Exhaustive and random searches (242 systems, 40 traces each) found no surprising flip, with or without priority fudging, including Liland's Fig. 3.1. One possible reason is that this planner takes the global optimum. Fudging stays implemented and checked, but nothing needs it.

**Agenda** ([`checks.agenda`](checks/agenda.jank)). Items have start, duration and end, adjacent items share a boundary, and add/remove/move rebuild the system. With 2n+1 constraints, `best-greedy` replaces enumeration. It is exact on acyclic plans (transversal-matroid argument) and falls back to enumeration otherwise. The two planners agree on 399 random systems. 40 seeded traces (771 edits, 302 adds, 261 removes, 266 moves) keep every constraint, and Stokke et al.'s removal property holds: no obsolete adjacency survives.

**Agenda fragments** ([`checks.agenda-fragments`](checks/agenda_fragments.jank)) is the second consumer of 7GUIs' [identified graphical fragments](../../7guis/notes/circle-drawer.md#identified-graphical-fragments). The view reads solved values from `domain.agenda` and adds an interaction: press lifts an item, release moves it to the index its position implies, and pressing an empty slot appends. No agenda transition changed. Every command except hover, release and Escape cancels an active drag, so a Remove or day switch mid-drag never moves an item.
- Item rects equal the solved start..end. Anything pickable is painted, and of two overlapping items the later is drawn on top and picked.
- 30 seeded traces of 60 commands (97 obsolete adjacencies) keep the constraints and the removal property, and a drag never names a missing item.
- The Qt check samples pixels, then reorders by drag, inserts through an empty slot, and tests Escape, Remove and a day switch mid-drag.
- Mutants caught: bottom-first hit test, and hit geometry shifted 4 px from paint.
- Cost: 206 domain lines and 52 wiring lines, with no projection cache.

## Decision

- Ownership needs one bit per widget ("has a user-only signal") and one rule ("ignore an echo of what was rendered"). `QLineEdit` has `textEdited`; spin boxes and check boxes need the rule. No data description or library API is warranted yet.
- `qt/set-quiet!` is wrong whenever anything else observes the widget.

## Limits

No incremental QuickPlan, no multi-output methods, and no planner that shows Liland's flip. The agenda has no undo.
