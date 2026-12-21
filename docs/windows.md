# Windows 11 x86-64

## Plan and progress

| Milestone | Status |
| --- | --- |
| Reuse the wxWidgets VM and install Qt Base | Verified |
| Build and link the counter with CLANG64 | Pending |
| Check integer widths and run the standard suite offscreen | Pending |
| Check moc, experimental dynamic classes and JIT startup | Pending |
| Verify native desktop behavior | Pending |

Packaging and CI are out of scope.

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
pkg-config --cflags --libs Qt6Widgets
EOF
```
