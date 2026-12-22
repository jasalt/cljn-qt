#!/usr/bin/env bash
# REPL reload walk-through in JIT mode (release check). Edits a scratch copy
# of scripts/reload-check/view.jank, never the repository.
set -euo pipefail
cd "$(dirname "$0")/.."
name=reload-check
source scripts/qt-flags.sh
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
cp -r scripts/reload-check "$root/reload"
export RELOAD_ROOT=$root
QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-offscreen} \
  "$JANK" "${flags[@]}" --module-path "$module_path:$root" run-main reload.main | tee "$root/out"
grep -qx 'reload walk-through passed' "$root/out"
