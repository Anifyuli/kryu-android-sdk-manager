{ self, placement }:
{ config, lib, pkgs, ... }: let
  cfg = config.programs.kryu-android-sdk-manager;

  envFlags = lib.concatStringsSep " " (
    lib.optional (cfg.sdkPath != null) "--set ANDROID_HOME ${lib.escapeShellArg cfg.sdkPath}"
    ++ lib.optional (cfg.javaHome != null) "--set JAVA_HOME ${lib.escapeShellArg cfg.javaHome}"
    ++ lib.optional (cfg.toolsSource != null) "--set KRYU_TOOLS_SOURCE ${lib.escapeShellArg cfg.toolsSource}"
  );

  wrapFlags = lib.concatStringsSep " " (
    [ envFlags ]
    ++ [
      "--prefix PATH : ${lib.makeBinPath (cfg.tools ++ lib.optional cfg.scrcpy.enable pkgs.scrcpy ++ [ pkgs.android-tools ])}"
    ]
  );

  kryuPackage = pkgs.symlinkJoin {
    name = "kryu-android-sdk-manager-wrapped";
    paths = [ cfg.package ];
    nativeBuildInputs = [ pkgs.makeWrapper ];
    postBuild = ''
      wrapProgram $out/bin/kryu-android-sdk-manager ${wrapFlags}
      wrapProgram $out/bin/kryu ${wrapFlags}
    '';
  };
in
{
  options.programs.kryu-android-sdk-manager = {
    enable = lib.mkEnableOption "Kryu, the Android SDK manager without Android Studio";

    package = lib.mkOption {
      type = lib.types.package;
      default = self.packages.${pkgs.stdenv.hostPlatform.system}.kryu-android-sdk-manager-managed;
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
      description = "Toolchains Kryu expects (JDK, Node, Gradle, …), exposed on Kryu's wrapped PATH rather than installed system-wide.";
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
      description = "Expose scrcpy on Kryu's wrapped PATH for smooth screen mirroring; without it Kryu falls back to screenshots.";
    };
  };

  config = lib.mkIf cfg.enable (placement kryuPackage);
}
