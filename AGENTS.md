Use `nix develop`. It builds upstream ClojureNative, pinned in `flake.lock`; `../clojurenative` is a source checkout for reference. Do not add devenv.

- "jank" was renamed ClojureNative 2026-12-11, see https://jank-lang.org/blog/2026-12-11-clojurenative/ if there's issues.

- Atomic commits

Do not refer anything "hand-written" or other way in which can be mixed up as content being human-made so that distinction of LLM generated content stays clear. Do not use "We" or other anthropomorphisms, prefer e.g. "Clankers" and preferably singular form when there's no reason.

Never report anything upstream (no issues, PRs or comments on ClojureNative or other external projects). Bugs found go only as local drafts in `docs/upstream-issues/<date>-<slug>/` with reproducible examples, as in [../AGENTS.md](../AGENTS.md). Earlier drafts are in `docs/clojurenative-issues.md`; check them for duplicates, but don't add new ones there.

GitHub issues of this repository are sunset (archived in `docs/github-issues/`). Track tasks only in beads (`bd`); don't open or comment on GitHub issues.

## Native helpers

Follow "Native C++ interop" in [../AGENTS.md](../AGENTS.md). Reuse these:

- `jqt::rooted_value`: a ClojureNative value held by Qt
- `jqt::guard`: wraps every callback invoked by Qt
- `jqt::caught_error`: an exception kept beyond its catch block
- `jqt::uncollectable`: a GC root for any other reference kept in memory the GC doesn't scan
- `jqt::conv::*`: value conversions; don't write new ones inline
- `jqt::conv::plain_text`: text for an API that ends at a NUL; rejects embedded NULs
- `cljn-qt.convert/int32`: wrap every caller-supplied argument of `(cpp/cast cpp/int ...)`,
  which otherwise drops the upper bits
- `jqt::diagnostic::runtime_exception`: a caught `jank::error_ref` as ex-info, keeping its details
- `jqt::id_of` / `jqt::object`: ids instead of stored QObject pointers

Positive examples and their regression tests:

- `resource.hpp`: shared GC-owned holder, explicit destruction and finalization;
  tested by `resource_test.jank`, including `with-meta`, forced GC and racing release
- `convert.hpp`: length-aware strings and checked conversions; tested by `convert_test.jank`
- `kernel.hpp::int_fits`: checked property narrowing
- `widget.hpp`: safe base/fallback behaviour for Qt overrides
- `native.jank`: scoped typed pointers and exception translation

Project-specific rules:

- Follow [the threading contract](docs/qt-api/threads.md). Never block the GUI
  thread on a worker. Qt thread pools are for pure C++ until ClojureNative
  execution and GC thread registration have been tested in a throwaway process.
- Make each native header self-contained: `#pragma once`, direct includes, and
  `inline` header functions/globals. Run `scripts/check-headers.sh [header.hpp ...]`
  in `nix develop` after changing one.
- Avoid `thread_local` in JIT headers; see
  `../jank-time-tracker/docs/upstream-issues/2026-12-14-jank-inline-thread-local-jit/`.
- For reflective calls, validate `QMetaType`, use `jqt::type_name(type)`
  in messages (`type.name()` can be null), and keep correctly typed argument/result storage alive
  through `invoke`.

<!-- BEGIN BEADS INTEGRATION v:1 profile:minimal hash:1105d646 -->
## Beads Issue Tracker

This project uses **bd (beads)** for issue tracking. Run `bd prime` to see full workflow context and commands.

### Quick Reference

```bash
bd ready              # Find available work
bd show <id>          # View issue details
bd update <id> --claim  # Claim work
bd close <id>         # Complete work
```

### Rules

- Use `bd` for ALL task tracking — do NOT use TodoWrite, TaskCreate, or markdown TODO lists
- Run `bd prime` for detailed command reference and session close protocol
- Use `bd remember` for persistent knowledge — do NOT use MEMORY.md files

**Architecture in one line:** issues live in a local Dolt DB; sync uses `refs/dolt/data` on your git remote; `.beads/issues.jsonl` is a passive export. See https://github.com/gastownhall/beads/blob/main/docs/core-concepts/sync-concepts.md for details and anti-patterns.

## Agent Context Profiles

The managed Beads block is task-tracking guidance, not permission to override repository, user, or orchestrator instructions.

- **Conservative (default)**: Use `bd` for task tracking. Do not run git commits, git pushes, or Dolt remote sync unless explicitly asked. At handoff, report changed files, validation, and suggested next commands.
- **Minimal**: Keep tool instruction files as pointers to `bd prime`; use the same conservative git policy unless active instructions say otherwise.
- **Team-maintainer**: Only when the repository explicitly opts in, agents may close beads, run quality gates, commit, and push as part of session close. A current "do not commit" or "do not push" instruction still wins.

## Session Completion

This protocol applies when ending a Beads implementation workflow. It is subordinate to explicit user, repository, and orchestrator instructions.

1. **File issues for remaining work** - Create beads for anything that needs follow-up
2. **Run quality gates** (if code changed) - Tests, linters, builds
3. **Update issue status** - Close finished work, update in-progress items
4. **Handle git/sync by active profile**:
   ```bash
   # Conservative/minimal/default: report status and proposed commands; wait for approval.
   git status

   # Team-maintainer opt-in only, unless current instructions forbid it:
   git pull --rebase
   git push
   git status
   ```
5. **Hand off** - Summarize changes, validation, issue status, and any blocked sync/commit/push step

**Critical rules:**
- Explicit user or orchestrator instructions override this Beads block.
- Do not commit or push without clear authority from the active profile or the current user request.
- If a required sync or push is blocked, stop and report the exact command and error.
<!-- END BEADS INTEGRATION -->

<!-- BEGIN BEADS CODEX SETUP: generated by bd setup codex -->
## Beads Issue Tracker

Use Beads (`bd`) for durable task tracking in repositories that include it. Use the `beads` skill at `.agents/skills/beads/SKILL.md` (project install) or `~/.agents/skills/beads/SKILL.md` (global install) for Beads workflow guidance, then use the `bd` CLI for issue operations.

### Quick Reference

```bash
bd ready                # Find available work
bd show <id>            # View issue details
bd update <id> --claim  # Claim work
bd close <id>           # Complete work
bd prime                # Refresh Beads context
```

### Rules

- Use `bd` for all task tracking; do not create markdown TODO lists.
- Run `bd prime` when Beads context is missing or stale. Codex 0.129.0+ can load Beads context automatically through native hooks; use `/hooks` to inspect or toggle them.
- Keep persistent project memory in Beads via `bd remember`; do not create ad hoc memory files.

**Architecture in one line:** issues live in a local Dolt DB; sync uses `refs/dolt/data` on your git remote; `.beads/issues.jsonl` is a passive export. See https://github.com/gastownhall/beads/blob/main/docs/core-concepts/sync-concepts.md for details and anti-patterns.
<!-- END BEADS CODEX SETUP -->
