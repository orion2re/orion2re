# Manual: File locations

You can install Orion2 Redone separately from Master of Orion II. Redone reads
the original game files where they are installed. Your Redone saves, settings,
and add-on mods go in your **personal files folder**, not in the original game's
folder, unless you use a [portable installation](#portable-mode).

## Original game discovery

1. Install your copy of **Master of Orion II**. If you installed from CD, apply
   the original game's 1.31 patch.
2. Open Orion2 Redone. If it finds your game, you don't need to choose anything.
3. If Redone asks where the game is installed, choose the **installed game's
   folder**, not the downloaded installer, a save folder, or Redone's `data`
   folder. On macOS you can also select the original **Master of Orion II** app.

In Steam, right-click the game in your Library and choose **Manage → Browse local
files** to see where Steam installed it. For GOG, choose the folder or app where
you installed the original game. Redone remembers a successful choice.

**If the game isn't found:** a translated or modified copy may not be recognized
automatically. Use the folder picker to choose it yourself. If Redone lists a
missing file, check that you selected the right folder and that the original
game is fully installed. If Redone says its own `base.zip` is missing or cannot be
opened, extract the **Redone ZIP** again or reinstall Redone instead.

## Find your saves and settings

Open your personal files folder using the instructions below. The game creates
its folders as needed, so some may not exist until you play, save, or enable a
feature.

| Platform | How to open the usual folder |
|---|---|
| **Windows** | Open File Explorer, paste `%LOCALAPPDATA%\orion2re` into the address bar, and press Enter. |
| **macOS** | In Finder, choose **Go → Go to Folder…** (Shift+Command+G), paste `~/Library/Application Support/orion2re/`, and press Return. |
| **Linux** | Open your home folder. Turn on **Show Hidden Files** (often Ctrl+H), then open `.local`, `share`, and `orion2re`. |

| What you are looking for | Where to look |
|---|---|
| Saved games (`SAVE*.GAM`), Hall of Fame (`HOF.M2`), and custom race (`ORION2RE.RAC`) | `saves/` |
| Copies of earlier turns, if auto-backup is on | `saves/backups/` |
| In-game settings (`ORION2RE.SET`) and personal config files | Directly in the personal files folder |
| Mods you add yourself | `mods/` |
| Log files and Windows crash reports | `logs/` and `crashes/` |

If you have a [portable installation](#portable-mode), look beside the Redone
executable instead. If you customized your folder locations, see
[advanced options](#advanced-options).

## Portable mode

If you put the Redone executable beside the original game files and the folder
allows saves, Redone normally keeps your saved games and settings beside that
executable too. This is called **portable mode**. Your personal config files
and `mods/` folder also go beside it. Backups go in `saves/` and temporary files
in `cache/`. The macOS `.app` always uses the personal folder in your Library.

## Migrating previous layouts

**Before updating, copy your saves and settings somewhere safe.** A numbered
release includes a fresh `data/orion2re.cfg`. If you edited the old one, copy it
to your [personal files folder](#find-your-saves-and-settings) **before** extracting
the update. If you used `data/user.cfg`, copy that too. Portable players should
put those copies beside the executable, not back inside `data/`. Nightly ZIPs
omit `orion2re.cfg`, including inside the macOS app.

**If an old save no longer appears:** Redone does not move or delete your saves
when the location changes. Close the game, find the old file, and **copy** it to
the new save folder. Do not replace a newer save with the same name.

- If you used the older macOS app, look beside the old Redone executable.
- If you used the older Linux user layout, saves were normally directly in
  `~/.local/share/orion2re/`. Copy them into its `saves/` folder. Personal config
  files were normally in `~/.config/orion2re/`; copy those into the new personal
  files folder, not into `saves/`.
- Copy `HOF.M2` and `ORION2RE.RAC` alongside your saves if you want to keep your
  Hall of Fame and last custom race. Old backup ZIPs can stay where they are.

## Configuration and mods

For a few personal settings, use [a plain-text `user.cfg`](../legacy-modding/configuration.md)
in your personal files folder. If you prefer to keep a complete `orion2re.cfg`
of your own, put it in the same folder: it takes the place of the shipped copy.
Redone reads `user.cfg` last if you use both. On macOS, leave the files inside
the app alone so its signature stays valid.

Put add-on mods in `mods/` in your personal files folder, not in Redone's
`data/mods/`. See [Using mods](../legacy-modding/index.md) for how to turn them on.

## Advanced options

These controls are optional. Use `-` on macOS and Linux, or `/` on Windows.
Put quotation marks around paths that contain spaces.

| Option (macOS/Linux spelling) | What it does |
|---|---|
| `-print-paths` | Shows the resource, original game, and writable locations without starting the game or writing files. |
| `-game-dir <path>` | Uses the original game at that location for this launch only. |
| `-write-dir <path>` | Chooses a different location for your personal files in user mode. |
| `-data-dir <path>` | Points to Redone's resource folder: the `data/` folder containing `base.zip`, not its parent. |
| `-path-mode auto`, `-path-mode portable`, `-path-mode user` | Chooses where personal files go. The default is `auto`. Portable mode requires a writable folder outside an app bundle. |
| `-no-dialog` | Reports startup errors without opening the folder picker. |

Relative paths start from the directory you launched from. `-config` uses a path
within the game's [configuration search locations](../legacy-modding/configuration.md#startup-options),
not an absolute file path.

Redone checks `-game-dir` first, then looks beside its executable, then checks
the remembered path in `paths.json`, then looks for GOG, Steam, and Heroic
installations. Steam's additional libraries are included. Linux also checks
common Wine and Flatpak Steam locations and `orion2re/game/` under the user and
system data directories. Explicit legacy CD layouts can use `ORIONCD.INI` in the
primary game folder; relative CD paths start from that folder. The startup check
looks at a few key files, not every file in an installation.

`ORION2RE_PATH_MODE` can set the default mode. On Linux, `ORION2RE_XDG=0` requests
portable mode and other nonempty values request user mode. A `user-data` or `xdg`
marker beside the executable requests user mode. A command-line mode overrides
the environment. If `XDG_DATA_HOME` is set to an absolute path, Linux keeps all
personal files in its `orion2re/` subfolder rather than splitting them across
separate XDG folders.

## Native Linux installation

CMake installs the executable and router under the configured `bindir`, and project runtime assets under `<datadir>/orion2re/data/`. Original proprietary game files are never included. Build before installing:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build --target orion2re orion2re-router --parallel
cmake --install build --component Runtime
```

Use `DESTDIR` for package staging. The installation prefix is recorded at configure time; changing only `cmake --install --prefix` does not update the executable's data path. A router-only build installs only the router.

Runtime assets are loaded beside the executable when `data/base.zip` is present,
otherwise from the configured system data directory. A user runtime tree never
replaces these resources implicitly. Use writable configuration and mod layers
for user customization instead.
