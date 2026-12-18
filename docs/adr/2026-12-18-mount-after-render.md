# Mount-scoped post-commit callback

Date: 2026-12-18

Status: **Accepted.** Implemented in `cljn-qt.ui` (bead `cljn-qt-2lc`). See "Implementation notes" at the end.

## Context

A view only returns data. Some work needs the widgets that a render has just
committed. Examples are writing derived native properties, measuring size
hints, refreshing sibling views and starting work that must not run before the
first committed tree. Today consumers sequence this themselves.
`../jank-time-tracker` (`534de59`) shows the patterns:

- **Render, then imperative updates.** `jktt/qt.jank` `render!` calls
  `ui/render!` and then `clock!`. `clock!` reads `(ui/ids mount)`, writes the
  ticker labels and fixes widths from size hints. Each caller must remember the
  pair. A render queued by a `:watch` would skip `clock!`, so the main mount has
  no `:watch`. A hand-written subscription replaces it.
- **Manual coalescing and liveness.** That subscription keeps its own `queued`
  flag and checks `(identical? ctx @current)` and `(qt/alive? win)` before
  rendering. `mount!` already provides the same coalescing and retirement for
  watched mounts.
- **Ordering by guesswork.** The `:loaded` warm-up chains two `qt/later!` calls
  ("Twice later: after the render job this same change queued"). This depends
  on queue order rather than on a commit having happened.
- **Render, then refresh another mount.** `reports.jank` and `projects.jank`
  call `ui/render!` on a second mount after updating shared state.

Reagent has `after-render`, and Replicant has render and lifecycle hooks. In
Qt, a zero-delay `qt/later!` is not equivalent. It runs after whatever is
already queued, not after a particular commit. It also says nothing about
failed or retired renders.

## Proposal

Add an `:after-render` option to `mount!`:

```clojure
(ui/mount! parent #(tracker-view ctx)
           {:watch [[(:state ctx) tracker-input]]
            :after-render (fn [m info] (clock! ctx))})
```

`(f m info)` runs on the GUI thread, synchronously, at the end of every render
of `m` that commits, whether the render was started by `mount!`, `render!` or a
watch. `info` is `{:initial? bool :replaced? bool :changed? bool}`, where
`:changed?` is false when the description was equal and nothing was parsed.

### Contract

1. **After publication.** The callback runs after `(ui/ids m)` and
   `(ui/root m)` refer to the new tree, the stats are updated and the
   `:render` observation has been emitted.
2. **Every committed render.** This includes initial, equal (pruned) and
   root-replacing renders. The callback checks `info` if it only cares about
   some of them. Equal renders are included because the tracker's `clock!`
   depends on time, not on the description.
3. **Not on failure.** It does not run when the view throws, parsing fails or
   reconciliation fails partway. In the last case the mount is dirty and the
   next successful render (a replacement) runs it.
4. **Not after retirement.** It does not run when the mount was retired
   before or during the render, for example when a write destroyed the
   owner. Check `@(:tree m)` immediately before calling it.
5. **No recursion.** A state change made inside the callback queues a render
   through the normal watch path and never renders synchronously. A call to
   `ui/render!` on the same mount from inside the callback throws. Without that
   rule, a callback that updates a watched atom could loop within one turn.
6. **Errors.** A throwing callback goes to `qt/on-error` with
   `:phase :after-render`. The commit stands, and the tree is not marked dirty.
   Under `{:on-error :quit}` the error is rethrown, as for render errors.
7. **No layout or paint guarantee.** The callback runs after native writes, not
   after Qt has laid out or painted. Size hints are current, but geometry may
   not be. Work that needs final geometry should use `qt/on-event!` with
   `:resize` or `:show`.
8. **Initial render.** For `mount!` the callback runs inside the same GUI call,
   after the watches and the initial catch-up check (`cljn-qt-zpv`). A
   catch-up render runs it again, with `:initial? false`.

### Not proposed

