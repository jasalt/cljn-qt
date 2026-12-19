#!/usr/bin/env bash
# AOT compile examples/cljn_qt/<name>.jank or test/cljn_qt/<name>.jank.
set -euo pipefail
cd "$(dirname "$0")"
name=${1:?usage: ./build.sh <example>}
JANK=${JANK:-jank}
OPT=${OPT:-2}
qt_modules=(Qt6Widgets)
case "$name" in
  dbus-monitor|dbus-test) qt_modules+=(Qt6DBus) ;;
  model-test) qt_modules+=(Qt6Test) ;;  # QAbstractItemModelTester
esac
flags=(-D QT_NO_KEYWORDS)
# On Linux, <QtWidgets/...> prefixed includes need the bare include dir; on macOS
# the framework search (JANK_EXTRA_FLAGS -F) must handle them instead, or the
# include_next shims in Qt's include dir recurse into themselves.
[[ $(uname -s) = Darwin ]] || flags+=(-I "$(pkg-config --variable=includedir Qt6Core)")
qt_libdir=$(pkg-config --variable=libdir Qt6Core)
fw_next=0
for f in $(pkg-config --cflags --libs "${qt_modules[@]}"); do
  if [[ $fw_next == 1 ]]; then
    # jank links frameworks (--framework) but only -l libs are loaded into its JIT;
    # on macOS also pass the framework binary so the JIT dlopens it.
    flags+=("--framework" "$f")
    [[ $(uname -s) == Darwin ]] && flags+=(-l"$qt_libdir/$f.framework/$f")
    fw_next=0
    continue
  fi
  case $f in
    -F*) ;;  # framework search dir: comes via JANK_EXTRA_FLAGS on macOS
    -framework|--framework) fw_next=1 ;;
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    *) flags+=("$f") ;;  # -l*, -isystem, etc: pass through
  esac
done
# Outside devenv, Nix ClojureNative needs the host loader/glibc to use system Qt.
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
# Only the explicitly separate dynamic prototype needs Qt private headers.
case "$name" in dynamic-demo|dynamic-test|pyside-style-demo|pyside-style-test)
  qt_inc=$(pkg-config --variable=includedir Qt6Core)
  qt_version=$(pkg-config --modversion Qt6Core)
  flags+=(-I "$qt_inc/QtCore/$qt_version" -I "$qt_inc/QtCore/$qt_version/QtCore")
  ;;
esac
lib_flags=()
[[ -n ${JQT_NIX_ENV:-} ]] || lib_flags=(-L /usr/lib64)
"$JANK" -O"$OPT" "${flags[@]}" -I src "${lib_flags[@]}" \
  --module-path "src:examples:test:bench" compile "cljn-qt.$name" --name "$name"
echo "built target/$name"
