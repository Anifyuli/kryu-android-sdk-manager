flake: { lib, pkgs, ... }:
{
  options.programs.kryu-android-sdk-manager = {
    enable = lib.mkEnableOption "Kryu, the Android SDK manager without Android Studio";

    package = lib.mkOption {
      type = lib.types.package;
      default = flake.packages.${pkgs.stdenv.hostPlatform.system}.kryu-android-sdk-manager-managed;
      description = ''
        The Kryu package to install. Defaults to the declarative build from
        this flake (compiled with KRYU_NIX_MANAGED); override with the regular
        build (kryu-android-sdk-manager) for the imperative variant.
      '';
    };

    tools = lib.mkOption {
      type = lib.types.listOf lib.types.package;
      default = [ ];
      example = lib.literalExpression "with pkgs; [ jdk21 nodejs ]";
      description = "Toolchains Kryu expects (JDK, Node, Gradle, …) installed declaratively alongside Kryu.";
    };

    installer = lib.mkOption {
      type = lib.types.nullOr (lib.types.enum [ "nix" "mise" "asdf" "sdkman" ]);
      default = "nix";
      description = ''
        Default tool installer offered by Kryu (KRYU_INSTALLER). The
        declarative build only offers Nix, so this only matters with the
        regular package. Null leaves Kryu's own default.
      '';
    };

    toolsSource = lib.mkOption {
      type = lib.types.nullOr (lib.types.enum [ "kryu" "system" ]);
      default = null;
      description = ''
        Whether Kryu uses the SDK's bundled tools or the ones on PATH
        (KRYU_TOOLS_SOURCE). Null leaves Kryu's default ("kryu").
      '';
    };

    sdkPath = lib.mkOption {
      type = lib.types.nullOr lib.types.str;
      default = null;
      description = ''
        Absolute Android SDK location. Passed to Kryu as KRYU_SDK_PATH and,
        with environment.enable, exported as ANDROID_HOME. Null lets Kryu
        detect the SDK itself.
      '';
    };

    javaHome = lib.mkOption {
      type = lib.types.nullOr lib.types.str;
      default = null;
      description = ''
        JDK location. Passed to Kryu as KRYU_JAVA_HOME and, with
        environment.enable, exported as JAVA_HOME. Null leaves Kryu's default.
      '';
    };

    environment.enable = lib.mkEnableOption "exporting ANDROID_HOME (sdkPath) and JAVA_HOME (javaHome) as session variables";

    scrcpy.enable = lib.mkOption {
      type = lib.types.bool;
      default = true;
      description = "Install scrcpy for smooth screen mirroring; without it Kryu falls back to screenshots.";
    };
  };
}
