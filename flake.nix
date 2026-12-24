{
  description = "cljn-qt development shell";

  inputs = {
    # Upstream ClojureNative, pinned in flake.lock. To use a local checkout:
    # nix develop --override-input jank 'git+file:../clojurenative?submodules=1'
    jank.url = "git+https://github.com/clojurenative/clojurenative.git?ref=main&submodules=1";
    # Qt and ClojureNative must share one C library, so ClojureNative's JIT can
    # load Qt without the host-binary patching in build.sh.
    nixpkgs.follows = "jank/nixpkgs";
  };

  outputs = { self, nixpkgs, jank }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "aarch64-darwin" "x86_64-darwin" ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems f;
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
          lib = pkgs.lib;
          isLinux = pkgs.stdenv.hostPlatform.isLinux;
          qt = pkgs.qt6;
          pluginPrefix = qt.qtbase.qtPluginPrefix;
          # On macOS, Nix's libc++ headers otherwise leave future threads unknown
          # to the GC, which aborts. Drop the flag once this is fixed:
          # https://github.com/clojurenative/clojurenative/issues/1276
          jankPkg = jank.packages.${system}.default.overrideAttrs (old:
            pkgs.lib.optionalAttrs pkgs.stdenv.hostPlatform.isDarwin {
              NIX_CFLAGS_COMPILE = toString [
                (old.NIX_CFLAGS_COMPILE or "")
                "-D_LIBCPP_REMOVE_TRANSITIVE_INCLUDES"
              ];
            });
        in
        {
          default = pkgs.mkShell {
            packages =
              [ jankPkg qt.qtbase pkgs.pkg-config pkgs.coreutils ]
              ++ lib.optionals isLinux [ qt.qtwayland pkgs.gcc ];
            shellHook = ''
              # Use the same C library for ClojureNative and Qt; no host-binary
              # patching is needed.
              export JQT_NIX_ENV=1
              export JANK="${jankPkg}/bin/jank"
              export QT_PLUGIN_PATH="${qt.qtbase}/${pluginPrefix}"
              ${lib.optionalString isLinux ''
                export QT_PLUGIN_PATH="''${QT_PLUGIN_PATH}:${qt.qtwayland}/${pluginPrefix}"
                export FONTCONFIG_FILE=${pkgs.makeFontsConf { fontDirectories = [ pkgs.dejavu_fonts ]; }}
              ''}
              ${lib.optionalString pkgs.stdenv.hostPlatform.isDarwin ''
                # jank's JIT (clang::Interpreter) does not parse -F/-iframework, so Qt's
                # darwin include shims (include_next into frameworks) cannot resolve.
                # Provide module-named symlinks to each framework's Headers and add them
                # as a plain include dir; the driver still gets -F for linking.
                qtlib="${qt.qtbase}/lib"
                mkdir -p target/qt-compat
                for m in QtCore QtGui QtWidgets QtDBus QtTest; do
                  ln -sfn "$qtlib/$m.framework/Headers" "target/qt-compat/$m"
                done
                # $PWD is the project root when nix develop runs the hook
                export JANK_EXTRA_FLAGS="-I$PWD/target/qt-compat -F$qtlib''${JANK_EXTRA_FLAGS:+ $JANK_EXTRA_FLAGS}"
              ''}
            '';
          };
        });
    };
}
