#!/usr/bin/env bash
# Copy the given paths (default: tracked and modified files) to the Windows checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
if (($#)); then paths=("$@"); else mapfile -t paths < <(git ls-files -mo --exclude-standard; git ls-files); fi
archive=$(mktemp --suffix=.tgz)
trap 'rm -f "$archive"' EXIT
printf '%s\n' "${paths[@]}" | sort -u | while read -r p; do [[ -e $p ]] && echo "$p"; done | tar czf "$archive" -T -
scp -q -P 2222 "$archive" Docker@host.lima.internal:C:/msys64/home/Docker/cljn-qt-sync.tgz
# -m stamps files with the extraction time: run and build.sh rebuild by mtime,
# and keeping the Lima mtimes left binaries stale after a header change.
echo 'tar xzmf ~/cljn-qt-sync.tgz' | scripts/win.sh
