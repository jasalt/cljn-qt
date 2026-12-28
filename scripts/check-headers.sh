#!/usr/bin/env bash
# Compile each native header on its own with -Wall -Wextra -Werror, so a header
# that relies on another one's includes fails here. Qt and ClojureNative headers are
# system headers: their warnings are hidden.
# Usage: scripts/check-headers.sh [header.hpp ...]   (default: all)
# JANK, CXX and JANK_EXTRA_FLAGS override the tools and add flags.
set -euo pipefail
cd "$(dirname "$0")/.."
health=$("${JANK:=jank}" check-health 2>&1) || { printf '%s\n' "$health" >&2; exit 1; }
field() { sed -nE "s/.*$1: (.*) \(found\).*/\1/p" <<<"$health" | head -n 1; }
: "${CXX:=$(field 'configured clang path')}"
resources=$(field 'jank resolved resource dir')
[[ -n $CXX && -n $resources ]] || { echo "check-headers: $JANK check-health names no clang or resource dir" >&2; exit 1; }

# The defines are ClojureNative's own (jank_common_compiler_flags in its CMakeLists.txt).
# resource.hpp uses the atomic shared_ptr functions, deprecated in C++20. Check
# that libc++ has std::atomic<std::shared_ptr> before replacing them.
flags=(-std=gnu++20 -fsyntax-only -Wall -Wextra -Werror -Wno-deprecated-declarations
       -Wno-unused-command-line-argument
       -DGC_THREADS -DPOINTER_MASK=0x0000FFFFFFFFFFFF -DIMMER_HAS_LIBGC=1
       -DIMMER_TAGGED_NODE=0 -DHAVE_CXX14=1 -DQT_NO_KEYWORDS
       -I src -isystem "$resources/include")
qt_cflags=$(pkg-config --cflags Qt6Widgets Qt6DBus Qt6Test)
read -r -a words <<<"${qt_cflags//$'\n'/ } ${JANK_EXTRA_FLAGS:-}"
for f in "${words[@]}"; do
  case $f in
    -I?*) flags+=(-isystem "${f:2}") ;;
    -F?*) flags+=(-iframework "${f:2}") ;;
    *) flags+=("$f") ;;
  esac
done
qt_inc=$(pkg-config --variable=includedir Qt6Core)
[[ $(uname -s) == Darwin ]] || flags+=(-isystem "$qt_inc")
private=$qt_inc/QtCore/$(pkg-config --modversion Qt6Core)

(($#)) || set -- src/cljn_qt/*.hpp
failed=0
for header in "$@"; do
  extra=()
  if grep -q '_p\.h>' "$header"; then
    if [[ ! -d $private/QtCore/private ]]; then
      echo "skip $header (no Qt private headers)"
      continue
    fi
    extra=(-isystem "$private" -isystem "$private/QtCore")
  fi
  if "$CXX" "${flags[@]}" ${extra[@]+"${extra[@]}"} -x c++ - <<<"#include \"$PWD/${header#"$PWD"/}\""; then
    echo "ok   $header"
  else
    echo "FAIL $header" >&2
    failed=1
  fi
done
exit "$failed"
