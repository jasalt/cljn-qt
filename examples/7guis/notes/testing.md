# Testing: traces, laws and interrupts

Seeded command traces against pure oracles, lens-style laws and inserted interrupts (GitHub #1). Shared helpers: [`support.trace`](../support/trace.jank) (seeded generation, shrinking, `interrupt`, `preserves`) and [`support.circle-laws`](../support/circle_laws.jank).

## CRUD traces

Code: [`checks.crud-trace`](../checks/crud_trace.jank).

A scripted prefix plus 40 seeded create/update/delete/filter/select commands run through all three CRUD GUIs. After each command, each GUI is compared with an oracle built from `domain.crud` alone: visible rows, current row, form text, and button enablement. A command the GUI can't perform (unlisted record, disabled button) is *blocked*, and the oracle must predict it. The model-backed lists run under a fatal `QAbstractItemModelTester`, and each notification is replayed on the old row ids to check that it explains the change.

On failure the check prints the seed, step, diff and a shrunk trace. A wrong-row `changed!` injected into `reactive.crud` shrank to *create, select, update*. Mutants that drop notifications, notify the wrong row, or reorder while announcing only changes are caught. The tester isn't attached to `QListWidget`: its internal model emits `modelReset` from its destructor, which crashes the tester.

## Temperature laws

Code: [`checks.temperature-laws`](../checks/temperature_laws.jank).

Lens-style laws on `domain.temperature`, with seeded doubles and decimal texts:

| Law | Holds? |
|---|---|
| `parse (fmt x)` ≈ x | within 5e-7 |
| `fmt` is canonical | yes |
| C → F → C, up to six decimals | exactly |
| F → C → F | within 1e-6 only: 895 of 2000 whole numbers are inexact (4425 °F → 4425.000001 °F) |
| `fmt (parse s) = s` | no, by design: `"100.0"`, `"1e2"`, `"+5"`, `"-0"` come back canonical |

The last row is why the GUIs write only the *other* field: typed text stays as typed. Four mutants are caught: one decimal, trailing zeros kept, `"-0"`, and a 1e-6 bias.

## Circle Drawer command properties

Code: [`checks.circles-commands`](../checks/circles_commands.jank), after Interacto.

Can-do, cannot-do, do, undo and redo are checked as laws at every state of a prefix plus 8 seeded 40-command suffixes (156 states mid-drag, 76 mid-preview):
- **Blocked:** while busy, undo/redo aren't offered and change nothing.
- **Undo/redo:** they restore the committed state, and undoing as far as offered then redoing returns the same history. Only this sequence law catches a stack bounded to three steps.
- **Do:** only an empty-space press, a drag release or the dialog's close commits. Each commit adds one entry and clears redo.
- **Cancel:** Escape or leave mid-drag restores the recorded circles.

The same traces drive `handles.circles` and `reactive.circles` in both drag modes (1146 commands done, 236 blocked per system). This found a real bug: Undo stayed enabled while the dialog was open but not yet moved. Seven mutants are caught, each with a shrunk trace.

## Interrupts and `preserves`

After ChimpCheck's `*>>` and `G preserves P`. `support.trace/interrupt` inserts seeded interrupts into a trace; `preserves` checks one state and returns a failure value, so it composes with the other laws.

The interrupt law: Escape and leave must preserve the recorded history in every state. They may end an interaction, never commit one. Running the 9 traces again with interrupts inserted adds 148 commands. A mutant where Escape commits an open preview is missed by the uninterrupted GUI traces, which never send Escape there. Only the interrupted traces catch it. The domain law tries both interrupts at every state and shrinks it to *press, open, preview, undo*.

Not generalized: close/reopen (a fresh window has nothing to preserve) and reload (#6 compares several observables at once).

## One trace format across checks? No

Every trace is already a vector of commands whose first element names the channel, folded by the task's `step`. Timer replay uses `[at kind value]`, and async Flight replies are commands. Live revisions are single actions between steps. A common interpreter would still need per-task dispatch and per-check driving (real delays, a fake clock, `drain_deletes`), so it would replace a `case` with a map. The four replay loops (`crud-trace`, `circles-commands`, `cells-oracle`, `cells-pull`) share only about three lines of `loop` header.

**Decision:** traces stay task-specific. `support.trace` keeps only what is actually duplicated: the seeded generator (eight checks) and shrinking.
