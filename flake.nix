{
  description = "Kryu, Android SDK Manager for Android";

  inputs.nixpkgs.url = "https://channels.nixos.org/nixpkgs-unstable/nixexprs.tar.zst";

  outputs = { self, nixpkgs }: let
    inherit (nixpkgs) lib;
    systems = [ "aarch64-darwin" "aarch64-linux" "x86_64-linux" ];
    pkgsFor = system: nixpkgs.legacyPackages.${system};
    sharedModule = lib.modules.importApply ./packaging/nix/shared.nix self;
  in {
      packages = lib.genAttrs systems (system: {
        # Imperative build: Kryu installs missing tools itself (nix profile
        # install on Nix systems, mise/dnf/apt/… elsewhere) and writes the
        # shell environment. The default for `nix profile install`.
        kryu-android-sdk-manager = (pkgsFor system).callPackage ./packaging/nix/package.nix {};

        # Declarative build (KRYU_NIX_MANAGED): tools and environment belong
        # to the Nix configuration. Used by the modules below.
        kryu-android-sdk-manager-managed = (pkgsFor system).callPackage ./packaging/nix/package.nix { managedByNix = true; };
        default = self.packages.${system}.kryu-android-sdk-manager;
      });

      overlays.default = final: _prev: {
        inherit (self.packages.${final.stdenv.hostPlatform.system})
          kryu-android-sdk-manager kryu-android-sdk-manager-managed;
      };

      nixosModules.kryu-android-sdk-manager.imports = [ sharedModule ./packaging/nix/nixos.nix ];
      nixosModules.default = self.nixosModules.kryu-android-sdk-manager;

      darwinModules.kryu-android-sdk-manager = [ sharedModule ./packaging/nix/darwin.nix ];
      darwinModules.default = self.darwinModules.kryu-android-sdk-manager;

      homeModules.kryu-android-sdk-manager = [ sharedModule ./packaging/nix/home.nix ];
      homeModules.default = self.homeModules.kryu-android-sdk-manager;

      formatter = lib.genAttrs systems (system: (pkgsFor system).nixfmt);

      checks = lib.genAttrs systems (system: {
        kryu-android-sdk-manager = self.packages.${system}.kryu-android-sdk-manager;
        kryu-android-sdk-manager-managed = self.packages.${system}.kryu-android-sdk-manager-managed;
      });

      devShells = lib.genAttrs systems (system: let
        pkgs = pkgsFor system;
      in pkgs.mkShell {
        packages = with pkgs; [
          cmake
          ninja
          pkg-config
          ffmpeg
        ] ++ (with qt6; [
          qtbase
          qtdeclarative
          qtsvg
          qttools
        ]) ++ lib.optional pkgs.stdenv.hostPlatform.isLinux pkgs.qt6.qtwayland;
        inputsFrom = [ self.packages.${system}.kryu-android-sdk-manager ];
      }
    );
  };
}
