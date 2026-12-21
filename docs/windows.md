# Windows 11 x86-64

## Plan and progress

| Milestone | Status |
| --- | --- |
| Reuse the wxWidgets VM and install Qt Base | Verified |
| Build and link the counter with CLANG64 | Verified imports of Qt6Widgets, Qt6Gui and Qt6Core DLLs |
| Check integer widths and run the standard suite offscreen | Verified: `./run-tests` passes all 15 (one known intermittent exit crash, see Findings) |
| Check moc, experimental dynamic classes and JIT startup | Pending |
| Verify native desktop behavior | Pending |

Packaging and CI are out of scope.

## Findings so far

- `<windows.h>` defines `pascal` as `__stdcall`, so `conv::pascal` could not compile. It is now `pascal_case`.
- Windows is LLP64, so `cpp/long` is 32-bit. Ids, indexes and integer property values are now cast through `cpp/qint64`. Native signatures already used `long long`.
- `usleep` is declared by `unistd.h` for the JIT but not for AOT compiled code. Tests use `QThread::msleep` and `QThread::usleep` instead.
- `counter.exe` links `Qt6Widgets.dll`, `Qt6Gui.dll` and `Qt6Core.dll` with no extra flags.
- **Root cause of the hangs and `GUI thread busy`:** `clojure.string/lower-case` and `upper-case` construct `std::locale{""}` on every call, about 30 ms each on Windows. `cljn-qt.convert/kebab` called them per character, so reflecting a class took seconds and hit the 5 s GUI-thread timeout. `convert.jank` now converts ASCII case itself, which is correct for Qt names (see `docs/clojurenative-issues.md`).
- **Intermittent exit crash (open):** in about 1 of 5 runs, a binary that resolved a stack trace (for example with `ex-map`, as `native-test` does) segfaults in cpptrace's exit-time destructor for its cached libdwarf resolvers (`dwarf_dealloc_die` under `~dwarf_resolver`). It exits with 139 and loses buffered output, which `run-tests` reports as `exited non-zero` with no output. Switching cpptrace to `cache_mode::hybrid` stops the crash, but then every `ex-info` repeats `SymInitialize`, and `resource-test` ran past 300 s. `jank.exe` also doesn't export cpptrace symbols to the JIT. So no workaround is applied yet; the details are in `docs/clojurenative-issues.md`.
- Earlier one-off failures after syncing came from stale binaries: `tar` restored the Lima mtimes, so `run` did not rebuild. `scripts/win-sync.sh` now extracts with `-m`.
- `(flush)` throws `TODO: port flesh` in this ClojureNative revision, so don't use it in tests (see `docs/clojurenative-gotchas.md`).
- A backgrounded process keeps the SSH session open, and scripts piped over SSH proved unreliable for long runs. Copy a script file and run `bash ~/x.sh </dev/null >log`, or run single tests with `scripts/win-test.ps1`, which sets a 45 s timeout, runs from the checkout root (`resource-test` writes `target/resource-test.png`) and redirects output to files.

## Test status

Offscreen, `OPT=0`, ClojureNative `5756c34b4`, Qt 6.12.1. `rm -rf target && OPT=0 ./run-tests` passes all 15 standard tests (`test-test` reports `{:pass 106, :fail 0}`). A run can still fail on the intermittent exit crash above. The exit prints `QThreadStorage: entry 0 destroyed before end of thread`, which is harmless.

Next, in order:

1. Decide on a workaround for the exit crash.
2. `JQT_TEST_DYNAMIC=1` (`dynamic-test`, `pyside-style-test`), then `./dev counter` for JIT and nREPL startup.
3. Native desktop checks over RDP.

`build.sh` and `dev` detect `MSYSTEM=CLANG64`, default to `~/clojurenative/compiler+runtime/build/jank.exe` (override `JANK`), use `;` for the module path and search `/clang64/bin` for DLLs. The `pkg-config` Qt library names work unchanged. The PE/COFF `-rpath` warning is harmless. Set `OPT=0` for faster exploratory builds. The compiler cache does not track flag changes; remove `target` before switching configurations.

## Setup

Use the Windows VM and compiler setup in [cljn-wxwidgets/docs/windows.md](https://github.com/jasalt/cljn-wxwidgets/blob/master/docs/windows.md), sections 1–3. The existing VM has ClojureNative `5756c34b4` and its pinned Clang `106644f6c` under MSYS2 CLANG64. Don't replace the pinned LLVM packages with stock Clang.

In the Windows **MSYS2 CLANG64** shell:

```bash
pacman -S --needed mingw-w64-clang-x86_64-{pkgconf,qt6-base}
cd ~
git -c core.autocrlf=false clone https://github.com/jasalt/cljn-qt.git
cd cljn-qt
pkg-config --modversion Qt6Widgets
```

Verified Qt 6.12.1-3 includes `moc.exe`, private QtCore headers and the `qoffscreen.dll` and `qwindows.dll` platform plugins. Keep `/clang64/bin` on PATH for DLL loading.

From Lima, `scripts/win.sh` runs stdin in **the Windows checkout**, not the local tree. Transfer changes before testing. For an offline checkout, a `git bundle create cljn-qt.bundle HEAD` transferred with SCP can replace the clone URL.

```bash
scripts/win.sh <<'EOF'
pwd
echo "$MSYSTEM"
./run counter --build-only
llvm-objdump -p target/counter.exe | grep 'DLL Name: Qt'
./run-tests
EOF
```
