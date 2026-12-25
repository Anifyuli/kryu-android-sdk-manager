# How-to guides

Step-by-step recipes for common jobs. Each one works in the app or with the
`kryu` command-line tool; pick whichever you like. The full reference is in
[gui.md](gui.md) (the app) and [cli.md](cli.md) (the command line).

- [Install Kryu](#install-kryu)
- [Set up Android development from zero](#set-up-android-development-from-zero)
- [Use the SDK Android Studio already has](#use-the-sdk-android-studio-already-has)
- [Set ANDROID_HOME, JAVA_HOME and PATH](#set-android_home-java_home-and-path)
- [Create and start an emulator](#create-and-start-an-emulator)
- [Test on a real phone without an emulator](#test-on-a-real-phone-without-an-emulator)
- [Connect a phone over USB or Wi-Fi](#connect-a-phone-over-usb-or-wi-fi)
- [Install an APK, take a screenshot, read logs](#install-an-apk-take-a-screenshot-read-logs)
- [Mirror and control a phone](#mirror-and-control-a-phone)
- [Install or update SDK packages](#install-or-update-sdk-packages)
- [Get the tools for Flutter, React Native or Kotlin](#get-the-tools-for-flutter-react-native-or-kotlin)
- [Move the SDK to another folder or drive](#move-the-sdk-to-another-folder-or-drive)
- [Update Kryu](#update-kryu)
- [Build Kryu from source](#build-kryu-from-source)
- [Troubleshooting](#troubleshooting)

## Install Kryu

| System | How |
|---|---|
| Fedora, RHEL/AlmaLinux/Rocky (EPEL 9/10) | `sudo dnf copr enable anifyuliansyah/kryu-android-sdk-manager` then `sudo dnf install kryu-android-sdk-manager` |
| openSUSE, Debian, Ubuntu | add the repository for your release from the [Open Build Service page](https://software.opensuse.org/download.html?project=home%3Ashukaku&package=kryu-android-sdk-manager), then install `kryu-android-sdk-manager` |
| Windows 10/11 (x64, arm64) | the `.msi` from [GitHub Releases](https://github.com/Anifyuli/kryu-android-sdk-manager/releases/latest) installs to Program Files with Start menu and desktop shortcuts; the `.zip` is portable: unpack anywhere and run `kryu-android-sdk-manager.exe` |
| macOS 12+ (Apple silicon, Intel) | open the `.dmg` and drag Kryu to Applications. It is not notarized: the first time, right-click the app › **Open** › **Open** |
| NixOS, or any *nix with Nix | `nix profile install github:Anifyuli/kryu-android-sdk-manager`, or the declarative modules (see below) |

Every package also installs the `kryu` command-line tool. On Windows and
macOS, **Environment › Apply** puts it on your `PATH` (see
[below](#set-android_home-java_home-and-path)).

### Nix and NixOS: imperative or declarative

The flake has two builds of Kryu:

- **Imperative** (`nix profile install github:Anifyuli/kryu-android-sdk-manager`
  or `nix run`): behaves like the distro packages. The **Tools** page offers
  Nix (`nix profile install`) alongside mise/asdf/SDKMAN!, and
  **Environment › Apply** writes the shell profiles.
- **Declarative** (the modules below): Kryu is compiled with
  `KRYU_NIX_MANAGED`. It offers no imperative installers and does not edit
  shell profiles — tools and adb belong to your Nix configuration (tools are
  exposed on Kryu's wrapped PATH only, not installed system-wide). The
  module wraps Kryu's binaries instead of touching your session: `sdkPath`
  and `javaHome` are passed as `ANDROID_HOME`/`JAVA_HOME` to Kryu's process
  only, so your shell environment stays clean (set those variables in your
  shell config yourself if your own terminal work needs them).

NixOS (`nixosModules.kryu-android-sdk-manager`):

```nix
{
  imports = [ inputs.kryu-android-sdk-manager.nixosModules.kryu-android-sdk-manager ];
  programs.kryu-android-sdk-manager = {
    enable = true;
    tools = with pkgs; [ jdk21 nodejs gradle ];  # on Kryu's wrapper PATH, not system-wide
    sdkPath = "/home/you/Android/Sdk";  # optional; Kryu detects it otherwise
    javaHome = "/path/to/jdk";  # optional; falls back to Kryu's Java detection
  };
}
```

darwin (`darwinModules.kryu-android-sdk-manager`) & home-manager (`homeModules.kryu-android-sdk-manager`)
installs the same options.

The SDK folder itself (`~/Android/Sdk`, downloaded by sdkmanager) stays
imperative in both modes — declarative covers Kryu and the host tools.

**The SDK's own programs on NixOS.** What sdkmanager downloads (the new
`sdkmanager`, the emulator, adb) is built for ordinary Linux systems and needs
[nix-ld](https://github.com/nix-community/nix-ld); Kryu says so when one of
them can't start. The emulator also needs these libraries:

```nix
{
  programs.nix-ld = {
    enable = true;
    libraries = with pkgs; [
      stdenv.cc.cc.lib zlib libbsd libuuid expat libpng dbus libdrm
      nss nspr libpulseaudio libGL vulkan-loader
      xorg.libX11 xorg.libxcb xorg.libXext xorg.libXi xorg.libxkbfile
      xorg.libICE xorg.libSM
    ];
  };
}
```

**adb.** Kryu runs the SDK's `platform-tools/adb`, and hands the same one to
scrcpy. The module's `android-tools` adb is only used with **Settings › Tools
source › System** or before platform-tools is installed. In that case, use one
adb everywhere: two different adb versions stop each other's server ("adb
server version doesn't match this client").

## Set up Android development from zero

**App:** the **Starter Pack** opens by itself while there is no SDK (and is
always on **Dashboard › Starter Pack**).

1. Check the **SDK folder** (a few GB). **Change** picks another one.
2. **Download** the command-line tools, the installer for the rest.
3. Untick anything you don't want, then **Install**. The progress panel in
   the bottom-right corner shows each download.
4. Go to **Environment** and apply the variables to your shells.

**Command line:**

```sh
kryu sdk starter              # shows the plan and asks first
kryu sdk starter --yes        # no questions
kryu sdk starter --no-emulator  # for testing on a real phone only
```

Both pick the newest SDK Platform, Build-Tools, the Emulator and a Google
Play system image for your processor, and create an emulator called
"My Phone" when you have none.

You also need a JDK 17+ for Gradle and the SDK tools; see
[Get the tools](#get-the-tools-for-flutter-react-native-or-kotlin).

## Use the SDK Android Studio already has

Kryu finds it by itself (`ANDROID_HOME`, `ANDROID_SDK_ROOT`, `~/Android/Sdk`,
`%LOCALAPPDATA%\Android\Sdk`, `~/Library/Android/sdk`). To pick it by hand:
**Settings › SDK & Location › Browse**. The command line uses the same
setting.

Kryu and Android Studio share the SDK and the emulators. Kryu keeps its own
command-line tools in `cmdline-tools/kryu` and never changes Studio's
settings or `cmdline-tools/latest`.

## Set ANDROID_HOME, JAVA_HOME and PATH

**App:** **Environment** shows what each shell sees. Tick the shells (bash,
zsh, fish, PowerShell) and **Apply to Selected Shells**. **Script Preview**
shows the exact lines; **Copy** them if you would rather paste them
yourself. Open a new terminal afterwards.

Applying again updates Kryu's block instead of adding lines. Kryu warns
about older lines elsewhere in the file that set the same variables.

## Create and start an emulator

**App:** **Emulators › Create Virtual Device**: pick a device, a system image
(downloaded if needed) and settings, then **Start** on its card.

**Command line:**

```sh
kryu avd images                      # system images for this computer
kryu avd profiles                    # device ids for --device
kryu avd create Pixel --image system-images/android-36/google_apis_playstore/x86_64 --device pixel_8
kryu avd start Pixel
kryu avd stop Pixel
```

The emulator needs hardware acceleration: KVM on Linux (the Dashboard shows
*KVM ready*), the Windows Hypervisor Platform on Windows, and nothing extra
on macOS. **Dashboard › Setup help** checks it and shows the steps. Use an
`x86_64` image on Intel/AMD and `arm64-v8a` on Apple silicon or ARM.

## Test on a real phone without an emulator

The Emulator and system images are optional. In the Starter Pack untick
**Android Emulator**: the system image and first emulator are skipped with
it, since an image only runs in the emulator. On the command line, use
`kryu sdk starter --no-emulator`. Platform-Tools (adb) is all a phone needs.

## Connect a phone over USB or Wi-Fi

On the phone: **Settings › About phone**, tap **Build number** seven times,
then turn on **Developer options › USB debugging**.

- **USB:** plug it in and allow the prompt on the phone. It appears under
  **Devices**, or in `kryu devices`.
- **Wi-Fi (Android 11+):** on the phone open **Wireless debugging › Pair
  device with pairing code**.
  - App: **Devices › Pair** with the IP:port and code, then **Connect** with
    the port on the Wireless debugging screen. **Save device** reconnects
    later in one click.
  - Command line: `kryu devices pair 192.168.1.20:37000 123456`, then
    `kryu devices connect 192.168.1.20:41000`.

ColorOS and MIUI phones also need *Disable permission monitoring* (ColorOS)
or *USB debugging (Security settings)* (MIUI) for touch input.

## Install an APK, take a screenshot, read logs

| Job | App (**Devices**, select the device) | Command line |
|---|---|---|
| Install an APK | **Install APK…** | `kryu devices install app.apk -s <serial>` |
| Screenshot | **Screenshot** (saved to `Pictures/Kryu`) | `kryu devices screenshot -s <serial>` |
| Logs | **Logcat** tab, or `logcat -d` in the ADB console | `adb logcat` |
| Reboot | **Reboot…** | `kryu devices reboot [recovery|bootloader]` |

Leave out `-s` when only one device is connected.

## Mirror and control a phone

Install [scrcpy](https://github.com/Genymobile/scrcpy) 2.0+ for a smooth,
live screen (without it Kryu shows screenshots). Select the phone under
**Devices**; click, drag, scroll and type on its screen. **Pop Out** opens it
in its own window with emulator-style buttons. **Sound** (Android 11+)
plays the phone's audio on the computer, and **Screen Off** keeps the phone's
own screen dark while you work.

## Install or update SDK packages

**App:** in **SDK Packages**, tick to install, untick to remove, or tick
packages marked *Update available*. Then press the button at the bottom.
**Update All** updates everything. Kryu lists what will change and asks
first.

**Command line:**

```sh
kryu sdk list --updates
kryu sdk update
kryu sdk install "platforms;android-36" "build-tools;36.0.0" "ndk;28.0.13004108"
kryu sdk uninstall "platforms;android-33"
```

Beta and canary packages: **SDK Packages › Update Sites › channel**.

## Get the tools for Flutter, React Native or Kotlin

**Tools** shows what each stack needs: JDK, Kotlin and Gradle; Flutter and
Dart; Node, npm, Yarn, pnpm, Bun and Watchman. **Install** runs the command
shown in its tooltip, after asking.

Choose the installer under **Install with**. Kryu only offers the ones that
exist on your system:

| System | Choices |
|---|---|
| Linux | mise, asdf, SDKMAN!, dnf, apt, zypper, pacman, Snap, Homebrew, Nix (NixOS) |
| macOS | mise, asdf, SDKMAN!, Homebrew, MacPorts |
| Windows | mise, winget, Scoop, Chocolatey |

- **mise** and **asdf** can be installed from the list in one step: mise
  from its official installer (winget on Windows), asdf from Homebrew on a
  Mac that has it, otherwise its release binary into `~/.local/bin`.
- The declarative Nix build (`KRYU_NIX_MANAGED`, see the Nix section above)
  offers no installer at all: missing tools are added to the Nix
  configuration and rebuilt, and their rows say which package to add.
- When the chosen installer has no package for a tool, Kryu uses the next
  one that does. For example, Watchman isn't packaged on Fedora or openSUSE,
  so it comes from mise (Meta's own build).
- After installing with mise or asdf, apply **Environment** again (or add
  their shims to `PATH`) so terminals see the new tools.
- **Declarative with mise:** every tool Kryu installs with mise is listed in
  mise's global `config.toml`. Tick **Only add to the mise config** to record
  tools without installing them, then **Install all (mise install)**, or run
  `mise install` yourself, here or on another computer with the same file.
  **Environment › mise (config)** puts `ANDROID_HOME`, `JAVA_HOME` and `PATH`
  in mise's config too.

## Move the SDK to another folder or drive

1. Close emulators and Android Studio.
2. Move the SDK folder with your file manager.
3. **Settings › SDK & Location › Browse** to the new place.
4. **Environment › Apply** again so `ANDROID_HOME` follows.

Emulators keep working: their files are in `~/.android/avd`, not the SDK.

## Update Kryu

How Kryu updates depends on how you installed it:

| Installed from | Updates |
|---|---|
| Copr, OBS (Linux) | Kryu tells you when a new version is out, at start and in **Settings › About**. Update it with your package manager: `sudo dnf upgrade`, `sudo zypper update`, or `sudo apt update && sudo apt upgrade`. |
| GitHub Releases (Windows) | Kryu offers the update at start or from **Settings › About › Update now**. It downloads it, closes, installs and starts again. The `.msi` install asks for administrator rights; the portable `.zip` is unpacked over its own folder. |
| GitHub Releases (macOS) | The same. The new app replaces the old one, which goes to the Trash. |
| Nix / NixOS | No update notice: update the package input and rebuild (`nix profile upgrade`, or your flake / system configuration). |
| Built from source | No check and no notice: `git pull` and build again. |

## Build Kryu from source

Requirements and per-system packages are in the
[README](../README.md#build-from-source). Then:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/kryu-android-sdk-manager
```

The build options (`KRYU_SELF_UPDATE`, FFmpeg, Qt location, universal macOS
builds, install prefix) are listed in the
[README](../README.md#build-from-source). A build from source has no update
check: update it with `git pull` and build again.

## Troubleshooting

| Problem | Fix |
|---|---|
| Emulator does not start or is very slow | **Dashboard › Setup help** runs the emulator's acceleration check and lists the steps for your system: VT-x/AMD-V in the firmware and the `kvm` group on Linux; Windows Hypervisor Platform or the Android Emulator hypervisor driver on Windows; nothing extra on macOS. |
| `sdkmanager` fails or hangs | It needs Java 17+: set **Settings › Java Home**, or install a JDK from **Tools**. Proxy and network errors are in **Logs**. |
| The emulator's side buttons do nothing | Edit the AVD and turn on **Enable keyboard input**. |
| A phone is listed as *unauthorized* | Unlock it and accept the USB debugging prompt; if none appears, revoke USB debugging authorizations on the phone and reconnect. |
| Mirroring shows screenshots | Install scrcpy 2.0+ and select the device again; **Logs** says why. |
| Anything else | Start Kryu from a terminal with `kryu-android-sdk-manager --verbose` and check **Logs**. Report it on [GitHub Issues](https://github.com/Anifyuli/kryu-android-sdk-manager/issues). |
