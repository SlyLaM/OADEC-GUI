"""Validate the delivered ZIP, then exercise a relocated copy on its native OS."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import zipfile


def check_archive(archive, platform):
    """Check every entry's encryption flag and CRC, plus required payloads."""
    prefix = "dist/" if platform.startswith("macOS-") else ""
    app = prefix + "OADEC-GUI.app/Contents/"
    if platform.startswith("macOS-"):
        required = [app + "MacOS/OADEC-GUI", app + "Info.plist"]
        required += [app + "PlugIns/platforms/" + name
                     for name in ("libqcocoa.dylib", "libqoffscreen.dylib")]
        required += [app + "Resources/qt.conf"]
        required += [app + "Helpers/" + name for name in ("oadec", "ffmpeg", "ffprobe")]
    elif platform == "Windows-x64":
        required = ["OADEC-GUI.exe", "platforms/qwindows.dll", "platforms/qoffscreen.dll",
                    "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "vcruntime140.dll", "msvcp140.dll"]
        required += ["tools/" + name + ".exe" for name in ("oadec", "ffmpeg", "ffprobe")]
    else:
        raise ValueError(f"Unsupported platform: {platform}")
    required += [prefix + name for name in ("README.md", "CHANGELOG.md", "LICENSE", "NOTICE.md",
                "LGPL-3.0.txt", "sources/OADEC-LICENSE",
                "sources/oadec-0.22.0-corresponding-source.tar.gz",
                "sources/oadec-0.22.0-experimental-bed.patch", "sources/ffmpeg-8.0.3.tar.gz",
                "sources/ffmpeg-build-config.txt")]
    with zipfile.ZipFile(archive) as package:
        entries = package.infolist()
        if any(entry.flag_bits & 1 for entry in entries):
            raise ValueError("Distribution ZIP contains password-encrypted entries")
        for name in required:
            if package.getinfo(name).file_size == 0:
                raise ValueError(f"Empty required package file: {name}")
        bad = package.testzip()
        if bad is not None:
            raise ValueError(f"ZIP integrity failure: {bad}")


def main():
    archive = Path(sys.argv[1]).resolve()
    platform = sys.argv[2]
    check_archive(archive, platform)
    mac = platform.startswith("macOS-")
    if (mac and sys.platform != "darwin") or (not mac and os.name != "nt"):
        raise RuntimeError("Runtime package checks require the native platform")
    with tempfile.TemporaryDirectory(prefix="OADEC relocated package ") as work:
        root = Path(work)
        destination = root / "extracted with spaces"
        destination.mkdir()
        if mac:
            # ditto preserves executable modes and Qt framework symlinks.
            subprocess.run(["/usr/bin/ditto", "-x", "-k", str(archive), str(destination)], check=True)
            app = destination / "dist/OADEC-GUI.app/Contents/MacOS/OADEC-GUI"
            tools = app.parent.parent / "Helpers"
        else:
            with zipfile.ZipFile(archive) as package:
                package.extractall(destination)
            app = destination / "OADEC-GUI.exe"
            tools = destination / "tools"
        # Remove inherited Qt/loader overrides and development tool paths.
        env = {key: value for key, value in os.environ.items()
               if not key.upper().startswith(("QT_", "DYLD_", "LD_")) and key.upper() != "PATH"}
        env["PATH"] = "/usr/bin:/bin" if mac else str(Path(os.environ["SystemRoot"]) / "System32")
        env["QT_QPA_PLATFORM"] = "offscreen"
        env["XDG_CONFIG_HOME"] = str(root / "settings")
        for flag in ("--verify-bundled-tools", "--smoke-test"):
            subprocess.run([str(app), flag], cwd=root, env=env, check=True, timeout=120)
        # Reuse the generated silent E-AC-3 round trip with the extracted engines.
        subprocess.run([sys.executable, str(Path(__file__).with_name("test-bundled-tools.py")),
                        str(tools)], cwd=root, env=env, check=True, timeout=180)
    print(f"{platform}: ZIP integrity, no encryption and relocated runtime checks passed")


if __name__ == "__main__":
    main()
