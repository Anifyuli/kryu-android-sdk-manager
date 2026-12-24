# Command line: `kryu`

`kryu` is installed next to the Kryu app and drives the same backends: it
reads the app's settings (SDK path, tools source, update channel), so the
two always agree on which SDK they manage.

```sh
kryu [options] <group> <command> [arguments]
```

- [Where to find it](#where-to-find-it)
- [Options](#options)
- [`kryu sdk`](#kryu-sdk): SDK packages
- [`kryu avd`](#kryu-avd): virtual devices
- [`kryu devices`](#kryu-devices): phones and emulators
- [`kryu java`](#kryu-java): Java for the SDK tools
- [`kryu mcp`](#kryu-mcp): MCP server for AI agents
- [Output and exit codes](#output-and-exit-codes)
- [Shell completion](#shell-completion)
- [Examples](#examples)

## Where to find it

| Install | Path |
|---|---|
| Copr, OBS, from source | `kryu` on your `PATH` (`/usr/bin/kryu`) |
| Windows | `kryu.exe` in the install folder (e.g. `C:\Program Files\Kryu`); add it to `PATH` to call it anywhere |
| macOS | `KryuSdkManager.app/Contents/MacOS/kryu`; link it with `sudo ln -s /Applications/KryuSdkManager.app/Contents/MacOS/kryu /usr/local/bin/kryu` |

## Options

| Option | Meaning |
|---|---|
| `-s`, `--serial <serial>` | Device to use. Can be left out when exactly one device is online. |
| `--json` | Print lists as JSON instead of a table. |
| `-v`, `--verbose` | Also show debug messages. |
| `-h`, `--help` | Show the commands. |
| `-V`, `--version` | Show the version. |

Options can go anywhere on the line: `kryu --json devices` and
`kryu devices --json` are the same.

## `kryu sdk`

| Command | What it does |
|---|---|
| `kryu sdk list` | Installed packages: path, version, description. |
| `kryu sdk list --available` | Packages you can install. |
| `kryu sdk list --updates` | Installed packages that have an update. |
| `kryu sdk install <package>...` | Install one or more packages. |
| `kryu sdk uninstall <package>...` | Remove packages. |
| `kryu sdk update` | Update every installed package. |
| `kryu sdk licenses` | Accept the SDK licenses. |
| `kryu sdk starter` | **Start here on a new computer.** Sets up what an Android app needs, like the app's Starter Pack: downloads the command-line tools if missing, then installs Platform-Tools, the newest SDK Platform and Build-Tools, the Emulator and a Google Play system image for your CPU, and creates an emulator "My Phone" when there is none. It shows the plan, with what each part is for, and asks first. `-y`/`--yes`: don't ask. `--no-emulator`: skip the Emulator, the system image and the first emulator (for testing on a real phone). `--json`: print the plan only. |
| `kryu sdk setup` | Download the Android command-line tools into the SDK folder (Kryu puts them in `cmdline-tools/kryu`, never touching Android Studio's `cmdline-tools/latest`). By default the newest from Google's repository, as Android Studio installs them (their `sdkmanager` is the Android CLI and needs no Java); Settings › Command-line Tools can point at a URL instead. |

Package paths are written the way `kryu sdk list` prints them, with slashes:
`platforms/android-36`, `build-tools/36.0.0`,
`system-images/android-36/google_apis/x86_64`.

`install`, `update` and `avd create` accept the SDK licenses for you, as
the app does.

## `kryu avd`

| Command | What it does |
|---|---|
| `kryu avd list` | Virtual devices with their profile, ABI, status (`running`/`stopped`) and serial when running. |
| `kryu avd images` | System images, installed and downloadable. |
| `kryu avd profiles` | Hardware profiles (`pixel_8`, `pixel_tablet`, …) for `--device`. |
| `kryu avd create <name> --image <path> [--device <id>]` | Create a virtual device. The system image is downloaded first if needed; the hardware keyboard is on. |
| `kryu avd start <name> [--headless]` | Start the emulator (it keeps running after `kryu` exits). `--headless` runs it without a window: use it over adb, or watch it on Kryu's Devices page. |
| `kryu avd stop <name>` | Stop a running emulator. |
| `kryu avd delete <name>` | Delete a virtual device. Refused while it is running. |

`<name>` is the AVD id shown in the first column of `kryu avd list`.

## `kryu devices`

`kryu device` works too.

| Command | What it does |
|---|---|
| `kryu devices` or `kryu devices list` | Connected phones and emulators: serial, state, name, Android version. |
| `kryu devices connect <host:port>` | Connect over Wi-Fi (wireless debugging). |
| `kryu devices pair <host:port> <code>` | Pair with the code from *Developer options › Wireless debugging › Pair device with pairing code*. Then `connect` with the port shown on the Wireless debugging screen. |
| `kryu devices disconnect <serial>` | Disconnect a Wi-Fi device. |
| `kryu devices install <apk> [-s serial]` | Install (or reinstall) an APK. |
| `kryu devices screenshot [-s serial]` | Save a screenshot to the folder set in Settings (default `Pictures/Kryu`). |
| `kryu devices reboot [recovery \| bootloader] [-s serial]` | Reboot, optionally into recovery or the bootloader. |

## `kryu java`

`sdkmanager` (in older command-line tools) and `avdmanager` are Java
programs. The Java Kryu gives them is a setting shared with the app
(Settings › Java for SDK tools).

| Command | What it does |
|---|---|
| `kryu java` | Show the source, the Java the SDK tools get, and Kryu's own JBR if downloaded. Exits 1 when no Java is found. |
| `kryu java install` | Download (or update to) the latest JetBrains Runtime, the Java Android Studio uses, into Kryu's data folder. |
| `kryu java use kryu` | Use Kryu's JBR, downloading it first if needed. |
| `kryu java use system` | `JAVA_HOME`, else `java` on `PATH`, else a JDK in the usual places. |
| `kryu java use custom` | Java Home from the app's Settings. |

## `kryu mcp`

Runs an [MCP](https://modelcontextprotocol.io) server, so an AI agent
(Claude Code, Cursor, …) can use Kryu: list and control devices and
emulators, take screenshots, read logs and logcat, install APKs and SDK
packages, create and edit AVDs, and read or change Kryu's settings.

| Command | What it does |
|---|---|
| `kryu mcp` | Serve over stdio: the agent starts `kryu mcp` itself. |
| `kryu mcp --http [--host addr] [--port n]` | Serve over HTTP at `http://<host>:<port>/mcp` (default `127.0.0.1:47821`, from Settings), with `/health` next to it. |
| `--key <secret>` | The access key (else `KRYU_MCP_KEY`, else the key set in Settings). |

HTTP always needs a key: send it as `Authorization: Bearer <key>` or
`X-API-Key: <key>`. Requests from web pages (an `Origin` other than
localhost) are refused. Over stdio a key is only asked for when one is set
in Settings; pass it with `KRYU_MCP_KEY`.

A client config for stdio (**Settings › MCP Server › Copy stdio config**
gives the same, with the key when one is set):

```json
{
  "mcpServers": {
    "kryu": { "command": "kryu", "args": ["mcp"] }
  }
}
```

## Output and exit codes

- Tables and JSON go to **stdout**; progress and messages go to **stderr**,
  so `kryu devices --json | jq …` gets clean JSON.
- Exit code `0`: done. `1`: something failed (the message says what).
  `2`: unknown command or missing argument.

## Shell completion

Completion is available for bash, zsh, fish and PowerShell. It completes
groups, commands and options, and also AVD names (`avd start|stop|delete`),
device serials (`-s`, `devices disconnect`), APK files (`devices install`)
and reboot modes.

| Shell | Copr / OBS / `cmake --install` | Manual setup |
|---|---|---|
| bash | installed to `/usr/share/bash-completion/completions/kryu`; needs the `bash-completion` package | `source completions/kryu.bash` in `~/.bashrc` |
| zsh | installed to `/usr/share/zsh/site-functions/_kryu` | copy `completions/_kryu` into a folder on `$fpath`, then `autoload -Uz compinit && compinit` |
| fish | installed to `/usr/share/fish/vendor_completions.d/kryu.fish` | copy `completions/kryu.fish` to `~/.config/fish/completions/` |
| PowerShell | — | add `. "C:\Program Files\Kryu\completions\kryu.ps1"` to your `$PROFILE` |

On **Windows and macOS** the app does this for you: **Environment › Apply**
puts `kryu` on `PATH` and loads its completion in each shell you pick. (On
macOS the scripts live in
`KryuSdkManager.app/Contents/Resources/completions/`.) zsh loads it when
`compinit` is active, as in most setups. Open a new shell afterwards.

## Examples

```sh
# Set up a fresh SDK in one go (asks first)
kryu sdk starter

# The same by hand
kryu sdk setup
kryu sdk install platform-tools platforms/android-36 build-tools/36.0.0 emulator

# Create a phone and start it
kryu avd images
kryu avd create Pixel_8 --image system-images/android-36/google_apis/x86_64 --device pixel_8
kryu avd start Pixel_8

# Install a build on every connected device
for s in $(kryu devices --json | jq -r '.[] | select(.state == "device") | .serial'); do
    kryu devices install app/build/outputs/apk/debug/app-debug.apk -s "$s"
done

# Update the SDK from a script (cron, CI)
kryu sdk list --updates
kryu sdk update
```
