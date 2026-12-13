# Circle Drawer: drag, gestures and fragments

Drag as one undoable gesture (#9), its two execution modes, a modifier scenario, and identified graphical fragments (`cljn-qt-cpl.2`).

## Circle drag

Context: #9, Kiss's own viscosity test.

A left press on a circle starts a drag, kept outside the history like the diameter preview (`domain.circles` `press`, `hover`, `release`, `cancel-drag`). The release commits it as one undo step. A press and release without a move adds nothing, and Escape or leaving the canvas restores the position. A press on empty space adds a circle as before. A drag can't start there, so moving before the release leaves the new circle in place. Undo, Redo and the context menu are refused during a drag (`menu-target`). The diameter dialog also refuses to start while a drag is in progress. The decisions live in the domain, so both GUIs make them identically. `reactive.circles` replays the gesture as `:press`/`:hover`/`:release`/`:cancel` commands without Qt, and [`checks.circles`](../checks/circles.jank) sends the same mouse and key events to both GUIs. The canvas takes click focus so it receives Escape. Before this change, a press inside a circle did nothing. It is now a zero-length drag with the same result.

## Continuous drag vs end-only

Context: #9, Interacto's two execution modes; `domain.circles`, [`checks.circles-commands`](../checks/circles_commands.jank), [`checks.circles`](../checks/circles.jank).

End-only stays the default. A history started from `c/continuous` (`:drag-mode :continuous`) runs drags the other way:
- **During moves:** each pointer move applies the drag to `:present`, measured from the `:origin` recorded at press.
- **On cancel:** Escape or leaving the canvas reverses it, putting the circle back at `:origin`.
- **On release:** the commit is made from the reverted state, so history gets one entry in either mode.

`c/committed` gives past, present and future as recorded, in either mode. The laws, `live.circles.r2` and the checks compare through it. Both GUIs take the initial history, so the same code runs both modes.

Comparison on the same traces: the prefix (now with an Escape cancel and a leave cancel) and 8 seeded suffixes are folded through both modes, and also replayed through both GUIs in both modes (4 systems).
- **Same in both modes, after every command:**
  - the circles shown;
  - the recorded history;
  - the drag;
  - the blocked outcomes: Undo, Redo, the menu and the diameter dialog are refused mid-drag identically (37 undo/redo refusals mid-drag per system).
- **Cancel and commit:** Escape and leave restore the exact pre-drag history. Release adds one entry that a single undo reverses. A press and release without a move adds none.
- **The observable difference** is `:present` mid-drag: continuous is ahead on 86 steps of the 9 traces. Anything that reads `:present` directly during a drag sees the move in continuous mode only (`circles` returns `:present` there). This is why the laws and `r2`'s properties had to switch from `:present` to `c/committed`.
- **For reload:** `r2`'s migration cancels the drag, which in continuous mode reverses the move. `checks.live-circles` checks this mid continuous drag.

Incomplete cancellation, a leave that drops a continuous drag without reversing it, passes every law in end-only mode, since there is nothing to reverse. In continuous mode the cancel law catches it, shrunk to *press, press on it, hover, leave*. The mode comparison also tells the two apart, at the leave in the prefix. Injected into the domain, the same bug fails `checks.circles`, `checks.circles-commands` and `checks.live-circles`. A release that commits without reverting first fails the do law, because the entry it records holds the moved circle as the "before" state.

Cost:
- **Code:** `domain.circles` gains about 40 lines of code (excluding comments) and loses 8. Most of it is `revert`, the undo-on-cancel, which every exit from a drag has to call (cancel, leave, release) and which `committed` reuses.
- **GUIs:** they don't change apart from `handles/open!` taking an initial history.
- **Extra state:** one key in the history (`:drag-mode`) and one in the drag (`:origin`).
- **Readers:** with end-only, `:present` always means the recorded history. With continuous, it means that only outside a drag, so every reader of history mid-drag has to know which mode is active. This is Interacto's "temporary variables shared across routines" drawback in small: the origin is state that only cancel and commit read. End-only needs none, since its preview is a pure function of the drag.

Lines changed for the addition (`git diff --numstat`, added/removed): domain 62/15, `handles.circles` 8/4, `reactive.circles` 13/5 (4 of the added lines are `step`'s docstring), checks 68/1. Both GUIs gained the same two handlers (release, Escape) and the focus policy. `handles/` also had to switch `:leave` to a full `refresh!`, because leaving can now cancel a drag, which re-enables Undo. In `reactive/`, the watch already refreshes after any change, so nothing comparable was needed. Most of the change is domain logic that neither style had to repeat.

## Optional Shift-drag scenario

Context: `reactive.shift-drag`, `checks.shift-drag`, `cljn-qt-8a1`.

Can a modifier change mid-gesture without another undo implementation? The variant turns a Shift mouse move into an axis-constrained hover, relative to the original press, horizontal on ties. Releasing Shift restores free movement on the next move. Both execution modes use their existing release/cancel/undo paths. The trace checks off-centre grabs, axis switching and modifier release. The other optional scenarios remain gated on a specific question or second consumer.

## Identified graphical fragments

Context: beads `cljn-qt-cpl.2`, after Loa; [`domain.circle-fragments`](../domain/circle_fragments.jank), [`reactive.circle-fragments`](../reactive/circle_fragments.jank), [`checks.circle-fragments`](../checks/circle_fragments.jank); [`domain.agenda-view`](../../experimental/constraints/domain/agenda_view.jank), [`reactive.agenda-fragments`](../../experimental/constraints/reactive/agenda_fragments.jank), [`checks.agenda-fragments`](../../experimental/constraints/checks/agenda_fragments.jank).

The question: can a pure projection produce fragments whose hit targets map to stable domain ids, so painting and picking share one view description? The baseline is `reactive.circles`. The one experimental factor is the picking rule: `domain.circles/nearest` (closest centre) against the topmost fragment in paint order. Everything else stays as it is: history, drag modes, the menu target, the dialog and the Qt wiring (`reactive.circles/open!` with `:history` and `:draw`).

A fragment has three identities, kept apart:
- `:fragment/id` names the visual occurrence: `[:circle 3]`, or for the agenda `[:item 3]`, `[:origin 3]` (the place a dragged item left) and `[:slot day k]`.
- `:domain/id` is the id that domain commands use.
- `:target` is what dispatch receives (`{:kind :circle :id 3}`, `{:kind :empty-slot :day 1 :slot 9 :time 270}`). It is nil for decoration such as the background, guides and the drag origin.

A fragment's geometry (centre and radius, or a half-open rect) is the only input both to its paint commands and to its hit test. Its `:z` is its index in paint order.

Shared domain changes (two commits, each run against the existing Circle checks):
- `domain.circles/hit` is a multimethod on the history's `:pick`. The default is `nearest`, so `reactive.circles`, `handles.circles` and their checks don't change.
- `:z-order :raise-on-drag` (Loa's `Hand`) raises the pressed circle at press, but only if a circle above it overlaps it. This prevents undo entries for z-changes nobody can see.
- The raise belongs to the drag. On release it commits as one undo step together with the move, even a zero-length one. Escape and leaving the canvas restore both the position and the order. In continuous mode, the raise is applied to `:present` during the drag and is undone on cancel, like the position.

Policies:
- **Circle target removal.** A menu target or drag holds an id. When undo removes that circle, `:adjust` starts nothing, and no other circle takes its place.
- **Agenda target removal.** Every agenda command except hover, release and Escape first cancels an active drag. A Remove or a day switch mid-drag therefore never moves an item, and a late release does nothing. `domain.agenda` still owns items, values, structural edits and solving. The view only reads solved values. The view's step adds an interaction (press on an item to select and lift it, release to move it to the index its fragment's position implies, press on an empty slot to append an item ending there). No agenda transition changed.

What differs observably from geometric picking:
- In `reactive.circles`, circles are transparent outlines, so no circle is visibly on top and nearest-centre picking isn't wrong.
- The difference appears once painting is opaque. The fragment variant paints white disks.
- Pixel probe: at points inside two overlapping circles, the fragment variant selects circle 1, and its selection fill is the pixel colour at all four probe points. The control paints the same opaque fragments but picks with `nearest`. It selected circle 0 at 106,100, where the rendered pixel is circle 1's white.
- Over the states that 11 overlap-heavy traces reach, the two rules disagree at 1,227 probe points.
- On 17 traces (the prefix plus seeded suffixes, plus the overlap-heavy ones), the command laws of `support.circle-laws` hold in both drag modes. Both modes show identical circles and committed histories after every command. The GUI replays the first five against the oracle in both modes.

Mutants and what catches them:
- **Bottom-first hit test:** the Circle picking checks and the Agenda cancellation-policy checks.
- **Paint order out of step with hit order:** `paint-follows-fragments!`.
- **Cancel that keeps the raise:** `support.circle-laws` (`:interrupt-preserves` on `:cancel`).
- **Agenda hit geometry shifted 4 px from paint:** the Agenda picking checks.

The two "target by vector position" controls (a raise, and an agenda removal) show that a position names another object afterwards. Neither implementation stores positions, so these controls demonstrate the hazard; they don't catch a bug.

Agenda checks:
- Item rects equal the solved start..end (sorted, since an edit can make a duration negative). Paint stays inside each fragment's rect, and anything pickable is painted, including a 1-unit item.
- Where a negative duration makes items overlap, the later item is drawn on top and is the one picked.
- 30 seeded traces of 60 view commands (1,800 steps, 97 obsolete adjacencies) check `holds?`, the obsolete-adjacency property of `checks.agenda` (in `experimental/constraints`), that days not shown are untouched, and that a drag or selection never names a missing item.
- The Qt check samples rendered pixels, then drags to reorder and tests Escape, Remove and a day switch mid-drag, and insertion through an empty slot.

Cost:
- `domain.circles`: 62 added lines.
- Circle variant: 121 domain lines and 17 wiring lines.
- Agenda view: 206 domain lines and 52 wiring lines.

The projection is recomputed on each paint and each pointer event. Circle shares one cached layout per circle vector, checked against `layout` as the oracle: hovering reuses it, with 0 layouts over 20 moves. The agenda has no cache: a fresh projection is the oracle, and no incremental projection was attempted.

**No `support.fragments`.** The two consumers share only `fragment-at` (topmost containing fragment, 2 lines) and `by-id` (1 line). Hit shapes, layout, paint and interaction all differ. Extracting them would be manufactured reuse, which is a negative result for a library. No new public cljn-qt API either: `cljn-qt.paint` has no fill, so both variants fill with wide polylines, and that was enough.

Limitations:
- No incremental projection or retained scene.
- Fragments aren't nested (Loa's anchors).
- Circle Drawer has no delete, so "removal" is undo of a creation.
- The agenda's selection is view state and isn't kept across day switches.
- The agenda has no undo.
