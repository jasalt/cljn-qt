# Models and incremental Cells

Sorted CRUD with row moves (#4), the Cells oracle and the pull-based Cells over a table model (#2, #4).

## Sorted CRUD

Context: #4, question 1.

The list is now sorted by `"Surname, Name"` ignoring case, with the id as tie-break (`domain.crud/sort-key`), so a surname edit can move a row. The task statement doesn't specify an order. `cljn-qt.model` gained `move!`, a wrapper for `beginMoveRows`/`endMoveRows` (`widget.hpp`, `model.jank`, tested in `model_test` with a `QListView` whose current row follows the moved row). `reactive.crud/update-rows!` works in three passes. It removes people who left. It then moves survivors out of order, keeping a longest increasing run in place, which is the fewest moves possible. Finally it inserts newcomers and announces changed rows. It no longer resets the model in any case. In the check, renaming the selected Tisch to Adler emits `[:move 2 0] [:change 0 0]` and keeps Roman current and Delete enabled. `mounted.crud` still resets, so there the selection is restored by id rather than kept by the view.

The trace oracle now replays each notification (insert, remove, move, change) on the old row ids and requires the result to match the new ids, with every changed survivor marked. Before, it only checked that some insert or remove was present. The prefix ends with a surname edit that moves the row. Over the 8 seeds, `reactive` emitted 13 moves and no reset. A third mutant, which reorders while announcing only changes, is caught and shrinks to *select, update*. An injected off-by-one in the move destination failed at seed 1 and shrank to four commands. Sorting changed which row the prefix's update hits, so the prefix now selects Max (row 1 under the filter) instead of Erika.

## Cells oracle

Context: [`checks.cells-oracle`](../checks/cells_oracle.jank).

A formula is parsed once when edited and stored under `:parsed`; propagation evaluates the stored expression. `domain.cells/recompute-all` evaluates a whole sheet from formulas alone in dependency order. Forty seeded sequences of 30 edits run in a 3×3 corner, so references, ranges, cycles, errors and `mod`/`div` by zero are frequent. After each edit, `edit` and `edit-ordered` must hold the recomputed values, and `:changed` must be exactly the cells whose value changed. Which cell of a cycle shows `#cycle` depends on edit order. The oracle therefore takes the refused cells from the sheet and requires each one to close a cycle under the formulas in force, and no cycle to remain without a refused cell. The oracle found a real bug: a refused formula stayed refused after its cycle was broken, so `A0 = B0`, `B0 = A0`, `A0 = 5` left B0 as `#cycle` until it was edited again. An edit now rewires refused cells whose cycle it broke. An injected bug that skips cells with two inputs in `edit-ordered` failed at seed 2 and shrank to four edits. Over the 1200 seeded edits, `edit` evaluated 1847 cells in total, while the sheets held 7554 non-empty cells summed over edits. [Bock et al.](../../../docs/research/literature.md)' minimal cost is that evaluation count, since the formulas have no `IF`.

Full-sheet edit ([`bench.cells`](../bench/cells.jank), JIT, best of three; 26×100 formula chains from A0, so all 2600 cells change):

| | Parses per edit | `edit` | `edit-ordered` |
|---|---|---|---|
| Before (re-parse on evaluation) | 2600 | 141 ms | 154 ms |
| After (`:parsed`) | 1 | 36–41 ms | 39–42 ms |
| `recompute-all` (parses every cell) | 2600 | 173–177 ms | |

Parsing all 2599 formulas alone takes about 111 ms (pull numbers are under [Pull Cells](incremental.md#pull-cells)). With parsing removed, the two propagation orders are within noise of each other on this chain sheet. A push/pull timing would now compare evaluation strategies rather than parse caching.

## Pull Cells

Context: #2 step 3 and #4 questions 2–3, [`pull.cells`](../pull/cells.jank), [`domain.cells-pull`](../domain/cells_pull.jank).

An edit rewires the dependency graph and marks the edited cell and its transitive users dirty, but evaluates nothing. A read evaluates the requested cell's dirty inputs first, depth first, with an explicit stack for the 2600-cell chain. The graph and cycle refusal reuse `domain.cells` (`rewire`, now public, and `breaks-free`), so refusals match the push versions. Each cell keeps a memo of up to four results, keyed by formula and input values, following Adapton. A dirty cell whose inputs match the newest entry is *verified* (an early cutoff), one matching an older entry is a *historical* hit, and anything else is *evaluated*.

The GUI is a `QTableView` over [`support.table-model`](../support/table_model.jank), an example-local `QAbstractTableModel` in `cpp/raw`, registered with `jqt::register_class` so `qt/make` creates it. It runs under the fatal model tester. `data()` returns the value for `Qt::DisplayRole` and the formula for `Qt::EditRole`, so the editor opens on the formula and Escape needs no restore. This removes `handles.cells`' item swapping, its `closeEditor` hook and its C++ item accessors. After an edit, `dataChanged` covers the bounding box of the dirty cells, and Qt reads back only those it shows.

Checks: [`checks.cells-pull`](../checks/cells_pull.jank) runs the 40 seeded oracle traces twice, once demanding a seeded subset of cells after each edit (so dirty cells accumulate) and once demanding every cell. Values and refused cells must match `recompute-all`. It also checks Adapton's three patterns. *Sharing*: after editing A0, a diamond's cells are evaluated once each. *Switching*: an input with only an undemanded dependent costs no evaluation until it is read. *History*: demand C0, edit A0, demand C1, revert A0, and C0 comes from its memo. With `memo-size` 1 the history case fails, as the issue predicted a one-value cache would. Shallow dirty marking (direct users only) is caught. So is a memo that ignores input values, injected by hand. [`checks.cells-view`](../checks/cells_view.jank) drives the real editor (formula on open, Escape, Return, a diamond, a cycle and its recovery) and records Qt's access pattern. A paint of the 640×420 window reads the display role of **78 cells**, of 2600, and no edit role. With Z99 reading A0 but scrolled out of view, editing A0 evaluates nothing for Z99. Scrolling to it evaluates it once.

[`bench.cells`](../bench/cells.jank), same chain sheet, JIT, best of three:

| | Evaluated | Time |
|---|---|---|
| push `edit` A0 | 2600 | 37 ms |
| pull edit A0 (mark 2600 dirty) | 0 | 5 ms |
| pull, then read a 78-cell viewport | 78 | 1 ms |
| pull, then read Z99 (needs 125 cells) | 125 | 2 ms |
| pull, edit then revert, read Z99 | 0 (125 historical) | 1 ms |

On this sheet, pull does far less work per edit because most dependents are never shown. The cost moves to reads: `data()` runs inside Qt's paint, and an evaluation error or a slow formula would surface there. A sheet whose every cell is visible would make pull pay the same evaluations as push, plus the dirty walk.

## Four memo entries or one current value?

Context: #2, libpqq's "separate demand, sharing and history"; [`bench.cells-memo`](../bench/cells_memo.jank).

The baseline is one current value per cell, libpqq's `Cached<T>`. `domain.cells-pull` now takes the memo size from the state (`with-memo-size`), so both configurations run on the same sheets, demands and edits.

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
