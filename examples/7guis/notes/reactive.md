# Reactive experiments

Each `reactive.*` namespace changes one propagation decision in a named baseline and reuses its domain and, where possible, its widgets.

| Task | Baseline | What changes | Result |
|---|---|---|---|
| Timer | `mounted.timer` | A pure `step` folds timestamped `tick`/`reset`/`duration` inputs. | A reset between ticks counts only later time, and a raised duration doesn't charge for a pause. Inputs replay without sleeping ([`checks.timer-replay`](../checks/timer_replay.jank)). |
| Flight Booker | `mounted.flight`, `handles.flight` | Widgets built once; each edit derives status from one snapshot and writes only changed properties. | **No gain**: all three versions book correctly, at 41 lines against 33 and 31. No property-binding API is justified. |
| Circle Drawer | `handles.circles` | Events become commands (`[:menu x y]`, `[:preview d]`) folded by a pure `step`. | The menu target is an id captured at open; two previews undo as one; the trace runs without Qt. |
| CRUD | `mounted.crud` | Model reset replaced by `insert!`/`remove!`/`move!`/`changed!`, matched by person id. | No `modelReset`, so the selection and scroll survive. Not faster: n changes cost n notifications (unmeasured). |
| Cells | `handles.cells` | `edit-ordered` evaluates in dependency order and publishes after the turn. | A diamond's join runs once instead of twice; the planning pass visits every reachable edge. |

**Skipped on purpose:**

- **Counter.** One input, one output, no derived graph. `mounted.counter` already folds clicks into an atom, and its check shows three clicks before a render count three. A signal version would restate that fold.
- **Temperature Converter as a cycle.** With two fields, `:text-edited` already marks the field the user owns, so a conversion never echoes back and `100.00` stays as typed. Provenance or [RIVar-style](../../../docs/research/reactive-reading.md#glitches-and-cycles-two-different-problems) cyclic assignment would solve a problem this task doesn't have; it needs an example with three or more mutually constrained values.
- **Another Timer or Cells variant.** The timestamped fold and the ordered pass answer the questions those tasks raise. Distributed glitch freedom has no counterpart in a single-process GUI.
- **Mounted Circle Drawer and Cells.** See [Not implemented yet](../README.md#not-implemented-yet).

## What the papers change about the design

See also [Choosing semantics for a reactive 7GUIs variant](../../../docs/research/reactive-reading.md) for the follow-up reading behind these experiments. [Literature for the 7GUIs research](../../../docs/research/literature.md) lists the wider literature scan (multi-way constraints, stateful testing, interaction state machines, live state migration) and what each paper changes in the [research proposal](../../../docs/research/research-proposal.md).

- **[Kiss, *Comparison of Object-Oriented and Functional Programming for GUI Development*](https://github.com/7guis/7guis/blob/master/thesis.pdf), §§3.3–3.9.** Keep the awkward interactions: a date field must admit invalid text, and a dozen slider moves in Circle Drawer are one undo step. Compare how easily a reader can find a dependency and change it, not just line counts.
- **[Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4.** Decide ownership per *property*, not per widget. Application-owned values are derived: gauge, enabled, styles. Toolkit-owned values are observed: list selection, table edits. For shared properties such as editable text, merge user and application updates by listening to user-originated signals (`:text-edited`, `cellChanged` with blocked writes). Cursor, focus and scroll stay in Qt. Subscriptions live as long as their widgets: timers and menus are parented, models are parented to the window, and `ui/unmount!` destroys the tree.
- **[Salvaneschi, Hintz & Mezini, *REScala*](https://dl.acm.org/doi/epdf/10.1145/2577080.2577083), §§3–5.** A Qt "signal" is a discrete occurrence; a REScala signal is a value that can be sampled. Counter folds occurrences. Book samples the dates *on click* and does not book whenever they change. A changed-cell set drives incremental table writes. REScala's height-ordered propagation prevents glitches, but atom watches plus coalesced renders are not that guarantee. Here, related outputs are computed from one immutable snapshot and effects are published after the transition.
