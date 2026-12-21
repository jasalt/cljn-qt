# Sourced by build.sh and dev from the project root with name set.
module_path=src:examples:test:bench
flags=(-D QT_NO_KEYWORDS -I src)
if [[ ${MSYSTEM:-} == CLANG64 ]]; then
  : "${JANK:=$HOME/clojurenative/compiler+runtime/build/jank.exe}"
  module_path=${module_path//:/;}
  # The JIT needs the Qt DLLs, not just the linker's import libraries.
  flags+=(-L "$(cygpath -m /clang64/bin)")
elif [[ -z ${JQT_NIX_ENV:-} && $(uname -s) == Linux ]]; then
  flags+=(-L /usr/lib64)
fi
: "${JANK:=jank}"
qt_modules=(Qt6Widgets)
case "$name" in
  dbus-monitor|dbus-test) qt_modules+=(Qt6DBus) ;;
  model-test) qt_modules+=(Qt6Test) ;;
esac
# On macOS let the framework search handle prefixed includes; the bare
# include directory would make Qt's include_next shims recurse.
[[ $(uname -s) = Darwin ]] || flags+=(-I "$(pkg-config --variable=includedir Qt6Core)")
qt_libdir=$(pkg-config --variable=libdir Qt6Core)
qt_output=$(pkg-config --cflags --libs "${qt_modules[@]}")
read -r -a qt_words <<< "${qt_output//$'\n'/ }"
fw_next=0
for f in "${qt_words[@]}"; do
  if [[ $fw_next == 1 ]]; then
    # --framework links the binary; -l also loads it into the JIT.
    flags+=(--framework "$f" -l"$qt_libdir/$f.framework/$f")
    fw_next=0
    continue
  fi
  case $f in
    -F*) ;;  # framework search dir comes via JANK_EXTRA_FLAGS on macOS
    -framework|--framework) fw_next=1 ;;
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    *) flags+=("$f") ;;
  esac
done
case "$name" in dynamic-demo|dynamic-test|pyside-style-demo|pyside-style-test)
  qt_inc=$(pkg-config --variable=includedir Qt6Core)
  qt_version=$(pkg-config --modversion Qt6Core)
  flags+=(-I "$qt_inc/QtCore/$qt_version" -I "$qt_inc/QtCore/$qt_version/QtCore")
  ;;
esac
