"""Exercise the native startup resolver without proprietary data or a display."""

import json
import os
from pathlib import Path
import shutil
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

        def run(*options, ok, binary=executable, env=None):
            result = subprocess.run(
                [str(binary), *(prefix + option for option in options)],
                cwd=launcher, env=env, capture_output=True, encoding="utf-8", errors="replace", timeout=20,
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

        portable = root / "portable"
        shutil.copytree(resources, portable / "data")
        portable_exe = portable / executable.name
        shutil.copy2(executable, portable_exe)
        for name in ("DIPLOMAT.LBX", "PATCH13.LBX", "FONTS.LBX", "BUFFER0.LBX", "GSTAR.LBX"):
            (portable / name).write_bytes(b"startup fixture, not actual game data")
        # Stop after config and diagnostics, before any window or real assets are needed.
        env = dict(os.environ, SDL_VIDEO_DRIVER="orion2re-smoke-unavailable")
        if sys.platform == "win32":
            env["PATH"] = str(executable.parent) + os.pathsep + env.get("PATH", "")

        portable_cfg = portable / "user.cfg"
        portable_opts = ("path-mode=portable", "no-dialog", "log")
        for config in ('interface portable_output_subdir = 1;', 'interface portable_output_subdir = "../outside";'):
            portable_cfg.write_text(config, encoding="utf-8")
            result = run(*portable_opts, ok=False, binary=portable_exe, env=env)
            assert "Failed to load configuration" in result and "user.cfg:1:" in result, result
            assert "portable_output_subdir" in result, result
            for parent in (portable, portable / "data"):
                assert not (parent / "logs").exists() and not (parent / "crashes").exists()
        assert not (root / "outside").exists()

        portable_cfg.unlink()
        run(*portable_opts, ok=True, binary=portable_exe, env=env)
        logs = list((portable / "logs").glob("game.*.log"))
        assert len(logs) == 1 and "SDL_Init(SDL_INIT_VIDEO) failed" in logs[0].read_text(encoding="utf-8")
        assert not (portable / "data" / "logs").exists()
        portable_cfg.write_text('interface portable_output_subdir = "data";', encoding="utf-8")
        run(*portable_opts, ok=True, binary=portable_exe, env=env)
        data_logs = list((portable / "data" / "logs").glob("game.*.log"))
        assert len(data_logs) == 1 and "SDL_Init(SDL_INIT_VIDEO) failed" in data_logs[0].read_text(encoding="utf-8")
        assert list((portable / "logs").glob("game.*.log")) == logs

        (user / "user.cfg").write_text(portable_cfg.read_text(encoding="utf-8"), encoding="utf-8")
        run(*common, "log", "game-dir=../portable", ok=True, env=env)
        assert len(list((user / "logs").glob("game.*.log"))) == 1
        assert not (user / "data").exists()
        for parent in (portable, portable / "data", user):
            assert not (parent / "cache").exists() and not (parent / "TEMP.TMP").exists()
    print("Native startup: path resolution, config errors, and portable log routing verified")


if __name__ == "__main__":
    build = Path(sys.argv[1])
    name = "orion2re.exe" if sys.platform == "win32" else "orion2re"
    binary = build / name if build.is_dir() else build
    check_startup(binary.resolve(strict=True))
