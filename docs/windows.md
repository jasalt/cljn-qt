# Windows 11 x86-64

## Plan and progress

| Milestone | Status |
| --- | --- |
| Reuse the wxWidgets VM and install Qt Base | Verified |
| Build and link the counter with CLANG64 | Verified imports of Qt6Widgets, Qt6Gui and Qt6Core DLLs |
| Check integer widths and run the standard suite offscreen | In progress: all 15 standard tests build; 5 pass, 4 hang, 1 fails and 5 are not yet run (see Test status) |
| Check moc, experimental dynamic classes and JIT startup | Pending |
| Verify native desktop behavior | Pending |

Packaging and CI are out of scope.

## Findings so far

- `<windows.h>` defines `pascal` as `__stdcall`, so `conv::pascal` could not compile. It is now `pascal_case`.
- Windows is LLP64, so `cpp/long` is 32-bit. Ids, indexes and integer property values are now cast through `cpp/qint64`. Native signatures already used `long long`.
- `usleep` is declared by `unistd.h` for the JIT but not for AOT compiled code. Tests use `QThread::msleep` and `QThread::usleep` instead.
- `counter.exe` links `Qt6Widgets.dll`, `Qt6Gui.dll` and `Qt6Core.dll` with no extra flags.
- `convert-test` passed after `rm -rf target`, but failed one assertion on the run before. The cause is unconfirmed; a stale compile cache is a guess. Clean `target` after changing sources or flags until this is understood.
- `(flush)` throws `TODO: port flesh` in this ClojureNative revision, so don't use it in tests (see `docs/clojurenative-gotchas.md`).
- A backgrounded process keeps the SSH session open. Start test runs with `scripts/win-test.ps1`, which sets a per-test timeout and redirects output to files.

## Test status

Offscreen, `OPT=0`, ClojureNative `5756c34b4`, Qt 6.12.1. Hangs print nothing; no cause is known yet.

| Test | Result |
| --- | --- |
| convert-test | Pass |
| paint-test | Pass |
| widget-test | Pass |
| resource-test | Pass |
| task-test | Pass |
| native-test | Hangs after printing the start of `run-tests`; which step varies between runs, and CPU stays busy (about 1 core), so it spins instead of waiting |
| model-test | Hangs |
| smoke-test | Hangs |
| moc-test | Hangs |
| start-test | Fails: `cljn-qt: GUI thread busy` (5000 ms timeout) |
| qobject-test, class-test, ui-test, observe-test, test-test | Build; not run (the runner stopped after the first hang) |

The tests that pass don't run a nested event loop or block a worker waiting on the GUI thread. The ones that hang or fail seem to. `start-test` and `native-test` both involve a worker thread calling into the GUI thread. That is the next thing to look at, along with how `qt/gui` waits.

Next, in order:

1. Read `qt/gui` and `later!` in `core.jank` and `kernel.hpp` for a wait that depends on POSIX behavior or on thread scheduling.
2. Run the five unrun tests with `scripts/win-test.ps1`.
3. `JQT_TEST_DYNAMIC=1`, then `./dev counter` for JIT and nREPL startup.
4. Native desktop checks over RDP.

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
