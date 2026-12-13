# Partial-state update intentions across two editable views

Beads `cljn-qt-cpl.3`, [prompt](todo.md), after Matsuda, Nguyen & Wang, *Lenses for Partially-Specified States* (2026, [arXiv:2601.04573](https://arxiv.org/abs/2601.04573)).

## The question

Two filtered, editable views of one task list are open at once. The question has three parts:
- Can both views submit explicit update intentions against one immutable source?
- Can compatible intentions merge without losing either user's edit, while incompatible ones are rejected as a whole?
- Can both views then be refreshed with valid Qt model notifications?

This is outside 7GUIs: CRUD has one view and applies each command immediately, so simultaneous edits to several projections never occur. The example isn't a lens framework either. It uses no `dup`, no `filter` lens and no partial orders, only maps and functions.

```sh
devenv shell
examples/experimental/partial-state/run reactive.tasks       # the window
examples/experimental/partial-state/run checks.intentions    # pure, no Qt
examples/experimental/partial-state/run checks.tasks         # offscreen Qt
examples/experimental/partial-state/run checks               # both
```

| Namespace | Lines | Contents |
|---|---|---|
| [`domain.tasks`](domain/tasks.jank) | 58 | source, projections |
| [`domain.intentions`](domain/intentions.jank) | 204 | intentions, merge, validation, atomic submit, preservation predicates, two baselines |
| [`reactive.tasks`](reactive/tasks.jank) | 184 | pure panel state (`act`, `apply-batch`, `discard`) and the Qt window |
| [`checks.intentions`](checks/intentions.jank) | 221 | pure checks |
| [`checks.tasks`](checks/tasks.jank) | 198 | offscreen Qt check |
| [`support.user`](support/user.jank) | 43 | input helpers, a local copy of a subset of `examples/7guis/checks/user.jank` |

## Schemas

**Source.** A sorted map `id → {:id :name :done :due-day :note}`, displayed in ascending id. `today` is day 1. The initial source has the paper's three tasks plus task 5 (done, due day 0), which neither view shows. Every task has a `:note`.

**Projections.** Ongoing shows the tasks that aren't done. Today shows the tasks due today, done or not. A row is the task without `:note`. The note is hidden: no view shows it or can update it, so every update made through a view must keep it.

**Intention.** `{:inserts {id task} :updates {id {field value}} :deletes #{id}}`.
- Inserts are new tasks.
- Updates change `:name`, `:done` or `:due-day` of an existing task. Completion is `{:done true}` and postponement is `{:due-day d}`: both are updates and never deletes, even though each removes the task from one view.

## Policies

**Within one view** (`then`), a later action replaces an earlier one:
- A second rename of the same task replaces the first.
- An update of a task inserted in the same batch folds into the insert.
- A delete drops earlier updates of the task.
- Deleting a task inserted in the same batch removes the insert, which leaves nothing.

**Between views** (`merge-all`), merging is order-free:
- An equal insert, field value or delete from both views is kept once.
- Different values for one field of one task are a `:field` conflict.
- A delete together with an update or insert of the same id is a `:delete` conflict.
- Two different inserts of one id are an `:insert` conflict.
- Updates to disjoint fields of one task merge.

**Against the source** (`validate`):
- Inserting an existing id is `:exists`. Inserts aren't upserts, and nothing is overwritten through a map merge.
- An update or delete of a missing id is `:missing`.
- An update of `:note`, an unknown field or an ill-typed value is `:invalid`.

**Conflicts and normalization.** A conflict names its kind, the task id, the field, and each view's value. `submit` returns `{:ok source' :merged w}` or `{:error conflicts}`. `normalize` drops updates that request current values, and an empty merged intention returns the identical source.

**Pending edits and selection** (`reactive.tasks`):
- Panel actions never touch the source. They extend the panel's pending intention.
- Each panel shows its *preview*: the source with its own pending intention applied, but not the other panel's.
- **Apply batch** submits both pending intentions against the same source.
- On success, the source is swapped once and both pending intentions are cleared.
- On a conflict, the source, both pending intentions and the selection stay as they were, and the status line lists the conflicts. The user can correct them, for example with **Discard** in one panel, and apply again.
- Every batch is logged with its pending intentions, together with the merged intention or the conflicts.
- A selected row that leaves its panel's preview is deselected.
- New ids come from one shared counter, so two panels' inserts can't collide by accident.

## Worked batches

**Simultaneous (§2.3).** Ongoing adds "Buy egg" (id 6, due today). Today deletes 2 and renames 3 to "Stretch".
- Before the batch, Ongoing shows `1 3 6` with "Jog", and Today shows `3` as "Stretch".
- After the batch the source is `1 3 5 6`. Ongoing shows `[1 "Buy milk"] [3 "Stretch"] [6 "Buy egg"]` and Today shows `[3 "Stretch"] [6 "Buy egg"]`.
- Task 3 keeps its note "5 km".
- The models emit two notifications: Ongoing gets a change of row 1 (Today's rename), and Today gets the insert of row 1 (Ongoing's task). Neither panel is notified about its own edits again: it already showed them.

**Conflicting.** Ongoing adds "Buy egg" and renames 3 to "Run". Today renames 3 to "Stretch".
- Apply is rejected with `field #3 name {:ongoing "Run", :today "Stretch"}`.
- The source is identical, both pending intentions and selections are kept, and there are no model notifications.
- After Discard in Today, the batch applies "Run" and "Buy egg".

## Explicit intentions against the two baselines

| Scenario | Explicit intentions | Sequential commands | Diff of projected states |
|---|---|---|---|
| Paper batch | all three survive | same source | same source |
| Complete 3 in Ongoing | 3 done, still in Today | same | **3 deleted**, also lost from Today |
| Postpone 3 in Today | 3 due later, still in Ongoing | same | **3 deleted** |
| Both rename 3 | rejected, nothing changes | **later view wins silently** | rejected (same merge) |
| Complete 3 in Ongoing, delete 3 in Today | rejected (`:delete`) | depends on view order: delete, then the completion is blocked; or completion, then delete | **both become deletes and merge**: the completion is lost without a conflict |

`diff` infers an intention from a view's rows before and after, as a state-based `put` would; its intentions then go through the same merge. It turns a row that left the view into a delete. That is the paper's §2.4 ambiguity, and the checks show it losing task 3. Sequential commands keep that distinction, but they resolve conflicts by arrival order without telling either user.

## Results

**Pure checks** (`checks.intentions`):
- The paper batch, with every request preserved in the source and in each view (`source-preserves?`, `view-preserves?`, the paper's w ≤ v′ read on rows).
- Completion and postponement against deletion.
- Filter crossings in both directions.
- No-op batches, which return the identical source.
- Stability: three round trips of the empty batch and of the diffs of unchanged views leave the source identical.
- Every conflict kind, and atomicity: a conflict rejects the compatible edits too.

**Merge laws** over 15 single and compound actions:
- Identity and idempotence for all 15.
- Commutativity for all 225 pairs, 26 of which conflict.
- Preservation after every successful pair.
- Associativity for all 2,665 triples whose pairwise merges succeed; 2,403 of them merge as a whole. Commutativity and associativity aren't claimed for rejected merges.

**Qt** (`checks.tasks`):
- Both models run under a fatal `QAbstractItemModelTester`.
- After every click, each list (read through Qt's model interface), its current row and its button enablement are compared with the pure preview.
- Notifications are exact and contain no resets: the paper batch is above, an empty batch gives `[]`, a rejected batch gives `[]`, a postponement removes its row from Today at action time and the batch then adds nothing, and un-completing in Today inserts the row into Ongoing on apply.

**Negative controls**, each caught:
- last-writer-wins `merge-with`;
- completion implemented as deletion;
- an update that drops hidden fields;
- an Apply that submits each view on its own. In Qt, Ongoing's insert and "Run" reached the source before Today's conflict, and the source ended with "Stretch";
- a list update that skips rows entering its filter.

## Observations and limits

- **Notifications are relative to the preview.** Since each panel shows its own pending edits, a batch only notifies a panel about the *other* panel's accepted edits. A design without previews (rows change only on Apply) would notify both panels of everything. It would also make pending edits invisible, so the user couldn't see what they are about to submit.
- **Most of the code is policy, not mechanism.** The merge is about 30 lines. Conflict reporting, validation and within-view sequencing make up the rest of `domain.intentions`. No lens abstraction would have shortened it at this size. The UI needed pending-intention state, previews, Discard and a log, which is real complexity compared with immediate CRUD commands. It pays off only when two people (or two panes) edit truly at once.
- Not covered:
  - Batching is synchronous and local: no CRDT, replicas or network semantics.
  - There is no general partial-state lens, no `dup`/`filter` composition, and no incremental view maintenance; previews are recomputed from the source on every action.
  - There is no undo.
  - A conflict is resolved by the user (Discard, then re-enter). There is no per-conflict resolution UI.
