{ config, lib, pkgs, ... }: let
  cfg = config.programs.kryu-android-sdk-manager;

  kryuEnv =
    lib.optionalAttrs (cfg.installer != null) { KRYU_INSTALLER = cfg.installer; }
    // lib.optionalAttrs (cfg.toolsSource != null) { KRYU_TOOLS_SOURCE = cfg.toolsSource; }
    // lib.optionalAttrs (cfg.sdkPath != null) { KRYU_SDK_PATH = cfg.sdkPath; }
    // lib.optionalAttrs (cfg.javaHome != null) { KRYU_JAVA_HOME = cfg.javaHome; };

  sessionEnv =
    kryuEnv
    // lib.optionalAttrs (cfg.environment.enable && cfg.sdkPath != null) {
      ANDROID_HOME = cfg.sdkPath;
    }
    // lib.optionalAttrs (cfg.environment.enable && cfg.javaHome != null) {
      JAVA_HOME = cfg.javaHome;
    };
in {
  config = lib.mkIf cfg.enable {
    environment.systemPackages =
      [ cfg.package ]
      ++ cfg.tools
      ++ lib.optional cfg.scrcpy.enable pkgs.scrcpy;
    environment.variables = sessionEnv;
    programs.adb.enable = lib.mkOverride 500 true;
  };
}
