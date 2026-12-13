# Circle Drawer: drag, gestures and fragments

Drag as one undoable gesture (#9), its two execution modes, a modifier scenario, and identified graphical fragments (`cljn-qt-cpl.2`).

## Circle drag

Kiss's own viscosity test: can a gesture be one undo step? A left press on a circle starts a drag, kept outside the history like the diameter preview (`domain.circles` `press`, `hover`, `release`, `cancel-drag`). Release commits one undo step, and a press and release without a move adds nothing. Escape or leaving the canvas restores the position. Undo, Redo, the menu and the dialog are refused mid-drag. The domain makes every decision, so both GUIs behave identically. `reactive.circles` replays the gesture as commands without Qt, and [`checks.circles`](../checks/circles.jank) sends the same mouse and key events to both GUIs.

## Continuous drag vs end-only

After Interacto's two execution modes. End-only (the default) leaves `:present` alone until release. Continuous (`c/continuous`) moves the circle in `:present` on every move, measured from an `:origin` recorded at press. Cancel reverses the move, and release commits from the reverted state, so both modes record one entry.

On the prefix plus 8 seeded traces, through the domain and both GUIs in both modes:
- the shown circles, recorded history, drag state and blocked outcomes are identical after every command;
- the only observable difference is `:present` mid-drag (86 steps), so laws and live properties read `c/committed` instead.

An incomplete cancel, a leave that doesn't reverse the move, passes every law in end-only mode. The cancel law catches it in continuous mode.

| Cost of continuous mode | |
|---|---|
| Domain | +62/−15 lines, mostly `revert` |
| GUIs | +8/−4 (`handles`), +13/−5 (`reactive`) |
| State | `:drag-mode` in the history, `:origin` in the drag |
| Readers | mid-drag, `:present` means the recorded history only in end-only mode |

**Decision:** keep end-only as the default. Continuous mode adds state that only cancel and commit read (Interacto's "temporary variables shared across routines").

## Optional Shift-drag scenario

`reactive.shift-drag`, `checks.shift-drag` (`cljn-qt-8a1`). Can a modifier change mid-gesture without another undo implementation? Yes. A Shift move becomes an axis-constrained hover relative to the press, and releasing Shift frees the next move. Both modes reuse their release, cancel and undo paths.

## Identified graphical fragments

Code: [`domain.circle-fragments`](../domain/circle_fragments.jank), [`reactive.circle-fragments`](../reactive/circle_fragments.jank), [`checks.circle-fragments`](../checks/circle_fragments.jank). The Agenda consumer is in [`experimental/constraints`](../../experimental/constraints/README.md).

After Loa. Can a pure projection produce fragments whose hit targets map to stable domain ids, so painting and picking share one description? The only factor changed from `reactive.circles` is picking: nearest centre against topmost fragment in paint order. A fragment keeps three identities apart:
- `:fragment/id`, the visual occurrence;
- `:domain/id`, which domain commands use;
- `:target`, what dispatch receives (nil for decoration).

Its geometry is the only input to both its paint commands and its hit test.

Domain additions: `domain.circles/hit` dispatches on `:pick`, with `nearest` as the default, so existing checks don't change. `:z-order :raise-on-drag` raises a pressed circle only if something above overlaps it. The raise commits with the move as one undo step, and cancel restores it.

Results:
- With transparent outlines, nearest-centre picking is never visibly wrong. With opaque disks, the two rules disagree at 1,227 probe points over 11 overlap-heavy traces. A pixel probe shows the nearest-centre control selecting a circle hidden under another.
- The command laws hold in both modes on 17 traces.
- Mutants caught: bottom-first hit test, paint order out of step with hit order, a cancel that keeps the raise, and hit geometry shifted 4 px.
- Cost: Circle variant 121 domain and 17 wiring lines; Agenda view 206 and 52.

**Decision: no `support.fragments` and no library API.** The two consumers share only `fragment-at` (2 lines) and `by-id` (1 line). Hit shapes, layout, paint and interaction all differ. Limits: no retained or incremental scene, no nested fragments.
