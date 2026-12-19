"""Tests for tools/verify_standalone_app.py using fake bundles in temp dirs.

Fixtures are tiny fake files; no game data, Mach-O binary or extended
attribute behavior is involved.
"""

import importlib.util
import os
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest import mock


SPEC = importlib.util.spec_from_file_location(
    "verify_standalone_app",
    Path(__file__).resolve().parents[2] / "tools/verify_standalone_app.py",
)
verify = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(verify)

MODS = ["one", "two"]
SYSTEM_LIBRARIES = ["/usr/lib/libSystem.B.dylib",
                    "/System/Library/Frameworks/Cocoa.framework/Cocoa"]


def system_only(_executable):
    return list(SYSTEM_LIBRARIES)


def make_bundle(root):
    app = root / "Orion2 Redone.app"
    files = ["Contents/Info.plist", "Contents/MacOS/orion2re",
             "Contents/Resources/orion2re.icns", "Contents/Resources/LICENSE",
             "Contents/Resources/data/base.zip",
             "Contents/Resources/data/orion2re.cfg",
             "Contents/Resources/data/mods/one.zip",
             "Contents/Resources/data/mods/two.zip"]
    for name in files:
        path = app / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"fake")
    return app


class VerifyStandaloneAppTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.app = make_bundle(self.root)

    def errors(self, libraries=system_only):
        return verify.verify_bundle(self.app, MODS, libraries)

    def test_valid_bundle_has_no_errors(self):
        self.assertEqual(self.errors(), [])

    def test_unexpected_file_is_rejected(self):
        (self.app / "Contents/Resources/extra.txt").write_bytes(b"x")
        self.assertTrue(any("extra.txt" in e for e in self.errors()))

    def test_unexpected_mod_archive_is_rejected(self):
        (self.app / "Contents/Resources/data/mods/three.zip").write_bytes(b"x")
        self.assertTrue(any("three.zip" in e for e in self.errors()))

    def test_missing_files_are_reported(self):
        (self.app / "Contents/Resources/data/mods/two.zip").unlink()
        (self.app / "Contents/Resources/LICENSE").unlink()
        errors = self.errors()
        self.assertTrue(any("two.zip" in e for e in errors))
        self.assertTrue(any("LICENSE" in e for e in errors))

    @unittest.skipIf(sys.platform == "win32", "Creating symlinks requires Unix")
    def test_symlink_is_rejected(self):
        exe = self.app / "Contents/MacOS/orion2re"
        exe.unlink()
        exe.symlink_to("../../../orion2re")
        self.assertTrue(any("symlink" in e for e in self.errors()))

    @unittest.skipIf(sys.platform == "win32", "Creating symlinks requires Unix")
    def test_symlinked_directory_is_rejected(self):
        mods = self.app / "Contents/Resources/data/mods"
        target = self.root / "elsewhere"
        mods.rename(target)
        mods.symlink_to(target)
        self.assertTrue(any("symlink" in e for e in self.errors()))

    def test_loose_original_game_files_are_rejected(self):
        for name in ("Contents/Resources/data/Font.lbx",
                     "Contents/Resources/data/FONTS.LBX",
                     "Contents/Resources/Orion2.exe",
                     "Contents/Resources/ORION95.EXE",
                     "Contents/Resources/save3.gam"):
            path = self.app / name
            path.write_bytes(b"x")
            errors = self.errors()
            self.assertTrue(any("original game file" in e and path.name in e
                                for e in errors), name)
            path.unlink()

    def test_unexpected_directory_is_rejected(self):
        (self.app / "Contents/Frameworks").mkdir()
        self.assertTrue(any("Frameworks" in e for e in self.errors()))

    def test_non_system_library_is_rejected(self):
        for library in ("/opt/homebrew/lib/libSDL3.dylib",
                        "@rpath/libfoo.dylib", "/usr/local/lib/libx.dylib",
                        "/usr/libexec/evil.dylib",
                        "/usr/lib/../../tmp/x.dylib",
                        "/System/Library/../../tmp/y.dylib"):
            errors = self.errors(lambda _e, lib=library: SYSTEM_LIBRARIES + [lib])
            self.assertTrue(any(library in e for e in errors), library)

    def test_parse_otool_output(self):
        text = ("/x/orion2re:\n"
                "\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1.0.0)\n"
                "\t@rpath/libz.dylib (compatibility version 1.0.0, current version 1.0.0)\n")
        self.assertEqual(verify.parse_otool_libraries(text),
                         ["/usr/lib/libSystem.B.dylib", "@rpath/libz.dylib"])

    @unittest.skipUnless(shutil.which("otool"), "otool is required")
    def test_non_mach_o_executable_is_an_error(self):
        errors = verify.verify_bundle(self.app, MODS)
        self.assertTrue(any("otool" in e for e in errors), errors)

    def test_missing_otool_is_an_error(self):
        empty = self.root / "empty-path"
        empty.mkdir()
        with mock.patch.dict(os.environ, {"PATH": str(empty)}):
            errors = verify.verify_bundle(self.app, MODS)
        self.assertTrue(any("otool" in e for e in errors), errors)

    def test_otool_that_cannot_start_names_otool_on_any_platform(self):
        windows_error = FileNotFoundError(
            2, "The system cannot find the file specified")
        with mock.patch.object(verify.subprocess, "run", side_effect=windows_error):
            errors = verify.verify_bundle(self.app, MODS)
        self.assertTrue(any("otool" in e and "cannot find the file" in e
                            for e in errors), errors)

    def test_missing_app_is_an_error(self):
        errors = verify.verify_bundle(self.root / "nope.app", MODS, system_only)
        self.assertTrue(errors)


if __name__ == "__main__":
    unittest.main()
