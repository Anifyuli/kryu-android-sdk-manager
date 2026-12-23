# Using the Kryu app

Kryu's window has a sidebar with eight pages. The button at the top of the
sidebar folds it into an icon rail for more room; hover an icon to see its
name. The bottom of the sidebar shows whether the SDK is ready and when
Kryu is busy.

- [First start](#first-start)
- [Dashboard](#dashboard)
- [SDK Packages](#sdk-packages)
- [Emulators](#emulators)
- [Devices](#devices)
- [Environment](#environment)
- [Tools](#tools)
- [Logs](#logs)
- [Settings](#settings)
- [Tips](#tips)

## First start

Until an SDK is set up, Kryu opens the **Starter Pack** at every start; with
an SDK that lacks essentials it offers it once. It is always on
**Dashboard › Starter Pack**. It walks through the setup, says in plain words
what each part is for, and installs the ticked ones in one go:

| Part | What it is for |
|---|---|
| SDK folder | Where everything is downloaded (a few GB); **Change** picks another folder. Android Studio can share it. |
| Command-line tools | `sdkmanager` and `avdmanager`: the installer for everything else. Downloaded first when missing. |
| Platform-Tools | `adb` and `fastboot`: install apps, read logs, run shell commands on phones and emulators. |
| SDK Platform | The Android API your app compiles against (`compileSdk`). |
| Build-Tools | `aapt2`, `d8`, `zipalign`, `apksigner`: turn code into an APK or bundle. |
| Android Emulator | Runs virtual phones and tablets. |
| System image | The Android system an emulator boots, with Google Play, for your processor (x86_64 or arm64). |

It picks the newest platform, Build-Tools and Google Play image your update
channel offers, can create a first emulator called "My Phone", and explains
words such as API level, AVD, ABI and JDK.

To set things up by hand instead:

1. **Settings › SDK & Location**: Kryu detects an existing SDK
   (`ANDROID_HOME`, `ANDROID_SDK_ROOT`, `~/Android/Sdk`, the folder Android
   Studio uses, and other common places). Pick another
   folder with **Browse**, or keep the suggested one for a new SDK.
2. **Dashboard**: if the command-line tools are missing, **Install Tools**
   downloads them. Kryu keeps its own copy in `cmdline-tools/kryu` and never
   changes Android Studio's `cmdline-tools/latest`.
3. **SDK Packages**: install a platform, Platform-Tools, the Emulator and a
   system image.
4. **Emulators › Create Virtual Device**, then **Start**.
5. **Environment**: write `ANDROID_HOME`, `JAVA_HOME` and `PATH` into your
   shells so terminals and build tools find the SDK.

Kryu works next to Android Studio on the same SDK and AVDs.

## Dashboard

An overview of your Android setup:

- **Android SDK**: location, installed packages, pending updates and
  command-line tools; **Choose** a different SDK folder.
- **Java (JAVA_HOME)**: the JDK in use (Gradle needs JDK 17+).
- **Emulators**: your virtual devices, or a shortcut to create one.
- **Toolchain**: how many supporting tools were found.
- **Development machine**: processor, memory, graphics, display, emulator
  acceleration and disk space of the SDK drive.
- **Starter Pack** opens the guided setup described in
  [First start](#first-start).
- **Refresh All** re-reads everything.

## SDK Packages

Laid out like Android Studio's SDK Manager:

- **SDK Platforms** groups packages by Android version (platform, sources,
  system images); **SDK Tools** lists Build-Tools, Platform-Tools, Emulator,
  Command-line Tools, NDK, CMake and extras.
- Tick packages to **install**, untick installed ones to **remove**, tick
  those marked *Update available* to **update**. The button at the bottom
  changes to match (*Install Selected*, *Update Selected*, *Install &
  Update*, *Remove Selected*) and the footer counts what will happen.
- **Update All** updates every installed package.
- **Search packages…** filters both tabs.
- **Accept Licenses** accepts the SDK licenses; installing does it for you.
- **Update Sites**: pick an **update channel** (Stable, Beta, Dev, Canary)
  and add **custom sites** (repository XML URLs, e.g. a company mirror).
  The newer "Android CLI" command-line tools only use Google's sites; Kryu
  says so and offers the classic tools.

## Emulators

Each virtual device has a card with its frame, Android version and ABI.

- **Start / Stop**: a running emulator shows a *Running* chip and its
  serial. **Delete** works once it is stopped.
- Click a card for **details**: hardware, system, performance, storage and
  network, the AVD folder (**Open folder**), plus **Edit** and Start/Stop.
- **Edit** changes display name, frame, orientation, cameras, network, boot
  mode (Quick boot or Cold boot), CPU cores, RAM, VM heap, internal storage,
  SD card, graphics acceleration and the hardware keyboard.
- **Import device frame** adds a skin from a folder or a `.zip`.

### Create Virtual Device

A wizard modelled on Android Studio's:

1. **Device**: pick a form factor (Phone, Tablet, Wear OS, Desktop, TV,
   Automotive) and a profile; search by name, or show obsolete profiles.
2. **System image**: filter by API level, services (Google Play, Google APIs, …)
   and ABI. Images that are not installed yet are downloaded before
   the device is created.
3. **Configure**: name, frame, orientation, cameras, network speed and
   latency, boot mode, storage, CPU, RAM, graphics and keyboard input.
   Keep **Enable keyboard input** on: the emulator's own side buttons need it.

## Devices

Lists USB phones, Wi-Fi devices and running emulators with model, Android
version, battery and screen size.

### Connecting

- **USB**: turn on *USB debugging* in Developer options and plug the phone in.
- **Wi-Fi**: on the phone open *Developer options › Wireless debugging ›
  Pair device with pairing code*. In Kryu choose **Pair**, enter the IP
  address & port and the code, then **Connect** with the port shown on the
  Wireless debugging screen.
- **Save device** keeps a Wi-Fi device in *Saved devices* to reconnect in one
  click; **Forget** removes it.

### Mirroring and control

Select a device to see its screen inside a device frame. With
[scrcpy](https://github.com/Genymobile/scrcpy) installed the screen is a live,
low-latency stream; without it Kryu falls back to slower screenshots.

- Click, drag and scroll on the screen to control the device; keyboard keys
  are sent too.
- **Frame** picks a frame: matched to the model, one from your SDK or
  Android Studio, Kryu's own phone/tablet/foldable frames, or none.
- **Pop Out** opens the device in its own floating window with an
  emulator-style toolbar:
  - power (hold for the power menu), volume up/down
  - screenshot, zoom in/out, rotate left/right
  - back, home, recent apps
  - **More**: sound on this computer, turn the device screen off, keep screen
    awake, open in scrcpy, back to Kryu
  - a latency and FPS meter

  The window has its own taskbar entry, like the emulator next to Android
  Studio. **Bring Back** returns the screen to the page.
- **Sound** plays the device's audio on the computer (Android 11+, needs
  scrcpy).
- **Screen Off** (phones) keeps mirroring while the phone's own screen stays
  dark; it turns back on when mirroring stops.
- **Keep Awake** stops the device from sleeping while it is plugged in.
- **Open in scrcpy** uses scrcpy's own window (no frame).

### Actions

**Install APK…**, **Screenshot** (saved to `Pictures/Kryu`, with an *Open*
link), **Reboot…** (normal, recovery, bootloader), **Disconnect**, and an
**ADB console** for commands such as `shell ls /sdcard`, `install app.apk`
or `logcat -d`. The **Properties**, **Packages** and **Logcat** tabs show
more about the device.

## Environment

Writes the Android variables into your shell profiles: bash, zsh, fish and
PowerShell.

- The table shows `ANDROID_HOME`, `ANDROID_SDK_ROOT`, `ANDROID_NDK_HOME`,
  `JAVA_HOME` and the `PATH` entries, whether each is set in this session,
  and whether its folder is in `PATH`.
- Pick shells and **Apply to Selected Shells**, or **Apply to All
  Installed**. Kryu writes one block between
  `# >>> kryu-android-sdk-manager >>>` markers, so applying again updates it
  instead of adding lines.
- **Script Preview** shows exactly what will be written; **Copy** it if you
  prefer to paste it yourself.
- Kryu warns about lines *outside* its block that set the same variables,
  since they may override it.

On Windows and macOS the block also puts the `kryu` command-line tool on
`PATH` and loads its tab completion (Linux packages install completion
system-wide). Values come from **Settings**. Open a new terminal after
applying.

## Tools

Checks the tools around the SDK, grouped by framework: adb, aapt2 and
apksigner; Java, Kotlin and Gradle; Flutter and Dart; Node, npm, Yarn, pnpm,
Bun and Watchman.

- Missing SDK tools install through **SDK Packages** (**Install via SDK**).
- Other tools install with the manager you choose under **Install with**:
  your system's (dnf, apt, zypper, pacman, Homebrew, MacPorts, winget,
  Scoop, Chocolatey, Snap) or a version manager (mise, asdf, SDKMAN!). Kryu
  shows the command and asks first.
- **Rescan** looks again.

## Logs

Everything Kryu runs and reports: downloads, `sdkmanager`, `avdmanager`,
`adb`, mirroring. Filter by level (Debug, Info, Warning, Error) or **Clear**
the list. Check here first when something does not work.

## Settings

- **SDK & Location**: Android SDK path (**Detect** or **Browse**), Java Home
  (empty uses the system Java, or pick a detected JDK).
- **Command-line Tools**: use Kryu's tools inside the SDK, or the
  `sdkmanager`/`avdmanager`/`emulator`/`adb` on your `PATH`; the download URL
  for the tools.
- **Appearance**: theme (System, Light, Dark; the accent follows your system
  color), font, and the file chooser (Kryu's own dialog or your desktop's).
- **About**: version and the components Kryu uses.

The `kryu` command-line tool reads these same settings; see
[cli.md](cli.md).

## Tips

- **The emulator's side buttons do nothing**: edit the AVD and turn on the
  hardware keyboard (*Keyboard input*).
- **ColorOS / MIUI phones ignore touches**: turn on *Disable permission
  monitoring* (ColorOS) or *USB debugging (Security settings)* (MIUI) in
  Developer options.
- **Mirroring is slow or shows screenshots**: install scrcpy 2.0+, then
  reselect the device; the reason is in **Logs**.
- **Start it from a terminal with `--verbose`** (`-v`) to watch what Kryu
  does: everything the Logs page shows, plus Qt and QML messages.
  `kryu-android-sdk-manager --help` lists the options.
