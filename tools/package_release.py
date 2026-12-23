#!/usr/bin/env python3
"""Package game builds with distributed defaults separate from player files."""

import argparse
import io
from pathlib import Path, PurePosixPath
import plistlib
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import zipfile


MACOS_PLATFORM = "osx-universal2"
FILENAMES = {
    "win32": "orion2re-win-win32.zip",
    "win64": "orion2re-win-win64.zip",
    "special-win7-win32": "orion2re-special-win7-win32.zip",
    MACOS_PLATFORM: "orion2re-osx-universal2.zip",
}
SOURCE_MODS = Path(__file__).resolve().parents[1] / "data" / "mods"
SOURCE_CONFIG = Path(__file__).resolve().parents[1] / "data" / "orion2re.cfg"
CONFIG_PATH = "data/orion2re.cfg"
APP = "Orion2 Redone.app"
APP_EXECUTABLE = f"{APP}/Contents/MacOS/orion2re"
APP_RESOURCES = f"{APP}/Contents/Resources"
UNWANTED_SUFFIXES = {
    ".pdb", ".obj", ".o", ".log", ".tmp", ".pyc",
    ".c", ".cpp", ".h", ".hpp", ".a", ".lib",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def executable_name(platform):
    return "orion2re" if platform == MACOS_PLATFORM else "orion2re.exe"


def archive_filename(platform, version=None):
    name = FILENAMES[platform]
    version = "main" if version is None else version
    require(re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", version)
            and ".." not in version, "Unsafe release version")
    return f"{name[:-4]}-{version}.zip"


def check_universal_macho(data):
    # Apple Clang emits a big-endian fat header around little-endian Mach-O slices.
    expected = {(0x01000007, 3), (0x0100000C, 0)}  # Generic x86_64 and arm64.
    fat_arch = struct.Struct(">5I")
    table_end = 8 + len(expected) * fat_arch.size
    require(len(data) >= table_end and data[:4] == b"\xca\xfe\xba\xbe",
            "Expected a Universal 2 Mach-O executable")
    require(struct.unpack_from(">I", data, 4)[0] == len(expected),
            "Expected exactly two Mach-O slices")
    ranges = []
    for cpu, subtype, offset, size, alignment in fat_arch.iter_unpack(data[8:table_end]):
        require((cpu, subtype) in expected, "Expected one x86_64 and one arm64 Mach-O slice")
        expected.remove((cpu, subtype))
        end = offset + size
        require(table_end <= offset and size >= 32 and end <= len(data)
                and alignment < 32 and offset % (1 << alignment) == 0,
                "Invalid Mach-O slice bounds or alignment")
        require(all(end <= start or offset >= stop for start, stop in ranges),
                "Overlapping Mach-O slices")
        ranges.append((offset, end))
        require(struct.unpack_from("<4I", data, offset) == (0xFEEDFACF, cpu, subtype, 2),
                "Mach-O slice is not an executable matching its table entry")


def check_architecture(data, platform):
    if platform == MACOS_PLATFORM:
        check_universal_macho(data)
    else:
        require(len(data) >= 64 and data[:2] == b"MZ", "Missing DOS/PE header")
        offset = struct.unpack_from("<I", data, 0x3C)[0]
        require(offset >= 64 and offset + 26 <= len(data), "Truncated PE header")
        require(data[offset:offset + 4] == b"PE\0\0", "Missing PE signature")
        machine = struct.unpack_from("<H", data, offset + 4)[0]
        optional_size, flags, magic = struct.unpack_from("<HHH", data, offset + 20)
        expected = (0x8664, 0x20B) if platform == "win64" else (0x14C, 0x10B)
        require((machine, magic) == expected, f"Wrong PE architecture for {platform}")
        require(flags & 2 and not flags & 0x2000, "PE is not a game executable")
        require(optional_size >= 2 and offset + 24 + optional_size <= len(data),
                "Truncated PE optional header")


def safe_name(name, allow_config=False):
    path = PurePosixPath(name)
    require(name and not path.is_absolute() and ".." not in path.parts
            and "\\" not in name and ":" not in name and "\0" not in name,
            f"Unsafe archive path: {name!r}")
    require((allow_config and name in {CONFIG_PATH, f"{APP}/Contents/Resources/{CONFIG_PATH}"})
            or not any(part.lower() in {"orion2re.cfg", "._orion2re.cfg"}
                       for part in path.parts), f"Player configuration included: {name}")
    require(path.suffix.lower() not in UNWANTED_SUFFIXES,
            f"Non-distributable file: {name}")
    return path.as_posix()


def check_zip(archive, allow_config=False):
    require(archive.infolist(), "Empty ZIP archive")
    seen = set()
    for entry in archive.infolist():
        name = safe_name(entry.filename, allow_config=allow_config)
        require(name.casefold() not in seen, f"Duplicate archive path: {name}")
        seen.add(name.casefold())
        mode = entry.external_attr >> 16
        kind = stat.S_IFMT(mode)
        require(kind in (0, stat.S_IFREG, stat.S_IFDIR),
                f"Unsupported archive entry: {name}")
    require(archive.testzip() is None, "ZIP CRC validation failed")


def supported_mods(source_mods):
    require(source_mods.is_dir(), f"Missing source mod directory: {source_mods}")
    return {f"data/mods/{path.name}.zip" for path in source_mods.iterdir()
            if path.is_dir()}


def resource_files(source_mods, version):
    files = {"data/base.zip"} | supported_mods(source_mods)
    if version not in (None, "main"):
        files.add(CONFIG_PATH)
    return files


def extract_verified(archive_path, destination, platform):
    if platform == MACOS_PLATFORM and sys.platform == "darwin":
        subprocess.run(["ditto", "-x", "-k", str(archive_path), str(destination)],
                       check=True)
        return
    # zipfile does not restore Unix modes. Only validated entries
    # reach this fallback, used for Windows and portable regression fixtures.
    with zipfile.ZipFile(archive_path) as archive:
        for entry in archive.infolist():
            target = destination / entry.filename
            mode = entry.external_attr >> 16
            if entry.is_dir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.read(entry))
                if mode:
                    target.chmod(stat.S_IMODE(mode))


