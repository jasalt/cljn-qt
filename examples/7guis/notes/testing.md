# Testing: traces, laws and interrupts

Seeded command traces against pure oracles, lens-style laws, command properties and inserted interrupts (GitHub #1). Shared helpers: [`support.trace`](../support/trace.jank) and [`support.circle-laws`](../support/circle_laws.jank).

## CRUD traces

Context: [`checks.crud-trace`](../checks/crud_trace.jank).

A trace is a scripted prefix plus 40 seeded create/update/delete/filter/select commands. `select` names a record id, resolved to its visible row when replayed. The prefix covers duplicate surnames, deleting the row before the selection, selecting a deleted record and a surname edit that leaves the filter. After **each** command, all three GUIs are compared with an oracle built from `domain.crud` alone, not with each other. The comparison covers visible rows, current row, form text, and Update/Delete enabled iff a visible record is selected. A command the GUI offers no way to do (unlisted record, disabled button) counts as *blocked*. The oracle must predict the block, and the GUI must not act on another record instead. The two model-backed lists run under a fatal `QAbstractItemModelTester`. Their notifications must cover each projection change, and redundant valid notifications are counted separately (0 in the fixed seeds). On a failure the check prints the seed, step and diff, and a trace shortened by dropping single commands. Before acceptance, a wrong-row `changed!` was injected into `reactive.crud`. It failed at seed 1, step 3 and shrank to *create, select, update*. A remove without notifications failed `checks.crud`, and a removal announced for one row while two left aborted under the tester (exit 134). The check also verifies that two mutants, one dropping notifications and one notifying the wrong row, are caught. An update to a person outside the filter can't be selected through the GUI, so the row-diff fixture checks that it emits nothing. The tester isn't attached to `handles/`' `QListWidget`: its internal model emits `modelReset` from its own destructor, and the tester crashes probing it.

## Temperature laws

Context: #1, [`checks.temperature-laws`](../checks/temperature_laws.jank).

These are lens-style laws on `domain.temperature`'s pure functions; there is no new API. Seeded doubles and decimal texts are written without going through floats.

What holds:
- `parse (fmt x)` is within 5e-7 of x.
- `fmt` is canonical: formatting a parsed formatted value changes nothing.
- Celsius text with up to six decimals survives C → F → C exactly.

What doesn't hold:
- F → C → F holds only within 1e-6, one unit of the last decimal, even for whole numbers. Rounding Celsius to six decimals errs by up to 0.5e-6, and × 1.8 makes that up to 0.9e-6 °F. For example, 4425 °F → 2440.555556 °C → 4425.000001 °F; 895 of 2000 sampled whole numbers are inexact.
- `fmt (parse s) = s` doesn't hold, by design. `"100.0"`, `"1e2"`, `" 5"`, `"+5"`, `"007"`, `"-0"`, values below 5e-7 and more than six decimals all come back canonical. A table in the check records each case. That's why the GUIs write only the other field: the typed `"100.0"` is kept until the user edits the other field, and the check shows that step too.

Four mutants are caught: one decimal, trailing zeros kept, `"-0"`, and a conversion biased by 1e-6.

## Circle Drawer command properties

Context: #1, Interacto; [`checks.circles-commands`](../checks/circles_commands.jank).

Can-do, cannot-do, do, undo and redo are checked as laws at every state of a scripted prefix plus 8 seeded 40-command suffixes. The generator favours more commands inside a drag or a preview: 156 states are mid-drag and 76 mid-preview. The laws are:
- **Blocked:** while busy, undo and redo are not offered and change nothing.
- **Cannot-do:** with an empty past or future, undo or redo changes nothing.
- **Can-do:** an offered undo moves present to future.
- **Undo/redo:** redo after undo, and undo after redo, restore the committed state. From any idle state, undoing as far as offered walks the past back entry by entry, and redoing as far as offered returns to the same history. A bounded undo stack (Undo still offered after three steps but doing nothing) passes every one-step law and is caught only by this sequence law, at the fourth undo.
- **Cancel:** Escape or leaving the canvas mid-drag shows exactly the recorded circles again and leaves past, present and future unchanged (added with the [continuous drag](circle-drawer.md#continuous-drag-vs-end-only)).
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

## Interrupts and `preserves`

Context: #1, ChimpCheck's `*>>` and `G preserves P`.

[`support.trace`](../support/trace.jank) gains two small functions:
- `interrupt` inserts seeded interrupts into a trace after about one command in four, keeping the commands in order;
- `preserves` tests `G preserves P` at one state and returns a failure value, so it composes with the other laws.

**Circle Drawer.**
- **The interrupt law:** Escape and leave must preserve the recorded history in every state, not just mid-drag. They may end an interaction, never commit one.
- **The interrupted traces:** the 9 traces also run with Escape or leave inserted (148 more commands, 20 of them Escapes with the dialog open). They go through the laws, the drag-mode comparison and all four GUI systems.
- **Mutant:** Escape with the dialog open commits the previewed diameter. The uninterrupted generator never sends Escape there, so the replayed GUI traces miss it; injected into `handles.circles`, only an interrupted trace catches it, at the inserted Escape. In the domain, the interrupt law tries both interrupts at every state, so it catches the mutant even on the plain prefix, shrunk to *press, open, preview, undo*.
- **Shrinking:** a continuous leave that keeps the move is now caught earlier by the same law, shrunk to four commands.

**Not generalized.**
- **Close/reopen** isn't an inserted interrupt. A fresh window starts from a new history, so "preserves" would only state that nothing persists. Window destruction is covered where it matters, in the effect checks.
- **#6 (reload)** keeps its explicit before/after comparison. It compares several observables at once (revision, state, widgets, text and ticker), and `preserves` would add nothing there.

## One trace format across checks? No

Context: #1, the multi-channel trace from the second proposal.

The CRUD and Circle Drawer traces are vectors of domain commands folded by a task's `step`, and so are the others:
- Timer replay uses `[at kind value]` through `reactive.timer/step`.
- Async Flight completions are ordinary commands (`[:booked n message]`) through `reactive.flight-async/step`, and the command log replays through a fresh window.
- Live revisions and destruction are single actions between steps (`upgrade!`, `unmount!`), each followed by asserts that only that check needs.

So the format is already shared: a vector whose first element names the channel. A common interpreter would still need task-specific dispatch per channel, plus the driving that differs per check: real `qt/later!` delays for replies, a fake clock for Timer, `drain_deletes` after destruction. It would replace a `case` with a map without removing code, so the traces stay task-specific. `support.trace` keeps the parts that are actually duplicated: the seeded generator (eight checks, now including `checks.live-timer`'s seeded Timer states) and shrinking. Reassessed after #9 and #6 added traces: the replay loops that remain are `checks.crud-trace`, `checks.circles-commands` (oracle vs GUI), `checks.cells-oracle` and `checks.cells-pull` (two sheets vs `recompute-all`). Each compares different things after each step: visible rows and notifications, history and enablement, values and refused cycles. Folding them into one interpreter would share only the `loop` header (about three lines each), so the decision stands. Bounded `dt` now arises in `checks.live-timer`, whose generator picks `dt` from 0.0567–2.5 s and feeds it straight to `domain.timer/tick`; it needed no trace type.
