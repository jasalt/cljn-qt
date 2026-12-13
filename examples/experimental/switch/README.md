# Switch: reset, pause, history

GitHub #10, after Czaplicki's switchable counters.

## Question

Czaplicki's script: five clicks, switch counter A out, five more clicks, switch it back. Is the answer 0, 5 or 10? Is that answer one policy decision in the domain, or a side effect of where the widgets keep state?

## Run

```sh
devenv shell
examples/experimental/switch/run handles.switch
examples/experimental/switch/run mounted.switch
examples/experimental/switch/run checks          # offscreen
```

Code: [`domain.switch`](domain/switch.jank), [`mounted.switch`](mounted/switch.jank), [`handles.switch`](handles/switch.jank), [`checks.switch`](checks/switch.jank). `support.trace` is a copy of the 7GUIs version.

## Result

One pure step function with a policy (Winograd-Cort & Hudak's terms):
- **reset** (0): the count is discarded on switch-out;
- **pause** (5): the hidden counter keeps its count and receives nothing;
- **history** (10): every counter counts every click.

`mounted.switch` uses one view for all three policies; hiding a counter removes its widgets under every policy, and the check asserts that. `handles.switch` keeps the count in the counter's own `QLabel`, so switching destroys it and the answer is 0 with no reset code. Pause and history would need the count moved out of the widget, at which point the design becomes the mounted one.

`preserves` over a seeded 40-event run, with P = "A's count". The table gives the number of states where P breaks:

| G | reset | pause | history |
|---|---|---|---|
| switch out and back | 6 | 0 | 0 |
| switch out, 5 clicks, switch back | 6 | 0 | 14 |

History keeps one number per counter, not a log, so 10,000 clicks still leave two numbers. *Duplicate* (copying A into a new counter C) needs no new mechanism, because the state is a value outside the view.

Mutants caught: an invisible-but-alive widget for A, and pause delivering clicks to hidden counters.

## Decision

Widget-owned state is reset state. Any other answer requires moving state out of the widget. No library change.

## Limits

Duplicate is checked in the domain only. The GUI has no duplicate action.
