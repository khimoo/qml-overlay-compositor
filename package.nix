{
  lib,
  stdenv,
  cmake,
  ninja,
  pkg-config,
  qt6,
  kdePackages,
  wayland,
  wayland-protocols,
  wayland-scanner,
  wlr-protocols,
  wl-clipboard,
}:

stdenv.mkDerivation {
  pname = "qml-overlay-compositor";
  version = "0.1.0";

  src = lib.fileset.toSource {
    root = ./.;
    fileset = lib.fileset.unions [
      ./CMakeLists.txt
      ./src
      ./scripts
      ./tests
      ./examples
    ];
  };

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    wayland-scanner
    qt6.wrapQtAppsHook
  ];

  buildInputs = [
    qt6.qtbase
    qt6.qtdeclarative
    qt6.qtwayland
    kdePackages.layer-shell-qt
    wayland
    wayland-protocols
    wlr-protocols
  ];

  nativeCheckInputs = [ wl-clipboard ];

  doCheck = true;
  preCheck = ''
    export QT_QPA_PLATFORM=offscreen
    # Exercise the same QtWayland server plugins as the installed wrapper.
    export QT_PLUGIN_PATH="${qt6.qtwayland}/${qt6.qtbase.qtPluginPrefix}''${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
    export HOME=$TMPDIR
  '';

  meta = {
    description = "QML nested overlay compositor framework for Wayland (Niri etc.)";
    license = lib.licenses.gpl3Plus;
    platforms = lib.platforms.linux;
    mainProgram = "qml-overlay-compositor";
  };
}
