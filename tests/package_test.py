"""Regression tests for rejecting incomplete, encrypted or corrupt distributions."""
import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location(
    "package_check", Path(__file__).resolve().parents[1] / "scripts/test-package.py")
package_check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package_check)


class PackageTests(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.addCleanup(self.work.cleanup)
        self.archive = Path(self.work.name) / "package.zip"

    def make_archive(self, omit=None):
        names = ["OADEC-GUI.exe", "platforms/qwindows.dll", "platforms/qoffscreen.dll",
                 "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "vcruntime140.dll", "msvcp140.dll",
                 "tools/oadec.exe", "tools/ffmpeg.exe", "tools/ffprobe.exe", "README.md",
                 "CHANGELOG.md", "LICENSE", "NOTICE.md", "LGPL-3.0.txt", "sources/OADEC-LICENSE",
                 "sources/oadec-0.22.0-corresponding-source.tar.gz",
                 "sources/oadec-0.22.0-experimental-bed.patch", "sources/ffmpeg-8.0.3.tar.gz",
                 "sources/ffmpeg-build-config.txt"]
        with zipfile.ZipFile(self.archive, "w") as archive:
            for name in names:
                if name != omit:
                    archive.writestr(name, b"fixture payload")

    def test_complete_unencrypted_archive(self):
        self.make_archive()
        package_check.check_archive(self.archive, "Windows-x64")

    def test_missing_engine_or_source_is_rejected(self):
        for missing in ("tools/oadec.exe", "sources/ffmpeg-8.0.3.tar.gz"):
            with self.subTest(missing=missing):
                self.make_archive(omit=missing)
                with self.assertRaises(KeyError):
                    package_check.check_archive(self.archive, "Windows-x64")

    def test_empty_engine_is_rejected(self):
        self.make_archive(omit="tools/oadec.exe")
        with zipfile.ZipFile(self.archive, "a") as archive:
            archive.writestr("tools/oadec.exe", b"")
        with self.assertRaisesRegex(ValueError, "Empty required"):
            package_check.check_archive(self.archive, "Windows-x64")

    def test_encrypted_flag_is_rejected_before_extraction(self):
        self.make_archive()
        data = bytearray(self.archive.read_bytes())
        central = data.index(b"PK\x01\x02")
        flags = struct.unpack_from("<H", data, central + 8)[0]
        struct.pack_into("<H", data, central + 8, flags | 1)
        self.archive.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "password-encrypted"):
            package_check.check_archive(self.archive, "Windows-x64")

    def test_corrupt_payload_is_rejected(self):
        self.make_archive()
        data = bytearray(self.archive.read_bytes())
        offset = data.index(b"fixture payload")
        data[offset] ^= 1
        self.archive.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "integrity failure"):
            package_check.check_archive(self.archive, "Windows-x64")

    def test_macos_offscreen_plugin_is_required(self):
        app = "dist/OADEC-GUI.app/Contents/"
        names = [app + "MacOS/OADEC-GUI", app + "Info.plist",
                 app + "PlugIns/platforms/libqcocoa.dylib", app + "Resources/qt.conf"]
        names += [app + "Helpers/" + name for name in ("oadec", "ffmpeg", "ffprobe")]
        names += ["dist/" + name for name in ("README.md", "CHANGELOG.md", "LICENSE", "NOTICE.md",
                  "LGPL-3.0.txt", "sources/OADEC-LICENSE",
                  "sources/oadec-0.22.0-corresponding-source.tar.gz",
                  "sources/oadec-0.22.0-experimental-bed.patch", "sources/ffmpeg-8.0.3.tar.gz",
                  "sources/ffmpeg-build-config.txt")]
        with zipfile.ZipFile(self.archive, "w") as archive:
            for name in names:
                archive.writestr(name, b"fixture payload")
        with self.assertRaises(KeyError):
            package_check.check_archive(self.archive, "macOS-arm64")
        with zipfile.ZipFile(self.archive, "a") as archive:
            archive.writestr(app + "PlugIns/platforms/libqoffscreen.dylib", b"fixture payload")
        for platform in ("macOS-arm64", "macOS-x64"):
            package_check.check_archive(self.archive, platform)


if __name__ == "__main__":
    unittest.main()
