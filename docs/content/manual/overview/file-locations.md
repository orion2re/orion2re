# Manual: Installation and file locations

You can put Orion2 Redone beside Master of Orion II or keep the two in separate
folders. Redone reads the original game files where they are installed; you
don't need to copy them. It uses its own `data/` folder for files that come with
Redone and keeps your saves and settings in a **personal files folder**.
You don't need to create or edit a config file to play.

Install your copy of Master of Orion II first. If you installed from CD, apply
the original game's 1.31 patch. Then follow the steps for your platform below.

## Windows

1. Extract the Redone ZIP into the original game folder **or** a separate
   folder of your choice. Keep Redone's `data/` folder beside `orion2re.exe`.
2. Open `orion2re.exe`, not the original game's launcher.

If the original files are beside `orion2re.exe` and the folder allows writes,
Redone normally keeps saves and settings beside the executable. This is called
**portable mode**. If you install separately or the original folder is read-only,
Redone uses your personal files folder instead. To open it, paste
`%LOCALAPPDATA%\orion2re` into File Explorer's address bar and press Enter.

## macOS

Extract the ZIP with Archive Utility and open **Orion2 Redone.app**. You can
keep the app beside the original game or move it elsewhere. The app carries its
own Redone files and always saves outside the bundle, even when it sits beside
the original game. Leave the files inside the app alone.

To find your personal files, choose **Go → Go to Folder…** in Finder
(Shift+Command+G), enter `~/Library/Application Support/orion2re/`, and press
Return. If macOS asks you to review the app, look in **System Settings → Privacy
& Security**.

## Linux

Run the Redone executable after building or installing the game. A writable
folder containing both the executable and the original game files normally
uses portable mode, just like on Windows. A separate or system-wide installation
normally saves to your personal files folder instead.

Open your home folder, turn on **Show Hidden Files** (often Ctrl+H), then open
`.local/share/orion2re/`. If you set `XDG_DATA_HOME` to an absolute path, look in
its `orion2re/` subfolder instead. For details on building and installing Redone,
see [Native Linux installation](#native-linux-installation).

## If Redone asks you to find the game

Redone checks beside its executable, then tries a previously chosen location
and looks for supported Steam, GOG, and Heroic installations. If it doesn't find
one, select the **installed Master of Orion II folder**, not the installer ZIP
or Redone's `data/` folder. On macOS you can also select the original game's app.
Redone remembers the location once startup succeeds.

In Steam, right-click the game in your Library and choose **Manage → Browse
local files** to see where it is installed. A translated or modified copy may
not be recognized automatically; try selecting it yourself. If Redone says its
own `base.zip` cannot be opened, re-extract or reinstall **Redone** instead.

## Find your saves and settings

Use the personal files folder shown for your platform above. In portable mode,
use the folder beside the Redone executable instead.

| What you need | Personal files folder | Portable mode (default) |
| --- | --- | --- |
| Saves (`SAVE1.GAM`, etc.) | `saves/` | Beside the executable |
| In-game settings and optional config | Directly in the personal files folder | Beside the executable |
| Optional turn backups | `saves/backups/` | `saves/` |
| Logs and Windows crash reports | `logs/` and `crashes/` | `logs/` and `crashes/` |

If a save no longer appears after an update or a move, it may still be in the
old folder. Close the game and **copy** it into the new save location without
overwriting newer saves. Redone does not move saves automatically.
See [Auto-backup](../user-facing-changes/interface.md#auto-backup) for how to
turn on backups and restore an earlier turn.

## Configuration and mods

You don't need a configuration file to play. To keep your own settings,
create `user.cfg` in the personal files folder shown above. In portable mode,
put it beside the Redone executable. Redone reads these files in order, skipping
any that are missing:

1. `data/orion2re.cfg` — the default configuration, when included.
2. `data/user.cfg` — an optional settings file in Redone's `data/` folder.
3. `user.cfg` in your personal files folder — your settings, applied last.

Redone does not read `orion2re.cfg` from beside the executable or from your
personal files folder. If you used such a copy before, move your custom
settings into `user.cfg`. Nightly ZIPs still omit `orion2re.cfg`.

### Portable output folders

By default, portable turn backups, logs, and Windows crash reports are kept
outside `data/` so replacing `data/` during an upgrade leaves them alone. To put
all three folders under `data/` instead, add this line to `user.cfg` **beside the
executable** and restart:

```cfg
interface portable_output_subdir = "data";
```

Use `""` for the default or another relative folder path with forward slashes.
Only the explicit `"data"` option can put these folders inside the installed resources.
This does not change regular save slots or cache, and has no effect in
personal-folder mode. Changing it does not move existing files. If you have
backups in `data/saves/`, copy them to `saves/` without overwriting newer backups
before replacing `data/`.

### Mods

Put add-on mods in `mods/` under the same folder as your optional config.
Shipped mods are kept separately in `data/mods/`.

## Advanced options

Most players do not need these options. Use `-` on Linux and macOS or `/` on
Windows (for example, `/print-paths`). Quote paths with spaces.

| Option | Use it to… |
| --- | --- |
| `-print-paths` | See the three locations Redone will use without playing or writing files. Look for `writable:` to find your personal files. |
| `-game-dir <path>` | Select the original game's folder or app for this launch only. |
| `-path-mode auto`, `-path-mode portable`, `-path-mode user` | Choose where saves and settings go. The default is `auto`; portable mode is not available for the macOS `.app`. |
| `-write-dir <path>` | Choose a different folder for your saves and settings in user mode. |
| `-data-dir <path>` | Point Redone to its own `data/` folder, the one containing `base.zip`. |
| `-no-dialog` | Report startup errors to stderr instead of opening a message box or folder picker. |

If you have a split CD installation, `ORIONCD.INI` in the original game folder
can point to the folder containing the remaining files. Relative paths in that
file start from the original game folder.

## Native Linux installation

CMake installs the executable and router under the configured `bindir`, and project runtime assets under `<datadir>/orion2re/data/`. Original proprietary game files are never included. Build before installing:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build --target orion2re orion2re-router --parallel
cmake --install build --component Runtime
```

Use `DESTDIR` for package staging. The installation prefix is recorded at configure time; changing only `cmake --install --prefix` does not update the executable's data path. A router-only build installs only the router.

Redone uses `data/` beside the executable if it contains `base.zip`, or the
configured system data directory otherwise. It does not look for its own
`base.zip` in your personal files folder.
