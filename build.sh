#!/usr/bin/env bash
# AOT compile examples/cljn_qt/<name>.jank or test/cljn_qt/<name>.jank.
set -euo pipefail
cd "$(dirname "$0")"
name=${1:?usage: ./build.sh <example>}
OPT=${OPT:-2}
source scripts/qt-flags.sh
# Outside `nix develop`, Nix ClojureNative needs the host loader/glibc to use system Qt.
jank_real=$(readlink -f "$(command -v "$JANK")")
if [[ -z ${JQT_NIX_ENV:-} && $jank_real == /nix/store/* ]]; then
  nix_bin=$(dirname "$jank_real")
  sys=$PWD/target/jank-sys
  if [[ ! -x $sys/bin/.jank-wrapped || $sys/bin/.jank-wrapped -ot $nix_bin/.jank-wrapped ]]; then
    mkdir -p "$sys/bin"
    install -m 755 "$nix_bin/.jank-wrapped" "$sys/bin/.jank-wrapped"
    rpath=$(patchelf --print-rpath "$sys/bin/.jank-wrapped")
    patchelf --set-interpreter /lib64/ld-linux-x86-64.so.2 \
             --set-rpath "/usr/lib64:$rpath" "$sys/bin/.jank-wrapped"
    ln -sfn "$(dirname "$nix_bin")/lib" "$sys/lib"
    { sed '$d' "$nix_bin/jank"
      echo "exec \"$sys/bin/.jank-wrapped\" \"\$@\""; } > "$sys/bin/jank"
    chmod +x "$sys/bin/jank"
  fi
  JANK=$sys/bin/jank
  export JANK_EXTRA_FLAGS=" -Wl,--allow-shlib-undefined -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2${JANK_EXTRA_FLAGS:+ $JANK_EXTRA_FLAGS}"
fi
if [[ -d target/_cache && -n $(find src -name '*.hpp' -newer target/_cache) ]]; then
  rm -rf target/_cache
fi
"$JANK" -O"$OPT" "${flags[@]}" --module-path "$module_path" compile "cljn-qt.$name" --name "$name"
echo "built target/$name"
