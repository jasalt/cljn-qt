# Switch: reset, pause, history (#10)

Czaplicki's switchable counters, outside 7GUIs: one propagation decision (where a switched-out counter's count lives) changed in a `handles/` and a `mounted/` baseline. Moved out of `examples/7guis` because it is not one of the seven tasks.

```sh
devenv shell
examples/experimental/switch/run checks          # every check, offscreen
examples/experimental/switch/run handles.switch
examples/experimental/switch/run mounted.switch
```

Shared code is copied, not imported, so the experiment doesn't depend on 7GUIs: `support.trace` (seeded traces and shrinking) is a copy of the 7GUIs version, and `support.user` holds the run/step helpers. User input comes from `cljn-qt.test`.

**Switch** ([`checks.switch`](checks/switch.jank), #10). `preserves` runs over a seeded 40-event run. P is "A's count", and the table gives the number of states where it breaks:

| G | reset | pause | history |
|---|---|---|---|
| switch out and back | 6 | 0 | 0 |
| switch out, 5 clicks, switch back (Czaplicki) | 6 | 0 | 14 |

**Switch: reset, pause, history** (#10; [`domain.switch`](domain/switch.jank), [`mounted.switch`](mounted/switch.jank), [`handles.switch`](handles/switch.jank)). Czaplicki's script is: five clicks, switch counter A out, five more clicks, switch it back. The answer is 0, 5 or 10, depending only on where the count lives and who receives clicks. That choice is one pure step function with a policy, named after Winograd-Cort & Hudak:
- **reset** (0): the count is discarded on switch-out;
- **pause** (5): non-interfering choice; the hidden counter keeps its count and receives nothing;
- **history** (10): the switched-out branch keeps running; every counter counts every click.

The mounted version is the same view for all three; only the atom's policy differs. Hiding a counter removes its node, and [`checks.switch`](checks/switch.jank) asserts that its widgets are destroyed under every policy, so no answer relies on a hidden live widget. Keeping A as an invisible widget instead is caught. `handles.switch` keeps the count in the counter's own `QLabel`, so switching destroys it and the answer is 0 with no reset code. Widget-owned state *is* reset. Pause and history would need the count moved out of the widget, at which point it becomes the mounted design.

Memory (Czaplicki, Krishnaswami): history keeps one number per counter, so 10 000 clicks still leave two numbers. Asking "which clicks" would need a log, O(clicks). *Duplicate* (Winograd-Cort & Hudak's example) copies A's count into a new counter C. After that the two diverge, with no new mechanism, because state is a value outside the view. It is checked in the domain only. Making pause deliver clicks to hidden counters is caught.
