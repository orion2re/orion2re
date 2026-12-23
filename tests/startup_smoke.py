"""Exercise the native startup resolver without proprietary data or a display."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def check_startup(executable):
    prefix = "/" if sys.platform == "win32" else "-"
    with tempfile.TemporaryDirectory(prefix="orion2re-startup-") as temporary:
        root = Path(temporary)
        launcher = root / "launcher"
        launcher.mkdir()
        resources = root / "resources"
        resources.mkdir()
        user = root / "writable 日本"
        game = root / "game"
        game.mkdir()
        for name in ("DIPLOMAT.LBX", "PATCH13.LBX", "FONTS.LBX", "BUFFER0.LBX", "GSTAR.LBX"):
            (game / name).write_bytes(b"startup fixture, not actual game data")

        def run(*options, ok):
            result = subprocess.run(
                [str(executable), *(prefix + option for option in options)],
                cwd=launcher, capture_output=True, encoding="utf-8", errors="replace", timeout=20,
            )
            if (result.returncode == 0) != ok:
                raise RuntimeError(f"Unexpected startup exit {result.returncode}: {result.stdout}{result.stderr}")
            return result.stdout + result.stderr

        common = ("data-dir=../resources", "write-dir=../writable 日本", "path-mode=user", "no-dialog")
        (resources / "base.zip").write_bytes(b"corrupt archive")
        for options in (("print-paths",), ()):
            result = run(*common, *options, ok=False)
            assert "base.zip" in result and not user.exists(), result
        with zipfile.ZipFile(resources / "base.zip", "w") as archive:
            archive.writestr("fixture.txt", "distributed fixture")
        result = run(*common, "game-dir=../game", "print-paths", ok=True)
        assert "mode: user" in result and "source: command line" in result and not user.exists(), result
        result = run(*common, "game-dir=../resources", "print-paths", ok=False)
        assert "Invalid game-dir" in result and not user.exists(), result
        user.mkdir()
        location = user / "paths.json"
        location.write_text(json.dumps({"version": 1, "original_game_directory": str(game)}), encoding="utf-8")
        before = location.read_bytes()
        result = run(*common, "print-paths", ok=True)
        assert "source: remembered" in result and location.read_bytes() == before, result
        (game / "BUFFER0.LBX").unlink()
        result = run(*common, "game-dir=../game", "print-paths", ok=False)
        assert "BUFFER0.LBX" in result, result
        assert list(user.iterdir()) == [location]
    print("Native startup: corrupt resources, explicit and remembered paths, and no-write inspection verified")


if __name__ == "__main__":
    build = Path(sys.argv[1])
    name = "orion2re.exe" if sys.platform == "win32" else "orion2re"
    binary = build / name if build.is_dir() else build
    check_startup(binary.resolve(strict=True))
