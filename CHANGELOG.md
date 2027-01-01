# Changelog

All notable changes to Kryu are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [1.2.5] - 2027-01-02

Keyboard and screen reader support, checkboxes that change when clicked, and
whole characters in command output.

### Added
- Buttons, segmented choices, checkboxes and list items work from the
  keyboard (Tab, then Space or Enter; arrow keys in a segmented choice) and
  read out to screen readers with a role and a name.

### Fixed
- Three checkboxes did not change when clicked: keyboard input in the
  emulator wizard, "save" in the Connect dialog and metered mobile data in
  the extended controls.
- A segmented choice or checkbox kept showing an old value after its setting
  changed elsewhere; the installer choice on the Tools page stays put when its
  install question is cancelled.
- Non-ASCII text (as 記 or é) in the ADB console, command output and update
  log no longer turns into � when a character arrives in two pieces.
- The device frame has no see-through seam at the edge of the screen at some
  window sizes.

## [1.2.4] - 2027-01-01

The sections of the settings have an icon each.

### Changed
- Settings: an icon in front of every section, to find it at a glance.

## [1.2.3] - 2026-12-29

Long console and Logcat output scrolls in the console again in a narrow
window.

### Fixed
- Devices, in a narrow window: long output in the ADB console or Logcat
  scrolls in the console again, instead of stretching it so the whole panel
  had to scroll.

## [1.2.2] - 2026-12-29

The AppImage and the Flatpak show their window on Wayland again.

### Fixed
- The AppImage (and the Flatpak made from it) showed a black window on
  Wayland: Qt's EGL client integration for Wayland was missing, so Qt
  Quick had no OpenGL. It comes along now.

## [1.2.1] - 2026-12-29

Flatpak via FlatPark, and the Windows and macOS builds build again from the
tagged source.

