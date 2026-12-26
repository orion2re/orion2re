#!/usr/bin/env python3
"""Regenerate the disk image window layout: background.tiff and DS_Store.

Run by hand on a Mac when the layout changes, then commit the two outputs. The
disk image packager never runs this script or its packages; it only copies the
committed files into the image.

    python3 -m venv venv && venv/bin/pip install pillow ds_store mac_alias
    venv/bin/python tools/dmg/make_layout.py

The text is drawn with Roboto Medium (Apache License 2.0, from the imgui
submodule), so the committed image holds no encumbered font. The Finder finds
the background through an alias that holds the volume name, so the volume must
stay named "Orion2 Redone" and the file must stay at .background/background.tiff.
"""

import pathlib
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont
from ds_store import DSStore
from mac_alias import Alias

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = pathlib.Path(__file__).resolve().parent
FONT = ROOT / "vendors/imgui/misc/fonts/Roboto-Medium.ttf"
VOLUME = "Orion2 Redone"
MOUNT_PATH = f"/Volumes/{VOLUME}"
WIDTH, HEIGHT = 660, 400
ICON_SIZE = 128
APP_POS, APPLICATIONS_POS = (165, 190), (495, 190)
TITLE = "Drag Orion2 Redone to Applications to install"
BACKGROUND = (242, 242, 242)
INK = (70, 70, 70)
ARROW = (140, 140, 140)


def draw(scale):
    image = Image.new("RGB", (WIDTH * scale, HEIGHT * scale), BACKGROUND)
    pen = ImageDraw.Draw(image)
    font = ImageFont.truetype(str(FONT), 26 * scale)
    pen.text((WIDTH * scale // 2, 62 * scale), TITLE, fill=INK, font=font, anchor="mm")
    y = APP_POS[1] * scale
    start = (APP_POS[0] + ICON_SIZE // 2 + 28) * scale
    end = (APPLICATIONS_POS[0] - ICON_SIZE // 2 - 28) * scale
    head = 22 * scale
    pen.line([(start, y), (end - head // 2, y)], fill=ARROW, width=7 * scale)
    pen.polygon([(end, y), (end - head, y - head * 0.7), (end - head, y + head * 0.7)], fill=ARROW)
    return image


def alias_for(alias, mount_path):
    """Return the alias bytes with the volume mounted at mount_path."""
    alias.volume.posix_path = mount_path
    alias.target.posix_path = "/.background/background.tiff"
    alias.target.carbon_path = f"{VOLUME}:.background:\0background.tiff".encode()
    alias.target.cnid_path = [alias.target.folder_cnid]
    return alias.to_bytes()


def main():
    with tempfile.TemporaryDirectory() as work:
        work = pathlib.Path(work)
        draw(2).save(work / "2x.tiff", dpi=(144, 144))
        draw(2).resize((WIDTH, HEIGHT), Image.LANCZOS).save(work / "1x.tiff", dpi=(72, 72))
        subprocess.run(["tiffutil", "-cathidpicheck", work / "1x.tiff", work / "2x.tiff",
                        "-out", OUT / "background.tiff"], check=True, capture_output=True)

        # A scratch volume with the final name, only to build the alias.
        scratch = work / "scratch.dmg"
        mount = work / "mount"
        mount.mkdir()
        subprocess.run(["hdiutil", "create", "-size", "8m", "-fs", "HFS+", "-volname", VOLUME,
                        scratch], check=True, capture_output=True)
        subprocess.run(["hdiutil", "attach", "-nobrowse", "-noautoopen", "-mountpoint", mount,
                        scratch], check=True, capture_output=True)
        try:
            (mount / ".background").mkdir()
            shutil.copyfile(OUT / "background.tiff", mount / ".background/background.tiff")
            alias = Alias.for_file(str(mount / ".background/background.tiff"))
            # The scratch volume is mounted at a temporary path. Record the path
            # the Finder uses for a mounted image instead.
            alias_bytes = alias_for(alias, MOUNT_PATH)
        finally:
            subprocess.run(["hdiutil", "detach", mount], check=True, capture_output=True)

    (OUT / "DS_Store").unlink(missing_ok=True)
    with DSStore.open(str(OUT / "DS_Store"), "w+") as store:
        store["."]["vSrn"] = ("long", 1)
        store["."]["bwsp"] = {
            "ShowStatusBar": False, "ShowToolbar": False, "ShowPathbar": False,
            "ShowSidebar": False, "ShowTabView": False, "ContainerShowSidebar": False,
            "PreviewPaneVisibility": False, "SidebarWidth": 0,
            "WindowBounds": f"{{{{200, 120}}, {{{WIDTH}, {HEIGHT}}}}}",
        }
        store["."]["icvp"] = {
            "viewOptionsVersion": 1, "backgroundType": 2, "backgroundImageAlias": alias_bytes,
            "backgroundColorRed": 1.0, "backgroundColorGreen": 1.0, "backgroundColorBlue": 1.0,
            "gridOffsetX": 0.0, "gridOffsetY": 0.0, "gridSpacing": 100.0, "arrangeBy": "none",
            "showIconPreview": True, "showItemInfo": False, "labelOnBottom": True,
            "textSize": 13.0, "iconSize": float(ICON_SIZE),
            "scrollPositionX": 0.0, "scrollPositionY": 0.0,
        }
        store["."]["icvl"] = ("type", b"icnv")
        store["Orion2 Redone.app"]["Iloc"] = APP_POS
        store["Applications"]["Iloc"] = APPLICATIONS_POS


if __name__ == "__main__":
    sys.exit(main())
