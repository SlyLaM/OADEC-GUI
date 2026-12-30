# OADEC GUI

[![Build OADEC GUI](https://github.com/SlyLaM/OADEC-GUI/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/SlyLaM/OADEC-GUI/actions/workflows/build.yml)

**Native object-audio decoder for macOS and Windows — 0.3.0 preview.**

OADEC GUI is a C++17 / Qt 6 Widgets desktop frontend for [oadec](https://github.com/blast1see/oadec), the independent object-audio decoder by blast1see. Decode supported TrueHD Atmos and E-AC-3 JOC streams into reconstructed object masters or PCM for post-production, inspection and playback.

The bundles include the decoding engine, FFmpeg and FFprobe. No Dolby software is included or required for decoding. This project is not affiliated with Dolby Laboratories.

> **Preview:** CI tests compilation, command generation, packaged binaries, GUI smoke checks and a synthetic E-AC-3-to-PCM round trip. Real-world ADM/DAMF interoperability and experimental bed reconstruction in Dolby Atmos Renderer still require validation. A distribution encode cannot recover the original production master.

## Download

Open the [Build OADEC GUI workflow](https://github.com/SlyLaM/OADEC-GUI/actions/workflows/build.yml), select a run with a successful job for your platform, and download its artifact.

| Platform | Artifact |
| --- | --- |
| macOS Apple Silicon | `OADEC-GUI-macOS-arm64` |
| macOS Intel | `OADEC-GUI-macOS-x64` (built only after Windows and Apple Silicon pass) |
| Windows x64 | `OADEC-GUI-Windows-x64` |

GitHub Actions wraps the packaged ZIP in an artifact download. Extract the outer archive and then the platform ZIP. The distribution ZIPs do not use password encryption.

CI checks the final inner ZIP for encryption, CRC integrity and required executables, notices and engine sources. It then extracts the package into a separate directory with spaces and reruns GUI smoke checks and the silent E-AC-3/PCM round trip using those extracted tools, with development tool paths and Qt/loader environment overrides removed. A successful native CI job confirms those checks on its runner OS; macOS 12 and real-world Atmos validation require separate tests.

The Qt offscreen plugin used by smoke checks is included in both macOS and Windows packages, so these checks can run independently of a development Qt installation.

On macOS, launch **OADEC-GUI.app** in the extracted folder. On Windows, launch **OADEC-GUI.exe** and keep the accompanying DLLs, plugins and `tools/` directory in place. The macOS application is ad-hoc signed, not Apple-notarized; use your operating system's standard application verification and approval workflow.

The macOS build targets macOS 12 or later; Intel and Apple Silicon have separate native packages. Windows packages use x64 MSVC. Current platform validation is shown by the workflow badge and per-job results, not by the preview version number.

## Workflow

1. Drag files into the source queue or select **Add files**. Import raw `.thd`, `.truehd`, `.mlp`, `.ec3`, `.eac3`, `.ac3` or supported media containers such as MKV, MP4, MOV and M2TS.
2. Select an audio stream per file. FFprobe lists the available tracks. FFmpeg extracts the selected elementary stream by stream copy, without transcoding. OADEC probes its metadata before export.
3. Choose an export mode and the corresponding settings. Optionally select **Verify source before export**.
4. Choose an output directory or enable **Same as source** to export next to each input file, including in mixed-directory batches.
5. Press **Decode & Export**. The batch runs sequentially with progress, cancellation, status and a detailed activity log.

Remove idle queue entries with **Delete**, **Backspace**, **Remove selected**, or the **×** next to a filename. Removing an entry does not delete the source file. The interface scrolls when the window is too short to fit all controls, including when opening **Tools / Settings**.

### Export modes

| Mode | Output | Relevant settings |
| --- | --- | --- |
| ADM BWF — object master | BWF/RF64 `.wav` | Experimental bed reconstruction |
| DAMF — Dolby Atmos file set | `.atmos`, `.atmos.audio`, `.atmos.metadata` | 24/25/30 fps; experimental bed reconstruction |
| PCM — render to speakers | WAV/RF64, Wave64, CAF | 2.0, 5.1, 5.1.2, 5.1.4, 7.1, 7.1.2, 7.1.4, 9.1.6; PCM sample format; split mono; BWF metadata for WAV |
| PCM — decode channel presentation | WAV/RF64, Wave64, CAF | TrueHD/MLP presentation; PCM sample format; split mono; BWF metadata for WAV |

PCM sample formats are 24-bit integer, 32-bit integer and 32-bit float. ADM and DAMF retain object/bed metadata instead of rendering to a fixed speaker layout; the speaker-layout and PCM controls are hidden for these modes. Object masters and speaker renders require supported Atmos streams. AC-3 and MLP can be used for compatible channel-presentation decoding.

### Experimental bed reconstruction (TrueHD only)

Distribution TrueHD Atmos can represent fixed speaker-position content as spatially coded objects rather than a production bed. The default engine preserves the decoded bed/object representation. With **Reconstruct bed (experimental — TrueHD only)** enabled for ADM or DAMF, the patched engine:

- Scans the complete object metadata stream before exporting.
- Identifies uniquely positioned, always-active, unity-gain point objects at canonical 7.1.2 bed positions, with compatible, unchanged metadata.
- Reassigns their PCM columns into otherwise unused bed channels, without summing, duplicating or rendering the other objects.
- Preserves objects that move, have incompatible metadata or cannot be assigned unambiguously. Skips reconstruction when a safe plan cannot be made.
- Reports the result and source-element-to-bed channel mapping in the activity log and `decode-report.json` (`bed_reconstruction`).

Disabled by default, available only with the patched TrueHD decoder. E-AC-3 JOC exports remain unchanged. This is a conservative heuristic, not recovery of the original production bed. In a cinema renderer, bed speaker arrays and fixed point objects may render differently; compare both versions before using the reconstructed master in a mix.

### Naming, reports and failed exports

Each job gets its own unique timestamped folder to avoid overwriting existing exports. Output base names use the source filename without its last extension. For example, `Example.mkv` produces `Example.wav` in ADM mode or the three `Example.atmos*` files in DAMF mode. PCM uses the selected container extension, with per-channel suffixes when split mono is selected.

The output directory can contain:

| File | Purpose |
| --- | --- |
| `source-info.txt` | Elementary-stream and Atmos inspection |
| `verify-report.json` | Optional verification result |
| `decode-report.json` | Engine decode/export report, including experimental mapping when applicable |
| `metadata-loss.json` | ADM/DAMF metadata-loss report |
| `activity.log` | Commands, progress events, diagnostics and job status |
| `INCOMPLETE.txt` | Failed, interrupted or unfinished export |

An export is considered complete only after the engine exits successfully and the expected files and reports are present. DAMF export failures can leave a three-file set that opens but is not confirmed complete. Do not ignore the marker; inspect the log and accompanying reports. The patched engine adds precise report-write diagnostics, but the previously reported real-world DAMF failure still needs a retest.

## Included tools

| Component | Bundled version |
| --- | --- |
| OADEC GUI | 0.3.0 preview |
| oadec | 0.22.0 + OADEC GUI patch |
| FFmpeg / FFprobe | 8.0.3 |
| Qt | 6.8.3 |
| Rust (engine build) | 1.99.1 |

The app prefers bundled tools (macOS: inside the app; Windows: `tools/`). Open **Tools / Settings** to choose other compatible executables. Source builds can fall back to PATH and standard Homebrew locations. No downloads or installations happen at runtime.

The application handles no DRM, does not include AC-4 support or a proprietary Dolby decoder, and does not encode Atmos.

## Build from source

Requirements: C++17 compiler, Qt 6.5 or later, CMake 3.21 or later; compatible oadec, FFmpeg and FFprobe binaries for decoding.

### macOS

Install Xcode command line tools and Qt 6. Adjust the Qt installation path as needed.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/macos" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/OADEC-GUI.app
```

### Windows

Install Visual Studio 2022 C++ tools, CMake and Qt 6 MSVC x64. From Developer PowerShell:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
& .\build\Release\OADEC-GUI.exe
```

### Command tests without Qt

```sh
cmake -S . -B build-core -DOADEC_BUILD_GUI=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

Package validator regression tests use Python 3: `python tests/package_test.py`. To test an existing distribution ZIP on its native platform, run `python scripts/test-package.py OADEC-GUI-Windows-x64.zip Windows-x64` (or use `macOS-arm64` / `macOS-x64` with the matching ZIP).

To reproduce the full packages, follow [the build workflow](.github/workflows/build.yml) and [the bundled-tool action](.github/actions/bundle-tools/action.yml). CI builds the pinned engines from source, checks architectures, runs tests and packages all executables. The Intel macOS job depends on successful Windows and Apple Silicon builds. On macOS, the CMake configuration removes the obsolete AGL link dependency from older Qt packages (removed in the macOS 26 SDK), while preserving OpenGL.

## Post-production limitations

- An ADM or DAMF reconstructed from a distribution encode contains the decoded spatially coded elements, not the original production session or all original objects. E-AC-3 JOC is lossy.
- Check channel mapping, delay/offset, loudness, alignment and the metadata-loss report. A speaker render is not an ADM.
- Initial timecode is not recovered from the media container. Export starts as decoded from the elementary stream. DAMF FPS is manually selected; BWF metadata does not reconstruct original timecode.
- TrueHD/MLP presentations depend on the stream; 0/1/2 do not guarantee a particular layout. Presentation 3 extracts TrueHD spatial elements, not a speaker render.
- Test DAMF in Dolby Atmos Renderer and ADM import in Pro Tools. Dolby tools may require a particular ADM profile or origin metadata. This application neither forges Dolby origin tags nor bypasses validation.

## Changes, support and licensing

- [Changelog](CHANGELOG.md) — changes by application version.
- [Issues](https://github.com/SlyLaM/OADEC-GUI/issues) — for bugs, include the app version, platform, export mode and relevant diagnostic reports. Remove sensitive paths and do not attach copyrighted media.
- [License](LICENSE) — OADEC GUI is GPL-3.0-only.
- [Third-party notices](third-party/NOTICE.md) — upstream decoder, pinned versions, patches, runtime licences and corresponding source. Bundled tools remain separate projects distributed under their own licenses; source archives and notices are included with the packages.
