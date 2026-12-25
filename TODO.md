# TODO

Planned work, in order. Done items move to `CHANGELOG.md`.

## Packaging (before the features)

- [x] **Smaller Windows packages**: build a minimal FFmpeg (H.264 decoder,
  swscale) with MSVC for x64 and arm64, as macOS does, instead of BtbN's full
  build (`avcodec` alone is 94 MB).
- [x] **AppImage** for Linux distributions without Copr/OBS packages: built on
  Ubuntu 22.04 with Qt 6.8 and a minimal FFmpeg, attached to each release.

## Next features

- [x] **Wi-Fi pairing by QR code**, as Android Studio: Kryu shows a QR code,
  the phone scans it from *Wireless debugging › Pair device with QR code*.
- [x] **Logcat viewer**: live, filtered by app, level and tag, with search and
  a colour per level (today the ADB console only dumps it).
- [x] **Drag & drop onto a device screen**: an APK installs, other files are
  pushed to `/sdcard/Download`.
- [x] **Emulator extended controls**, as the emulator's own panel: location
  (a point or a GPX/KML route), cellular, battery, phone, virtual sensors,
  fingerprint and snapshots.
- [ ] **SDK cleaner**: find system images no AVD uses and old Build-Tools, show
  the space they take and remove them.
