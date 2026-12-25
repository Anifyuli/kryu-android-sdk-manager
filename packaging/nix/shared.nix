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
        Absolute Android SDK location. Passed to Kryu's wrapped binaries as
        ANDROID_HOME (process-local only, never the user session). Null lets
        Kryu detect the SDK itself.
      '';
    };

    javaHome = lib.mkOption {
      type = lib.types.nullOr lib.types.str;
      default = null;
      description = ''
        JDK location. Passed to Kryu's wrapped binaries as JAVA_HOME
        (process-local only, never the user session). Null leaves Kryu's
        Java detection (JAVA_HOME / PATH / found JDKs) in charge.
      '';
    };

    scrcpy.enable = lib.mkOption {
      type = lib.types.bool;
      default = true;
      description = "Install scrcpy for smooth screen mirroring; without it Kryu falls back to screenshots.";
    };
  };
}
