"""No game installation is needed: the fixture app wraps a system command."""

import importlib.util
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock


SPEC = importlib.util.spec_from_file_location(
    "package_dmg", Path(__file__).resolve().parents[2] / "tools/package_dmg.py"
)
packaging = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(packaging)


class DiskImageTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.build = self.root / "build"
        self.output = self.root / "output"
        self.app = self.build / packaging.APP
        (self.app / "Contents/MacOS").mkdir(parents=True)
        (self.app / "Contents/Resources/data").mkdir(parents=True)
        (self.app / "Contents/Resources/data/base.zip").write_bytes(b"source-owned fixture")
        (self.app / "Contents/Info.plist").write_bytes(plistlib.dumps({
            "CFBundleExecutable": "orion2re", "CFBundleIdentifier": "org.orion2re.test",
            "CFBundlePackageType": "APPL"}))

    def sign_app(self):
        shutil.copyfile("/usr/bin/true", self.app / "Contents/MacOS/orion2re")
        (self.app / "Contents/MacOS/orion2re").chmod(0o755)
        subprocess.run(["codesign", "--force", "--sign", "-", str(self.app)],
                       check=True, capture_output=True)

    def mounted(self):
        """A folder with the layout of a mounted image."""
        mount = self.root / "mount"
        shutil.copytree(self.app, mount / packaging.APP)
        (mount / ".background").mkdir()
        (mount / ".DS_Store").write_bytes(b"")
        (mount / "Applications").symlink_to("/Applications")
        return mount

    def test_unsafe_versions_are_rejected(self):
        self.assertEqual(packaging.image_filename("v2.0.4"), "Orion2-Redone-v2.0.4-macos-universal2.dmg")
        for version in ("", "../main", "a..b", "a/b", "-main"):
            with self.subTest(version=version), self.assertRaisesRegex(ValueError, "Unsafe"):
                packaging.image_filename(version)

    @unittest.skipIf(sys.platform == "win32", "Creating symlinks requires Unix")
    def test_image_contents_are_checked(self):
        mount = self.mounted()
        with mock.patch.object(packaging, "verify_signature"):
            packaging.verify_contents(mount, self.app)
            (mount / packaging.APP / "Contents/Resources/data/base.zip").write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "file differs"):
                packaging.verify_contents(mount, self.app)
            (mount / packaging.APP / "Contents/extra").write_bytes(b"")
            with self.assertRaisesRegex(ValueError, "different files"):
                packaging.verify_contents(mount, self.app)
            (mount / "extra").write_bytes(b"")
            with self.assertRaisesRegex(ValueError, "Unexpected disk image contents"):
                packaging.verify_contents(mount, self.app)

    @unittest.skipIf(sys.platform == "win32", "Creating symlinks requires Unix")
    def test_wrong_applications_shortcut_is_rejected(self):
        mount = self.mounted()
        (mount / "Applications").unlink()
        (mount / "Applications").symlink_to("/tmp")
        with self.assertRaisesRegex(ValueError, "shortcut"):
            packaging.verify_contents(mount, self.app)

    @unittest.skipUnless(sys.platform == "darwin", "hdiutil requires macOS")
    def test_native_image_is_built_and_never_replaced(self):
        self.sign_app()
        image = packaging.package(self.build, self.output, "v2.0.0")
        self.assertEqual(image.name, "Orion2-Redone-v2.0.0-macos-universal2.dmg")
        with self.assertRaisesRegex(ValueError, "Refusing to replace"):
            packaging.package(self.build, self.output, "v2.0.0")

    @unittest.skipUnless(sys.platform == "darwin", "codesign requires macOS")
    def test_incomplete_or_changed_app_is_rejected(self):
        self.sign_app()
        data = self.app / "Contents/Resources/data/base.zip"
        data.write_bytes(b"changed after signing")
        with self.assertRaises(subprocess.CalledProcessError):
            packaging.package(self.build, self.output)
        data.unlink()
        with self.assertRaisesRegex(ValueError, "does not contain its data"):
            packaging.package(self.build, self.output)


if __name__ == "__main__":
    unittest.main()
