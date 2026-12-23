#!/usr/bin/env python3
"""Package the self-contained macOS app as a disk image with an Applications shortcut."""

import argparse
import filecmp
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time


APP = "Orion2 Redone.app"
# The background alias in the committed layout holds the volume name.
VOLUME = "Orion2 Redone"
LAYOUT = Path(__file__).resolve().parent / "dmg"
CONTENTS = {".DS_Store", ".background", "Applications", APP}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def image_filename(version):
    require(re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", version)
            and ".." not in version, "Unsafe release version")
    return f"Orion2-Redone-{version}-macos-universal2.dmg"


def run_hdiutil(*arguments):
    # hdiutil often reports "Resource busy" on CI runners.
    for attempt in range(5):
        result = subprocess.run(["hdiutil", *map(str, arguments)], check=False)
        if result.returncode == 0:
            return
        time.sleep(attempt + 1)
    raise ValueError(f"hdiutil {arguments[0]} failed")


def verify_signature(app):
    subprocess.run(["codesign", "--verify", "--strict", "--deep", str(app)], check=True)


def bundle_entries(app):
    entries = {}
    for path in app.rglob("*"):
        name = path.relative_to(app).as_posix()
        require(not path.is_symlink(), f"Unexpected symlink in the app: {name}")
        entries[name] = path.is_dir()
    return entries


def stage_image(app, stage):
    subprocess.run(["ditto", "--norsrc", "--noextattr", "--noqtn", "--noacl",
                    str(app), str(stage / APP)], check=True)
    os.symlink("/Applications", stage / "Applications")
    (stage / ".background").mkdir()
    shutil.copyfile(LAYOUT / "background.tiff", stage / ".background/background.tiff")
    shutil.copyfile(LAYOUT / "DS_Store", stage / ".DS_Store")


def verify_contents(mount, app):
    """Check what a player sees: mount is the image's root, app the bundle it was made from."""
    require({path.name for path in mount.iterdir()} == CONTENTS, "Unexpected disk image contents")
    shortcut = mount / "Applications"
    require(shortcut.is_symlink() and os.readlink(shortcut) == "/Applications",
            "Applications is not a shortcut to /Applications")
    packaged = mount / APP
    require(packaged.is_dir() and not packaged.is_symlink(), "The app is missing from the disk image")
    entries = bundle_entries(app)
    require(bundle_entries(packaged) == entries, "The packaged app has different files")
    for name, is_directory in entries.items():
        require(is_directory or filecmp.cmp(packaged / name, app / name, shallow=False),
                f"Packaged file differs: {name}")
    verify_signature(packaged)


def verify_image(image, app):
    run_hdiutil("verify", image)
    with tempfile.TemporaryDirectory(prefix="orion2re-mount-") as mount:
        run_hdiutil("attach", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", mount, image)
        try:
            verify_contents(Path(mount), app)
        finally:
            run_hdiutil("detach", mount)


def package(build_dir, output_dir, version="main"):
    filename = image_filename(version)
    require(sys.platform == "darwin", "Disk images can only be made on macOS")
    app = build_dir.resolve() / APP
    require(app.is_dir() and not app.is_symlink(), f"Missing app bundle: {app}")
    require((app / "Contents/Resources/data/base.zip").is_file(), "The app does not contain its data")
    verify_signature(app)
    output_dir.mkdir(parents=True, exist_ok=True)
    result = output_dir.resolve() / filename
    require(not result.exists() and not result.is_symlink(),
            f"Refusing to replace existing package: {result}")
    with tempfile.TemporaryDirectory(prefix="orion2re-dmg-") as temporary:
        stage = Path(temporary) / "stage"
        stage.mkdir()
        stage_image(app, stage)
        image = Path(temporary) / filename
        run_hdiutil("create", "-volname", VOLUME, "-srcfolder", stage,
                    "-fs", "HFS+", "-format", "UDZO", "-ov", image)
        verify_image(image, app)
        # Exclusive creation also rejects a collision introduced during assembly.
        with result.open("xb") as destination, image.open("rb") as source:
            shutil.copyfileobj(source, destination)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path, help="build folder holding the app")
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--version", default="main", help="filename version (default: main)")
    args = parser.parse_args()
    try:
        print(f"Verified {package(args.build_dir, args.output_dir, args.version)}")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Packaging failed: {error}\n")


if __name__ == "__main__":
    main()
