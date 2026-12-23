"""No game installation or runnable platform binaries are needed for these tests."""

import importlib.util
import io
from pathlib import Path
import plistlib
import stat
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zipfile


SPEC = importlib.util.spec_from_file_location(
    "package_release", Path(__file__).resolve().parents[2] / "tools/package_release.py"
)
packaging = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(packaging)
MACOS_PLATFORM = "osx-universal2"
X86_64 = (0x01000007, 3)
ARM64 = (0x0100000C, 0)


def macho_slice(architecture):
    return struct.pack("<8I", 0xFEEDFACF, *architecture, 2, 0, 0, 0, 0)


def universal_macho(*architectures, signature=b""):
    table = bytearray(struct.pack(">2I", 0xCAFEBABE, len(architectures)))
    offset = 8 + 20 * len(architectures)
    payload = bytearray()
    for index, architecture in enumerate(architectures):
        data = macho_slice(architecture)
        if index == len(architectures) - 1:
            data += signature
        table.extend(struct.pack(">5I", *architecture, offset + len(payload), len(data), 2))
        payload.extend(data)
    return bytes(table + payload)


def synthetic_executable(platform):
    if platform == MACOS_PLATFORM:
        return universal_macho(X86_64, ARM64)
    data = bytearray(128)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 64)
    data[64:68] = b"PE\0\0"
    machine, magic = (0x8664, 0x20B) if platform == "win64" else (0x14C, 0x10B)
    struct.pack_into("<H", data, 68, machine)
    struct.pack_into("<HHH", data, 84, 2, 2, magic)
    return bytes(data)


def runtime_zip():
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as archive:
        archive.writestr("./", b"")
        archive.writestr("./runtime.txt", b"source-owned runtime fixture")
        archive.writestr("./REPLACEMENT.LBX/0.txt", b"source-owned LBX entry")
        archive.writestr("./MOD.LBX", b"source-owned replacement")
    return buffer.getvalue()


class PackagingTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.build = self.root / "build"
        self.output = self.root / "output"
        self.mods = self.root / "source-mods"
        for name in ("one", "two"):
            (self.mods / name).mkdir(parents=True)
        (self.build / "Release").mkdir(parents=True)
        (self.build / "data/mods").mkdir(parents=True)
        for name in ("base.zip", "mods/one.zip", "mods/two.zip"):
            (self.build / "data" / name).write_bytes(runtime_zip())
        self.config = self.build / "data/orion2re.cfg"
        self.config.write_bytes(b"untouched build configuration")
        (self.build / "data/extra.dat").write_bytes(b"additional runtime asset")
        # Synthetic Mach-O headers are not signable executables.
        signature_check = mock.patch.object(packaging, "verify_bundle_signature")
        signature_check.start()
        self.addCleanup(signature_check.stop)

    def package(self, platform="win32", version=None):
        return packaging.package(platform, self.build, self.output, self.mods,
                                 version=version)

    def windows_exe(self, platform="win32"):
        (self.build / "Release/orion2re.exe").write_bytes(synthetic_executable(platform))

    def test_windows_packages_and_configuration_preservation(self):
        (self.build / "Release/orion2re.pdb").write_bytes(b"separate release symbols")
        for platform in ("win32", "win64"):
            with self.subTest(platform=platform):
                self.windows_exe(platform)
                archive = self.package(platform)
                self.assertEqual(archive.name, f"orion2re-win-{platform}-main.zip")
                packaging.verify_archive(archive, platform, self.mods)
                with zipfile.ZipFile(archive) as result:
                    self.assertEqual({name.split("/")[0] for name in result.namelist()},
                                     {"orion2re.exe", "data"})
                    self.assertEqual(result.read("orion2re.exe"), synthetic_executable(platform))
                    self.assertNotIn("data/extra.dat", result.namelist())
                    self.assertNotIn(packaging.CONFIG_PATH, result.namelist())
                self.assertEqual(self.config.read_bytes(), b"untouched build configuration")

    def test_missing_runtime_assets(self):
        self.windows_exe()
        for name in ("base.zip", "mods/two.zip"):
            path = self.build / "data" / name
            path.unlink()
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.package()
            path.write_bytes(runtime_zip())
        self.assertFalse(list(self.output.glob("*.zip")))

    def test_stale_mods_and_old_writable_files_are_not_distributed(self):
        self.windows_exe()
        (self.build / "data/mods/obsolete.zip").write_bytes(runtime_zip())
        (self.build / "data/user.cfg").write_text("personal settings")
        (self.build / "data/saves").mkdir()
        (self.build / "data/saves/backup.zip").write_bytes(runtime_zip())
        with zipfile.ZipFile(self.package()) as archive:
            self.assertNotIn("data/mods/obsolete.zip", archive.namelist())
            self.assertNotIn("data/user.cfg", archive.namelist())
            self.assertFalse(any(name.startswith("data/saves/") for name in archive.namelist()))

    def test_verifier_rejects_unlisted_files(self):
        self.windows_exe()
        archive = self.package()
        original = archive.read_bytes()
        for name in ("data/user.cfg", "data/paths.json", "data/saves/backup.zip", "data/mods/obsolete.zip"):
            archive.write_bytes(original)
            with zipfile.ZipFile(archive, "a") as result:
                result.writestr(name, b"unlisted file")
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Unexpected distribution entry"):
                packaging.verify_archive(archive, "win32", self.mods)

    def test_versioned_release_packages(self):
        for platform in packaging.FILENAMES:
            self.assertEqual(packaging.archive_filename(platform),
                             packaging.FILENAMES[platform][:-4] + "-main.zip")
            self.assertEqual(packaging.archive_filename(platform, "v2.0.0"),
                             packaging.FILENAMES[platform][:-4] + "-v2.0.0.zip")
        for platform in ("win32", "win64"):
            with self.subTest(platform=platform):
                self.windows_exe(platform)
                archive = self.package(platform, version="v2.0.0")
                packaging.verify_archive(archive, platform, self.mods, version="v2.0.0")
                with zipfile.ZipFile(archive) as result:
                    self.assertEqual(result.read(packaging.CONFIG_PATH),
                                     packaging.SOURCE_CONFIG.read_bytes())
                self.assertEqual(self.config.read_bytes(), b"untouched build configuration")
                with self.assertRaises(ValueError):
                    packaging.verify_archive(archive, platform, self.mods)
        for version in ("", "../v2", "/v2", "v2/tag", "v2\\tag", "v2\n", "-v2"):
            with self.subTest(version=version), self.assertRaises(ValueError):
                packaging.archive_filename("win32", version)

    def test_special_win7_package_is_versioned_and_requires_x86(self):
        platform = "special-win7-win32"
        self.windows_exe("win64")
        with self.assertRaisesRegex(ValueError, "Wrong PE architecture"):
            self.package(platform)
        self.windows_exe()
        for version in ("main", "v2.0.0"):
            with self.subTest(version=version):
                archive = self.package(platform, version=version)
                self.assertEqual(archive.name, f"orion2re-special-win7-win32-{version}.zip")
                packaging.verify_archive(archive, platform, self.mods, version=version)
                with zipfile.ZipFile(archive) as result:
                    self.assertIn("orion2re.exe", result.namelist())
                    self.assertEqual(packaging.CONFIG_PATH in result.namelist(), version != "main")

    def test_release_requires_canonical_config(self):
        self.windows_exe()
        self.config.unlink()
        archive = self.package(version="v2.0.0")
        with zipfile.ZipFile(archive) as result:
            entries = [(entry, result.read(entry)) for entry in result.infolist()
                       if entry.filename != packaging.CONFIG_PATH]
        for config in (None, b"player configuration"):
            with zipfile.ZipFile(archive, "w") as result:
                for entry, data in entries:
                    result.writestr(entry, data)
                if config is not None:
                    result.writestr(packaging.CONFIG_PATH, config)
            with self.subTest(config=config), self.assertRaises(ValueError):
                packaging.verify_archive(archive, "win32", self.mods, version="v2.0.0")

    def test_release_rejects_config_outside_canonical_path(self):
        self.windows_exe()
        archive = self.package(version="v2.0.0")
        original = archive.read_bytes()
        for name in ("orion2re.cfg", "data/mods/orion2re.cfg",
                     "data/ORION2RE.CFG", "data/._orion2re.cfg"):
            archive.write_bytes(original)
            with zipfile.ZipFile(archive, "a") as result:
                result.writestr(name, packaging.SOURCE_CONFIG.read_bytes())
            with self.subTest(name=name), self.assertRaises(ValueError):
                packaging.verify_archive(archive, "win32", self.mods, version="v2.0.0")

    def test_wrong_architecture_and_malformed_runtime_zip(self):
        self.windows_exe("win64")
        with self.assertRaises(ValueError):
            self.package("win32")
        self.windows_exe()
        (self.build / "data/base.zip").write_bytes(b"not a zip")
        with self.assertRaises(zipfile.BadZipFile):
            self.package()

    def test_nested_config_is_excluded_but_config_in_runtime_zip_is_rejected(self):
        self.windows_exe()
        (self.build / "data/mods/orion2re.cfg").write_bytes(b"config")
        archive = self.package()
        with zipfile.ZipFile(archive) as result:
            self.assertFalse(any(n.endswith("orion2re.cfg") for n in result.namelist()))
        archive.unlink()
        with zipfile.ZipFile(self.build / "data/base.zip", "w") as runtime:
            runtime.writestr("orion2re.cfg", "config")
        for version in (None, "main", "v2.0.0"):
            with self.subTest(version=version), self.assertRaises(ValueError):
                self.package(version=version)

    def test_unsafe_runtime_archives(self):
        self.windows_exe()
        for name in ("../escape", "/absolute", "C:/drive", "a\\..\\escape", "debug.pdb"):
            with zipfile.ZipFile(self.build / "data/base.zip", "w") as runtime:
                runtime.writestr(name, "bad")
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.package()

    def test_missing_executable_and_existing_output(self):
        with self.assertRaises(ValueError):
            self.package()
        self.windows_exe()
        archive = self.package()
        before = archive.read_bytes()
        with self.assertRaises(ValueError):
            self.package()
        self.assertEqual(archive.read_bytes(), before)

    def test_loose_installation_data_is_excluded(self):
        self.windows_exe()
        (self.build / "data/ORIGINAL.LBX").write_bytes(b"not for distribution")
        with zipfile.ZipFile(self.package()) as archive:
            self.assertNotIn("data/ORIGINAL.LBX", archive.namelist())

    @unittest.skipIf(sys.platform == "win32", "Creating symlinks requires Unix")
    def test_dangling_output_symlink_is_not_followed(self):
        self.windows_exe()
        self.output.mkdir()
        outside = self.root / "outside"
        (self.output / packaging.archive_filename("win32")).symlink_to(outside)
        with self.assertRaises(ValueError):
            self.package()
        self.assertFalse(outside.exists())

    def test_outer_archive_paths_and_filename(self):
        self.windows_exe()
        archive = self.package()
        original = archive.read_bytes()
        for name in ("../escape", "/absolute", "data/orion2re.cfg", "debug.pdb"):
            archive.write_bytes(original)
            with zipfile.ZipFile(archive, "a") as result:
                result.writestr(name, "bad")
            with self.subTest(name=name), self.assertRaises(ValueError):
                packaging.verify_archive(archive, "win32", self.mods)
        wrong_name = archive.with_name("versioned-package.zip")
        wrong_name.write_bytes(original)
        with self.assertRaises(ValueError):
            packaging.verify_archive(wrong_name, "win32", self.mods)

    def test_architecture_headers(self):
        for platform in packaging.FILENAMES:
            with self.subTest(platform=platform):
                packaging.check_architecture(synthetic_executable(platform), platform)
                with self.assertRaises(ValueError):
                    packaging.check_architecture(b"truncated", platform)
                wrong = "win32" if platform == "win64" else "win64"
                with self.assertRaises(ValueError):
                    packaging.check_architecture(synthetic_executable(wrong), platform)

    def test_universal_macho_requires_both_generic_slices(self):
        packaging.check_architecture(universal_macho(ARM64, X86_64), MACOS_PLATFORM)
        for architecture in (ARM64, X86_64):
            for data in (macho_slice(architecture), universal_macho(architecture),
                         universal_macho(architecture, architecture)):
                with self.subTest(architecture=architecture, data=data), self.assertRaises(ValueError):
                    packaging.check_architecture(data, MACOS_PLATFORM)

    def test_universal_macho_rejects_malformed_slices(self):
        original = synthetic_executable(MACOS_PLATFORM)
        # Field offsets in the fat table and embedded Mach-O headers.
        for fmt, offset, value, message in (
            (">I", 16, 0, "bounds"),
            (">I", 20, 64, "Overlapping"),
            (">I", 36, len(original), "bounds"),
            ("<I", 52, ARM64[0], "matching its table entry"),
            ("<I", 60, 6, "not an executable"),
        ):
            data = bytearray(original)
            struct.pack_into(fmt, data, offset, value)
            with self.subTest(offset=offset), self.assertRaisesRegex(ValueError, message):
                packaging.check_architecture(data, MACOS_PLATFORM)

    def mac_archive(self, link_target=None, mode=0o755, standalone=None,
                    link_mode=stat.S_IFREG | 0o755, include_icon=True,
                    icon_name="orion2re.icns", icon_data=b"icns\x00\x00\x00\x08"):
        archive = self.root / packaging.archive_filename(MACOS_PLATFORM)
        universal = synthetic_executable(MACOS_PLATFORM)
        with zipfile.ZipFile(archive, "w") as result:
            info = zipfile.ZipInfo("orion2re")
            info.create_system = 3
            info.external_attr = (stat.S_IFREG | mode) << 16
            result.writestr(info, universal if standalone is None else standalone)
            link = zipfile.ZipInfo(packaging.APP_EXECUTABLE)
            link.create_system = 3
            link.external_attr = link_mode << 16
            result.writestr(link, universal if link_target is None else link_target)
            result.writestr(f"{packaging.APP}/Contents/Info.plist",
                            plistlib.dumps({"CFBundleExecutable": "orion2re",
                                            "CFBundleIconFile": icon_name}))
            if include_icon:
                result.writestr(f"{packaging.APP}/Contents/Resources/orion2re.icns", icon_data)
            for name in ("base.zip", "mods/one.zip", "mods/two.zip"):
                result.write(self.build / "data" / name, f"data/{name}")
                result.write(self.build / "data" / name, f"{packaging.APP}/Contents/Resources/data/{name}")
        return archive

    @unittest.skipIf(sys.platform == "win32", "Symlink extraction requires Unix")
    def test_mac_archive_real_executable_permissions_and_layout(self):
        packaging.verify_archive(self.mac_archive(), MACOS_PLATFORM, self.mods)
        for kwargs in ({"mode": 0o644}, {"link_target": "../../../../outside"},
                       {"link_mode": stat.S_IFLNK | 0o755}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                packaging.verify_archive(self.mac_archive(**kwargs), MACOS_PLATFORM, self.mods)

    def test_mac_archive_requires_universal_executable_in_both_locations(self):
        for field in ("standalone", "link_target"):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "Universal 2"):
                archive = self.mac_archive(**{field: macho_slice(ARM64)})
                packaging.verify_archive(archive, MACOS_PLATFORM, self.mods)

    def test_mac_archive_requires_app_icon(self):
        for kwargs in ({"include_icon": False}, {"icon_name": "missing.icns"},
                       {"icon_data": b"not an icon"}, {"icon_data": b"icns\x00\x00\x00\xff"}):
            with self.subTest(kwargs=kwargs), self.assertRaisesRegex(ValueError, "app icon"):
                packaging.verify_archive(self.mac_archive(**kwargs), MACOS_PLATFORM, self.mods)

    @unittest.skipIf(sys.platform == "win32", "Executable modes require Unix")
    def test_mac_bundle_signature_bytes_can_differ_from_standalone_binary(self):
        archive = self.mac_archive(link_target=universal_macho(X86_64, ARM64, signature=b"bundle-signature-fixture"))
        packaging.verify_archive(archive, MACOS_PLATFORM, self.mods)

    def native_mac_build(self):
        exe = self.build / "orion2re"
        exe.write_bytes(synthetic_executable(MACOS_PLATFORM))
        exe.chmod(0o755)
        link = self.build / packaging.APP_EXECUTABLE
        link.parent.mkdir(parents=True)
        link.write_bytes(exe.read_bytes())
        link.chmod(0o755)
        (link.parent.parent / "Info.plist").write_bytes(
            plistlib.dumps({"CFBundleExecutable": "orion2re", "CFBundleIconFile": "orion2re.icns"}))
        resources = link.parent.parent / "Resources"
        resources.mkdir()
        icon = b"icns\x00\x00\x00\x08"
        (resources / "orion2re.icns").write_bytes(icon)
        return icon

    def package_native_mac(self, version):
        real_run = subprocess.run

        def run(command, **kwargs):
            # The fixture has only Mach-O headers, not signable executable code.
            if command[0] == "codesign":
                return None
            return real_run(command, **kwargs)

        with mock.patch.object(packaging.subprocess, "run", side_effect=run):
            return self.package(MACOS_PLATFORM, version=version)

    @unittest.skipUnless(sys.platform == "darwin", "Native ditto requires macOS")
    def test_native_ditto_packaging(self):
        icon = self.native_mac_build()
        for version in (None, "main", "v2.0.0"):
            with self.subTest(version=version):
                archive = self.package_native_mac(version)
                self.assertEqual(archive.name, f"orion2re-osx-universal2-{version or 'main'}.zip")
                packaging.verify_archive(archive, MACOS_PLATFORM, self.mods, version=version)
                with zipfile.ZipFile(archive) as result:
                    self.assertEqual(result.read(f"{packaging.APP}/Contents/Resources/orion2re.icns"), icon)
                    bundled_config = f"{packaging.APP_RESOURCES}/{packaging.CONFIG_PATH}"
                    if version == "v2.0.0":
                        for name in (packaging.CONFIG_PATH, bundled_config):
                            self.assertEqual(result.read(name), packaging.SOURCE_CONFIG.read_bytes())
                    else:
                        self.assertNotIn(packaging.CONFIG_PATH, result.namelist())
                        self.assertNotIn(bundled_config, result.namelist())
                archive.unlink()

    @unittest.skipUnless(sys.platform == "darwin", "Native ditto requires macOS")
    def test_native_ditto_omits_extended_attributes(self):
        self.native_mac_build()
        stage_distribution = packaging.stage_distribution

        def stage_with_attributes(platform, build_dir, stage, **kwargs):
            stage_distribution(platform, build_dir, stage, **kwargs)
            # Staging copies can drop xattrs, so tag the archiver's inputs directly.
            paths = [stage / "orion2re", stage / "data/base.zip"]
            if kwargs["version"] == "v2.0.0":
                paths.append(stage / packaging.CONFIG_PATH)
            for path in paths:
                subprocess.run(["xattr", "-w", "com.example.orion2re-test", "1", str(path)], check=True)

        with mock.patch.object(packaging, "stage_distribution", side_effect=stage_with_attributes):
            for version in ("main", "v2.0.0"):
                with self.subTest(version=version):
                    archive = self.package_native_mac(version)
                    with zipfile.ZipFile(archive) as result:
                        sidecars = [name for name in result.namelist()
                                    if "__MACOSX" in name.split("/") or Path(name).name.startswith("._")]
                        self.assertEqual(sidecars, [])


if __name__ == "__main__":
    unittest.main()