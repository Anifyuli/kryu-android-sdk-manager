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

![The Starter Pack lists what to install, with each part explained](images/starter.png)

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
| Android Emulator | Runs virtual phones and tablets. Optional: untick it to test on a real phone only; the system image and first emulator are skipped with it. |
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

![Dashboard: development machine, SDK, emulators, Java and toolchain](images/dashboard.png)

An overview of your Android setup:

- **Android SDK**: location, installed packages, pending updates and
  command-line tools; **Choose** a different SDK folder.
- **Java (JAVA_HOME)**: the JDK in use (Gradle needs JDK 17+).
- **Emulators**: your virtual devices, or a shortcut to create one.
- **Toolchain**: how many supporting tools were found.
- **Development machine**: processor, memory, graphics, display, emulator
  acceleration and disk space of the SDK drive. *Graphics* names the GPU
  Kryu renders on (the dGPU when you launch it there), with every GPU
  underneath.
- **Setup help** (next to the acceleration chip): what the emulator's own
  check (`emulator -accel-check`) says, and the steps for your system: KVM
  on Linux, Windows Hypervisor Platform or the Android Emulator hypervisor
  driver on Windows, Hypervisor.framework on macOS. Commands have a copy
  button; **Check again** reruns the check.
- **Starter Pack** opens the guided setup described in
  [First start](#first-start).
- **Refresh All** re-reads everything.

## SDK Packages

![SDK Packages, grouped by Android version](images/sdk.png)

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

![Emulators page with one card per virtual device](images/emulators.png)

Each virtual device has a card with its frame, Android version and ABI.

- **Start / Stop**: a running emulator shows a *Running* chip and its
  serial. A ring turns around its icon while it boots or shuts down.
  **Edit** and **Delete** work once it is stopped.
- The arrow next to **Start** has more ways to start: **without a window
  (headless)**, which runs it in the background so you watch and control it
  on the Devices page (or over adb), **Cold boot**, and both. Headless uses
  the host GPU when graphics is Automatic. `kryu avd start <name> --headless`
  does the same from a terminal.
- Click a card for **details**: hardware, system, performance, storage and
  network, the AVD folder (**Open folder**), plus **Edit** and Start/Stop.
- **Edit** opens the same form as Create Virtual Device, filled in, like
  Android Studio's: name, system image (the device's data is erased; a
  missing image is downloaded first), hardware profile (**Previous**), frame,
  orientation, cameras, network, boot (Quick, Cold, or a saved snapshot),
  storage and SD card, CPU cores, RAM, VM heap, graphics, preferred ABI and
  keyboard input.
- **Import device frame** adds a skin from a folder or a `.zip`.

### Create Virtual Device

![Create Virtual Device: picking a hardware profile](images/avd-wizard.png)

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
- **Wi-Fi, by QR code** (as Android Studio): in Kryu choose **Pair**; on the
  phone open *Developer options › Wireless debugging › Pair device with QR
  code* and scan the code Kryu shows. Kryu pairs and connects by itself. The
  phone and the computer must be on the same Wi-Fi (Kryu finds the phone over
  mDNS, which some guest or office networks block).
- **Wi-Fi, by pairing code**: **Pair › Pairing code**; on the phone open
  *Pair device with pairing code*, enter its IP address & port and the code,
  then **Connect** with the port shown on the Wireless debugging screen.
- **Save device** keeps a Wi-Fi device in *Saved devices* to reconnect in one
  click; the pencil edits its name and address (the wireless port changes
  when debugging is turned off and on), the cross forgets it.
- The pencil next to a device's name **renames** it. The name belongs to the
  phone itself (its hardware serial), so it stays over USB and every wireless
  address; **Reset** goes back to the model name.

### Mirroring and control

![Devices page mirroring an emulator, with the ADB console](images/devices.png)

Select a device to see its screen inside a device frame. With
[scrcpy](https://github.com/Genymobile/scrcpy) installed the screen is a live,
low-latency stream; without it Kryu falls back to slower screenshots. An
emulator's screen comes straight from the emulator (at 60 fps, like Android
Studio's embedded emulator), scrcpy or not.

- Click, drag and scroll on the screen to control the device. After a click
  on the screen (or in the pop-out window) your keyboard types on the
  device: text, Enter, Backspace, arrows, Tab, Esc and Ctrl shortcuts.
- **Drag files onto the screen** (here or in the pop-out window): an APK
  installs, other files and folders are copied to the device's *Download*
  folder. A notice on the screen shows how it goes; failures are in Logs.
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

  Pop out as many devices as you like: each gets its own window, stream and
  toolbar, and the Devices page can show yet another one meanwhile.
  Closing Kryu's main window leaves the pop-outs open; **Back to Kryu** (×)
  puts that device back on the Devices page and brings the main window back,
  as does starting Kryu again. Closing the last pop-out while the main window
  is closed quits Kryu.

  The window has its own taskbar entry, like the emulator next to Android
  Studio. **Bring Back** returns the screen to the page.
- **Sound** plays the device's audio on the computer (Android 11+, needs
  scrcpy).
