#!/usr/bin/env python3
"""Verify the contents of a standalone macOS app bundle before it is signed.

The bundle must hold exactly the expected files, no symlinks, no original game
files, and an executable that links only against system libraries.
"""

import argparse
from pathlib import Path
import posixpath
import subprocess
import sys

SYSTEM_LIBRARY_PREFIXES = ("/usr/lib/", "/System/Library/")
GAME_FILE_NAMES = {"orion2.exe", "orion95.exe"}
RESOURCES = "Contents/Resources"
EXECUTABLE = "Contents/MacOS/orion2re"


def expected_files(mods):
    files = {"Contents/Info.plist", EXECUTABLE,
             f"{RESOURCES}/orion2re.icns", f"{RESOURCES}/LICENSE",
             f"{RESOURCES}/data/base.zip", f"{RESOURCES}/data/orion2re.cfg"}
    files.update(f"{RESOURCES}/data/mods/{mod}.zip" for mod in mods)
    return files


def expected_directories(files):
    directories = set()
    for name in files:
        parent = Path(name).parent
        while str(parent) != ".":
            directories.add(parent.as_posix())
            parent = parent.parent
    return directories


def is_original_game_file(name):
    lowered = name.lower()
    return (lowered.endswith(".lbx") or lowered in GAME_FILE_NAMES
            or (lowered.startswith("save") and lowered.endswith(".gam")))


def parse_otool_libraries(text):
    libraries = []
    for line in text.splitlines():
        if line.startswith("\t"):
            libraries.append(line.strip().rsplit(" (", 1)[0])
    return libraries


def linked_libraries(executable):
    try:
        result = subprocess.run(["otool", "-L", str(executable)],
                                capture_output=True, text=True, check=False)
    except OSError as error:
        raise OSError(f"Could not run otool -L on {executable}: {error}") from error
    if result.returncode != 0:
        raise OSError(f"otool -L failed for {executable}: {result.stderr.strip()}")
    libraries = parse_otool_libraries(result.stdout)
    # otool exits 0 for a file that is not an object; every real executable
    # links at least libSystem.
    if not libraries:
        raise OSError(f"otool -L found no linked libraries in {executable}: "
                      f"{result.stdout.strip()}")
    return libraries


def verify_bundle(app, mods, list_libraries=linked_libraries):
    errors = []
    app = Path(app)
    if app.is_symlink() or not app.is_dir():
        return [f"Not a bundle directory: {app}"]
    expected = expected_files(mods)
    directories = expected_directories(expected)
    found = set()
    for path in sorted(app.rglob("*")):
        name = path.relative_to(app).as_posix()
        if path.is_symlink():
            errors.append(f"Unexpected symlink: {name}")
        elif path.is_dir():
            if name not in directories:
                errors.append(f"Unexpected directory: {name}")
        elif path.is_file():
            found.add(name)
            if is_original_game_file(path.name):
                errors.append(f"Loose original game file: {name}")
            elif name not in expected:
                errors.append(f"Unexpected file: {name}")
        else:
            errors.append(f"Unexpected special file: {name}")
    errors.extend(f"Missing file: {name}" for name in sorted(expected - found))
    executable = app / EXECUTABLE
    if executable.is_file() and not executable.is_symlink():
        try:
            libraries = list_libraries(executable)
        except OSError as error:
            errors.append(str(error))
            libraries = []
        errors.extend(f"Non-system library: {library}" for library in libraries
                      if not posixpath.normpath(library).startswith(SYSTEM_LIBRARY_PREFIXES))
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--mod", action="append", default=[], dest="mods",
                        help="expected mod archive name without .zip; repeatable")
    arguments = parser.parse_args()
    errors = verify_bundle(arguments.app, arguments.mods)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
