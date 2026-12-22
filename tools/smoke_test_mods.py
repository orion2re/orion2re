#!/usr/bin/env python3
"""Start, save, and cold-load one Orion2re game per mod."""

import argparse
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile


def discover_mods(data_dir):
    mods = set()
    for entry in (data_dir / "mods").iterdir():
        if entry.is_dir() and (entry / "mod.json5").is_file():
            mod = entry.name
        elif entry.is_file() and entry.suffix.lower() == ".zip":
            mod = entry.stem
        else:
            continue
        mod = mod.lower()
        if not re.fullmatch(r"[a-z][a-z0-9_-]*", mod):
            raise ValueError(f"invalid package name: {entry.name}")
        mods.add(mod)
    return mods


def stage_data(source, target):
    target.mkdir()
    shutil.copytree(source / "mods", target / "mods", ignore=shutil.ignore_patterns(".DS_Store"))
    if (source / "base.zip").is_file():
        shutil.copyfile(source / "base.zip", target / "base.zip")
    elif (source / "base").is_dir():
        with zipfile.ZipFile(target / "base.zip", "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted((source / "base").rglob("*")):
                if path.is_file() and path.name != ".DS_Store":
                    archive.write(path, path.relative_to(source / "base").as_posix())
    else:
        raise ValueError(f"expected base.zip or base/ in {source}")


def run_phase(command, workspace, phase, timeout, env):
    with (workspace / f"{phase}.log").open("wb") as log:
        try:
            result = subprocess.run(command, cwd=workspace, env=env, stdin=subprocess.DEVNULL,
                                    stdout=log, stderr=subprocess.STDOUT, timeout=timeout)
        except subprocess.TimeoutExpired as exc:
            raise RuntimeError(f"{phase} timed out after {timeout:g}s") from exc
    if result.returncode:
        raise RuntimeError(f"{phase} exited with status {result.returncode}")


def run_mod(args, workspace, mod):
    workspace.mkdir()
    stage_data(args.data_dir, workspace / "data")
    (workspace / "smoke.cfg").write_text(f"enable {mod};\n", encoding="utf-8")
    prefix = "/" if os.name == "nt" else "-"
    command = [str(args.orion2re), f"{prefix}save-load-smoke={workspace}",
               f"{prefix}config=smoke.cfg", f"{prefix}game-dir={args.game_dir}",
               f"{prefix}seed={args.seed}"]
    if args.compact_layout:
        command += [f"{prefix}data-dir={workspace / 'data'}", f"{prefix}write-dir={workspace}",
                    f"{prefix}path-mode=user", f"{prefix}no-dialog"]
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    resources = workspace / "data"
    before = {p.relative_to(resources): (p.stat().st_size, p.stat().st_mtime_ns)
              for p in resources.rglob("*") if p.is_file()}
    if args.compact_layout and os.name != "nt":
        for path in resources.rglob("*"):
            path.chmod(0o555 if path.is_dir() else 0o444)
        resources.chmod(0o555)
    try:
        run_phase(command, workspace, "new-save", args.timeout, env)
        save = workspace / "saves/SAVE1.GAM" if args.compact_layout else workspace / "SAVE1.GAM"
        if not save.is_file() or not save.stat().st_size:
            raise RuntimeError(f"new-save did not produce {save}")
        run_phase([*command, f"{prefix}load-save=1"], workspace, "load", args.timeout, env)
        after = {p.relative_to(resources): (p.stat().st_size, p.stat().st_mtime_ns)
                 for p in resources.rglob("*") if p.is_file()}
        if args.compact_layout and before != after:
            raise RuntimeError("distributed resources changed during save/load")
    finally:
        if args.compact_layout and os.name != "nt":
            resources.chmod(0o755)
            for path in resources.rglob("*"):
                path.chmod(0o755 if path.is_dir() else 0o644)


def show_log_tail(workspace):
    logs = list((workspace / "logs").glob("game.*.log"))
    if not logs:
        logs = list(workspace.glob("*.log"))
    if logs:
        latest = max(logs, key=lambda path: path.stat().st_mtime_ns)
        with latest.open("rb") as log:
            log.seek(max(0, latest.stat().st_size - 4096))
            lines = log.read().decode("utf-8", errors="replace").splitlines()
        for line in lines[-12:]:
            print(f"  {line}", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--orion2re", required=True, type=Path, help="path to a Debug game executable")
    parser.add_argument("--data-dir", required=True, type=Path, help="directory containing mods/ and base.zip or base/")
    parser.add_argument("--game-dir", required=True, type=Path, help="directory containing the original MOO2 LBX files")
    parser.add_argument("--mod", action="append", help="test only this mod (repeatable; default: all)")
    parser.add_argument("--seed", type=int, default=1, help="new-game seed (default: 1)")
    parser.add_argument("--timeout", type=float, default=60, help="seconds per process (default: 60)")
    parser.add_argument("--keep-artifacts", action="store_true", help="also keep successful saves and logs")
    parser.add_argument("--compact-layout", action="store_true", help="exercise normal three-root startup with read-only resources and compact saves")
    args = parser.parse_args()
    for attr in ("orion2re", "data_dir", "game_dir"):
        setattr(args, attr, getattr(args, attr).expanduser().resolve())
    if not args.orion2re.is_file():
        parser.error(f"executable not found: {args.orion2re}")
    if not args.game_dir.is_dir():
        parser.error(f"original game directory not found: {args.game_dir}")
    if not ((args.data_dir / "base.zip").is_file() or (args.data_dir / "base").is_dir()):
        parser.error(f"expected base.zip or base/ in {args.data_dir}")
    if not (1 <= args.seed <= 0xFFFFFFFF):
        parser.error("--seed must be in 1..4294967295")
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be positive and finite")
    try:
        available = discover_mods(args.data_dir)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    selected = set(args.mod) if args.mod else available
    if not selected:
        parser.error(f"no mods found in {args.data_dir / 'mods'}")
    if selected - available:
        parser.error(f"unknown mods: {', '.join(sorted(selected - available))}")

    root = Path(tempfile.mkdtemp(prefix="orion2re-smoke-"))
    failures = 0
    try:
        for mod in sorted(selected):
            workspace = root / mod
            print(f"[{mod}] new game, save, cold load", flush=True)
            try:
                run_mod(args, workspace, mod)
            except (OSError, ValueError, RuntimeError) as exc:
                failures += 1
                print(f"[{mod}] FAIL: {exc}", file=sys.stderr, flush=True)
                show_log_tail(workspace)
            else:
                print(f"[{mod}] PASS", flush=True)
                if not args.keep_artifacts:
                    shutil.rmtree(workspace)
    finally:
        if any(root.iterdir()):
            print(f"Artifacts: {root}", flush=True)
        else:
            root.rmdir()
    print(f"{len(selected) - failures}/{len(selected)} mods passed (seed {args.seed})")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
