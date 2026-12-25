{
  lib,
  stdenv,
  cmake,
  ninja,
  pkg-config,
  qt6,
  ffmpeg,
  withFfmpeg ? true,
  # Declarative build (NixOS / nix-darwin / home-manager module): compiled
  # with KRYU_NIX_MANAGED, so Kryu offers no imperative installers and does
  # not edit shell profiles — the Nix configuration owns tools and env.
  managedByNix ? false,
  ...
}:

stdenv.mkDerivation {
  pname = "kryu-android-sdk-manager";
  version = lib.fileContents ../../VERSION;
  # Hash-stable source: packaging/CI/docs-only changes must not rebuild Kryu.
  src = lib.cleanSourceWith {
    src = ../../.;
    filter =
      path: type:
      let
        rel = lib.removePrefix (toString ../../.) (toString path);
      in
      !(
        lib.hasPrefix "/packaging" rel
        || lib.hasSuffix ".nix" rel
        || rel == "/flake.lock"
        || (
          type == "directory"
          && builtins.elem rel [
            "/.github"
            "/.copr"
            "/debian"
            "/docs"
            "/scripts"
            "/build"
            "/dist"
            "/CMakeFiles"
          ]
        )
        || builtins.elem rel [
          "/kryu-android-sdk-manager.spec"
          "/CMakeCache.txt"
          "/cmake_install.cmake"
          "/compile_commands.json"
          "/README.md"
        ]
      );
  };

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    qt6.qttools # lrelease for the bundled translations
    qt6.wrapQtAppsHook
  ];

  buildInputs = [
    qt6.qtbase
    qt6.qtdeclarative # Qt Quick and Quick Controls 2 (the Material style)
    qt6.qtsvg
  ]
  ++ lib.optional withFfmpeg ffmpeg # libavcodec/libswscale for screen mirroring
  ++ lib.optional stdenv.hostPlatform.isLinux qt6.qtwayland;

  cmakeFlags = lib.optional managedByNix "-DKRYU_NIX_MANAGED=ON";

  # KRYU_SELF_UPDATE stays at its CMake default (OFF): packages update through
  # Nix, and the updater would try to write into the immutable store.

  meta = {
    description = "Android SDK, emulator and device manager without Android Studio";
    homepage = "https://github.com/Anifyuli/kryu-android-sdk-manager";
    license = lib.licenses.mit;
    platforms = lib.platforms.unix;
    mainProgram = "kryu-android-sdk-manager";
  };
}