def verify_archive(archive_path, platform, source_mods=SOURCE_MODS, staged=None,
                   version=None):
    require(archive_path.name == archive_filename(platform, version),
            "Unexpected output filename")
    exe = executable_name(platform)
    resources = resource_files(source_mods, version)
    release_config = CONFIG_PATH in resources
    required = {exe} | resources
    allowed = set(required)
    if platform == MACOS_PLATFORM:
        required |= {APP_EXECUTABLE, f"{APP}/Contents/Info.plist", f"{APP_RESOURCES}/orion2re.icns"}
        required |= {f"{APP_RESOURCES}/{name}" for name in resources}
        allowed = required | {f"{APP}/Contents/_CodeSignature/CodeResources"}
    directories = {parent.as_posix() for name in allowed for parent in PurePosixPath(name).parents}
    with zipfile.ZipFile(archive_path) as archive:
        check_zip(archive, allow_config=release_config)
        names = set(archive.namelist())
        if release_config and CONFIG_PATH in names:
            require(archive.read(CONFIG_PATH) == SOURCE_CONFIG.read_bytes(),
                    "Distributed configuration differs from canonical source")
        for entry in archive.infolist():
            path = PurePosixPath(entry.filename)
            require(path.as_posix() in (directories if entry.is_dir() else allowed),
                    f"Unexpected distribution entry: {entry.filename}")
            if not entry.is_dir() and path.suffix.lower() == ".zip":
                with zipfile.ZipFile(io.BytesIO(archive.read(entry))) as runtime:
                    check_zip(runtime)
        missing = required - names
        if platform == MACOS_PLATFORM:
            require(f"{APP_RESOURCES}/orion2re.icns" in names, "Missing app icon")
        require(not missing, f"Missing runtime assets: {sorted(missing)}")
        check_architecture(archive.read(exe), platform)
        if staged is not None:
            for path in staged.rglob("*"):
                if path.is_file() and not path.is_symlink():
                    name = path.relative_to(staged).as_posix()
                    require(archive.read(name) == path.read_bytes(),
                            f"Staged file changed or missing: {name}")
        if platform == MACOS_PLATFORM:
            require(archive.getinfo(exe).external_attr >> 16 & 0o111,
                    "macOS executable has no executable permission")
            require(stat.S_ISREG(archive.getinfo(APP_EXECUTABLE).external_attr >> 16)
                    and archive.getinfo(APP_EXECUTABLE).external_attr >> 16 & 0o111,
                    "App executable must be a real executable copy")
            # Signing a bundle updates its executable's Mach-O signature bytes.
            check_architecture(archive.read(APP_EXECUTABLE), platform)
            for name in resources:
                require(archive.read(f"{APP}/Contents/Resources/{name}") == archive.read(name),
                        f"Bundle resource differs: {name}")
            info = plistlib.loads(archive.read(f"{APP}/Contents/Info.plist"))
            require(info.get("CFBundleExecutable") == "orion2re", "Invalid app metadata")
            require(info.get("CFBundleIconFile") == "orion2re.icns", "Invalid app icon metadata")
            icon_path = f"{APP}/Contents/Resources/orion2re.icns"
            require(icon_path in names, "Missing app icon")
            icon = archive.read(icon_path)
            require(len(icon) >= 8 and icon[:4] == b"icns" and
                    int.from_bytes(icon[4:8], "big") == len(icon), "Invalid app icon")
    with tempfile.TemporaryDirectory(prefix="orion2re-extract-") as temporary:
        destination = Path(temporary)
        config = destination / "orion2re.cfg"
        sentinel = b"player configuration\x00\xff\r\n"
        config.write_bytes(sentinel)
        previous_config = destination / CONFIG_PATH
        previous_config.parent.mkdir()
        previous_config.write_bytes(sentinel)
        extract_verified(archive_path, destination, platform)
        require(config.read_bytes() == sentinel, "Extracting resources replaced writable configuration")
        expected_config = SOURCE_CONFIG.read_bytes() if release_config else sentinel
        require(previous_config.read_bytes() == expected_config,
                "Extraction did not respect the configuration upgrade policy")
        if platform == MACOS_PLATFORM:
            link = destination / APP_EXECUTABLE
            require(link.is_file() and not link.is_symlink(), "Extraction lost the real bundle executable")
            check_architecture(link.read_bytes(), platform)
            require((destination / exe).stat().st_mode & 0o111,
                    "Extraction lost executable permissions")
            if sys.platform == "darwin":
                verify_bundle_signature(destination / APP)


