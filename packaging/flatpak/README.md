# FlatPark package

[FlatPark](https://flatpark.org/docs/packagers/) is a signed Flatpak remote
that repackages official downloads as extra-data. This directory is Kryu's
package: copy `io.github.anifyuli.kryu_android_sdk_manager/` to
`registry/` in a checkout of <https://github.com/flatpark/flatpark> and open a
pull request there.

- The x86_64 AppImage from GitHub Releases is pinned by URL, SHA-256 and size
  in the managed extra-data block; FlatPark's updater moves the pin and the
  metainfo `<release>` itself, from `resolve-update.sh`, so a Kryu release
  needs nothing here.
- `apply_extra.sh` unpacks it offline at install time with FlatPark's
  `appimage-tools`; the wrappers exec the unmodified binaries.
- Runtime `org.freedesktop.Platform//26.08`: the AppImage carries its own Qt.
- The metainfo is upstream's plus FlatPark's disclosures and bug form.

## Check (in the FlatPark checkout)

```bash
cp -r <kryu>/packaging/flatpak/io.github.anifyuli.kryu_android_sdk_manager registry/
node scripts/read-descriptor.mjs registry/io.github.anifyuli.kryu_android_sdk_manager/flatpark.yml
node scripts/audit-descriptor.mjs registry/io.github.anifyuli.kryu_android_sdk_manager/flatpark.yml
./scripts/check-apply-extra.sh io.github.anifyuli.kryu_android_sdk_manager
./scripts/publish.sh --verify io.github.anifyuli.kryu_android_sdk_manager
```

Then install it, use the main features (SDK install, an emulator, a USB
device), and say in the PR what was and wasn't tested.
