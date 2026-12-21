# Windows 11 x86-64

## Plan and progress

| Milestone | Status |
| --- | --- |
| Reuse the wxWidgets VM and install Qt Base | Verified |
| Build and link the counter with CLANG64 | Verified imports of Qt6Widgets, Qt6Gui and Qt6Core DLLs |
| Check integer widths and run the standard suite offscreen | In progress: `convert-test` builds and runs, but one assertion fails; the suite is not yet run |
| Check moc, experimental dynamic classes and JIT startup | Pending |
| Verify native desktop behavior | Pending |

Packaging and CI are out of scope.

## Findings so far

- `<windows.h>` defines `pascal` as `__stdcall`, so `conv::pascal` could not compile. It is now `pascal_case`.
- Windows is LLP64, so `cpp/long` is 32-bit. Ids, indexes and integer property values are now cast through `cpp/qint64`. Native signatures already used `long long`.
- `usleep` is declared by `unistd.h` for the JIT but not for AOT compiled code. Tests use `QThread::msleep` and `QThread::usleep` instead.
- `counter.exe` links `Qt6Widgets.dll`, `Qt6Gui.dll` and `Qt6Core.dll` with no extra flags.
- `convert-test` fails one assertion on Windows. The assertion text is not captured yet; `checked` now prints it. The new `item-data` index check at 2^32 is the first suspect, since it is new.

## Blocked

The Windows VM stopped answering SSH on port 2222 after the Lima VM rebooted during the session. The web console on 8006 and RDP on 3389 answer, but `sshd` resets the connection before the key exchange. The container probably needs `podman restart win11` on the Fedora host, or `sshd` needs a restart inside Windows. Remaining steps below can't run until then.

Next, in order:

1. `scripts/win-sync.sh`, then `./run convert-test` to read the failing assertion.
2. `./run-tests` offscreen.
3. `moc-test`, `qobject-test`, `class-test`, then `JQT_TEST_DYNAMIC=1`.
4. `./dev counter` for JIT and nREPL startup.
5. Native desktop checks over RDP.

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