- **Per-node hooks** such as an `:after-render` prop. Per-widget work fits
  `:on-create` or ordinary props. A per-node update hook would run during
  reconciliation, before the whole commit is published.
- **Explicit flush** that drains a queued watch render synchronously. The
  `pending!` probe shows redundant view evaluation, but not incorrect output. A
  flush would need generations, so that an older queued job cannot consume a
  newer invalidation. Revisit only with a measured cost.
- **Disposers returned from `:on-create`.** That would change existing
  behavior. Cleanup of non-QObject resources needs a separate opt-in design.

## Alternatives considered

- **Status quo** (`ui/render!` followed by the caller's work). This works for
  explicit renders but cannot cover watched renders, so consumers give up
  `:watch` and coalesce by hand.
- **Observing `:render` events** (`qt/observe!`). Observers are process-wide
  tools, run with observation suppressed and identify the mount only by root
  ID. Using them for application logic mixes the tool stream with control flow.
- **A `qt/later!` inside the view.** This makes views impure and runs once per
  view evaluation, including failed and equal renders, with no ordering
  guarantee.

## Acceptance criteria

The option should ship only when a variant of the tracker passes all of these:

- `clock!` is attached as `:after-render`, and the main mount uses `:watch`
  with a selector instead of the hand-written subscription and `queued` flag.
- Clock ticks, resize behavior and ticker widths are unchanged.
- Stale-context rejection still holds. After a context rebuild, no callback
  runs for the old mount.
- The warm-up no longer uses the double `qt/later!`.

Tests in `ui-test`:

- Order: ids are published before the callback.
- `info` values for initial, equal, changed and replaced renders.
- No call after a view that throws, after a partial failure, or after
  unmounting or owner destruction during a render.
- An atom change inside the callback causes one queued render and no
  recursion.
- `ui/render!` called from inside the callback throws.
- A throwing callback reports `:phase :after-render`, and the tree stays
  committed.

## Implementation notes (2026-12-18)

- Implemented as proposed. The callback is skipped when `(:tree m)` is nil
  when it would run, which is the same check `retire!` relies on.
- **Writing this found a latent bug.** `render!` restored a retired mount's
  tree when a synchronous signal during reconciliation unmounted it, because
  it reset `(:tree m)` with the reconciled result unconditionally. A
  root replacement whose `:on-create` ended the mount had the same problem.
  Both paths now leave a retired mount retired, and delete a replacement root
  built for a mount that ended meanwhile.
- Covered in `ui-test` (`after-render-tests`): ordering and `info` for initial,
  equal, changed and replaced renders; no call after failure, unmount, or a
  write that unmounts; one queued render for a callback's state change;
  `render!` from the callback throws; a throwing callback is reported with
  `:phase :after-render` and the commit stands. Each assertion was checked
  against a deliberately broken implementation. Without the recursion guard
  the test binary crashes with a stack overflow.

## Consumer migration (2026-12-18)

`jank-time-tracker` `f53130d` meets the acceptance criteria above:

- The main mount now uses `{:watch [state] :after-render ...}`. `clock!` and
  the report warm-up run in the callback. The hand-written subscription,
  its `queued` flag, the `render!`-then-`clock!` pair and the double
  `qt/later!` are gone. `drop-content!` unmounts the tracker mount.
- Stale-context rejection is an `(identical? ctx @current)` check inside the
  callback. Before `setup!` publishes ctx, the parts `clock!` needs don't
  exist yet; after `drop-content!` the context is stale.
- `bb smoke` passed 295 of 295 checks, including ticker sizing and advance,
  "typing leaves the entry rows alone", "Reports warm-up and first refresh",
  and rebuild/refresh preserving the content root. `bb test` passed 77 tests
  with 377 assertions. (`ea67303` first fixed an existing AOT build failure
  in `reports.jank`.)
- `jank-synth` and the cljn-qt examples have no render-then-update code to
  migrate.
