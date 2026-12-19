{
  description = "cljn-qt development shell";

  inputs = {
    # Same nixpkgs revision as ../clojurenative/flake.lock: Qt and ClojureNative
    # then share one C library, so ClojureNative's JIT can load Qt without the
    # host-binary patching in build.sh.
    nixpkgs.url = "github:NixOS/nixpkgs/1e69be93f90631933f1b6cb823bc985c152d2575";
    # A checkout of https://github.com/clojurenative/clojurenative next to this one,
    # with submodules initialized.
    jank.url = "git+file:../clojurenative?ref=llm-macos-fixes&submodules=1";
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
          jankPkg = jank.packages.${system}.default;
        in
        {
          default = pkgs.mkShell {
            packages =
              [ jankPkg qt.qtbase pkgs.pkg-config pkgs.coreutils ]
              ++ lib.optionals isLinux [ qt.qtwayland pkgs.gcc ];
            shellHook = ''
              # Use the same C library for ClojureNative and Qt; no host-binary
              # patching is needed. Mirrors JQT_NIX_ENV from devenv.nix.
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
