#!/usr/bin/env bash
# AOT-compile and run the repro and control repeatedly. On Windows, some runs
# exit 139 (SIGSEGV) at exit and lose buffered stdout (no "done").
set -euo pipefail
JANK=${JANK:-jank}
cd "$(dirname "$0")"
rm -rf target
"$JANK" -O0 --module-path src compile trace-exit --name repro
"$JANK" -O0 --module-path src compile trace-control --name control
bin() { local b=target/$1; [[ ${MSYSTEM:-} == CLANG64 ]] && b+=.exe; printf '%s' "$b"; }
runs=${RUNS:-30}
for name in repro control; do
  crashes=0
  b=$(bin "$name")
  for i in $(seq 1 "$runs"); do
    rc=0; out=$("$b" </dev/null 2>&1) || rc=$?
    if ((rc != 0)); then
      crashes=$((crashes + 1))
      printf '%s run %d: exit %d, %d output lines\n' "$name" "$i" "$rc" "$(printf '%s\n' "$out" | grep -c .)"
    fi
  done
  printf '%s: %d/%d runs exited non-zero\n' "$name" "$crashes" "$runs"
done
