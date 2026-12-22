#!/usr/bin/env bash
# Launch every runnable example in JIT mode, offscreen, and check that it opens
# a window: scripts/smoke-examples.sh [namespace ...]
# Skipped by default: dbus-monitor (needs a session bus), and dynamic-demo and
# pyside-style-demo (need Qt's private headers). examples/experimental has its
# own module roots and isn't covered.
set -euo pipefail
cd "$(dirname "$0")/.."
name=smoke-examples
source scripts/qt-flags.sh
if (($# == 0)); then
  while IFS= read -r f; do
    ns=${f%.jank} ns=${ns#examples/7guis/} ns=${ns#examples/}
    ns=${ns//\//.} ns=${ns//_/-}
    case $ns in
      checks.*|bench.*|cljn-qt.dev-*|cljn-qt.dbus-monitor|cljn-qt.dynamic-demo|cljn-qt.pyside-style-demo) ;;
      *) set -- "$@" "$ns" ;;
    esac
  done < <(grep -rl --include='*.jank' '^(defn -main' examples/7guis examples/cljn_qt | sort)
fi
out=$(mktemp)
trap 'rm -f "$out"' EXIT
QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-offscreen} \
  "$JANK" "${flags[@]}" --module-path "$module_path:examples/7guis:scripts" run-main smoke-examples -- "$@" | tee "$out"
opened=$(grep -c '^ok: ' "$out" || true)
echo "$opened of $# examples opened a window"
[[ $opened == "$#" ]]
