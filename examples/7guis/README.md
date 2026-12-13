# 7GUIs in cljn-qt

Compare ways to express the [same seven tasks](https://eugenkiss.github.io/7guis/tasks), not seven different widget sets. All seven tasks run in the `handles/` style. Counter, Temperature Converter, Flight Booker, Timer and CRUD also run in the `mounted/` style. Circle Drawer and Cells don't have mounted versions yet ([see why](#not-implemented-yet)). Five tasks also have a `reactive/` experiment (Flight has three: bindings, async booking and a fading invalid style), and Cells has a pull-based version in `pull/`. `handles.resize` and `mounted.resize` add an image-resize dialog for #5, which is outside 7GUIs. `switch` (#10) adds Czaplicki's switchable counters. These are not a third style: each one changes a single propagation decision in a `handles/` or `mounted/` baseline. Counter and Temperature Converter [deliberately don't have one](#reactive-experiments).

From the repository root, with the `../clojurenative` checkout:

```sh
devenv shell
examples/7guis/run                       # list the runnable namespaces
examples/7guis/run handles.cells
examples/7guis/run mounted.crud
examples/7guis/run checks                # routine regression checks, offscreen
examples/7guis/run checks-all            # exhaustive, offscreen
QT_QPA_PLATFORM=offscreen examples/7guis/run checks.flight-async  # one affected feature
```

Use `checks` during everyday development. It starts four namespaces: `domain-check` for conversion, booking, timer and CRUD rules; `cells-check` for formula propagation and history; `crud` for real Qt model/selection updates across three implementations; and `circles` for mouse input, dialog lifetime and undo. Add the specific namespace for the feature being changed. Use `checks-all` before releases or after cross-cutting changes: it discovers every runnable check, including seeded traces, async isolation, live revisions and negative controls. New experimental checks join that suite automatically, not the routine one.

The local runner uses JIT and adds this directory to the module path. It doesn't change the repository's `./run` AOT or `./dev` nREPL launchers. The first start of each namespace compiles for some seconds.

| Directory | Contents |
|---|---|
| [`domain/`](domain) | Task semantics without Qt: conversion, date validation, timer arithmetic, filtering, undo history, formula parsing and propagation. Both approaches use it, so their differences are wiring only. |
| [`handles/`](handles) | Imperative: `qt/make` (or `ui/build` once for a static layout), `qt/on!`, `qt/set!`. Widgets, or an atom beside them, hold state; handlers write whichever widgets change. |
| [`mounted/`](mounted) | Reconciled: one atom per window, a view function of it, `ui/mount! … {:watch [state]}`. Handlers only update the atom. |
| [`reactive/`](reactive) | One experiment per task, each a variation of a named baseline rather than a shared library. Timer and CRUD vary `mounted/`; Circle Drawer and Cells vary `handles/` and reuse its widgets; Flight sits between the two. See [Reactive experiments](#reactive-experiments). |
| [`pull/`](pull) | [`pull.cells`](pull/cells.jank): Cells over a table model whose `data()` demands values, so only what Qt paints is evaluated (#2 step 3, #4). See [Pull Cells](#task-notes). |
| [`search/`](search) | Search as you type (beads `cljn-qt-cpl.1`, outside 7GUIs): three wirings of one [`domain.search`](domain/search.jank) over a simulated native dictionary. See [Search as you type](#task-notes). |
| [`replay/`](replay) | Read-only replay viewer (beads `cljn-qt-cpl.4`): a fault's trace replayed before and after its fix, the first changed observation and filters. See [Read-only replay pilot](#read-only-replay-pilot). |
| [`live/`](live) | [`live.timer`](live/timer.jank): a live-revision host for the mounted Timer, with revisions in [`live/timer/`](live/timer) (#6). |
| [`support/`](support) | Effects shared across styles, so no style imports another: the steady clock used by every Timer, the owned [effect runner](support/effects.jank) and the example-local [table model](support/table_model.jank). Also the seeded command generator and trace shrinking used by the trace checks. |
| [`bench/`](bench) | Measurements run by hand, not checks: [`bench.cells`](bench/cells.jank) times and counts a full-sheet Cells edit. |
| [`checks/`](checks) | Offscreen checks. [`checks.user`](checks/user.jank) types, clicks, drags, sends mouse and key events, runs timed steps and attaches a fatal `QAbstractItemModelTester` to a model. Each GUI check runs the same steps against every approach, plus the steps that distinguish a reactive experiment. [`checks.crud-trace`](checks/crud_trace.jank) replays seeded command traces against a pure oracle. [`checks.circles-commands`](checks/circles_commands.jank) does the same for Circle Drawer's undoable commands, and [`checks.temperature-laws`](checks/temperature_laws.jank) checks conversion laws without Qt. |

## Implementation handoff

[#1](../../docs/github-issues/1.md) and steps 1–2 of [#2](../../docs/github-issues/2.md) are done: see [CRUD traces](#task-notes) and [Cells oracle](#task-notes). The pull-based Cells variant (#2 step 3) is a separate decision. It needs a table model, which is [#4](../../docs/github-issues/4.md). [#9](../../docs/github-issues/9.md) is done: see [Circle drag](#task-notes). The continuous-with-undo-on-cancel comparison is done too: see [Continuous drag vs end-only](#task-notes). Its Shift-constrained drag, drag-lock substitution and stock-widget event filter remain optional change scenarios. [#3](../../docs/github-issues/3.md) is done: see [Owned effects](#task-notes). The "no render triggers a render" count is done (see [No render triggers a render](#task-notes)); so is the animation consumer (see [Invalid-date fade](#task-notes)). The two follow-ups from the issue comments are done too: cancellation isolation with real `task/start!` workers (see [Cancellation isolation with real tasks](#task-notes)) and handler-cost counts (see [Handler cost on high-frequency input](#task-notes)). This doesn't settle the effect question as a whole: the runner stays example-local, native work isn't stopped early, and the event bridge's per-event cost is recorded rather than fixed. [#4](../../docs/github-issues/4.md) question 1 is done: `model/move!` is in the library, and CRUD is sorted and uses moves (see [Sorted CRUD](#task-notes)). Questions 2–3 and #2 step 3 are done example-local: see [Pull Cells](#task-notes). The one-current-value baseline is measured against the four-entry memo: see [Four memo entries or one current value?](#task-notes). Promoting the table model is left to a second user. [#5](../../docs/github-issues/5.md) is done for the resize dialog: see [Resize](#task-notes). Quiet writes and provenance differ observably, while priority fudging showed no effect on this planner. The agenda (stage 2) is done too. [#10](../../docs/github-issues/10.md) is done: see [Switch](#task-notes). [#6](../../docs/github-issues/6.md)'s pilot passes: see [Live revision pilot](#task-notes), including a ClojureNative var-reversion hazard. Migrated copies are now checked against application properties before the swap (see [Properties before the swap](#task-notes)). The issue order is exhausted. [`support.trace`](support/trace.jank) has the seeded generator and shrinking for command traces. #1's follow-ups are done: [Circle Drawer command properties](#task-notes) (now with restoration after undo/redo sequences), [Temperature laws](#task-notes), and a recorded decision against one [multi-channel trace format](#task-notes), reassessed after the #6 and #9 traces. Interrupts as random insertions and `preserves` are done too: see [Interrupts and `preserves`](#task-notes). Close/reopen stays a scripted step.

**Task tracking moved to beads** (`bd ready`, `bd list --all`) on 2026-12-13. The GitHub issues #1–#10 are closed, and their full text is archived in [`docs/github-issues/`](../../docs/github-issues/README.md); "#N" in this README refers to those files. Open work: the supplemental examples epic (from [the suggestion](../experimental/suggested-supplemental-examples-for-7guis.md); search as you type is done, see [Search as you type](#task-notes)), a QuickPlan planner that might show Liland's flip (former #5), and optional change scenarios; parked items (former #7) are deferred beads with their gates. The var-reversion hazard stays a local draft ([issue 6](../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var)); nothing is reported upstream. [Reviewed order and scope](research-proposal.md#suggested-order) and [tracker #8](../../docs/github-issues/8.md) give the later acceptance criteria; #7 is parked. [Reactive reading](reactive-reading.md) explains the experiments already built. The [first](research-proposal.md) and [second](research-proposal-2.md) proposals preserve alternatives and review decisions; their original recommendations are not additional backlog items. [Literature](literature.md) is the evidence record.

## Task notes

**Counter.** `handles/` writes the field in the click handler. `mounted/` only increments; three clicks before a render yield `3` in **one** render because each occurrence is folded into the atom. A boolean or "latest event" signal would miss clicks. This is REScala's `fold` over an event.

**Temperature Converter: who owns the text?** In `handles/`, Qt owns both strings. A `:text-edited` handler converts valid input and sets **only the other field**. It doesn't listen to `:text-changed`: a programmatic write must not become a fresh edit and round-trip the user's `100.00` to `100`. In `mounted/`, an edit updates one atom containing both strings. [`domain.temperature/edit`](domain/temperature.jank) keeps incomplete text such as `-`, and the other field retains its last good value. Converted values show up to six decimals without trailing zeros: one decimal turned 0.01 °C into `32` °F and back into `0`, while six keep `0.01` and hide floating-point noise.

**Flight Booker.** `handles/` has no state outside the widgets. A `refresh!` reads the three inputs back into a domain map and reapplies `flight/status`. Every signal path must remember to call it. `mounted/` derives `:enabled` and the invalid style in the view, so it cannot forget one. The view can't describe combo items, so both add them once through `native/with`.

**Timer.** A `QTimer` timeout is a wakeup, not a measured interval. All versions sample `std::chrono::steady_clock` (not `jank.runtime.current_time`, which is the adjustable system clock on libstdc++), so the gauge stays correct under a busy event loop. (Compilation delayed the first tick by over 3 s in the check.) The timer is parented to the window, so destroying the window stops it. In `mounted/` the timer is an effect *beside* the view, not a node in it: a `QTimer` child in a layout description would not mean anything.

**CRUD.** The selection is a person id, not a row index. The check uses two people with the same surname under a filter to catch row/id confusion. Filtering the selected person away clears the selection, so Update/Delete can't act on an invisible row. `handles/` lays out once with `ui/build`, then refills a `QListWidget`. Repopulating needs `blockSignals`, or Qt's own `currentRowChanged` reads as a user selection. `mounted/` uses a `QListView` and `cljn-qt.model`. So the two CRUD versions differ in more than one factor (widget kind as well as style); `reactive.crud` against `mounted.crud` is the comparison that changes one thing. Item views are not reconciled children, so an atom watch resets the model and restores the current row. A `syncing` flag separates that from a user selection: the same issue, in a different place.

**CRUD traces** ([`checks.crud-trace`](checks/crud_trace.jank)). A trace is a scripted prefix plus 40 seeded create/update/delete/filter/select commands. `select` names a record id, resolved to its visible row when replayed. The prefix covers duplicate surnames, deleting the row before the selection, selecting a deleted record and a surname edit that leaves the filter. After **each** command, all three GUIs are compared with an oracle built from `domain.crud` alone, not with each other. The comparison covers visible rows, current row, form text, and Update/Delete enabled iff a visible record is selected. A command the GUI offers no way to do (unlisted record, disabled button) counts as *blocked*. The oracle must predict the block, and the GUI must not act on another record instead. The two model-backed lists run under a fatal `QAbstractItemModelTester`. Their notifications must cover each projection change, and redundant valid notifications are counted separately (0 in the fixed seeds). On a failure the check prints the seed, step and diff, and a trace shortened by dropping single commands. Before acceptance, a wrong-row `changed!` was injected into `reactive.crud`. It failed at seed 1, step 3 and shrank to *create, select, update*. A remove without notifications failed `checks.crud`, and a removal announced for one row while two left aborted under the tester (exit 134). The check also verifies that two mutants, one dropping notifications and one notifying the wrong row, are caught. An update to a person outside the filter can't be selected through the GUI, so the row-diff fixture checks that it emits nothing. The tester isn't attached to `handles/`' `QListWidget`: its internal model emits `modelReset` from its own destructor, and the tester crashes probing it.

**Temperature laws** (#1, [`checks.temperature-laws`](checks/temperature_laws.jank)). These are lens-style laws on `domain.temperature`'s pure functions; there is no new API. Seeded doubles and decimal texts are written without going through floats.

What holds:
- `parse (fmt x)` is within 5e-7 of x.
- `fmt` is canonical: formatting a parsed formatted value changes nothing.
- Celsius text with up to six decimals survives C → F → C exactly.

What doesn't hold:
- F → C → F holds only within 1e-6, one unit of the last decimal, even for whole numbers. Rounding Celsius to six decimals errs by up to 0.5e-6, and × 1.8 makes that up to 0.9e-6 °F. For example, 4425 °F → 2440.555556 °C → 4425.000001 °F; 895 of 2000 sampled whole numbers are inexact.
- `fmt (parse s) = s` doesn't hold, by design. `"100.0"`, `"1e2"`, `" 5"`, `"+5"`, `"007"`, `"-0"`, values below 5e-7 and more than six decimals all come back canonical. A table in the check records each case. That's why the GUIs write only the other field: the typed `"100.0"` is kept until the user edits the other field, and the check shows that step too.

Four mutants are caught: one decimal, trailing zeros kept, `"-0"`, and a conversion biased by 1e-6.

**Circle Drawer command properties** (#1, Interacto; [`checks.circles-commands`](checks/circles_commands.jank)). Can-do, cannot-do, do, undo and redo are checked as laws at every state of a scripted prefix plus 8 seeded 40-command suffixes. The generator favours more commands inside a drag or a preview: 156 states are mid-drag and 76 mid-preview. The laws are:
- **Blocked:** while busy, undo and redo are not offered and change nothing.
- **Cannot-do:** with an empty past or future, undo or redo changes nothing.
- **Can-do:** an offered undo moves present to future.
- **Undo/redo:** redo after undo, and undo after redo, restore the committed state. From any idle state, undoing as far as offered walks the past back entry by entry, and redoing as far as offered returns to the same history. A bounded undo stack (Undo still offered after three steps but doing nothing) passes every one-step law and is caught only by this sequence law, at the fourth undo.
- **Cancel:** Escape or leaving the canvas mid-drag shows exactly the recorded circles again and leaves past, present and future unchanged (added with the [continuous drag](#task-notes)).
- **Do:** only a press on empty space, a drag's release or the dialog's close may commit. A commit adds exactly one entry and clears redo, and undo right after it restores the previous state. Any other command leaves history alone, so there are no empty entries and no entry per slider move.

The same traces are replayed through `handles.circles` and `reactive.circles` with mouse, Escape, leave, menu, slider and button input. After each command the GUI is compared with the oracle: committed circles, preview, drag, Undo/Redo enabled and dialog presence. A disabled button, a menu that doesn't open, and a slider or close without a dialog are *blocked* outcomes the oracle must predict. Each system runs in both drag modes, over the 9 traces and the same 9 with interrupts inserted. Per system, 1146 commands were done and 236 blocked, including 54 undo/redo attempts refused mid-drag and 54 mid-preview.

The check found a bug in `handles.circles`: Undo stayed enabled while the dialog was open but not yet moved, because `refresh!` ran only on the first slider move. The domain still refused the undo. It is fixed. Six mutants are caught, each with its shrunk trace:
- undo offered while busy, shrunk to *press, press on it, hover*;
- a commit that keeps redo;
- a commit per slider move;
- undo that forgets redo;
- an entry for a zero-length drag;
- undo bounded to three steps (sequence law only);
- Escape committing an open preview (the interrupt law; see below).

**Interrupts and `preserves`** (#1, ChimpCheck's `*>>` and `G preserves P`). [`support.trace`](support/trace.jank) gains two small functions:
- `interrupt` inserts seeded interrupts into a trace after about one command in four, keeping the commands in order;
- `preserves` tests `G preserves P` at one state and returns a failure value, so it composes with the other laws.

**Circle Drawer.**
- **The interrupt law:** Escape and leave must preserve the recorded history in every state, not just mid-drag. They may end an interaction, never commit one.
- **The interrupted traces:** the 9 traces also run with Escape or leave inserted (148 more commands, 20 of them Escapes with the dialog open). They go through the laws, the drag-mode comparison and all four GUI systems.
- **Mutant:** Escape with the dialog open commits the previewed diameter. The uninterrupted generator never sends Escape there, so the replayed GUI traces miss it; injected into `handles.circles`, only an interrupted trace catches it, at the inserted Escape. In the domain, the interrupt law tries both interrupts at every state, so it catches the mutant even on the plain prefix, shrunk to *press, open, preview, undo*.
- **Shrinking:** a continuous leave that keeps the move is now caught earlier by the same law, shrunk to four commands.

**Switch** ([`checks.switch`](checks/switch.jank), #10). `preserves` runs over a seeded 40-event run. P is "A's count", and the table gives the number of states where it breaks:

| G | reset | pause | history |
|---|---|---|---|
| switch out and back | 6 | 0 | 0 |
| switch out, 5 clicks, switch back (Czaplicki) | 6 | 0 | 14 |

This restates the policies as properties: only pause preserves the count across Czaplicki's script, and history preserves it only if nothing happens while the counter is hidden.

**Not generalized.**
- **Close/reopen** isn't an inserted interrupt. A fresh window starts from a new history, so "preserves" would only state that nothing persists. Window destruction is covered where it matters, in the effect checks.
- **#6 (reload)** keeps its explicit before/after comparison. It compares several observables at once (revision, state, widgets, text and ticker), and `preserves` would add nothing there.

**One trace format across checks? No** (#1, the multi-channel trace from the second proposal). The CRUD and Circle Drawer traces are vectors of domain commands folded by a task's `step`, and so are the others:
- Timer replay uses `[at kind value]` through `reactive.timer/step`.
- Async Flight completions are ordinary commands (`[:booked n message]`) through `reactive.flight-async/step`, and the command log replays through a fresh window.
- Live revisions and destruction are single actions between steps (`upgrade!`, `unmount!`), each followed by asserts that only that check needs.

So the format is already shared: a vector whose first element names the channel. A common interpreter would still need task-specific dispatch per channel, plus the driving that differs per check: real `qt/later!` delays for replies, a fake clock for Timer, `drain_deletes` after destruction. It would replace a `case` with a map without removing code, so the traces stay task-specific. `support.trace` keeps the parts that are actually duplicated: the seeded generator (eight checks, now including `checks.live-timer`'s seeded Timer states) and shrinking. Reassessed after #9 and #6 added traces: the replay loops that remain are `checks.crud-trace`, `checks.circles-commands` (oracle vs GUI), `checks.cells-oracle` and `checks.cells-pull` (two sheets vs `recompute-all`). Each compares different things after each step: visible rows and notifications, history and enablement, values and refused cycles. Folding them into one interpreter would share only the `loop` header (about three lines each), so the decision stands. Bounded `dt` now arises in `checks.live-timer`, whose generator picks `dt` from 0.0567–2.5 s and feeds it straight to `domain.timer/tick`; it needed no trace type.

**Circle Drawer** (`handles/` and `reactive/`). The canvas is a `cljn-qt.paint` widget. Input arrives through `qt/on-event!`, the menu is a native `QMenu`, and the diameter dialog is built with `ui/build`. Undo comes from persistent data: [`domain.circles`](domain/circles.jank) keeps the history as a vector of circle vectors. The dialog previews a diameter outside the history and commits once when it closes. The check drags the slider twice and requires a single undo to restore the original circle. Undo and Redo are disabled while a preview is open. The selection is derived from the last pointer position, so leaving the canvas, undo and redo can't leave a removed or distant circle gray. The paint API has no ellipse or fill command, so circles are 48-segment polylines and the selection fill is a thick ring.

**Optional Shift-drag scenario** (`reactive.shift-drag`, `checks.shift-drag`, `cljn-qt-8a1`). Can a modifier change mid-gesture without another undo implementation? The variant turns a Shift mouse move into an axis-constrained hover, relative to the original press, horizontal on ties. Releasing Shift restores free movement on the next move. Both execution modes use their existing release/cancel/undo paths. The trace checks off-centre grabs, axis switching and modifier release. The other optional scenarios remain gated on a specific question or second consumer.

**Circle drag** (#9, Kiss's own viscosity test). A left press on a circle starts a drag, kept outside the history like the diameter preview (`domain.circles` `press`, `hover`, `release`, `cancel-drag`). The release commits it as one undo step. A press and release without a move adds nothing, and Escape or leaving the canvas restores the position. A press on empty space adds a circle as before. A drag can't start there, so moving before the release leaves the new circle in place. Undo, Redo and the context menu are refused during a drag (`menu-target`). The diameter dialog also refuses to start while a drag is in progress. The decisions live in the domain, so both GUIs make them identically. `reactive.circles` replays the gesture as `:press`/`:hover`/`:release`/`:cancel` commands without Qt, and [`checks.circles`](checks/circles.jank) sends the same mouse and key events to both GUIs. The canvas takes click focus so it receives Escape. Before this change, a press inside a circle did nothing. It is now a zero-length drag with the same result.

**Continuous drag vs end-only** (#9, Interacto's two execution modes; `domain.circles`, [`checks.circles-commands`](checks/circles_commands.jank), [`checks.circles`](checks/circles.jank)). End-only stays the default. A history started from `c/continuous` (`:drag-mode :continuous`) runs drags the other way:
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

**Owned effects** (#3, [`support.effects`](support/effects.jank)). A window derives the effects it wants from its state as `{key spec}`, as an Elm subscription is a function of the model. The runner diffs that map after each change: it starts new keys, restarts changed specs and stops removed ones. Every effect is keyed `[owner key]`. When the owner is destroyed, the runner stops its effects through `qt/forget-hooks`. A completion is delivered only while its effect is current and its owner is alive; otherwise it is dropped and counted. Three consumers use it:

- `reactive.timer`: `{:ticker {:kind :timer ...}}` while `elapsed < duration`, so the `QTimer` exists only while the gauge isn't full. It replaces the timer code that sat beside `ui/mount!`.
- `reactive.circles`: `{:dialog {:kind :adjust-dialog :circle c}}` while a diameter is previewed, so the pure trace covers the dialog's lifetime too. The handler for *Adjust* now only sends `[:adjust]`. Stopping the dialog without closing it (window destroyed) sends no `:finish`, so nothing is committed.
- [`reactive.flight-async`](reactive/flight_async.jank) (new): Book starts a simulated 400 ms request. The states are `:idle → :requesting n → :booked | :failed`, following Fowler's separate states. A completion carries its request number and is applied only to the current request. A second click while requesting is **refused** (the button is disabled, and `step` ignores `[:book]`), not queued. Editing a date abandons the request.

The booking is an *external* effect: its spec has `:external [:book session n]`, and the runner records that id in a journal and doesn't start it again. Timers and dialogs are replayable and are simply re-derived. Replaying a window's command log (which holds the replies as commands) through a fresh window that shares the journal rebuilds the same state and sends no request. The same holds through a `step` redefined with `with-redefs`. This is at most once per journal, not distributed exactly-once. The session in the id came from a failing check: two windows on one journal both produced `[:book 1]`, and the second request was skipped.

[`checks.flight-async`](checks/flight_async.jank) covers the named interleavings from the issue. An old reply after a newer request or an edit is ignored, both in `step` and live, and is counted as dropped. Closing the window before the reply suppresses delivery. Two windows booking at once on one runner, with one closed: the other completes, the closed one receives nothing, and the runner counts one delivery and one drop. The service's reply still arrives, because a sent request can't be recalled; only its delivery is suppressed. `checks.timer` requires the ticker to be absent while the gauge is full and present after raising the duration, and no tick after the window closes. `checks.circles` requires one dialog across two slider moves, and that destroying the window with the dialog open stops it and commits nothing. Injected bugs: delivering regardless of owner and token, ignoring the journal, disabling the owner hook, and a ticker that always runs. Each failed the matching check.

**Did it reduce code?** No, it moved code. `git diff --numstat`: `reactive.timer` +15/−7, `reactive.circles` +31/−7 (docstrings included); the runner is 98 non-blank lines and `reactive.flight-async` 87. What it bought is checkable lifetime: whether a timer runs or a dialog is open is a function of state, and owner death and stale completions are handled in one place instead of in each handler. This is not yet a case for a cljn-qt API (finding 5). `cljn-qt.task` already covers owner cancellation for background work. The runner's other parts (spec diffing, the journal) would need a user outside these examples first. A real async booking would use `task/start!` with `:owner`, and its `:on-done` would call `deliver!`. The simulated one uses a delayed `qt/later!`, so stale completions are tested without threads.

Writing these checks surfaced a library bug, now fixed in `kernel.hpp`. `qt/later!` with a delay used `QTimer::singleShot`, whose timer is a child of the event dispatcher. If one was still pending, or not yet deleted, when the loop stopped, Qt destroyed it in thread cleanup at exit, after the JIT code of its slot was gone: a segfault after a passing check. Delayed jobs now use an unparented single-shot `QTimer` that deletes itself after firing. One still pending at exit is leaked, not destroyed.

**Sorted CRUD** (#4, question 1). The list is now sorted by `"Surname, Name"` ignoring case, with the id as tie-break (`domain.crud/sort-key`), so a surname edit can move a row. The task statement doesn't specify an order. `cljn-qt.model` gained `move!`, a wrapper for `beginMoveRows`/`endMoveRows` (`widget.hpp`, `model.jank`, tested in `model_test` with a `QListView` whose current row follows the moved row). `reactive.crud/update-rows!` works in three passes. It removes people who left. It then moves survivors out of order, keeping a longest increasing run in place, which is the fewest moves possible. Finally it inserts newcomers and announces changed rows. It no longer resets the model in any case. In the check, renaming the selected Tisch to Adler emits `[:move 2 0] [:change 0 0]` and keeps Roman current and Delete enabled. `mounted.crud` still resets, so there the selection is restored by id rather than kept by the view.

The trace oracle now replays each notification (insert, remove, move, change) on the old row ids and requires the result to match the new ids, with every changed survivor marked. Before, it only checked that some insert or remove was present. The prefix ends with a surname edit that moves the row. Over the 8 seeds, `reactive` emitted 13 moves and no reset. A third mutant, which reorders while announcing only changes, is caught and shrinks to *select, update*. An injected off-by-one in the move destination failed at seed 1 and shrank to four commands. Sorting changed which row the prefix's update hits, so the prefix now selects Max (row 1 under the filter) instead of Erika.

**Cells** (`handles.cells` and `reactive.cells`). A `QTableWidget` shows values. Double-click swaps in the formula and opens Qt's editor; Escape restores the value through the delegate's `closeEditor`. On commit, [`domain.cells/edit`](domain/cells.jank) rewires dependencies and returns the cells whose values changed. Only those cells are rewritten, with signals blocked. The domain check shows that its breadth-first propagation is **not glitch-free**: in a diamond, one cell is evaluated twice and sees an old input once. That intermediate value never reaches Qt, because the table receives only the final sheet.

**Cells oracle** ([`checks.cells-oracle`](checks/cells_oracle.jank)). A formula is parsed once when edited and stored under `:parsed`; propagation evaluates the stored expression. `domain.cells/recompute-all` evaluates a whole sheet from formulas alone in dependency order. Forty seeded sequences of 30 edits run in a 3×3 corner, so references, ranges, cycles, errors and `mod`/`div` by zero are frequent. After each edit, `edit` and `edit-ordered` must hold the recomputed values, and `:changed` must be exactly the cells whose value changed. Which cell of a cycle shows `#cycle` depends on edit order. The oracle therefore takes the refused cells from the sheet and requires each one to close a cycle under the formulas in force, and no cycle to remain without a refused cell. The oracle found a real bug: a refused formula stayed refused after its cycle was broken, so `A0 = B0`, `B0 = A0`, `A0 = 5` left B0 as `#cycle` until it was edited again. An edit now rewires refused cells whose cycle it broke. An injected bug that skips cells with two inputs in `edit-ordered` failed at seed 2 and shrank to four edits. Over the 1200 seeded edits, `edit` evaluated 1847 cells in total, while the sheets held 7554 non-empty cells summed over edits. [Bock et al.](literature.md)' minimal cost is that evaluation count, since the formulas have no `IF`.

Full-sheet edit ([`bench.cells`](bench/cells.jank), JIT, best of three; 26×100 formula chains from A0, so all 2600 cells change):

| | Parses per edit | `edit` | `edit-ordered` |
|---|---|---|---|
| Before (re-parse on evaluation) | 2600 | 141 ms | 154 ms |
| After (`:parsed`) | 1 | 36–41 ms | 39–42 ms |
| `recompute-all` (parses every cell) | 2600 | 173–177 ms | |

Parsing all 2599 formulas alone takes about 111 ms (pull numbers are under [Pull Cells](#task-notes)). With parsing removed, the two propagation orders are within noise of each other on this chain sheet. A push/pull timing would now compare evaluation strategies rather than parse caching.

**Pull Cells** (#2 step 3 and #4 questions 2–3, [`pull.cells`](pull/cells.jank), [`domain.cells-pull`](domain/cells_pull.jank)). An edit rewires the dependency graph and marks the edited cell and its transitive users dirty, but evaluates nothing. A read evaluates the requested cell's dirty inputs first, depth first, with an explicit stack for the 2600-cell chain. The graph and cycle refusal reuse `domain.cells` (`rewire`, now public, and `breaks-free`), so refusals match the push versions. Each cell keeps a memo of up to four results, keyed by formula and input values, following Adapton. A dirty cell whose inputs match the newest entry is *verified* (an early cutoff), one matching an older entry is a *historical* hit, and anything else is *evaluated*.

The GUI is a `QTableView` over [`support.table-model`](support/table_model.jank), an example-local `QAbstractTableModel` in `cpp/raw`, registered with `jqt::register_class` so `qt/make` creates it. It runs under the fatal model tester. `data()` returns the value for `Qt::DisplayRole` and the formula for `Qt::EditRole`, so the editor opens on the formula and Escape needs no restore. This removes `handles.cells`' item swapping, its `closeEditor` hook and its C++ item accessors. After an edit, `dataChanged` covers the bounding box of the dirty cells, and Qt reads back only those it shows.

Checks: [`checks.cells-pull`](checks/cells_pull.jank) runs the 40 seeded oracle traces twice, once demanding a seeded subset of cells after each edit (so dirty cells accumulate) and once demanding every cell. Values and refused cells must match `recompute-all`. It also checks Adapton's three patterns. *Sharing*: after editing A0, a diamond's cells are evaluated once each. *Switching*: an input with only an undemanded dependent costs no evaluation until it is read. *History*: demand C0, edit A0, demand C1, revert A0, and C0 comes from its memo. With `memo-size` 1 the history case fails, as the issue predicted a one-value cache would. Shallow dirty marking (direct users only) is caught. So is a memo that ignores input values, injected by hand. [`checks.cells-view`](checks/cells_view.jank) drives the real editor (formula on open, Escape, Return, a diamond, a cycle and its recovery) and records Qt's access pattern. A paint of the 640×420 window reads the display role of **78 cells**, of 2600, and no edit role. With Z99 reading A0 but scrolled out of view, editing A0 evaluates nothing for Z99. Scrolling to it evaluates it once.

[`bench.cells`](bench/cells.jank), same chain sheet, JIT, best of three:

| | Evaluated | Time |
|---|---|---|
| push `edit` A0 | 2600 | 37 ms |
| pull edit A0 (mark 2600 dirty) | 0 | 5 ms |
| pull, then read a 78-cell viewport | 78 | 1 ms |
| pull, then read Z99 (needs 125 cells) | 125 | 2 ms |
| pull, edit then revert, read Z99 | 0 (125 historical) | 1 ms |

On this sheet, pull does far less work per edit because most dependents are never shown. The cost moves to reads: `data()` runs inside Qt's paint, and an evaluation error or a slow formula would surface there. A sheet whose every cell is visible would make pull pay the same evaluations as push, plus the dirty walk.

**Four memo entries or one current value?** (#2, libpqq's "separate demand, sharing and history"; [`bench.cells-memo`](bench/cells_memo.jank)). The baseline is one current value per cell, libpqq's `Cached<T>`. `domain.cells-pull` now takes the memo size from the state (`with-memo-size`), so both configurations run on the same sheets, demands and edits.

Correctness: `checks.cells-pull` runs every check in both configurations, and both pass:
- the 40 seeded traces against `recompute-all`, demanding a subset and then everything;
- sharing (the diamond), switching (the hidden dependent), early cutoff, cycle recovery and the 2600-cell chain.

History is asserted as an expected difference, not a failure:
- **Demand A, B, then A again across edits:** C0 is *verified* in both configurations. Its single entry survives an edit it wasn't read at. The difference is the edited cell A0, which is *historical* with four entries and *evaluated* with one.
- **The same cell demanded at both revisions:** one entry evaluates C0 again, where four entries reuse it.

So a one-value cache does reuse values across a revert, as long as the cell wasn't demanded at the intermediate revision.

Measurements, from 25 timed runs per configuration after a warm-up, repeated three times. Each workload starts from the same fully demanded state, and every final value is checked against `recompute-all`. Counts are exact. A time difference counts only when the interquartile ranges don't overlap: occasional runs of 5–10× the median make min–max ranges overlap everywhere.

| Workload | Evaluated (4 / 1) | Historical (4 / 1) | Median ms, 4 entries | Median ms, 1 entry | Verdict over 3 runs |
|---|---|---|---|---|---|
| chain: edit A0, read Z99 | 125 / 125 | 0 / 0 | 11.4–14.1 | 9.0–12.5 | noise 3/3 |
| viewport: edit A0, read 78 shown | 78 / 78 | 0 / 0 | 7.7–10.4 | 7.9–9.6 | 1 slower once, noise 2/3 |
| diamonds: edit A0, read 25 joins | 76 / 76 | 0 / 0 | 1.27–1.41 | 1.15–1.37 | 1 faster 2/3 (~8 %), noise 1/3 |
| edit then revert, read Z99 each time | 125 / 250 | 125 / 0 | 15.1–21.9 | 20.7–22.0 | noise 3/3 |
| edit-revert ×5 | 125 / 1250 | 1125 / 0 | 100–110 | 108–110 | noise 3/3 |
| non-reverting edits ×5 | 1250 / 1250 | 0 / 0 | 111–117 | 112–115 | noise 3/3 |
| read Z99 after a revert (read only) | 0 / 125 | 125 / 0 | 1.35–1.44 | 1.87–2.18 | 1 slower 3/3 (~1.4×) |
| read Z99 after a fresh edit (read only) | 125 / 125 | 0 / 0 | 1.98–2.06 | 1.86–1.97 | 1 faster once (~10 %), noise 2/3 |

Verifications were 0 in every workload: on this chain, every edit changes every downstream value, so early cutoff never fires. Four entries hold up to 2975 memo entries against 2600.

**Decision: keep four entries, without claiming a measured speed-up.** Historical reuse is real and exact in the counts: edit-revert ×5 evaluates 125 cells instead of 1250. Isolated, a reverted read costs about 1.4× more with one entry, every time. But on every whole workload the evaluations it saves are within noise: these formulas are one `add`, so an evaluation costs roughly what a memo lookup costs. One entry is slightly faster on reads that can't hit history (diamonds, fresh reads). That's a lookup over fewer entries, and smaller than the history gain. Neither result calls for tuning.

What decides it is the cost of the code. One entry would remove only the historical branch of `settle` and one stat. Correctness doesn't depend on the size, and the size is now a state value, so changing it is one argument. A sheet with expensive formulas would favour four entries; this one doesn't show that. The cache size isn't exposed in `pull.cells`.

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

**Switch: reset, pause, history** (#10; [`domain.switch`](domain/switch.jank), [`mounted.switch`](mounted/switch.jank), [`handles.switch`](handles/switch.jank)). Czaplicki's script is: five clicks, switch counter A out, five more clicks, switch it back. The answer is 0, 5 or 10, depending only on where the count lives and who receives clicks. That choice is one pure step function with a policy, named after Winograd-Cort & Hudak:
- **reset** (0): the count is discarded on switch-out;
- **pause** (5): non-interfering choice; the hidden counter keeps its count and receives nothing;
- **history** (10): the switched-out branch keeps running; every counter counts every click.

The mounted version is the same view for all three; only the atom's policy differs. Hiding a counter removes its node, and [`checks.switch`](checks/switch.jank) asserts that its widgets are destroyed under every policy, so no answer relies on a hidden live widget. Keeping A as an invisible widget instead is caught. `handles.switch` keeps the count in the counter's own `QLabel`, so switching destroys it and the answer is 0 with no reset code. Widget-owned state *is* reset. Pause and history would need the count moved out of the widget, at which point it becomes the mounted design.

Memory (Czaplicki, Krishnaswami): history keeps one number per counter, so 10 000 clicks still leave two numbers. Asking "which clicks" would need a log, O(clicks). *Duplicate* (Winograd-Cort & Hudak's example) copies A's count into a new counter C. After that the two diverge, with no new mechanism, because state is a value outside the view. It is checked in the domain only. Making pause deliver clicks to hidden counters is caught.

**Live revision pilot** (#6; [`live.timer`](live/timer.jank), revisions in [`live/timer/`](live/timer), [`checks.live-timer`](checks/live_timer.jank)). The mounted Timer is split into a host and revisions. The host keeps, in `defonce` atoms, plain-data state, the *symbol* of the revision namespace in charge, and the window, mount and `QTimer`. The view and the ticker resolve the revision's var on every call, so after an upgrade no old fn value stays reachable. Each revision provides `view`, `tick`, `valid?` and `migrate`. `upgrade!` loads the revision, migrates a copy of the live state, rejects it if it contains a fn or fails `valid?`, and only then swaps state and revision together on the GUI thread. Ticks are timer callbacks, not queued events, so nothing crosses a swap; that pending-event policy is "none to handle". While the timer runs, the check moves through four revisions:
- **r2** adds a milliseconds label. The new label appears, existing widgets and the `QTimer` keep their identity, and elapsed keeps growing.
- **r-bad** puts a formatter fn in the state. It is refused with the path `[:format]`, and nothing changes.
- **r3-naive** renames the keys to milliseconds without converting. That is a by-name migration, so 3.7 s would become 3 ms. `valid?` (whole ms) refuses it.
- **r3** converts explicitly. The state is `{:elapsed-ms … :duration-ms …}`, ticking continues in ms, and the slider writes the new shape.

The check also caught both injected bugs: skipping the fn check, and an r3 migration that truncates instead of converting.

Metrics the check can measure: state and widget identity survival, ticker continuity, rejected upgrades with an unchanged revision, and the absence of fns in the state. It can't measure focus or scroll position (offscreen windows have no focus), or edit-to-visible latency. Revisions are separate namespaces loaded with `require`, not the same file reloaded, so a check can script them. `load` of a namespace-named module that starts with `in-ns` also redefines vars in place.

**Properties before the swap** (#6). `valid?` checks shape. It can't tell 3.7 s converted to 3700 ms from 3.7 s truncated to 3 ms, since both are whole milliseconds. A revision may now also provide `(properties before after)`, which compares the migrated copy with the live state it came from. `live.host/upgrade!` runs it after `valid?`, still on the copy and before the swap, and refuses with `{:rejected :property :failures …}`. The copy → migrate → check → swap order is unchanged, and there are no intermediate migration states.
- **Timer r3** uses `domain.timer` as the oracle for what the seconds state meant:
  - elapsed is the same time within 1 ms;
  - duration is the same slider position;
  - the timer is running after the swap exactly when it was before;
  - ticking commutes with the migration within 2 ms, including stopping at the duration. Ticks of 0, 0.1, 0.0567, 1 and 100 s are tried.
- **Seeded states:** r3's properties hold on 248 seeded `domain.timer` states (8 traces of 30 ticks, duration changes and resets; 22 states are stopped by a lowered duration).
- **Composite migration:** going r1 → r3 directly equals going r1 → r2 → r3. Neither passes through a renamed-but-unconverted state (Tesone et al.).
- **Controls that pass `valid?`:** each is refused by the property on the seeded states and on the running window. After the refusal the revision, state, widgets, shown text and running `QTimer` are unchanged.
  - **r3-coerced** renames and truncates, so 3.7 s becomes 3 ms. Caught by `:elapsed`.
  - **r3-slow-tick** migrates correctly, but its tick adds seconds to a millisecond count. Caught by `:tick`.
- **Circles r2:**
  - committed history and the shown circles are unchanged;
  - circle ids are not reissued;
  - #1's command laws hold at the migrated copy under r2's step. The laws moved from `checks.circles-commands` to [`support.circle-laws`](support/circle_laws.jank), so one copy serves both.

  Two controls pass `valid?` and are refused mid-drag, with the drag going on: a migration that restarts `:next-id`, and an undo that forgets redo.
- **Injected bugs, all caught:**
  - the host skipping properties (both checks);
  - properties compared against the copy instead of the live state (a native throw, now refused as `:properties-threw` rather than escaping the event loop);
  - a refusal that modifies the state;
  - r3's tick property removed.
- **Fixed on the way:** r1 and r3 `valid?` required elapsed ≤ duration. `domain.timer` keeps elapsed when the duration is lowered below it, so every upgrade while the timer was stopped that way was refused.

Not covered: the Kelvin and CRUD-column scenarios (Edwards' table), and focus or scroll survival. Properties are per revision, not generated, and a revision without `properties` is checked by shape alone. r2 (a view change) has none, since its state is unchanged.

**Reload during an interaction** ([`live.circles`](live/circles.jank), [`checks.live-circles`](checks/live_circles.jank)). `reactive.circles/open!` now accepts a history atom plus step and draw fns. The live host passes ones that resolve the revision on each call. The shared upgrade logic moved to [`live.host`](live/host.jank). The interaction policy is the revision's `migrate`: r2 cancels a drag or preview in progress and keeps past, present and future. Its `valid?` refuses any state with an interaction in progress, so a migration that keeps the drag is rejected on the copy, and the drag goes on under r1.
- **Mid-drag.** After the upgrade the circle is back at its pre-drag position and history is unchanged. The rest of the gesture (move, release) arrives under r2 and commits nothing.
- **Mid-dialog.** Dropping the preview stops the dialog effect, the dialog is destroyed, and the previewed diameter isn't committed. A slider value sent to the old dialog before its deferred deletion is counted as dropped by the effect runner, not delivered.

Two injected bugs were caught: a migration that commits the drag instead of cancelling it, and a runner that delivers stale commands.

**A ClojureNative reload hazard found while probing.** Redefining a var with `defn` (through `eval` or `load`) works for every caller that goes through the var. But a function value captured *before* the redefinition and never called is still a lazy `deferred_cpp_function`. When it is called for the first time, `realize` binds the var's root to *its* compiled code, so the var silently reverts to the old definition for everyone (`compiler+runtime/src/cpp/jank/runtime/obj/deferred_cpp_function.cpp`). Reproduced in five lines:
1. capture `old f`;
2. redefine `f`;
3. call through the var: v2;
4. call `old`: v1;
5. call through the var again: **v1**.

If `old` was called once before the redefinition, the var stays v2. This is another reason the host holds symbols rather than fn values. It would affect any library handler stored as a fn value (`qt/on!` with a fn) that first fires after a reload. It is drafted, with a Qt-free repro and a suggested fix, as [issue 6](../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var); it is kept as a local draft only.

**No render triggers a render** (#3 leftover, Willow's third check; [`checks.render-cascade`](checks/render_cascade.jank)). For each of the seven mounted examples, the check applies inputs one at a time (typing, clicks, a slider drag, combo and checkbox changes) and lets the event loop settle twice. An input may cause at most one render, and the second settle must cause none. This makes the mounted convention "render must not write state" testable, including the indirect case: a render's `setValue` emits a signal whose `:on` handler swaps the atom. All seven render once per input. Timer's Reset renders 0 times, because its `QTimer` is stopped for the check and elapsed is already 0. The unguarded resize dialog (`mounted.resize` with `guard?` false) is the negative control: 2, 3, 1 and 4 renders per input, so the check fails.

**Cancellation isolation with real tasks** (#3, Leijen §3.4; [`support.native-work`](support/native_work.jank), [`checks.task-isolation`](checks/task_isolation.jank)). The simulated booking above uses `qt/later!`. This check uses `cljn-qt.task/start!` with `:owner`.

The work is one C++ call that ignores cancellation. It blocks on a gate, then returns 42 or throws `std::runtime_error`. It runs in `start!`'s ClojureNative `future`, not on `QThreadPool`, because `docs/qt-api/threads.md` leaves the GC question there unverified. The gate makes the order deterministic.

Two owners, A and B, start work. A is cancelled either by destroying its window or by `task/cancel!`, at one of two moments:
- **While running:** both workers are still blocked. They are released afterwards and finish.
- **While queued:** A's worker has already returned and its delivery is waiting on a GUI thread that the check keeps busy.

All 8 combinations (success/error × destroy/`cancel!` × running/queued) pass:
- A receives no result and no error.
- A's `:on-finished` runs exactly once: `:cancelled` when cancelled while running, the worker's own `:done` or `:failed` when cancelled while queued, as documented.
- B receives its result or error, and its cleanup runs once.
- Both workers finish, so delivery is suppressed while the work itself is not stopped.

Controls run through the same scenario and are caught:
- **No owner check:** a plain `future` plus `later!` delivers to the dead owner, both on the success and the error path and when queued.
- **Missed cleanup.**
- **Duplicate cleanup:** cleanup is also called from the result callback.

Two injections into `cljn-qt.task` were caught and reverted: dropping the `silenced?` test in `deliver!` failed the queued cases, and delivering `:on-finished` twice failed every case.

This covers delivery and cleanup for one task per owner. Stopping native work early (a cancellation flag the C++ code reads) and many tasks per owner are not covered.

**Handler cost on high-frequency input** (#3, Willow; [`checks.handler-cost`](checks/handler_cost.jank)). Counts are taken by wrapping domain vars. Each var is called once first, because of [issue 6](../../docs/clojurenative-issues.md#6-calling-a-fn-value-captured-before-a-redefinition-reverts-the-var). Events are sent synchronously in one burst between two event-loop turns. Times are offscreen and JIT, from one machine and two runs.

| 1000 events | domain calls | paint requests | paints | renders | dispatch |
|---|---|---|---|---|---|
| Circle drag, `handles` | 1000 `hover`, 0 `nearest` | 1000 | 1 | – | 556–592 ms |
| Circle drag, `reactive` | 1000 `step` + `hover` | 1000 | 1 | – | 420–480 ms |
| Circle hover, `handles` | 1000 `hover` + 1000 `nearest` | 1000 | 1 | – | 295–318 ms |
| Circle hover, `reactive` | 1000 `step`, `hover`, `nearest` | 1000 | 1 | – | 432–463 ms |
| Timer wakeups, `reactive`, fake clock, one burst | 1000 `step` + `tick`, 1 `label` | – | – | 1 | 3–4 ms |
| Timer, real `QTimer` at 1 ms for 1 s, `handles` | ~1000 `tick` + `label` | – | – | – | – |
| same, `mounted` | ~1000 `tick` + `label` | – | – | ~1000 | – |
| same, `reactive` | ~1000 `step` + `tick` + `label` | – | – | ~1000 | – |

Where the time goes, for 1000 hover moves:

| | Time |
|---|---|
| Paint widget without a handler | 1 ms |
| A no-op `qt/on-event!` handler | 304–312 ms |
| `handles.circles` | 318–322 ms |
| The domain alone, same paths | 2–4 ms |

Building cljn-qt's event map accounts for about 280 of those ms; 120 of it is `kebab` on the event type name.

**Fixed in the library** (`cljn-qt-sas.4`). `qt/event-map` now caches the keyword per event type and per key name (`c/kebab-keyword`) and builds the map in one pass. The maps are unchanged (`smoke_test`, and equal to the old implementation on mouse, wheel, key, resize, bare and unknown events). One run after the change: a no-op handler takes 7 ms per 1000 hover moves, against 281 ms in the same session before. `handles.circles` hover dispatch takes 12 ms, against 311 ms. Drag dispatch is 292 ms (`handles`) and 131–165 ms (`reactive`). The tables above are the measurements from before the fix.

What this shows:
- **Domain work is per event and cheap.** A drag doesn't hit-test, because the dragged circle stays selected. A hover hit-tests the three circles once.
- **Painting is already coalesced by Qt.** 1000 `update()` requests give one paint. The control that draws inside the handler shows 1001 draws.
- **`mount!` coalesces renders per event-loop turn**, so a burst of 1000 Timer wakeups renders once and computes the label once. A real 1 ms `QTimer` puts every timeout in its own turn, so each tick renders. That is about 1000 renders a second, which this window keeps up with. The real timer runs at 100 ms.
- **The dominant per-event cost was the cljn-qt event bridge**, about 0.3 ms per event, not handlers or the domain. At a typical 1000 Hz mouse that's about 30 % of a core while moving. It was a library finding (finding 10), not a reason for example-level throttling, and is now fixed (see above).

So no throttling or coalescing was added, and no API: nothing measured here exceeds a frame budget because of handler or domain work.

**Invalid-date fade** (#3, the optional animation consumer; [`reactive.flight-fade`](reactive/flight_fade.jank), [`checks.flight-fade`](checks/flight_fade.jank)). This uses `mounted.flight`'s view with the invalid style removed. Each invalid date field gets an effect `{:kind :fade :field k}`, derived from state like Timer's ticker and Circle Drawer's dialog. The fade is a `QVariantAnimation` parented to the window; its value sets the field's background alpha. Stopping it, because the date became valid or the window closed, destroys the animation and clears the style.

With `(fade-kind :manual)` the animation isn't started. The check moves it through the writable `currentTime` (0, 150 and 300 ms give alpha 0, 128 and 255), as Timer replay feeds its own times.
- Another invalid edit renders but keeps the same effect and alpha, because `mount!` writes only changed props.
- A valid date destroys the animation and clears the style.
- Closing mid-fade stops it, so it isn't leaked.
- One run on the real clock reaches full alpha.
- A stop fn that doesn't destroy the animation is caught.

Two findings:
- `QVariantAnimation` is not in cljn-qt's class list, so the example registers it with `jqt::register_class`.
- Integer start and end values written from jank used to become `qlonglong` variants. `QVariantAnimation` has no interpolator for those, so `currentValue` stayed invalid and `valueChanged` never fired, without any error. This is fixed in the library: `jqt::to_variant` now gives `int` when the value fits, as PySide does, and is covered by `convert-test`. The fade now animates alpha from 0 to 255 directly.

On a running animation, `setCurrentTime` is overridden by the next frame. That is why the check uses the manual clock rather than steering a started animation.

**Search as you type** (beads `cljn-qt-cpl.1`, [prompt](todo-search.md); [`domain.search`](domain/search.jank), [`support.dictionary`](support/dictionary.jank), [`search/`](search), [`checks.search`](checks/search.jank)). Async Flight refuses a second request. Here one window holds a debounce timer and several lookups at once. A lookup scans 50,000 generated words in C++, with configurable latency and failure, an optional gate per request so a check orders the replies, and two worker variants: one C++ call that ignores cancellation, and a cooperative loop that checks `cancelled?` between eight chunks and reports progress.

The domain decides what is requested and what is shown, so the wirings differ only in how requests run and stop. `[:edit text]` starts a new debounce generation, and `[:fire g]` issues a request only for the current generation. Two delivery policies:
- **Latest only:** an edit abandons outstanding requests for other queries, and a reply is shown only if it is newer than the one shown.
- **Every result:** each reply goes into a log in request order. Early replies wait in a buffer, so cancelling can't hide a race. At most `:max-outstanding` (4) requests run at once; a query fired while full waits and is issued when a slot frees.

The three wirings share one mounted window:
- [`search.direct`](search/direct.jank) (23 lines): `task/start!` with `:owner` per request, never cancelled. The domain drops stale replies.
- [`search.latest`](search/latest.jank) (25 lines): one `task/latest` slot, and `task/run!` cancels the previous task. This is `task/latest`'s first consumer outside `task_test`.
- [`search.effects`](search/effects.jank) (42 lines): `support.effects` derives the debounce and one search per outstanding request from state. An abandoned request stops its effect, which cancels its task.

What the checks show (pure laws, 40 seeded interleavings, and 41 GUI scenarios with real `task/start!` workers):
- **Stale replies.** An older success or error released after a newer one never replaces it, in all five wiring/policy pairs. `direct` leaves this to the domain: the old task finishes and its reply is dropped. In `latest` and `effects`, the old task is cancelled, so `cljn-qt.task` suppresses the reply before it reaches the domain.
- **Close.** Closing with a pending debounce, outstanding requests or both delivers nothing afterwards, and each task's cleanup runs exactly once with `:cancelled`. The debounce never fires, because its `QTimer` dies with the window. Workers that ignore cancellation still finish. A plain `future` + `qt/later!` wiring is the negative control and is caught delivering after close.
- **Two owners.** Closing one window doesn't affect another window's request.
- **Debounce races.** Keys typed during the debounce give one request for the last text. An edit after a request started abandons it under latest-only, and keeps it under every-result.
- **`task/latest` with every result** stalls the log: `run!` cancels request 1, which the domain still waits for. This is a recorded negative result. `task/latest` fits only the latest-only policy.

Measured over one typing script (8 keys at about 16 keys/s, with two pauses), a 120 ms service and three scans per lookup:

| Wiring/policy | Debounce | Requests | Native work started / stopped early | Most in flight | Domain steps | Dropped by domain | Renders | Last key → result |
|---|---|---|---|---|---|---|---|---|
| direct, latest | 0 | 8 | 8 / 0 | 8 | 67–87 | 46–62 | 31–36 | 295–334 ms |
| latest, latest | 0 | 8 | 8 / 5 | 2 | 40 | 0 | 39–40 | 135–138 ms |
| effects, latest | 0 | 8 | 8 / 5 | 1 | 39–41 | 0 | 38–40 | 136–137 ms |
| direct or effects, every | 0 | 8 | 8 / 0 | 3 | 84–87 | 0 | 76–82 | 136–137 ms |
| any | 100 ms | 3 | 3 / 0 | 1 | 34–38 | 0 | 33–37 | 231–243 ms |

The ranges are from three runs. Most of `direct`'s dropped completions are progress reports from abandoned requests. Its eight overlapping scans compete for the CPU, which doubles the visible latency. `latest` has up to two lookups in flight because `run!` starts the new task before cancelling the old one; `support.effects` stops before it starts. Every-result renders about twice as often, once per logged reply. A 100 ms debounce makes the wirings indistinguishable on this script: one request per pause, at the cost of the debounce in the latency.

What `cljn-qt.task` already guarantees, and the example didn't have to add: silenced delivery after `cancel!` (including a delivery already queued), cleanup through `:on-finished` exactly once, cancellation when the `:owner` is destroyed, and coalesced progress. `:max-buffered` belongs to `task/worker`, which no wiring needs. What the example proves on top: the stale-reply policy per query (a domain decision, and the only protection `direct` has), the debounce generation, and bounded work. With latest-only, only cancellation bounds native work. Without it, the work grows with the keys typed during one lookup (8 in flight). With every-result, the domain's cap bounds it in every wiring.

**`task/latest`: keep, unchanged.** It is the shortest correct latest-only wiring and does what its docstring says. Two limits go into its docs rather than its code: it is a latest-only policy, and the old and new tasks briefly overlap. `support.effects` gives the same results with 17 more lines and also covers the debounce and every-result, but it remains example-local.

On the open question of flushable promises: the per-request gates made the reply order deterministic without fake promises. What the checks still lack is a way to wait until every delivery has run. They poll the native in-flight counter and then wait 50 ms for the queued deliveries. A task-level "await quiescence" would remove that wait. It hasn't been added, because one consumer doesn't justify it.

**Identified graphical fragments** (beads `cljn-qt-cpl.2`, [prompt](todo-loa.md), after Loa; [`domain.circle-fragments`](domain/circle_fragments.jank), [`reactive.circle-fragments`](reactive/circle_fragments.jank), [`checks.circle-fragments`](checks/circle_fragments.jank); [`domain.agenda-view`](domain/agenda_view.jank), [`reactive.agenda-fragments`](reactive/agenda_fragments.jank), [`checks.agenda-fragments`](checks/agenda_fragments.jank)). The question: can a pure projection produce fragments whose hit targets map to stable domain ids, so painting and picking share one view description? The baseline is `reactive.circles`. The one experimental factor is the picking rule: `domain.circles/nearest` (closest centre) against the topmost fragment in paint order. Everything else stays as it is: history, drag modes, the menu target, the dialog and the Qt wiring (`reactive.circles/open!` with `:history` and `:draw`).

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
- 30 seeded traces of 60 view commands (1,800 steps, 97 obsolete adjacencies) check `holds?`, the obsolete-adjacency property of `checks.agenda`, that days not shown are untouched, and that a drag or selection never names a missing item.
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

### Read-only replay pilot

Beads `cljn-qt-cpl.4`; [suggested supplemental examples §4](../experimental/suggested-supplemental-examples-for-7guis.md). [`support.replay`](support/replay.jank) (63 lines) replays one trace through two systems, before and after a fix. Each run gives one observation per command, and the comparison reports the first changed observation. Filters by command and observation key are views over the compared rows: the recorders aren't changed, and filtering never replays. [`support.replay-faults`](support/replay_faults.jank) (165 lines) holds 10 faults the checks already catch:
- the six Circle Drawer command mutants (bounded undo and Escape-commits-preview get their own short traces, since the prefix doesn't reach them);
- two CRUD notification mutants, replayed through `mounted.crud` windows;
- the `cells-pull` shallow-dirty control;
- a Flight reply applied without its request number.

[`replay.viewer`](replay/viewer.jank) (104 lines) shows the rows with changes marked, the first changed observation and both observations of the selected row. [`checks.replay`](checks/replay.jank) checks the comparison:
- every fault diverges, first at its recorded observation;
- fixed against fixed never diverges, and the Qt CRUD runs included replay identically twice;
- filters keep trace indices and never replay.

**Predicted first divergence against observed.** Each fault's first divergent observation was written down from the mutant's code before anything was replayed (`:predicted`). For 6 of 10 the prediction was exact. One had the right step but the wrong keys, and three were wrong:
- every slider move commits: predicted at the second preview, but the first already commits;
- undo forgets redo: predicted at the undo during a drag, which is refused;
- shallow dirty: predicted at a direct user, but the stale cell was two levels down.

The recorded value is the observed one.

**Viewer against the existing reports (logs + REPL).** The 10 faults were presented in a seeded random order. For logs, "steps" counts running the check, plus, when the check's report isn't the first changed observation, replaying both systems and reading rows up to it.

| | correct first divergence | steps (sum) | wrong reports |
|---|---|---|---|
| Existing check reports | 7 of 10 | 41 | bounded undo: the restoration law reports step 4, observation 8; undo forgets redo: the law reports step 0, observation 9; stale reply: the Flight check asserts on a scripted state, no step |
| Viewer | 10 of 10 | 10 | — |

The law checks report the first *state* where a violating command can be constructed, which precedes the first divergence a replay can show. Both answers are useful, but they are different answers.

**Decision: keep `support.replay` and the check; leave the viewer as is, and keep the workbench parked.** The viewer's 10/10 comes from `support.replay/first-divergence`. Calling the same function from the REPL gives the same answer in one step. So what beats the logs is the before/after comparison, not the window. Timings are machine time (1–1,500 ms per fault, dominated by Qt CRUD windows) and say nothing about people. No person debugged with either method, so the planned human measurement of steps and time is still open. It needs participants who don't know the faults, and the predictions above show that knowing the code doesn't give the answer. Not attempted: source editing, patch reconciliation, live revisions, effect or constraint panels.

### Editable gesture workbench

The replay-only pilot above remains read-only. For `cljn-qt-d5r`, the replay-win gate was explicitly waived for a separate, example-local editor; this is not evidence that the viewer beats the REPL.

Run `devenv shell -- examples/7guis/run workbench.editor`. The window has two columns. The left one holds the canvases and every per-event view on one shared event axis (landscape, lanes, interaction state, divergence strip, slider); the right one holds the rule controls and the details for the current event. Click the circle in **Draft** to grab it, move it off its starting point, then change **Draft snap x** and **y** (e.g. 32 and 1) before dropping it. Grab stays active when the pointer leaves the canvas, so the spin boxes are usable mid-gesture. **Saved** and **Draft** show the same input at the same event, interpreted with different per-axis snap distances relative to the original press. Click in Draft again to drop, or press Escape with the canvas focused to cancel. The **divergence strip** above the slider marks every event where Saved and Draft observe differently (drawn circles, selection, active drag, committed history) with a tall bar; short ticks mark presses and releases, a cross marks cancels, and a box marks the current event. Clicking the strip scrubs there; **Previous/Next divergence** jump between bars, and the status line lists which observation keys differ at the current event. A line under the status gives the difference at the current event in words, e.g. `circle 0: dx +3 dy -6`. **Overlay** hides the Saved pane and draws each changed Saved circle as a dashed grey ghost on the Draft canvas, with a line to its Draft centre. **Goal mode** turns a Draft click into a goal instead of input: "after this event, the nearest circle should be centred here" (green cross). The workbench replays the whole trace under every rule with x and y in 1..64, keeps the rules that meet the goal, and groups rules whose observations agree at every event, listing each group with how many events it changes compared with Saved. **Lock x/y** fixes an axis at its current Draft value. **Use candidate** sets Draft; **Accept draft** stays a separate step. If no rule fits, the status says so; nothing is approximated. **Rule landscape** shows one row per rule (pinned rules, then x = y at 1, 2, 4 … 64, then Draft) and one column per event; a cell is white where that rule observes the same as Saved and yellow, orange or red as the largest circle offset grows (under 4, under 16, 16 px or more). Clicking a cell makes its rule Draft and scrubs to its event; **Pin Draft rule** keeps up to three rules at the top. Rows are computed when first shown and cached until the trace or Saved rule changes. **Why?** explains the selected circle (or the first changed one) at the current event for both rules, e.g. `x: 96 = 80 + 16 × round((93 − 80) / 16)`. The explanation comes from derivation records that `workbench.why` folds beside the state: where the circle came from (start, an added press, a drag), which press and move determined it, and the snap arithmetic per axis. **Shrink** looks for a shorter trace that still shows the chosen property (the same first changed keys, a differing final state, or any divergence). It works on gestures rather than raw events: it drops whole gestures, drops single moves, and moves coordinates halfway toward the press point, until no reduction keeps the property. The preview summarizes the result and greys the removed events in the divergence strip; **Save as branch** records the shrunk trace as a new branch from event 0, so it can be saved as a capsule. **Native lanes** registers a `qt/observe!` observer while checked and files what cljn-qt saw, per recorded input, into six lanes: the input, the observation keys the transition changed, Qt events delivered to handlers, signals, property writes that changed a value (old → new), and declarative renders. Stroke width grows with the count; clicking a column scrubs there, and the text in the right column lists the items for the current event. Only the live end of a branch is recorded, and the lanes' own widgets are excluded. **Interaction state** shows the gesture as three states (idle, over a circle, dragging) derived from the history at the cursor, Saved thin grey and Draft thick blue, with the last Draft transition as an arrow. **Insert release here** and **Insert cancel here** create a new branch with that event after the current one and the rest of the trace replayed after it; the original branch is kept. The machine is shown, not edited. Drag the **event position slider** to scrub both timelines without recording, or use **Previous/Next** for single steps. **Live** returns to the tip of the selected branch. To fork, scrub back and click the Draft canvas, change the snap rule, or accept a changed draft. The new branch starts at that event; the old branch keeps its future. Scrubbing or hovering over a past event does not fork. Use **History branch** to switch between timelines; each entry identifies its parent and fork event, and switching restores its cursor and rules. **Accept draft** makes that rule the saved baseline for the active branch. **Save…** writes a version-1 EDN replay capsule (`workbench.capsule`): the initial state, every branch's rules, cursor and events with stable ids, and the branch lineage, but no cached histories. **Load…** validates it and rebuilds every history by a fresh fold; a bad file is reported in a dialog and leaves the session unchanged.

`workbench.gesture` reuses states up to the first move whose result can depend on snapping and replays the suffix. `checks.workbench` compares every cached state to a fresh fold, round-trips a three-branch session through a capsule (text and file), checks every landscape cell against a fresh comparison, checks that a scripted click's lanes are exactly what the observer stream delivered and that no observer remains afterwards, checks every derived transition against the declared machine and that inserted events branch and replay correctly, shrinks a 30-event trace under each property to a valid, 1-minimal reproduction of at most 5 events, checks that each explained centre equals the drawn one and that explanations are dependency-sensitive (perturbing a cited move or rule axis can change the centre; perturbing an uncited one never does), checks that every goal candidate meets its goal and equals a fresh replay and that the groups cover exactly the rules in the grid that meet it, the divergence marks to a fresh comparison of both rules (`workbench.diff`, built on `support.replay/compare-runs`), including after a second patch and acceptance. Its Qt check changes the spin box during a grab and checks both circle positions. Run it with `QT_QPA_PLATFORM=offscreen examples/7guis/run checks.workbench` inside devenv. This prototype edits one rule of its own input canvas, not arbitrary source or other applications. The only library addition is the generic `qt/observe!` hook ([ADR](../../docs/adr/2026-12-13-observation-hook.md)).

## Reactive experiments

Each `reactive.*` namespace reuses the domain and, where possible, the baseline's widgets, so the diff is the propagation strategy. Each check targets the interaction that distinguishes it.

| Task | Baseline | Experiment | What the check shows |
|---|---|---|---|
| Timer | `mounted.timer` | A pure `step` folds timestamped `tick`/`reset`/`duration` inputs. Reset and slider edits sample the clock too, not only timeouts. | A reset between two ticks counts only time after the reset; raising the duration after a pause doesn't charge for the pause. The same inputs replay through `step` and through the controls, without sleeping ([`checks.timer-replay`](checks/timer_replay.jank)). |
| Flight Booker | `mounted.flight` (state) and `handles.flight` (writes) | State is an atom as in `mounted/`, but there is no view function: widgets are built once, as in `handles/`. Each edit derives `flight/status` from one snapshot and writes only the properties whose value changed. Book is an occurrence that samples the snapshot, not a binding. | Switching from a valid return trip to one-way and booking in the same turn books a one-way flight. **All three versions pass this**, so the bindings add nothing to booking correctness; only the bindings variant also counts one booking per click, because only it accepts a submit function. 41 lines against 33 mounted and 31 handles: **no gain** over `mounted.flight`, whose view already derives every property. A property-binding API isn't justified by this task. |
| Circle Drawer | `handles.circles` | Mouse, menu, dialog and button events become commands such as `[:menu x y]` or `[:preview d]`; a pure `step` folds them into the history. Painting, the menu and the dialog stay Qt effects. The dialog is shared with `handles/`. | The menu target is a circle id captured when the menu opens, so hovering another circle before *Adjust* doesn't retarget it. Two previews undo as one step; closing unchanged adds no history. The same command trace runs without Qt. |
| CRUD | `mounted.crud` | The mounted form, with the model reset replaced by `insert!`/`remove!`/`move!`/`changed!` calls. Rows are matched by person id, so no list order is assumed. People present before and after who change places are moved, the fewest rows possible (#4). | Editing a first name emits one `dataChanged` for that row and keeps the selected id. Changing the surname out of the filter emits one removal and clears the selection. No `modelReset` is emitted. A direct check covers unsorted rows, a mixed insert/remove/change and the reorder fallback. The gain is that views keep their selection and scroll position, not speed: each step copies the row vector and emits its own signal, so changing n rows costs O(n²) copying and n notifications, where a reset is one. This hasn't been measured. |
| Cells | `handles.cells` | The same editor with `domain.cells/edit-ordered`: plan the affected cells in dependency order, evaluate a formula only if an input changed, publish after the turn. | On an unequal-path diamond, the join runs once, after both branches; the breadth-first baseline runs it twice. Both reach the same sheet. The ordered pass traverses every reachable edge to plan, even where an unchanged value would stop the baseline early. |

**Skipped on purpose:**

- **Counter.** One input, one output, no derived graph. `mounted.counter` already folds clicks into an atom, and its check shows three clicks before a render count three. A signal version would restate that fold.
- **Temperature Converter as a cycle.** With two fields, `:text-edited` already marks the field the user owns, so a conversion never echoes back and `100.00` stays as typed. Provenance or [RIVar-style](reactive-reading.md#glitches-and-cycles-two-different-problems) cyclic assignment would solve a problem this task doesn't have; it needs an example with three or more mutually constrained values.
- **Another Timer or Cells variant.** The timestamped fold and the ordered pass answer the questions those tasks raise. Distributed glitch freedom has no counterpart in a single-process GUI.
- **Mounted Circle Drawer and Cells.** See [Not implemented yet](#not-implemented-yet).

## What the papers change about the design

See also [Choosing semantics for a reactive 7GUIs variant](reactive-reading.md) for the follow-up reading behind the [reactive experiments](#reactive-experiments). [Literature for the 7GUIs research](literature.md) lists the wider literature scan (multi-way constraints, stateful testing, interaction state machines, live state migration) and what each paper changes in the [research proposal](research-proposal.md).

- **[Kiss, *Comparison of Object-Oriented and Functional Programming for GUI Development*](https://github.com/7guis/7guis/blob/master/thesis.pdf), §§3.3–3.9.** Keep the awkward interactions: a date field must admit invalid text, and a dozen slider moves in Circle Drawer are one undo step. Compare how easily a reader can find a dependency and change it, not just line counts.
- **[Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4.** Decide ownership per *property*, not per widget. Application-owned values are derived: gauge, enabled, styles. Toolkit-owned values are observed: list selection, table edits. For shared properties such as editable text, merge user and application updates by listening to user-originated signals (`:text-edited`, `cellChanged` with blocked writes). Cursor, focus and scroll stay in Qt. Subscriptions live as long as their widgets: timers and menus are parented, models are parented to the window, and `ui/unmount!` destroys the tree.
- **[Salvaneschi, Hintz & Mezini, *REScala*](https://dl.acm.org/doi/epdf/10.1145/2577080.2577083), §§3–5.** A Qt "signal" is a discrete occurrence; a REScala signal is a value that can be sampled. Counter folds occurrences. Book samples the dates *on click* and does not book whenever they change. A changed-cell set drives incremental table writes. REScala's height-ordered propagation prevents glitches, but atom watches plus coalesced renders are not that guarantee. Here, related outputs are computed from one immutable snapshot and effects are published after the transition.

## Findings for cljn-qt

Measured with the examples here. Line counts are non-blank, non-comment lines per file, namespace docstring included, `domain/` and `support/` excluded: Counter 13/17 (handles/mounted), Temperature 15/18, Flight 31/33, Timer 31/33, CRUD 65/80. On these small tasks, the mounted versions are not shorter. Their gain is that derived properties cannot be left stale, while user-owned state at the Qt boundary still needs explicit care.

1. **Fixed: subclass properties shadowed by base declarations.** `(qt/set! dialog :modal true)` threw "read-only": `QWidget` declares a read-only `modal` and `QDialog` redeclares it writable, but reflection kept the first declaration. `core.jank` now keeps the last, as Qt does; `smoke_test` covers it.
2. **Item population was the main gap.** Combo items, list items and table cells all needed `native/with` or a `cpp/raw` helper. **Added:** a `ui` `:items` prop and `qt/set-items!` for `QComboBox`/`QListWidget` texts (`cljn-qt-sas.2`). The flight variants, agenda, replay viewer, handles CRUD and workbench no longer touch `QComboBox`/`QListWidget` natively. Tables remain. CRUD's mounted list needs an example-specific watch, a model and a re-entrancy flag. A declarative `:items` prop for combos and lists, plus a table model (`cljn-qt.model` is list-only), would remove most native code here. The example-local [`support.table-model`](support/table_model.jank) (about 60 lines of C++) is enough for `pull.cells`. It takes a fixed size and two roles. A library version would need `cljn-qt.model`'s row operations for both axes before a second user justifies it.
3. **Non-QObject handles.** `QTableWidgetItem` is not a `QObject`, so it has no id; Cells needs about 20 lines of C++ to read and write cell text. A table model avoids items altogether, as `pull.cells` shows.
4. **Quiet writes.** `qt/set-quiet!` covers properties, but repopulating a list (`clear`, `addItems`, `setCurrentRow`) needs a `blockSignals` around several native calls. **Added:** `(qt/quietly id f)` (`cljn-qt-sas.2`); handles CRUD's `fill-list!` is now `set-items!` and a `:current-row` write inside it.
5. **Effects beside a mount.** Mounted Timer and CRUD attach a `QTimer` or model to `ui/root` themselves, outside the view. A mount option for owned effects with cleanup, or keyed non-widget children, would make the ownership explicit. The example-local [`support.effects`](support/effects.jank) (#3) does this for three consumers. It made their lifetimes checkable but did not shorten them, so it stays out of the library for now (see [Owned effects](#task-notes)).
6. **Painting.** Circle Drawer needs ellipses and fills; polylines approximate them.
7. **Slots.** Starting a `QTimer` needed `native/with` and `cpp/.start`, because reflection reached properties and signals, not slots. **Added:** `qt/invoke!` calls public slots and `Q_INVOKABLE`s by keyword or signature, with argument conversion and overload choice by value (`cljn-qt-sas.1`). Every Timer, the effect runner, search and the fade start their `QTimer` or animation with `(qt/invoke! t :start)`. Non-slot member functions such as `QComboBox::addItems` still need `native/with`.
8. **Testing.** User-level input helpers belonged in the library's test support. **Added:** [`cljn-qt.test`](../../docs/qt-api/test.md) (`cljn-qt-sas.3`). [`checks/user.jank`](checks/user.jank) now re-exports it and keeps only the item-model tester (Qt6Test) and run helpers. Keys go by `Qt::Key` name with modifiers, and mouse events take modifiers. Qt 6 delegates commit on Return through a queued call, so a synchronous check must process events after the key press. `type!` replaces a field's text in one edit; `keys!` sends one key press per character at the cursor, which the Temperature check uses to show that a mounted render keeps the cursor and that every prefix (`-`, `-4`) is handled.
9. **Provenance.** Spin boxes, sliders and check boxes have no user-only signal. `qt/set-quiet!` hides writes from every listener, so it is wrong when anything else observes the widget. `mount!` writes with `qt/set!` and can't mark its writes. In mounted views, comparing each signal with the rendered value worked for both widget kinds in [Resize](#task-notes), with no library change.
10. **Event bridge cost.** Every `qt/on-event!` delivery builds an event map with `kebab` on the event type name: about 0.3 ms per event offscreen (JIT), against about 3 µs for Circle Drawer's domain work ([Handler cost](#task-notes)). **Fixed:** the type and key keywords are cached and the map is built in one pass. A no-op handler now costs about 7 µs per event.

## Not implemented yet

- **Mounted Circle Drawer and Cells.** In both, most of the state is in a non-child Qt object: the canvas painting and menu, or table items. A mounted version would mostly duplicate `handles/` around a `ui/mount!` shell without better table-item and mount-owned effect support (the existing list model does not cover either task) (findings 2, 3 and 5).
- **A general signals/events library.** The `reactive/` experiments are deliberately separate and example-local. None needed `hold`/`snapshot` adapters, and none of them shrank the wiring enough to justify one. The likeliest API candidate is a fold-commands pattern for windows with modal sub-interactions. The row-move operation for `cljn-qt.model` is now `model/move!` (#4). Representing the count with an atom does not require REScala.
- `defclass :generated` widgets, `:moc` objects and the `:runtime` backend are alternatives for virtual overrides and Qt-visible properties. None of the tasks needs them yet.

API references: [core](../../docs/qt-api/core.md), [declarative UI](../../docs/qt-api/ui.md), [typed native access](../../docs/qt-api/native.md), [model](../../docs/qt-api/model.md), [paint](../../docs/qt-api/paint.md), [class backends](../../docs/qt-api/class.md).

Other implementations: [7GUIs gallery](https://eugenkiss.github.io/7guis/implementations), [upstream repository](https://github.com/7guis/7guis), [Clojure/Seesaw](https://github.com/eugenkiss/7guis-Clojure-Seesaw), [Replicant](https://codeberg.org/cjohansen/replicant-7uis.git).
