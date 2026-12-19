# Manual: File locations

The native game supports portable installations on Windows, macOS, and Linux. Linux also supports system-wide installations with per-user files following the [XDG Base Directory Specification](https://specifications.freedesktop.org/basedir-spec/latest/). macOS can also run as a [standalone app](#standalone-macos-app) that keeps your files in your Library folder.

## Portable mode

By default, the game keeps saves, settings, the Hall of Fame, and temporary files in the directory containing the executable. Configuration and mods live under `data/`. The game uses this directory regardless of the working directory of the launcher.

Optional backup copies of your turns are kept under `data/saves/`, separate from
your normal saves. See [Auto-backup](../user-facing-changes/interface.md#auto-backup)
for how to turn it on, find your backups, and restore an earlier turn.

`ORIONCD.INI` is optional. A readable path in it adds a fallback directory for original game files, such as a CD. If the original files are already in the game directory, no INI is needed.

On Linux, `ORION2RE_XDG=0` forces portable mode, even for a read-only installation. No XDG directories are consulted or created in that mode; the executable directory must be writable to save progress or settings. Windows and the portable macOS app keep their existing portable behavior and ignore the XDG mode controls.

## Standalone macOS app

On macOS there are two layouts.

- **Portable app.** `Orion2 Redone.app` sits beside the original game files. It works like portable mode above. This is the app in the release ZIP.
- **Standalone app.** The app holds the game's own data and finds the original files by itself. Your saves, settings, and mods live in your Library folder. The standalone app is not in the release ZIP. Build it from source with the `orion2re-standalone-app` target; see [Building the standalone macOS app](#building-the-standalone-macos-app).

The rest of this section is about the standalone app.

### Where things live

Inside the app, in `Contents/Resources/`, are the bundled mods and the default settings (`data/orion2re.cfg`). Do not edit them. They are replaced when you install a new version of the app.

Your own files go in `~/Library/Application Support/orion2re/`:

| Files | Location |
|---|---|
| Saves (`SAVE*.GAM`), `HOF.M2`, last custom race `ORION2RE.RAC` | `~/Library/Application Support/orion2re/` |
| Settings: `ORION2RE.SET`, `language.ini`, `user.cfg` | `~/Library/Application Support/orion2re/` |
| User mods | `~/Library/Application Support/orion2re/mods/` |
| Optional [auto-backup ZIPs](../user-facing-changes/interface.md#auto-backup) | `~/Library/Application Support/orion2re/saves/` |
| The remembered game folder, `game-folder.txt` | `~/Library/Application Support/orion2re/` |
| Logs | `~/Library/Logs/orion2re/logs/`, written only when the game is started with `-log` (always in debug builds) |
| Temporary file `TEMP.TMP` | `~/Library/Caches/orion2re/` |

The app creates these folders the first time it starts. To open the main folder in Finder, choose **Go > Go to Folder…** (Shift-Command-G) and enter `~/Library/Application Support/orion2re`.

Put personal settings in `user.cfg` and install user mods as `mods/<id>/` or `mods/<id>.zip`, as described under [Configuration and mods](#configuration-and-mods). A user mod replaces a bundled mod with the same ID.

The app never writes to the original game folder. It only reads from it. If the folder has a `LANGUAGE.INI`, the app uses it as the starting language until you change the language, which saves your own `language.ini` in `~/Library/Application Support/orion2re/`.

### Finding the original game files

The standalone app needs the original version 1.31 files from your own copy of the game. They must include `DIPLOMAT.LBX` and `PATCH13.LBX`. A folder that has only `DIPLOMAT.LBX` is an unpatched game and is not accepted.

At startup the app looks for the files in this order:

1. The folder it remembered from last time, if it still has the files.
2. A GOG install: an app named `Master of Orion 2` (or `Master of Orion II`) in `/Applications` or `~/Applications`. An app that contains the GOG game's `goggame-1207661633.info` file also counts. The app looks inside it for a `game` folder, or for a Boxer game box.
3. A Steam install, under `~/Library/Application Support/Steam`. The app reads Steam's library list and looks for the game (Steam app 410980) in each library.
4. The folder `~/.local/share/orion2re/game`.

The first folder that works is remembered in `game-folder.txt`, so later starts are quick.

If none of these works, the app explains what is missing and shows a window to choose the game. Choose the Master of Orion 2 app, or the folder that holds the game files. If your choice is missing a file, the app tells you which one and asks again. Choose **Quit** or cancel to leave without starting the game.

!!! note "Steam is untested"
    The Steam layout has not been tried with a real Steam install. If the app does not find your Steam copy, choose the folder by hand.

To make the app look again, quit it and delete `game-folder.txt` from the folder above. The next start repeats the search. You can also start the executable with `-game-dir "<folder>"` to use a folder that holds the game files for one run. That folder is not remembered.

### Copying existing saves

The first time the standalone app starts with no saves of its own, it looks for `SAVE*.GAM` files next to the game files it found. It also looks at the top level of the app that holds them and at the folder that holds that app. If it finds some, it asks whether to copy them. Choose the folder to copy from if there are several. The original files stay where they are and are not changed.

The app never replaces a save it already has. If the copy fails, you are told, nothing is left half copied, and you are asked again at the next start. If you choose Don't Copy, it does not ask again. To copy saves later, quit the game and copy your `SAVE*.GAM` files into `~/Library/Application Support/orion2re/` yourself. Copy `HOF.M2` too if you want your Hall of Fame. Only `SAVE*.GAM` files are copied for you. The question is not asked when you start the game with `-game-dir`.

### Building the standalone macOS app

Configure a release build, then build the standalone target:

```sh
cmake --preset osx-release
cmake --build --preset osx-release --target orion2re-standalone-app --parallel
```

The app is created as `Orion2 Redone.app` in the `standalone/` folder inside the build folder. It needs Python 3 at build time. The app does not use `ORION2RE_GAME_DIR`. If that option is set, the build still copies the usual files into it, as any other build does. The build also gives the app an ad-hoc signature.

## XDG mode on Linux

XDG mode is selected when:

- `ORION2RE_XDG=1` is set (any nonempty value other than `0` enables it);
- an `xdg` marker exists next to the executable; or
- the executable directory is not writable, as in a system-wide installation.

The environment override takes precedence over the marker and automatic detection.

| Files | Location | Default |
|---|---|---|
| Configuration: `ORION2RE.SET`, `language.ini`, `user.cfg`, user `orion2re.cfg` | `$XDG_CONFIG_HOME/orion2re/` | `~/.config/orion2re/` |
| Saves, `HOF.M2`, last custom race `ORION2RE.RAC` | `$XDG_DATA_HOME/orion2re/` | `~/.local/share/orion2re/` |
| Optional [auto-backup ZIPs](../user-facing-changes/interface.md#auto-backup) | `$XDG_DATA_HOME/orion2re/saves/` | `~/.local/share/orion2re/saves/` |
| User mods | `$XDG_DATA_HOME/orion2re/mods/` | `~/.local/share/orion2re/mods/` |
| Debug and sanitizer logs | `$XDG_STATE_HOME/orion2re/logs/` | `~/.local/state/orion2re/logs/` |
| Temporary file `TEMP.TMP` | `$XDG_CACHE_HOME/orion2re/` | `~/.cache/orion2re/` |

Empty or relative XDG home-directory values fall back to the defaults under `$HOME`. Relative entries in `$XDG_DATA_DIRS` are ignored. New user directories are created with private permissions (`0700`); existing directory permissions are not changed.

### Configuration and mods

Put personal settings in `user.cfg` in your configuration directory. It is loaded automatically after the main configuration if present, so you do not need to copy the installed `data/orion2re.cfg`. A user copy of `orion2re.cfg`, if present, still takes precedence over the installed main configuration. Both `user.cfg` and included `.cfg` files are searched in the user configuration directory first; private mod configuration stays inside its package.

Install user mods as `mods/<id>/` or `mods/<id>.zip` under the user data directory. A user package replaces an installed package with the same ID; other installed packages remain available. Do not install both directory and ZIP forms of the same ID. Enable packages in your configuration as described in [Using mods](../legacy-modding/index.md).

### Original game files

Provide the original version 1.31 game files from your own legitimate copy. For loose original files, the search order is:

1. the resolved runtime-data directory (normally the executable directory, or the system data directory for an installed game);
2. the executable directory, if different;
3. `$XDG_DATA_HOME/orion2re/game/`;
4. `$XDG_DATA_HOME/orion2re/` as a convenience fallback;
5. `orion2re/game/` under each absolute `$XDG_DATA_DIRS` entry (default `/usr/local/share` and `/usr/share`);
6. the optional CD path supplied by `ORIONCD.INI`.

The recommended location is `~/.local/share/orion2re/game/`. `ORIONCD.INI` and the initial `language.ini` are found beside the executable, in the installed data directory, or alongside original files in the XDG locations. Once you change the language, your configuration-directory copy takes precedence.

### Switching modes

Files are not moved automatically. Before switching to XDG mode, copy `SAVE*.GAM`, `HOF.M2`, and `ORION2RE.RAC` into the user data directory, and `ORION2RE.SET`, `language.ini`, `user.cfg`, and any customized `orion2re.cfg` into the user configuration directory. Copy them back to their portable locations to switch back. Keep backups when switching.

## Native Linux installation

CMake installs the executable and router under the configured `bindir`, and project runtime assets under `<datadir>/orion2re/data/`. Original proprietary game files are never included. Build before installing:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build --target orion2re orion2re-router --parallel
cmake --install build --component Runtime
```

Use `DESTDIR` for package staging. The installation prefix is recorded at configure time; changing only `cmake --install --prefix` does not update the executable's data path. A router-only build installs only the router.

Runtime assets are loaded beside the executable when `data/base.zip` is present, otherwise from the configured system data directory. The game does **not** automatically select a runtime tree from the user's home directory, even in XDG mode. Use the configuration and mod layers for user customization instead.
