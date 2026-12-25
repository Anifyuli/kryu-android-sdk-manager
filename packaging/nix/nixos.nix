{ config, lib, pkgs, ... }: let
  cfg = config.programs.kryu-android-sdk-manager;

  envFlags = lib.concatStringsSep " " (
    lib.optional (cfg.sdkPath != null) "--set ANDROID_HOME ${lib.escapeShellArg cfg.sdkPath}"
    ++ lib.optional (cfg.javaHome != null) "--set JAVA_HOME ${lib.escapeShellArg cfg.javaHome}"
    ++ lib.optional (cfg.toolsSource != null) "--set KRYU_TOOLS_SOURCE ${lib.escapeShellArg cfg.toolsSource}"
  );

  # Wrapper-local environment: the variables exist only in Kryu's process
  # (and its child tools), never in the user's shell session.
  kryuPackage =
    if envFlags == "" then
      cfg.package
    else
      pkgs.symlinkJoin {
        name = "kryu-android-sdk-manager-wrapped";
        paths = [ cfg.package ];
        postBuild = ''
          ${pkgs.makeWrapper}/bin/wrapProgram $out/bin/kryu-android-sdk-manager ${envFlags}
          ${pkgs.makeWrapper}/bin/wrapProgram $out/bin/kryu ${envFlags}
        '';
      };
in {
  config = lib.mkIf cfg.enable {
    environment.systemPackages =
      [ kryuPackage ]
      ++ cfg.tools
      ++ lib.optional cfg.scrcpy.enable pkgs.scrcpy;
    programs.adb.enable = lib.mkOverride 500 true;
  };
}
