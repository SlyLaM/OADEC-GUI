#!/usr/bin/env bash
set -euo pipefail
name="${1:?artifact suffix missing}"
arch="${2:?architecture missing}"
app=dist/OADEC-GUI.app
mkdir -p dist
cp -R build/OADEC-GUI.app dist/
# macdeployqt normally deploys Cocoa only. The smoke tests must use an
# app-local offscreen plugin instead of QT_PLUGIN_PATH from install-qt-action.
offscreen="$app/Contents/PlugIns/platforms/libqoffscreen.dylib"
mkdir -p "$(dirname "$offscreen")"
cp "${QT_ROOT_DIR:?Qt root missing}/plugins/platforms/libqoffscreen.dylib" "$offscreen"
macdeployqt "$app" "-executable=$offscreen"
mkdir -p "$app/Contents/Helpers"
for tool in oadec ffmpeg ffprobe; do
    cp bundled-tools/"$tool" "$app/Contents/Helpers/"
    chmod 755 "$app/Contents/Helpers/$tool"
    test "$(lipo -archs "$app/Contents/Helpers/$tool")" = "$arch"
    codesign --force --sign - "$app/Contents/Helpers/$tool"
done
test "$(lipo -archs "$app/Contents/MacOS/OADEC-GUI")" = "$arch"
# Adding helpers changes the bundle seal. Sign ad hoc (no notarization).
codesign --force --deep --sign - "$app"
codesign --verify --deep "$app"
QT_QPA_PLATFORM=offscreen "$app/Contents/MacOS/OADEC-GUI" --verify-bundled-tools
QT_QPA_PLATFORM=offscreen "$app/Contents/MacOS/OADEC-GUI" --smoke-test
cp README.md CHANGELOG.md LICENSE dist/
cp third-party/* dist/
cp -R bundled-sources dist/sources
mkdir -p dist/sources/build-scripts
cp scripts/build-oadec.sh scripts/build-ffmpeg.sh scripts/test-bundled-tools.py scripts/test-package.py scripts/package-macos.sh .github/actions/bundle-tools/action.yml dist/sources/build-scripts/
ditto -c -k --keepParent dist "OADEC-GUI-$name.zip"
