# Changelog

## 0.3.0 — Preview

Changes since 0.2.0. Platform packages are subject to CI validation; real-world ADM/DAMF and cinema renderer compatibility remain under test.

### Added

- Optional experimental TrueHD bed reconstruction for ADM and DAMF, disabled by default. It scans metadata before writing, conservatively reassigns eligible static spatial elements to free standard bed channels, and reports the mapping.
- Remove selected queue entries with Delete or Backspace, or remove individual entries with the × button.
- Export filenames follow the source basename and selected output format.
- Detailed diagnostics for failed exports and final report writes.

### Changed

- Bundled decoder updated to pinned oadec 0.22.0 with the reproducible OADEC GUI patch.
- Export settings show only controls relevant to the selected format.
- Scrollable content and minimum combo-box heights prevent controls being compressed by Tools / Settings.
- Application version is defined centrally in CMake and shown in the GUI.
- README, workflow badge and packaged documentation are updated.

### Build and verification

- macOS packages explicitly include and deploy the offscreen Qt plugin used by smoke tests. Previously those tests could load it from the runner's inherited `QT_PLUGIN_PATH`, despite its absence from the delivered ZIP.
- Added checks on the final distribution ZIP: CRC integrity, no password encryption, required executables, notices and engine sources. CI extracts it into a separate path with spaces and reruns GUI checks and the silent E-AC-3/PCM round trip with development tool paths and Qt/loader overrides removed.
- Added regression tests rejecting missing or empty payloads, encryption flags and corrupt ZIP data. Native relocated-package checks remain subject to the corresponding CI job result; these checks do not validate real-world Atmos or macOS 12 runtime compatibility.
- Fixed the renderer-call signature and Windows patch line-ending handling.
- CI tests include experimental bed reconstruction, command construction, a synthetic E-AC-3/PCM round trip, and bundled GUI/tool smoke checks.
- Intel macOS packages continue to build only after both primary platforms succeed.
- The Apple Silicon runner uses `macos-26` in an attempt to avoid repeated cancellations before compilation; the macOS deployment target remains 12.0.
- Remove Qt's obsolete AGL link dependency for compatibility with the macOS 26 SDK; OpenGL remains linked.

### Known limitations

- Experimental bed reconstruction does not reproduce the original production bed and may alter cinema rendering through bed arrays.
- Real-world DAMF interoperability and the reported export failure remain to be retested with the updated decoder.
- Initial container timecode is not reconstructed. No DRM handling or Atmos encoding.
