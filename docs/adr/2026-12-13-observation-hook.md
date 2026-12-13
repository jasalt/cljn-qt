# One generic observation hook

Date: 2026-12-13

## Context

The 7GUIs gesture workbench (`cljn-qt-d5r.10`) wants to align raw Qt input,
pure state transitions and the native effects they cause: property writes,
signals, events and declarative renders. Example code could wrap `qt/set!`
and `qt/on!` locally, but it would miss writes made by `ui/mount!` and by other
libraries, and every tool would need its own wrappers. A workbench-specific
hook in the library would violate "no workbench names in cljn-qt".

## Decision

Add a single generic stream to `cljn-qt.core`:

- `(observe! key f)` / `(unobserve! key)` / `(unobserve!)`. Keys replace in
  place, like `on!` handler keys, so re-evaluating in a REPL never stacks
  observers.
- One plain map per occurrence: `:kind` plus `:seq` (process-wide,
  increasing) and `:t-ns`. Four kinds are emitted at the library's existing
  choke points: `:write` (`write!`, with old and new values read back
  from Qt), `:signal` (`dispatch!`), `:event` (`dispatch-event!`) and
  `:render` (`ui/render!`, with this render's stat deltas).
- `(observing)` and `(emit! m)` are public, so other namespaces (`paint`,
  models, applications) can add kinds without changing the core.
- Cost when unused: one atom deref per occurrence; no map is built.
- Observers run on the GUI thread after the occurrence. Occurrences caused
  by an observer are not observed, which prevents feedback loops in tools
  that display what they observe. A throwing observer goes through
  `on-error` with `:phase :observer`; dispatch and other observers continue.

## Consequences

Tools can record a native execution trace without wrappers and without
knowing which library made a write. Only occurrences that pass through
cljn-qt are visible: Qt's internal property changes, `cpp/` interop writes
and signals without a cljn-qt handler are not. Write observation costs two
extra property reads per write while an observer is registered. Because
the stream is in-process and synchronous, an observer that is slow slows
the GUI; tools should buffer and render later (`later!`).