def verify_bundle_signature(app):
    subprocess.run(["codesign", "--verify", "--strict", "--all-architectures", str(app)], check=True)


def stage_distribution(platform, build_dir, stage, version=None, source_mods=SOURCE_MODS):
    exe = executable_name(platform)
    source_exe = build_dir / (exe if platform == MACOS_PLATFORM else f"Release/{exe}")
    require(source_exe.is_file() and not source_exe.is_symlink(),
            f"Missing executable: {source_exe}")
    check_architecture(source_exe.read_bytes(), platform)
    data = build_dir / "data"
    require(data.is_dir() and not data.is_symlink(), f"Missing runtime data: {data}")
    (stage / "data").mkdir()
    for name in sorted(resource_files(source_mods, version)):
        source = SOURCE_CONFIG if name == CONFIG_PATH else build_dir / name
        require(source.is_file() and not source.is_symlink(), f"Missing or invalid runtime file: {source}")
        if name.startswith("data/mods/"):
            require(not source.parent.is_symlink(), f"Unexpected runtime symlink: {source.parent}")
        destination = stage / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)
    if platform == MACOS_PLATFORM:
        require(sys.platform == "darwin", "macOS packaging requires Apple's ditto")
        app = build_dir / APP
        require(app.is_dir() and not app.is_symlink(), f"Missing app bundle: {app}")
        for source in (source_exe, app):
            subprocess.run(["ditto", str(source), str(stage / source.name)], check=True)
        bundled_data = stage / APP / "Contents/Resources/data"
        if bundled_data.exists():
            shutil.rmtree(bundled_data)
        shutil.copytree(stage / "data", bundled_data)
        subprocess.run(["codesign", "--force", "--sign", "-", str(stage / APP)], check=True)
        verify_bundle_signature(stage / APP)
    else:
        shutil.copy2(source_exe, stage / exe)


def package(platform, build_dir, output_dir, source_mods=SOURCE_MODS, version=None):
    output_dir.mkdir(parents=True, exist_ok=True)
    filename = archive_filename(platform, version)
    result = output_dir.resolve() / filename
    require(not result.exists() and not result.is_symlink(),
            f"Refusing to replace existing package: {result}")
    with tempfile.TemporaryDirectory(prefix="orion2re-package-") as temporary:
        temporary = Path(temporary)
        stage = temporary / "stage"
        stage.mkdir()
        stage_distribution(platform, build_dir.resolve(), stage, version=version, source_mods=source_mods)
        archive_path = temporary / filename
        if platform == MACOS_PLATFORM:
            subprocess.run(["ditto", "-c", "-k", "--norsrc", "--noextattr", "--noqtn", "--noacl",
                            str(stage), str(archive_path)], check=True)
        else:
            with zipfile.ZipFile(archive_path, "w", zipfile.ZIP_DEFLATED) as archive:
                for path in sorted(stage.rglob("*")):
                    archive.write(path, path.relative_to(stage).as_posix())
        verify_archive(archive_path, platform, source_mods, staged=stage, version=version)
        # Exclusive creation also rejects a collision introduced during assembly.
        with result.open("xb") as destination, archive_path.open("rb") as source:
            shutil.copyfileobj(source, destination)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=FILENAMES)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--version", default="main",
                        help="ZIP version suffix (default: main; release tags include canonical config)")
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    try:
        if args.verify_only:
            archive = args.output_dir / archive_filename(args.platform, args.version)
            verify_archive(archive, args.platform, version=args.version)
        else:
            archive = package(args.platform, args.build_dir, args.output_dir,
                              version=args.version)
        print(f"Verified {archive}")
    except (OSError, ValueError, KeyError, struct.error, zipfile.BadZipFile,
            RuntimeError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Packaging failed: {error}\n")


if __name__ == "__main__":
    main()