- **Turn Screen Off**: while the screen is mirrored, Kryu keeps mirroring
  with the phone's own screen dark; it turns back on when mirroring stops,
  and Kryu notices when the phone's power button turns it on again. Without
  mirroring it locks the device, like its power button.
- **Keep Awake** stops the device from sleeping while it is connected. When
  it disconnects (cable pulled, Wi-Fi gone, Kryu closed) the device gets its
  own screen timeout back by itself within 30 seconds.
- **Open in scrcpy** uses scrcpy's own window (no frame).

### Actions

The buttons come in three rows: **Screen** (show, pop out, scrcpy),
**Controls** (keep awake, screen off, sound) and **Tools** (**Screenshot**,
saved to `Pictures/Kryu` with an *Open* link; **Install APK…**; **Reboot…**:
normal, recovery, bootloader). **Disconnect** is next to a wireless device's
name. The **ADB console** runs commands such as `shell ls /sdcard`,
`install app.apk` or `logcat -d`; the chips above it (Packages, Logcat,
Battery, Properties, Storage, Wireless) run common ones. Like a Bash
terminal, each command follows a coloured `kryu@device:~$` prompt, colour
codes in the output show, and a failed command's exit code is in red.

The **Logcat** tab beside it shows the device's log live, coloured by level
(errors red, warnings orange). Filter it by lowest level, by app (its package
name, e.g. `com.example.app`; the app's earlier lines show too, and it is
followed across restarts) and by text in the tag or message. Scrolled up, the
list stays put; back at the bottom, it follows again. **Pause** holds the
list, **Copy** takes the lines shown, and the bin empties the list (the
device keeps its log).

## Environment

![Environment page: variables and the shells to write them to](images/environment.png)

Writes the Android variables into your shell profiles: bash, zsh, fish and
PowerShell. With [mise](https://mise.jdx.dev), the **mise (config)** target
writes them as `[env]` into `conf.d/kryu.toml` in mise's global config folder
(`~/.config/mise`, `%USERPROFILE%\.config\mise` on Windows, or
`MISE_CONFIG_DIR`), so every shell and tool mise activates gets them, without
a block in each profile. Your own `config.toml` is left alone.

- The table shows `ANDROID_HOME`, `ANDROID_SDK_ROOT`, `ANDROID_NDK_HOME`,
  `JAVA_HOME` and the `PATH` entries, whether each is set in this session,
  and whether its folder is in `PATH`.
- Pick shells and **Apply to Selected Shells**, or **Apply to All
  Installed**. Kryu writes one block between
  `# >>> kryu-android-sdk-manager >>>` markers, so applying again updates it
  instead of adding lines.
- **Script Preview** shows exactly what will be written, with line numbers
  and long lines wrapped; **Copy** it if you prefer to paste it yourself.
- Kryu warns about lines *outside* its block that set the same variables,
  since they may override it.

On Windows and macOS the block also puts the `kryu` command-line tool on
`PATH` and loads its tab completion (Linux packages install completion
system-wide). Values come from **Settings**. Open a new terminal after
applying.

## Tools

![Tools page: detected Android SDK, Java and Kotlin tools](images/tools.png)

Checks the tools around the SDK, grouped by framework: adb, aapt2 and
apksigner; Java, Kotlin and Gradle; Flutter and Dart; Node, npm, Yarn, pnpm,
Bun and Watchman. (Flutter versions are managed with mise or asdf.)

- Missing SDK tools install through **SDK Packages** (**Install via SDK**).
- Other tools install with the manager you choose under **Install with**:
  your system's (dnf, apt, zypper, pacman, Homebrew, MacPorts, winget,
  Scoop, Chocolatey, Snap) or a version manager (mise, asdf, SDKMAN!). Only
  the ones for your system are listed. Kryu shows the command and asks first.
- mise and asdf can be installed from that list: mise with its official
  installer (winget on Windows), asdf with Homebrew on a Mac that has it,
  otherwise its release binary into `~/.local/bin` (asdf has no Windows
  version).
