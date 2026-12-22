# AOT binary segfaults at exit on Windows after resolving a stack trace

Status: found 2026-12-21 in cljn-qt on Windows 11 x86-64 (MSYS2 CLANG64);
not reported yet.
Upstream: [clojurenative/clojurenative issues](https://github.com/clojurenative/clojurenative/issues).
Duplicate check: not done (no upstream search from this checkout).

Run `./run.sh`, with `JANK` pointing at the compiler/runtime build if `jank`
isn't on `PATH`. Expected on Windows: `repro` has a few non-zero exits with
139 (SIGSEGV) and no output, while `control` has none. Example:

```text
repro run 3: exit 139, 0 output lines
repro: 1/25 runs exited non-zero
control: 0/25 runs exited non-zero
```

---

## Issue draft

**Title:** AOT binary segfaults at exit on Windows after resolving a stack trace

## Description

An AOT binary that has resolved a stack trace (for example with `ex-map`)
sometimes segfaults at process exit on Windows. The exit status is 139 and
buffered stdout is lost, so the last lines the program printed are missing.

In cljn-qt's test suite this shows up as a test binary that exits non-zero
with no output (often `native-test`, which calls `ex-map`), while the same
binary passes when rerun.

## Reproduction steps

`src/trace_exit.jank`:

```clojure
(ns trace-exit)

(defn -main [& _]
  (println "trace frames:" (count (:trace (ex-map (ex-info "probe" {})))))
  (println "done"))
```

`src/trace_control.jank` is the same without the `ex-map` call. `run.sh`
AOT-compiles both with `jank -O0 --module-path src compile ... --name ...`
and runs each 30 times:

```sh
JANK=/path/to/jank.exe ./run.sh
```

Observed: 4 of 30 runs of `repro` (another session: 1 of 25) exited 139 with
no output; 0 of 25 runs of `control` did. Using the same source with no Qt
dependencies reproduces it.

Under gdb, after the process prints its output and begins exiting:

```text
Thread 1 received signal SIGSEGV, Segmentation fault.
#0  dwarf_dealloc_die (die=0x9a4e110) at .../libdwarf/src/lib/libdwarf/dwarf_alloc.c:902
#1  cpptrace::v1::detail::libdwarf::die_object::release
#2  cpptrace::v1::detail::libdwarf::die_object::~die_object
#3  ...::dwarf_resolver::compile_unit::~compile_unit
...
#23 __dtor__...cpptrace.v1.detail.libdwarf.get_resolver...::resolver_map
#24 ucrtbase!bsearch_s
#25 ucrtbase!_execute_onexit_table
#30 __tmainCRTStartup
```

The same run without resolving a trace (`control`) does not crash.

## Cause and observations

With the default `cache_mode::prioritize_speed`, cpptrace caches libdwarf
resolvers in a function-local static `resolver_map` in
`third-party/cpptrace/src/symbols/symbols_with_libdwarf.cpp` (`get_resolver`).
At exit that static's destructor destroys each cached `dwarf_resolver`.
`~dwarf_resolver` calls `finish_debug()`, then its `compile_unit` members
(`cu_cache`) are destroyed and their `die_object`s release DIEs. The crash is
in that exit-time teardown in `third-party/cpptrace`.

Two related findings:

- Calling `cpptrace::experimental::set_cache_mode(cpptrace::cache_mode::hybrid)`
  before any trace prevented the crash (0 of 30 runs). However, in that mode
  `ensure_syminit()` in `dbghelp_utils.cpp` no longer reuses its SymInitialize
  cache, so every `ex-info` trace runs `SymInitialize` again. In a Qt app
  where many exceptions were created, a test went from about 10 s to over
  300 s. So this avoids the segfault but is not a usable workaround as-is.
- The JIT compiles ClojureNative code against `jank.exe`, which does not
  export cpptrace's symbols (`set_cache_mode` could not be resolved from JIT
  code: `LLVM ERROR: Program used external function ... which could not be
  resolved`). Setting the cache mode from jank code therefore only works in
  AOT builds that link the symbol from `libjank`.

Expected: resolving a trace never crashes at exit, and the cached symbol
lookup stays fast on Windows.

## Environment

- Windows 11 x86-64, MSYS2 CLANG64
- ClojureNative `5756c34b4`
- clang 23.0.0git (pinned `jank-lang/llvm-project` `106644f6c`)
- Qt 6.12.1 (the crash reproduces without Qt)

## I acknowledge that
- [ ] I have searched the ClojureNative repository (both open and closed Issues) and confirm this is not a duplicate of an existing issue.
- [ ] I have checked the "Preview" tab on all text fields to ensure that everything looks right, and have wrapped all configuration and code in code blocks with a group of three backticks (` ``` `) on separate lines.
