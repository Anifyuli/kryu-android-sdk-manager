{ config, lib, pkgs, ... }: let
  cfg = config.programs.kryu-android-sdk-manager;

  envFlags = lib.concatStringsSep " " (
    lib.optional (cfg.sdkPath != null) "--set ANDROID_HOME ${lib.escapeShellArg cfg.sdkPath}"
    ++ lib.optional (cfg.javaHome != null) "--set JAVA_HOME ${lib.escapeShellArg cfg.javaHome}"
    ++ lib.optional (cfg.toolsSource != null) "--set KRYU_TOOLS_SOURCE ${lib.escapeShellArg cfg.toolsSource}"
  );

  # Tools (and scrcpy) live on Kryu's wrapped PATH only, not system-wide.
  # android-tools (adb/fastboot) rides along the same way, so every module
  # flavour gets a working adb without programs.adb.
  wrapFlags = lib.concatStringsSep " " (
    [ envFlags ]
    ++ [
      "--prefix PATH : ${lib.makeBinPath (cfg.tools ++ lib.optional cfg.scrcpy.enable pkgs.scrcpy ++ [ pkgs.android-tools ])}"
    ]
  );

  # Wrapper-local environment: the variables (and tool PATH) exist only in
  # Kryu's process (and its child tools), never in the user's shell session.
  kryuPackage = pkgs.symlinkJoin {
    name = "kryu-android-sdk-manager-wrapped";
    paths = [ cfg.package ];
    postBuild = ''
      ${pkgs.makeWrapper}/bin/wrapProgram $out/bin/kryu-android-sdk-manager ${wrapFlags}
      ${pkgs.makeWrapper}/bin/wrapProgram $out/bin/kryu ${wrapFlags}
    '';
  };
in {
  config = lib.mkIf cfg.enable {
    environment.systemPackages = [ kryuPackage ];
  };
}