### Added
- A Flatpak package for [FlatPark](https://flatpark.org), made from the
  AppImage (`packaging/flatpak/`); each release tells FlatPark about itself.

### Fixed
- In a Flatpak, Kryu's window has the app's own icon, and Kryu doesn't
  announce new versions: Flatpak updates it.
- The Windows and macOS builds: on their case-insensitive file systems the
  new `VERSION` file stood in for the C++ `<version>` header. It is
  `VERSION.txt` now.

## [1.2.0] - 2026-12-26

Nix support and AppStream metadata: install Kryu with Nix or NixOS, and find
it in software centres.

### Added
- AppStream metadata, so software centres such as GNOME Software and
  Discover show Kryu with its description, screenshots and release notes.
- Nix support (thanks to @fmway, #2): a flake with two builds and one module
  for NixOS, nix-darwin and home-manager. `nix profile install` gives the
  ordinary Kryu, which can also install tools with Nix; the modules use a
  declarative build that installs nothing itself and leaves the shell
  profiles to your configuration. See the how-to for nix-ld, which the SDK's
  own programs (and the emulator's libraries) need on NixOS.

### Changed
- The version now lives in the `VERSION` file.

### Fixed
- A stored custom Java Home that no longer exists no longer hides the Java
  Kryu would find otherwise.

## [1.1.3] - 2026-12-25

Livelier buttons and pages, button colours that follow how much an action
matters, and a faster Emulators page.

### Changed
- Refresh buttons (Re-detect, Rescan, Refresh, Refresh All) spin for a
  moment on every click, also when the work is done at once, and finish
  their turn instead of snapping back.
- Buttons shrink a little when pressed, and pages come in with a short fade
  and rise.
- Button colours follow how much an action matters: the main action filled,
  destructive ones (delete, remove, clear, disconnect, reboot, end call) in
  red, refresh and detect outlined. Text buttons with a label and the buttons
  at the bottom of dialogs have an outline, so none is bare text.

### Performance
- The Emulators page opens about eight times faster (CPU) and with half the
  memory: it no longer lists the SDK packages again (Kryu keeps that list up
  to date after each action) nor reads the device definitions again, and the
  create/edit form is built when first opened.

## [1.1.2] - 2026-12-25

A map to pick the emulator's location, Extended controls from a popped-out
device window, and a clearer Extended controls sidebar.

### Added
- Extended controls from a popped-out device window too (More › Extended
  controls…), in a window of their own next to it.
- A map in Extended controls › Location: click to pick the point, drag and
  zoom. Its tiles come from OpenStreetMap, fetched only while that section is
  open and cached on disk.

### Changed
- Extended controls: the selected section is marked in the accent colour,
  with a gap between sections, and its icons line up with the title.

## [1.1.1] - 2026-12-25

An SDK cleaner that finds system images no emulator uses and older
Build-Tools, NDK and CMake versions, plus a fix for the SDK Packages page.

### Added
- SDK cleaner (SDK Packages › Clean Up…): lists system images no emulator
  uses, and Build-Tools, NDK and CMake versions older than the newest stable
  one installed, with the space each takes. Nothing is ticked up front; the
  ones you pick are removed in one go.

### Fixed
- Opening the Update Sites tab, or a package list refresh while it was open,
  printed "TypeError: Type error" from the SDK Packages page.

## [1.0.0] - 2026-12-25

Kryu 1.0: extended controls for emulators, as in the emulator's own panel,
on top of the SDK, emulator and device tools of the 0.x releases.

### Added
- Extended controls for emulators (Devices › Extended controls…), as in the
  emulator's own panel: location (a point, or a GPX/KML route played back),
  cellular (network type, latency, signal, voice and data status, metered
  data), battery (level, charger, health, status), phone (incoming calls and
  SMS), virtual sensors (temperature, light, pressure, humidity, proximity,
  magnetic field, rotation), fingerprint touches and snapshots (save, load,
  delete). Kryu only sends the console commands these controls need.

## [0.9.0] - 2026-12-25

Downloads that keep going in the background, with a queue and desktop
notifications, plus fixes for the command-line tools download and NixOS.

### Added
- Downloads in the background: closing Kryu while it downloads or installs
  SDK packages or tools only hides it. Its tray icon shows the progress and
  opens it again; Kryu quits by itself once the work is done.
- Install, update and remove no longer wait for running work: they join the
  queue, for SDK packages and tools alike.
- Desktop notifications while Kryu isn't the window in front: when a
  download or install starts, at 50% and 90%, and when it finishes or fails.
  The tray icon's menu shows what runs, with its percentage.

### Fixed
- Downloading the command-line tools stayed at 0% until the end: Google's
  server sent the zip gzip-compressed, so its size wasn't known. Kryu now asks
  for it as is.
- The command-line tools no longer need `unzip`: without it, Kryu extracts
  them with bsdtar, Python or the JDK's `jar` (NixOS has no unzip by default).
- On NixOS without nix-ld the SDK's programs can't start (the new sdkmanager
  runs a prebuilt `android` program): the error now says so and names
  `programs.nix-ld.enable`.
- An emulator closed from its own window (the X on its side toolbar) before
  it finished booting left Kryu's start animation spinning for up to three
  minutes; Kryu now notices that the emulator process ended.
- After a quick boot (from a snapshot) the start animation could keep
  spinning: the emulator doesn't always log "Boot completed" then. A loaded
  snapshot now counts as started.

## [0.8.0] - 2026-12-25

Wi-Fi pairing by QR code, a Logcat viewer and drag & drop onto device
screens, plus an AppImage for Linux.

### Added
- Wi-Fi pairing by QR code, as in Android Studio: **Devices › Pair** shows a
  code to scan from the phone's *Wireless debugging* screen; Kryu pairs and
  connects by itself. Pairing by code stays one tab away.
- Drag & drop onto a device's screen: APKs install, other files and folders
  are copied to the device's Download folder.
- A Logcat viewer on the Devices page, beside the ADB console: live, coloured
  by level, filtered by level, app and text, with pause and copy.
- An AppImage for Linux distributions without a Kryu package (Arch, Mint,
  older Ubuntu, …), with its own Qt and FFmpeg.

### Changed
- Windows packages are much smaller: FFmpeg is built with only the H.264
  decoder Kryu uses, as on macOS.

### Fixed
- A pop-out whose device went away (e.g. a Wi-Fi connection dropping) left
  "ReferenceError: page is not defined" in the log.
- In a narrow window (1024 px) the console card beside the device screen got
  almost no room and was cut off; it now goes below the screen, and the
  panel scrolls.

## [0.7.0] - 2026-12-24

The MCP server from 0.6.1 made this a feature release; 0.7.0 adds these.

### Changed
- SDK Packages: an installed package picked for removal shows a red X
  instead of a tick, and **Remove Selected** and **Install Selected** have
  their own icons.
- Starter Pack: an installed Android Emulator can be unticked, to skip the
  system image and first emulator.

### Fixed
- **Update now** on Fedora and openSUSE refreshes the repositories first
  (`dnf upgrade --refresh`, `zypper refresh`): with cached metadata it found
  nothing to upgrade.
- Scroll bars no longer cover buttons at the right edge (Starter Pack's
  **Change**, and other scrolling lists).
- A "TypeError: Type error" warning from SDK Packages while its list
  changed.

## [0.6.1] - 2026-12-24

### Added
- MCP server for AI agents (by @fiandev): `kryu mcp` over stdio, or HTTP from
  `kryu mcp --http` and **Settings › MCP Server**. Agents can list and
  control devices and emulators, take screenshots, read logs and logcat,
  install APKs and SDK packages, create and edit AVDs, and read or change
  settings. HTTP always needs an access key and refuses requests from web
  pages. Shell completion and all 7 translations cover it.

### Fixed
- A popped-out device kept its old frame when the frame was changed on the
  Devices page; it now changes at once.

## [0.6.0] - 2026-12-24

### Added
- Pop out several devices at once: each in its own window, with its own
  stream, toolbar and input, while the Devices page shows another device.
- Settings › **Java for SDK tools**: Kryu's own JetBrains Runtime (JBR),
  downloaded like Android Studio's, the system's Java, or Java Home. The SDK
  tools Kryu starts (also from `kryu`) get that Java, so `sdkmanager` works
  without Java installed system-wide.
- `kryu java`, `kryu java install` and `kryu java use <kryu|system|custom>`:
  the same choice from the command line; the app and `kryu` share one JBR.
- Settings › Command-line Tools: **Latest** (default) downloads Google's
  newest command-line tools from its SDK repository, as Android Studio does
  (24.0 now: its `sdkmanager` is the Android CLI, which needs no Java), or
  **URL** a given archive. Before, Kryu always fetched the 19.0 tools.
- ADB console in colour, like a Bash terminal: a `kryu@device:~$` prompt,
  ANSI colours in the output, failed exit codes in red.
- Script Preview: line numbers, and long lines wrap.
- Traditional Chinese (Taiwan), 繁體中文（台灣）, with Taiwan's wording.
- Settings › Rendering: the graphics API Kryu draws with (Automatic,
  Direct3D 11/12, Metal, OpenGL, Vulkan or Software, as the system offers),
  to try when Kryu stutters or flickers; `QSG_RHI_BACKEND` still wins.

### Changed
- The screenshot folder field holds the folder itself (`Pictures/Kryu` by
  default), to edit in place, instead of showing it greyed out.
- Closing Kryu's main window while devices are popped out leaves the
  pop-outs open; **Back to Kryu** brings the main window back (as does
  starting Kryu again). Closing the last pop-out then quits Kryu.

### Fixed
- Windows and macOS: phone screens stream smoothly (H.264); those builds had
  no FFmpeg, so mirroring a phone fell back to screenshots (a few frames a
  second). They now ship FFmpeg's LGPL libraries (on macOS a minimal,
  universal build: the H.264 decoder only).
- The Logs page redrew itself 60 times a second even with nothing new (a
  layout loop in its rows); it now draws only when a line arrives, and a new
  line adds one row instead of re-filtering the whole log.
- Hovering the sidebar (and other list items) flashed a dark band: the
  highlight faded in from black.
- Windows packages carried about 10 MB of build leftovers (`.lib`, `.exp`).
- Windows: Kryu had no icon in Start menu search, on its shortcuts, in
  Explorer and in Apps & features (the .exe files had none built in).
  macOS: the app now has its icon in Finder, Launchpad and Spotlight.
- Downloading the command-line tools could end early in `kryu sdk setup`
  (and re-enable the app's Download button) while the server hadn't sent
  the size yet.
- Creating a virtual device that failed (e.g. avdmanager, still a Java
  program, finding no Java) only left a line in Logs after the wizard had
  closed; a dialog now says why, with **Open Settings** when Java is the
  cause, and the tool's output goes to Logs.
- SDK Packages stayed empty with no reason given when `sdkmanager` had no
  Java (e.g. a fresh NixOS or Windows); it now says what's missing. Java Home
  in Settings never reached `sdkmanager` before.

## [0.5.1] - 2026-12-24

### Changed
- Updates: the dialog shows what's new, names your system and, on Linux,
  updates Kryu with its package manager (dnf, zypper or apt, through pkexec)
  then restarts it; Windows and macOS show the download's progress. **Later**,
  **Skip this version**, and a setting to stop the reminders.
- Settings › About: **What's new** shows this version's changes, from the
  changelog built into Kryu (works offline).
- Starting Kryu while it runs brings the running one forward instead of
  opening a second one, and closing the main window quits Kryu, pop-out
  window included.
- The ring around a starting or stopping emulator turns smoothly (an arc
  turned on the render thread instead of Material's busy indicator).

### Fixed
- A button's icon stayed tilted after its busy spinner stopped (e.g. after
  **Check for updates**).
- The pop-out device window has its own taskbar entry and icon, and shows
  that icon in Alt+Tab (Plasma and other Wayland desktops): the packages now
  install its `kryu-android-sdk-manager-device.desktop` and icon.
- An emulator still booting when Kryu first saw it stayed listed as
  `emulator-5554` (no AVD name, model or screen size) until Kryu restarted.

## [0.5.0] - 2026-12-24

### Added
- Type on the mirrored device with your keyboard (text, Enter, Backspace,
  arrows, Ctrl shortcuts), on the Devices page and in the pop-out window.
- Emulators: **Edit** is the Create form, filled in, like Android Studio's:
  change the system image (data erased, downloaded first if missing), the
  hardware profile, boot from a chosen snapshot, cameras, network,
  orientation, SD card and preferred ABI too.
- Start an emulator without a window (headless), or cold boot it, from the
  arrow next to Start; `kryu avd start <name> --headless`. Headless uses the
  host GPU when graphics is Automatic. A ring turns around the emulator's
  icon until it has booted, and while it shuts down.
- Settings: choose the screenshot folder (default `Pictures/Kryu`), also
  used by `kryu devices screenshot`.
- Rename any phone (pencil next to its name), kept by its hardware serial
  over USB and wireless debugging; edit a saved device's name and address.
- Logs: every line names its source (SDK, Emulator, Devices, Tools,
  Environment, App), with a source filter and search; emulator output, devices
  connecting and disconnecting, and Qt/QML warnings are logged too.

### Changed
- Devices: actions in three labelled rows (Screen, Controls, Tools), small
  quick-command chips over a larger ADB console, a centred empty state with
  an icon, and **Turn Screen Off** always there (locks the device when its
  screen isn't mirrored).
- Emulators mirror straight from the emulator (its gRPC endpoint, as Android
  Studio's embedded emulator): 60 fps instead of ~15, with touch, wheel, keys
  and typing; Rotate turns the emulated device. Falls back to scrcpy when the
  emulator has no gRPC endpoint. On emulators without keyboard input
  (`hw.keyboard=no`), which ignore keys sent that way, keys and typing go
  through adb.
- The keys under the mirrored screen are all the same grey, with outline
  icons (Back is a triangle, as on the emulator), on the Devices page and in
  the pop-out window. The status line says when an emulator streams itself
  rather than through scrcpy.

### Fixed
- Kryu's frames fit the screen cleanly: nothing shows through at the rounded
  corners, no dark line inside light frames, and no hairline between screen
  and frame on light backgrounds (the pop-out window on a light desktop).
- Keep Awake no longer leaves a phone with no screen timeout (shown as empty
  in its Settings) after the cable is pulled, Wi-Fi drops or Kryu closes: the
  phone puts its own timeout back after 30 s without Kryu, and Kryu does too
  when the phone comes back.
- Screen Off follows the phone: pressing its power button turns the switch
  back off in Kryu.

## [0.4.1] - 2026-12-23

### Added
- Updates: the Windows and macOS installers from GitHub Releases check for a
  new version, then download and install it (`.msi`, portable `.zip` or
  `.dmg`) and restart. Linux packages show a notice; the package manager
  updates. Builds from source don't check (CMake option `KRYU_SELF_UPDATE`,
  off by default).
- How-to guides (docs/howto.md): setup, emulators, phones, packages, tools,
  updates and troubleshooting, in the app and on the command line.
- Tools: asdf installs from the installer list, like mise. Watchman installs
  through mise where the system has no package (Fedora, openSUSE, Windows);
  a tool the chosen installer lacks comes from the next one that has it.
- Settings › About: author credit and links to GitHub.
- Languages: English, Spanish, Portuguese (Brazil), Chinese (Simplified),
  Japanese, Korean and Indonesian, picked in Settings › Appearance ›
  Language (default: the system's) and switched without a restart.
- mise, declaratively: Environment can write the variables to mise's config
  (`conf.d/kryu.toml`); Tools can only add tools to mise's config, shows those
  not installed yet and installs them with `mise install`.
- SDK Packages: a Size column (download size, or space on disk once
  installed), and the install confirmation shows the total download.
- Dashboard › Setup help: emulator acceleration as the emulator's own
  `-accel-check` reports it (KVM, WHPX/AEHD, Hypervisor.framework), with
  setup steps for this computer's OS and commands to copy.

### Changed
- The Emulator is optional in the Starter Pack: unticking it also skips the
  system image and first emulator. `kryu sdk starter --no-emulator` skips all
  three.
- Dashboard text wraps instead of being cut off with "…".
- Dashboard › Graphics names the GPU Kryu renders on, so a launch on the
  dGPU (Windows GPU preference, `prime-run`, `DRI_PRIME=1`) shows the dGPU;
  all GPUs are listed underneath. Windows and macOS show a GPU now too.
- Windows: emulator acceleration is checked instead of "not verified".
- Selectors (level filter, language, font, AVD options, …) are pills the
  height of the buttons, in Material 3 filled-field colors (neutral fill,
  thin outline) so they don't look like the tonal buttons beside them.
- Browse and Detect sit level with the SDK and Java path fields.
- Settings › Appearance: the accent can be picked (the system's, or one of
  the Material 3 seed colors, by name); a system accent changed while Kryu
  runs recolors it at once; theme is a System/Light/Dark switch, and every row lines up
  with a short note beside it.
- Package search covers both tabs, matches each word anywhere in the name,
  path, version or group ("38", "play arm64 36") and falls back to fuzzy
  matching ("bldtls").
- Text and outlined buttons and links use an accent tone that stays readable
  on accent-tinted cards and with any system accent.
- Less memory: pages are built when first opened (about 30 MB less at
  start, and the SDK and emulator lists load once instead of twice);
  Emulators, Environment, Tools, Logs and Settings are let go a minute after
  you leave them and the memory goes back to the system (about 13 MB after
  visiting them); file choosers and the Starter Pack are only made when
  opened; SDK Packages no longer copies the size tables for every row.

### Removed
- fvm from Tools (mise and asdf manage Flutter versions).

## [0.4.0] - 2026-12-23

### Added
- Progress panel: downloads, installs, updates and tool installs show what is
  happening, with the percentage and file from `sdkmanager` and how many
  actions wait in the queue. `kryu sdk install`, `update` and `starter` show
  the same progress in the terminal.
- Confirmation before actions that change things: updating, installing and
  removing SDK packages, installing tools, writing shell profiles, rebooting a
  device and deleting an emulator. Each lists what it touches.

### Changed
- Status pills look the same everywhere: green with a check for installed or
  active, amber with an arrow for updates, outlined for not installed.
- SDK Packages: groups with installed packages are tinted and marked with a
  green stripe ("2 of 4 installed"), installed rows too; amber for updates.

### Fixed
- No more `QFSFileEngine::open: No file name specified` warnings when no
  SDK is set up yet.

## [0.3.2] - 2026-12-23

### Fixed
- The installed app failed to start with `Module "Kryu" contains no type
  named "Main"`: it only found its QML module when started from the build
  folder. Affected the Linux packages and the macOS app.

## [0.3.1] - 2026-12-23

### Added
- `kryu sdk starter`: the Starter Pack on the command line. It shows what an
  app needs and why, asks, installs it and creates a first emulator
  (`--yes`, `--no-emulator`, `--json` for the plan only).

## [0.3.0] - 2026-12-23

### Fixed
- `kryu -v` printed the version instead of turning on verbose output; the
  version is now `-V`/`--version`.

### Changed
- The SDK status moved from the bottom bar into the sidebar footer (a dot
  with a tooltip in the icon rail); the bottom bar is gone.
- The app accepts `--verbose`/`-v` (activity log and Qt/QML messages in the
  terminal), `--help` and `--version`/`-V`.
- Sidebar tooltips in the icon rail sit beside the icon in Material 3 style.

### Added
- **Starter Pack**: guided Android SDK setup for beginners. It opens at every
  start until an SDK is set up (and from the Dashboard any time): pick the SDK
  folder, download the command-line tools, then install the packages an app
  needs, each explained in plain words, and create a first emulator.
- Tab completion for `kryu` in bash, zsh, fish and PowerShell, installed with
  the Linux packages. On Windows and macOS, **Environment › Apply** puts `kryu`
  on `PATH` and loads its completion.
- User guides: [docs/gui.md](docs/gui.md) for the app and
  [docs/cli.md](docs/cli.md) for the command line.

## [0.2.1] - 2026-12-23

### Changed
- Shown name is now "Kryu: SDK Manager for Android", following Google's
  brand guidelines. Package names, commands and settings stay the same.
- The app icon's sources and licenses are listed in THIRD-PARTY-NOTICES.md.

## [0.2.0] - 2026-12-23

### Added
- `kryu` command-line tool: `kryu sdk`, `kryu avd` and `kryu devices` for
  scripts and terminals, sharing the app's settings; `--json` for lists.
- The pop-out device window has its own taskbar entry, apart from Kryu, like
  the emulator next to Android Studio.

### Fixed
- Windows: the command-line tools download now unpacks (the build failed on
  MSVC); the `.msi` builds with WiX 5.
- macOS: links with the Xcode 26 SDK.

## [0.1.0] - 2026-12-23

First public release.

### SDK
- Install, remove and update SDK packages through `sdkmanager`, Android
  Studio-style: SDK Platforms and SDK Tools tabs, grouped packages, per-item
  selection, **Update Selected** / **Update All**, automatic license
  acceptance.
- Update channels (Stable, Beta, Dev, Canary) and custom update sites
  (`repositories.cfg`), without changing Android Studio's own settings.
- Download the command-line tools into any SDK location (per-OS URLs), or use
  the tools already on `PATH` (*System* mode).

### Emulators (AVD)
- Studio-style **Create Virtual Device** wizard: device profiles by category
  (phone, tablet, Wear OS, TV, automotive), system images (with
  download), frame, cameras, network, boot, storage, CPU/RAM/heap, graphics,
  keyboard input.
- Edit existing AVDs; device frames from the SDK, Android Studio, imported
  zips/folders and Kryu's own frames.
- Cards show when an emulator is running, with **Start/Stop**; click a card for
  a details sheet (hardware, system, performance, storage, path).

### Devices (ADB)
- List USB, wireless and emulator devices with type icons and details;
  pair (wireless debugging), connect, disconnect and save devices.
- **Screen mirroring** in a device frame using the scrcpy server and FFmpeg
  (around 60 fps, display latency usually under 20 ms), with a screenshot-based
  fallback; touch, swipe, scroll and hardware keys.
- **Floating window** with an emulator-style toolbar: power (hold for the
  power menu), volume, screenshot, zoom, rotate left/right, back/home/recents,
  live latency/FPS meter and a menu with sound, keep awake, scrcpy and more.
- Frames follow the device's rotation; the window stays on screen.
- Optional **sound forwarding** (Android 11+), **Keep Awake** (restores the
  device's settings afterwards), **turn the phone screen off** while mirroring,
  screenshots to `~/Pictures/Kryu`, APK install, reboot modes, ADB console.
- Bundled frames: corner punch-hole, aurora, twin pill, waterdrop, classic,
  tablet (landscape/portrait) and foldable.

### Environment and tools
- Write `ANDROID_HOME`, `ANDROID_SDK_ROOT`, `JAVA_HOME` and `PATH` into bash,
  zsh, fish and PowerShell profiles inside a managed block.
- Detect adb, sdkmanager, avdmanager, emulator, Java, Gradle, Flutter, Dart,
  Node and npm; install missing tools with the system package manager.

### Interface
- Material 3 look that follows the system accent color and light/dark mode;
  collapsible icon-rail sidebar; Kryu's own or the system file chooser.
- Dashboard with machine, SDK and toolchain status (Linux, Windows, macOS).
- English UI with an Indonesian translation.

### Packaging
- Windows (`.msi`, `.zip`) and universal macOS (`.dmg`) builds on GitHub
  Releases; Fedora/EPEL via Copr; openSUSE, Debian and Ubuntu via OBS.

[1.2.5]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.5
[1.2.4]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.4
[1.2.3]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.3
[1.2.2]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.2
[1.2.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.1
[1.2.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.2.0
[1.1.3]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.1.3
[1.1.2]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.1.2
[1.1.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.1.1
[1.0.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v1.0.0
[0.9.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.9.0
[0.8.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.8.0
[0.7.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.7.0
[0.6.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.6.1
[0.6.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.6.0
[0.5.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.5.1
[0.5.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.5.0
[0.4.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.4.1
[0.4.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.4.0
[0.3.2]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.2
[0.3.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.1
[0.3.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.3.0
[0.2.1]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.2.1
[0.2.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.2.0
[0.1.0]: https://github.com/Anifyuli/kryu-android-sdk-manager/releases/tag/v0.1.0
