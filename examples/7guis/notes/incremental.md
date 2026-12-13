# Models and incremental Cells

Sorted CRUD with row moves (#4), the Cells oracle, and pull-based Cells over a table model (#2, #4).

## Sorted CRUD

The list is sorted by `"Surname, Name"` (id as tie-break), so a surname edit moves a row. `cljn-qt.model` gained `move!` (`beginMoveRows`/`endMoveRows`). `reactive.crud/update-rows!` removes people who left, moves survivors that are out of order (keeping a longest increasing run, the fewest moves possible), inserts newcomers and announces changed rows. It never resets the model. Renaming the selected Tisch to Adler emits `[:move 2 0] [:change 0 0]` and keeps the selection. `mounted.crud` still resets and restores the selection by id. Over 8 seeds, `reactive.crud` emitted 13 moves and no reset, and an off-by-one in the move destination was caught.

## Cells oracle

Code: [`checks.cells-oracle`](../checks/cells_oracle.jank).

`domain.cells/recompute-all` evaluates a whole sheet from its formulas. Forty seeded sequences of 30 edits in a 3×3 corner (frequent references, cycles, errors and division by zero) check that `edit` and `edit-ordered` match it, and that `:changed` is exactly the set of cells whose value changed. Refused cells must each close a cycle, and no cycle may remain unrefused. The oracle found a real bug: a formula stayed refused after its cycle was broken. Over 1,200 edits, `edit` evaluated 1,847 cells. That is [Bock et al.](../../../docs/research/literature.md)' minimal cost, since the formulas have no `IF`.

Parsing once per edit (stored under `:parsed`) cut a full-sheet edit on a 2,600-cell chain ([`bench.cells`](../bench/cells.jank)) from 141 ms to 36–41 ms. After that, push orders are within noise of each other.

## Pull Cells

Code: [`pull.cells`](../pull/cells.jank), [`domain.cells-pull`](../domain/cells_pull.jank), [`checks.cells-pull`](../checks/cells_pull.jank), [`checks.cells-view`](../checks/cells_view.jank).

An edit marks dirty; a read evaluates dirty inputs depth-first. Each cell memoizes up to four results keyed by formula and input values (Adapton), counted as *verified*, *historical* or *evaluated*. The GUI is a `QTableView` over the example-local [`support.table-model`](../support/table_model.jank) (about 60 lines of `cpp/raw`). `data()` returns the value for display and the formula for editing, which removes `handles.cells`' item swapping and cell accessors.

The checks run the 40 oracle traces twice (partial and full demand) against `recompute-all`, plus Adapton's sharing, switching and history patterns. A paint of the 640×420 window reads 78 of 2,600 cells. An off-screen dependent is evaluated only when it is scrolled to.

| Chain sheet, JIT | Evaluated | Time |
|---|---|---|
| push `edit` A0 | 2600 | 37 ms |
| pull edit A0 (mark 2600 dirty) | 0 | 5 ms |
| pull, then read the viewport | 78 | 1 ms |
| pull, edit then revert, read Z99 | 0 (125 historical) | 1 ms |

The cost moves into reads: `data()` runs inside Qt's paint, so a slow or failing formula surfaces there. If every cell is visible, pull pays push's evaluations plus the dirty walk.

## Four memo entries or one current value?

Code: [`bench.cells-memo`](../bench/cells_memo.jank).

The baseline is one current value per cell, libpqq's `Cached<T>`. The memo size is now a state value (`with-memo-size`), and every `checks.cells-pull` check passes with either size. History differs as expected: one entry re-evaluates a cell demanded at both revisions of an edit and revert.

Across eight workloads (25 runs each, repeated three times, compared by interquartile range), the counts differ exactly where history applies: edit-revert ×5 evaluates 125 cells with four entries against 1,250 with one. Timings are within noise everywhere except two cases. A read after a revert is about 1.4× slower with one entry. Reads that can't hit history are up to 10 % faster with one entry. These formulas are a single `add`, so an evaluation costs about as much as a memo lookup.

**Decision:** keep four entries without claiming a speed-up. One entry would remove only one branch of `settle`, and correctness doesn't depend on the size.
