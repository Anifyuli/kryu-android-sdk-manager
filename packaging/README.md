# Packaging & releases

| Channel | Formats | Built by |
|---|---|---|
| GitHub Releases | Windows `.msi`/`.zip` (x64, arm64), macOS universal `.dmg`, Linux x86_64 `.AppImage` (`packaging/appimage/build-appimage.sh`) | `.github/workflows/release.yml` on a `v*` tag |
| Fedora Copr — [anifyuliansyah/kryu-android-sdk-manager](https://copr.fedorainfracloud.org/coprs/anifyuliansyah/kryu-android-sdk-manager/) | RPM for Fedora and EPEL | Copr SCM package + GitHub webhook, `.copr/Makefile` |
| openSUSE Build Service — [home:shukaku](https://build.opensuse.org/package/show/home:shukaku/kryu-android-sdk-manager) | openSUSE Tumbleweed/Slowroll/Leap, Debian, Ubuntu | `packaging/obs/_service` |
| Nix flake | Imperative and declarative (managed) builds, NixOS/darwin/home-manager modules | `flake.nix` + `packaging/nix/`, built by the user's Nix |
| FlatPark | Signed Flatpak remote; installs the official AppImage as extra-data | `packaging/flatpak/io.github.anifyuli.kryu_android_sdk_manager/`, built in a FlatPark checkout |

## Making a release

1. `python3 packaging/bump-version.py X.Y.Z "Summary." "Bullet" …` does
   all of this step. By hand: bump the version in `VERSION.txt` (read by CMake and `packaging/nix/package.nix`),
   `kryu-android-sdk-manager.spec`,
   `packaging/opensuse/kryu-android-sdk-manager.spec`,
   `packaging/obs/kryu-android-sdk-manager.dsc` (`Version` and
   `DEBTRANSFORM-TAR`), `packaging/windows/kryu.wxs` (`ProductVersion`) and
   `debian/changelog`; add a `CHANGELOG.md` section, and a `<release>` at the
   top of `resources/desktop/io.github.anifyuli.kryu_android_sdk_manager.metainfo.xml`
   (check it with `appstreamcli validate`).
2. Commit, then tag and push: `git tag -a vX.Y.Z -m "Kryu X.Y.Z" && git push --follow-tags`.
3. GitHub Actions builds the installers into the release; create the release
   notes from `CHANGELOG.md` (`gh release create vX.Y.Z --notes-file …`).
   To rebuild the installers for an existing release from `master`:
   `gh workflow run release.yml -f tag=vX.Y.Z`. Jobs that GitHub cancels
   because no runner picked them up (common for macOS) are re-run
   automatically by `.github/workflows/retry-no-runner.yml`, up to 4 attempts.
4. Copr builds automatically (webhook).
5. OBS: `osc service remoterun home:shukaku kryu-android-sdk-manager`
   (the service fetches `master`; its version comes from the latest tag).

## Fedora Copr

The Copr package uses the **SCM / make_srpm** method on this repository's
`master` branch with webhook rebuilds, so every push builds. `.copr/Makefile`
makes the tarball with `git archive` and the SRPM. Commits that are not
tagged get a `.YYYYMMDD.git<hash>` release suffix so they upgrade cleanly; a
tagged commit builds as plain `X.Y.Z-1`.

Build locally the same way: `make -f .copr/Makefile srpm outdir=/tmp/srpm`.

FFmpeg is only a BuildRequires on Fedora; EPEL has none, so EPEL builds mirror
with screenshots.

## openSUSE Build Service

`packaging/obs/_service` (a copy of the package's `_service`) uses `tar_scm`
to fetch `master` from GitHub, names the version after the latest tag, then
extracts:

- `packaging/opensuse/kryu-android-sdk-manager.spec` → RPM repositories;
- `packaging/obs/kryu-android-sdk-manager.dsc` → Debian/Ubuntu repositories,
  built from that tarball (`DEBTRANSFORM-TAR`) plus `debian.tar.gz`, which a
  second `tar_scm` makes from the repository's `debian/` directory.

The project config of `home:shukaku` has
`Prefer: libavcodec61 libavcodec62 libavcodec63`, so Debian/Ubuntu pick the
plain FFmpeg library over the `-extra` variant.
