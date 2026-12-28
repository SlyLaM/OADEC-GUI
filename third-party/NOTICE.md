# Third-party software in the OADEC GUI distribution

The front end is GPL-3.0-only. It calls separate bundled command-line programs; they retain their own identities and licenses. No Dolby executable, licensed key or media content is included.

## oadec

- Project and authorship: [blast1see/oadec](https://github.com/blast1see/oadec)
- Version: 0.21.0, commit `e99b48296edc7129fe2e387522574b217942ebec`.
- License: GPL-3.0-only. Its original license is in `sources/OADEC-LICENSE`.
- Corresponding source including the vendored, locked Rust crates, their copyright/permission notices, and Cargo configuration is in `sources/oadec-0.21.0-corresponding-source.tar.gz`. See also the included build scripts and upstream README.
- Rust compiler version: 1.99.1, as specified by the source project's toolchain file.

## FFmpeg and FFprobe

- Project: [FFmpeg](https://ffmpeg.org/), contributors
- Version: 8.0.3, commit `8ae0b34901ba60a802f183ee75a250a9fc3e09a5`.
- The bundled executables are built with GPL and nonfree components disabled and external library autodetection disabled; applicable LGPL notices and source are included in `sources/`. See `sources/ffmpeg-build-config.txt` for the exact configure arguments and `sources/ffmpeg-8.0.3.tar.gz` for source.
- The GUI launches these separate programs to probe media and copy the selected elementary stream. No library linking between FFmpeg and the GUI.

## Qt runtime

- Qt 6.8.3, distributed as dynamically linked Qt libraries/plugins under applicable Qt open-source terms (LGPL-3.0 / GPL as applicable).
- Official exact-version source: https://download.qt.io/archive/qt/6.8/6.8.3/single/qt-everywhere-src-6.8.3.tar.xz .
- Component source and associated licensing files: https://download.qt.io/archive/qt/6.8/6.8.3/submodules/ .
- LGPL-3.0 and GPL-3.0 texts are provided alongside this notice. Recipients may replace compatible Qt runtime libraries and debug modifications of the libraries, subject to their respective licenses; no restriction in this project prevents that.
- On Windows, the Visual Studio x64 CRT redistributable DLLs are deployed app-locally; see Microsoft's redistributable terms.

## Rebuilding

The exact build scripts and notices for oadec/FFmpeg are included in `sources/build-scripts/`. The application source and CI configuration are available at https://github.com/SlyLaM/OADEC-GUI . The bundled engines can also be replaced by the user via Tools / Settings.