- When the chosen installer has no package for a tool, Kryu uses the next one
  that does (Watchman on Fedora comes from mise, for example).
- With mise, installing records the tool in mise's global `config.toml`
  (`mise use -g`), so the config is the list of your tools. **Only add to the
  mise config** records it without installing (**Add to config**); tools the
  config lists but that aren't installed show *In mise config*, and **Install
  all (mise install)** installs them. **Open config** opens the file. Copy it to
  another computer and run `mise install` there for the same tools.
- **Rescan** looks again.

## Logs

Everything Kryu runs and reports, each line with its source: **SDK**
(downloads, `sdkmanager`), **Emulator** (`avdmanager`, and the output of
emulators Kryu starts), **Devices** (`adb`, mirroring, devices connecting and
disconnecting), **Tools**, **Environment** and **App** (Qt and QML warnings).
Search the text, filter by source or level (Debug, Info, Warning, Error), or
**Clear** the list. Check here first when something does not work.

## Settings

![Settings: SDK & Location and Appearance](images/settings.png)

- **SDK & Location**: Android SDK path (**Detect** or **Browse**), Java Home
  (empty uses the system Java, or pick a detected JDK), and the screenshot
  folder (`Pictures/Kryu` until you type or browse another; emptied, it goes
  back to that; **Open** shows it).
- **Java for SDK tools**: the Java that runs `sdkmanager` and `avdmanager`
  (the classic command-line tools are Java programs; the newer Android CLI
  needs none):
  - **Kryu (JBR)**: like Android Studio, Kryu downloads the JetBrains Runtime
    from JetBrains into its own data folder (about 100 MB; **Update** gets
    the latest).
  - **System**: `JAVA_HOME`, else `java` on `PATH`, else a JDK in the usual
    places (Android Studio's, `/usr/lib/jvm`, mise, sdkman, …).
  - **Java Home**: the folder in the field above.
  When `sdkmanager` can't run for want of Java, **SDK Packages** says so.
- **Command-line Tools**: use Kryu's tools inside the SDK, or the
  `sdkmanager`/`avdmanager`/`emulator`/`adb` on your `PATH`. Which tools Kryu
  downloads: **Latest** (Google's newest, as Android Studio installs them;
  their `sdkmanager` is the Android CLI and needs no Java) or **URL** (a
  mirror or a fixed version).
- **Appearance**: theme (System, Light, Dark), accent (your system's accent
  color, followed live, or one of the Material 3 seed colors: baseline
  purple, indigo, blue, teal, green, yellow, orange, deep orange, pink), language (System, English, Español, Português, 中文（简体）, 繁體中文（台灣）, 日本語, 한국어,
  Bahasa Indonesia; switches at once), font, and the file chooser (Kryu's own
  dialog or your desktop's), and **Rendering**: the graphics API (Automatic
  lets Qt choose; Direct3D 11/12, Metal, OpenGL, Vulkan or Software, as the
  system offers), read when Kryu starts; try another if it stutters.
- **MCP Server**: lets AI agents use Kryu (devices, emulators, screenshots,
  logs, SDK packages, settings) over [MCP](https://modelcontextprotocol.io).
  Over stdio the agent starts `kryu mcp` itself; that always works. **Enable
  HTTP server** serves it at `http://127.0.0.1:47821/mcp` while Kryu is open
  (bind address and port can be changed); HTTP needs an **Access key**
  (**Generate** makes one). **Copy stdio config** and **Copy HTTP config**
  copy a ready client config, key included. See [cli.md](cli.md#kryu-mcp).
- **About**: version (**What's new** shows its changes, offline), author
  and a link to the source on GitHub, and updates. When a new version is out, Kryu opens the update dialog at start
  (and **Update…** opens it any time): what's new in that version, your
  system, then:
  - Windows and macOS installers from GitHub Releases: **Update now**
    downloads the new version (with a progress bar), closes Kryu, installs it
    and starts it again.
  - Linux packages (Copr, OBS): Kryu knows your system's package manager
    (dnf, zypper or apt). **Update now** runs it (your password is asked by
    the system), shows its output, then **Restart Kryu**. Copr and OBS
    publish a few hours after GitHub: until then Kryu says the repository
    doesn't have the new version yet. Without pkexec, Kryu shows the command
    to copy.
  - **Later** asks again at the next start, **Skip this version** waits for
    the one after, and *Tell me when a new version is out* (also in About)
    turns the dialog off.
  - Built from source: no check; update with `git pull` and rebuild.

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
