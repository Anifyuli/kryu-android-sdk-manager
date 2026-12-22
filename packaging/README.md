# Packaging & distribution

Kryu ships through three channels:

| Channel | Formats | Where the config lives |
|---|---|---|
| GitHub Releases | `.exe`/`.msi` (x64+arm64), `.dmg` (arm64+x64), `.deb`, `.rpm`, tarball | `.github/workflows/release.yml` |
| Fedora Copr | RPM for Fedora + EPEL chroots | `kryu-android-sdk-manager.spec` + `.github/workflows/copr.yml` |
| openSUSE OBS | Debian/Ubuntu (`debian/`) + openSUSE (`packaging/opensuse/*.spec`) | this directory + `debian/` |

## GitHub Releases

Push a `v*` tag (or run the workflow manually). The `Release` workflow builds
all formats and attaches them to the GitHub release:

- **Windows** — MSVC build, `windeployqt`, then `.zip` and `.msi` (WiX) for
  `x64` and `arm64`. arm64 uses the `windows-11-arm` hosted runner.
- **macOS** — `macdeployqt` bundle + `hdiutil` DMG for `arm64` and `x64`.
- **Linux** — `.deb` + source tarball (Ubuntu runner) and `.rpm` (CPack).

## Fedora Copr — project already created

Project: <https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/>
Chroots enabled: `fedora-43/44/45-x86_64`, `fedora-44-aarch64`,
`epel-9/10-x86_64`, `epel-10-aarch64`.

`.github/workflows/copr.yml` builds an SRPM on tag push and uploads it to
Copr. One-time setup remaining — add repository secrets:

- `COPR_USERNAME` = `anifyuliansyah`
- `COPR_TOKEN` = API token from <https://copr.fedorainfracloud.org/api_3/token>
- variable `COPR_PROJECT` = `anifyuliansyah/kryu-android-sdk-manager`
- optional `COPR_CHROOTS` to limit/extend chroots per build

The spec is `kryu-android-sdk-manager.spec` at the repo root; bump `Version`
and the `%changelog` entry on each release.

## openSUSE OBS

OBS project creation is only possible via the web UI (the API does not expose
it). Create **two** projects under `home:shukaku` (account `shukaku`):

1. **`home:shukaku:kryu`** — type *rpm*, linked to `openSUSE:Factory`
   (Tumbleweed) and optionally `openSUSE:15.6` (Leap).
2. **`home:shukaku:kryu-deb`** — type *Debian_Ubuntu*, linked to e.g.
   `Debian:12` and `Ubuntu:24.04`.

### Sources for the rpm project (`home:shukaku:kryu`)

In the package `kryu-android-sdk-manager`, add two download-url sources:

- Upstream tarball — use the GitHub archive of the release tag so the
  filename matches `Source0` in the spec:
  `https://github.com/Anifyuli/kryu-android-sdk-manager/archive/refs/tags/v0.1.0.tar.gz`
- Spec file:
  `https://raw.githubusercontent.com/Anifyuli/kryu-android-sdk-manager/master/packaging/opensuse/kryu-android-sdk-manager.spec`

Keep `Version:` in `packaging/opensuse/kryu-android-sdk-manager.spec` in sync
with the tag. Qt6-devel package names differ between openSUSE versions — if a
`BuildRequires` is missing, check `zypper se libqt6` on the target and adjust.

### Sources for the Debian/Ubuntu project (`home:shukaku:kryu-deb`)

The `debian/` directory lives at the **repo root**, so a single upstream
tarball is enough — OBS picks up `debian/` automatically:

- `https://github.com/Anifyuli/kryu-android-sdk-manager/archive/refs/tags/v0.1.0.tar.gz`

Keep `debian/changelog` version (`0.1.0-1`) in sync with the tag.
