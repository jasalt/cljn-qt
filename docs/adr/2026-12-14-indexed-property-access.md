# Cache Qt property indexes in the class spec

Date: 2026-12-14

## Context

`cljn-qt.core` already reflected each class once, but every `qt/get` and
`qt/set!` converted the keyword back to a Qt name and called
`indexOfProperty`. Some writes repeated the lookup for conversion and
again for the write. The initial reflection already had both the native
name and the index.

## Decision

Cache the index, native name, kind, writability and class under each
property keyword in the private class spec. Keep the highest index for
redeclared properties: `QDialog` makes `QWidget`'s read-only `modal`
property writable.

Pass the index to the kernel for reads, writes and resets. Retrieve the
`QMetaProperty` from the live object's meta-object and reuse it for
conversion, equality checks and writing. Keep keyword validation and
error reporting in ClojureNative. `qt/describe` and `qt/props` retain
their public return shapes.

## Consequences

The cache assumes a stable property layout for each Qt class name.
Runtime meta-object versions have distinct class names. A future backend
that changes the layout under the same name must change the cache key or
invalidate the entry before reusing it.

In `./run bench B1` (offscreen, 20,000 calls per case), `qt/get :value`
fell from 18.48 to 0.64 µs per call and `qt/set! :value` from 20.07 to
1.65 µs. The indexed figures are medians of three runs. B1 repeats the
same value, so the write result measures the equal-value path, not the
cost of changing widget state. The benchmark does not isolate name
conversion from native lookup. Further native lowering needs separate
workload evidence.
