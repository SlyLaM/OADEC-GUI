#!/usr/bin/env bash
set -euo pipefail
root="$(pwd -P)"
# The exact checkout is validated in the workflow in the caller shell.
mkdir -p "$root/bundled-tools" "$root/bundled-sources"
cd _deps/ffmpeg
test "$(cat RELEASE)" = "8.0.3"
# Native codecs and container support; no third-party libraries or networking.
# All native demuxers/parsers/muxers are retained for unusual stream layouts.
flags=(
    --disable-autodetect
    --disable-debug
    --disable-doc
    --disable-ffplay
    --disable-network
    --disable-shared
    --enable-static
    --disable-gpl
    --disable-nonfree
    --disable-x86asm
)
if [[ "${RUNNER_OS:-}" == Windows ]]; then
    flags+=(--target-os=mingw32 --arch=x86_64 --extra-ldflags=-static)
fi
printf '%q ' ./configure "${flags[@]}" > "$root/bundled-sources/ffmpeg-build-config.txt"
printf '\n' >> "$root/bundled-sources/ffmpeg-build-config.txt"
./configure "${flags[@]}"
if [[ "${RUNNER_OS:-}" == macOS ]]; then jobs="$(sysctl -n hw.ncpu)"; else jobs="$(nproc)"; fi
# Avoid unbounded memory/CPU on self-hosted systems.
(( jobs > 6 )) && jobs=6
if [[ "${RUNNER_OS:-}" == Windows ]]; then
    make -j"$jobs" ffmpeg.exe ffprobe.exe
else
    make -j"$jobs" ffmpeg ffprobe
fi
if [[ "${RUNNER_OS:-}" == Windows ]]; then
    # A packaged command-line engine must not depend on MSYS/MinGW runtime DLLs.
    for name in ffmpeg ffprobe; do
        objdump -p "$name.exe" | grep 'DLL Name'
        if objdump -p "$name.exe" | grep -Eqi 'DLL Name: (libgcc|libstdc\+\+|libwinpthread|msys-|cygwin)'; then
            echo "Unexpected build-environment DLL dependency in $name.exe" >&2
            exit 1
        fi
        cp "$name.exe" "$root/bundled-tools/"
    done
else
    for name in ffmpeg ffprobe; do
        otool -L "$name"
        if otool -L "$name" | tail -n +2 | grep -Ev '^[[:space:]]*(/usr/lib/|/System/Library/)' | grep -q .; then
            echo "Unexpected non-system library dependency in $name" >&2
            exit 1
        fi
        cp "$name" "$root/bundled-tools/"
    done
fi
cp LICENSE.md COPYING.LGPLv2.1 COPYING.LGPLv3 "$root/bundled-sources/"
