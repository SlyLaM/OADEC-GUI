# OADEC GUI

Native desktop frontend for [oadec](https://github.com/blast1see/oadec), an independent object-audio decoder by blast1see. Built in C++17 and Qt 6 Widgets, with a graphite interface. Not affiliated with Dolby Laboratories.

**Preview (0.2.0).** Native packages include the decoder, FFmpeg and FFprobe. Command generation and a synthetic E-AC-3 → PCM round-trip are tested in CI. Real Atmos exports and compatibility with individual Dolby/DAW versions must still be validated; no equivalent-to-master guarantee.

## What it does

- Import raw `.thd`, `.truehd`, `.mlp`, `.ec3`, `.eac3`, `.ac3` or video/audio containers.
- Use FFprobe to list supported tracks and select one stream per source file.
- Demultiplex the chosen stream with FFmpeg stream copy, never re-encode. No DRM handling.
- Inspect each elementary stream with oadec before export; optionally verify stream integrity.
- Export ADM BWF, DAMF, speaker renders (2.0 through 9.1.6), or PCM channel presentations.
- Optional experimental TrueHD bed reconstruction for ADM and DAMF, off by default.
- Select PCM container, bit depth, split mono, and DAMF frame rate. Show per-stage progress, support sequential batches and cancellation.
- Save source info, engine reports, metadata loss reports for ADM/DAMF, and activity logs alongside outputs. A unique subfolder per job protects existing exports. Unsuccessful and interrupted jobs retain an INCOMPLETE marker; inspect before using.
- **Same as source**: save each export into its own new subfolder alongside that source, including mixed-directory batches. When unchecked, use the selected output directory.

## Download and use

Download the appropriate ZIP from the [GitHub Actions artifacts](https://github.com/SlyLaM/OADEC-GUI/actions) of a successful build:

- macOS Apple Silicon: `OADEC-GUI-macOS-arm64`
- macOS Intel: `OADEC-GUI-macOS-x64` (built after both primary platform CI jobs are green)
- Windows 64-bit: `OADEC-GUI-Windows-x64`

Extract the whole archive. Launch **OADEC-GUI.app** on macOS or **OADEC-GUI.exe** on Windows. The packages contain Qt runtime libraries, the native oadec 0.22.0 decoder (OADEC GUI patch), and FFmpeg/FFprobe 8.0.3. macOS helpers are inside the .app; Windows helpers are in the sibling `tools/` folder. No separate audio tool installation or PATH configuration is needed. macOS builds are ad-hoc signed, not Apple-notarized. Use the usual OS software-verification and approval workflow for unsigned/not-notarized software.

The default executable lookup prefers the bundled tools. If desired, use **Tools / Settings** to explicitly select alternate compatible binaries. Source builds without the bundled tools can fall back to PATH or standard Homebrew locations. No engine downloads or installation occur at application runtime.

This project includes no DRM handling, AC-4 decoder, Dolby proprietary decoder or audio encoding workflow. The pinned third-party source and notices are placed in each distribution's `sources/` folder; see NOTICE.md.

## Build from source

### macOS

Install Qt 6 (6.5 or later), CMake 3.21+, Xcode command line tools, oadec and FFmpeg. From Terminal in the repo, use the Qt path appropriate to your installation, e.g.:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/macos" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/OADEC-GUI.app
```

### Windows

Install Visual Studio 2022 C++ tools, CMake and Qt 6 MSVC x64, plus oadec and FFmpeg. From Developer PowerShell:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
& .\build\Release\OADEC-GUI.exe
```

To reproduce the complete package, follow .github/workflows/build.yml and .github/actions/bundle-tools/action.yml. CI builds pinned engines from source, verifies their native architecture and tests the actual bundled programs. It caches the engines per operating system/architecture to avoid rebuilding unchanged source.

### Command tests (no Qt required)

```sh
cmake -S . -B build-core -DOADEC_BUILD_GUI=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

## Notes for post-production

An ADM/DAMF reconstructed from a distribution encode contains the spatially coded elements, not the original production session or all original objects. E-AC-3 JOC is lossy. Check the metadata-loss report, channel mapping, source delay/offset, loudness and alignment. A PCM speaker render is not an ADM. Initial timecode is not recovered from the container by this version; extracted audio starts as decoded from the elementary stream. Set DAMF FPS to your project rate; this is not automatically inferred from video. PCM BWF metadata does not reconstruct original timecode. Core presentations are codec-dependent (inspect source info; 0/1/2 are not guaranteed to correspond to every layout). PCM presentation 3 is TrueHD object elements only, not a rendered speaker layout.

**Reconstruct bed (experimental, TrueHD Atmos only)**: scans the entire metadata stream before writing. Only uniquely positioned, always-active, unity-gain point objects with unchanged canonical 7.1.2 coordinates and no incompatible metadata are promoted into otherwise unused bed channels. PCM columns are reassigned, not summed or duplicated; remaining objects retain their motion. A collision, unsupported programme, incomplete metadata, or no qualifying object leaves the original elements unchanged; details appear in the activity log and `decode-report.json`. No original pre-spatial-coding objects are recovered. Cinema bed arrays may sound different from point objects; compare the normal and experimental masters. E-AC-3 JOC exports remain unchanged. The option requires the patched bundled decoder.

Prefer DAMF for testing in the Dolby Atmos Renderer, and test ADM import in Pro Tools; some Dolby tools restrict accepted ADM profile or origin metadata. This app does not forge Dolby origin tags or bypass validation. The engine's loss report does not guarantee no audible change. No test against a real Dolby decoder has been performed for this GUI.

## License and attribution

This frontend is released under GPL-3.0-only. See LICENSE. The independent upstream oadec engine is GPL-3.0-only and credited to [blast1see/oadec](https://github.com/blast1see/oadec). Bundled oadec, FFmpeg and Qt remain separate projects under their respective licenses. See third-party/NOTICE.md and the supplied source archives and license terms.
