# Manual: Configuration

Config files are optional. To save personal settings, mod selections, or build queue presets, create a plain-text `user.cfg` in your [personal files folder](../overview/file-locations.md#configuration-and-mods). Redone loads `data/orion2re.cfg`, then `data/user.cfg`, then your personal `user.cfg`, skipping files that don't exist. It does not read a copy of `orion2re.cfg` beside the executable or in the personal files folder.

Each file executes top to bottom: an `enable` applies the package's dependencies and then its configuration at that point, and an `include` executes its contents at that point. Later assignments to the same field win. Cross-field validation checks the combined final state, and loading commits only if the complete configuration succeeds.

If no config file exists, Redone uses its built-in defaults. It does not rewrite these files.

## Startup options

Use `/` before option names on Windows and a single `-` on Linux and macOS:

| Windows | Linux / macOS | Effect |
| --- | --- | --- |
| `/config configs/test.cfg` | `-config configs/test.cfg` | Load this VFS configuration path instead of `orion2re.cfg`. |
| `/skip-intro` | `-skip-intro` | Skip the logos and intro movie. |
| `/load-save 10` | `-load-save 10` | Load `SAVE10.GAM` on the first main-menu pass. Save numbers are 1 through 10. |
| `/seed 12345` | `-seed 12345` | Override the starting random seed for new games. Accepts decimal whole numbers from 1 through 4294967295. |

Options with values also accept `=`, for example `/config=configs/test.cfg`, `-load-save=1`, or `-seed=12345`. Quote an entire path argument if it contains spaces. Unknown options, repeated options, missing values, and out-of-range numbers are errors.

Without `seed`, new games use a time-based random seed. The override applies to each new game started during that process; loading a save restores its saved RNG state instead. Reproducing a game also requires the same game settings, mods, and engine version. The debug oracle recorder also accepts this override, defaulting to seed `1` when it is omitted; replay restores the recorded save's RNG state.

Configuration paths use forward slashes on all platforms and are VFS paths, not absolute filesystem paths; for example, `configs/test.cfg` normally selects `data/configs/test.cfg`. An explicitly selected configuration must exist. It replaces the first layer, and Redone still reads both optional `user.cfg` files in the same order, including on reload. Configuration selection does not create separate saved games or `ORION2RE.SET` files.

Automatic save loading is attempted once and follows the normal Continue path, including its interactive error messages and multiplayer-save restrictions. A failed attempt returns to the main menu after any error is dismissed; it is not a headless test mode. Combine it with `skip-intro` to reach a saved game faster.

## Changing a setting

Each assignment ends with a semicolon. For example, this enables vertical synchronization and selects a presentation scaler:

```text
interface vsync_enabled = true;
interface scaler = pixelart;
```

To override one mod setting, put the assignment after the mod's `enable` line in the same file:

```text
enable v150i;
colony android_morale = all_droids;
```

An assignment before `enable` can be overridden by that mod. A package activates only once per configuration evaluation, including when loaded as a dependency; repeating `enable` does not reapply its settings or change its priority. To reset a value, assign it explicitly.

This replaces the older behavior where all mod settings overrode main/user settings regardless of statement position. When upgrading an existing multi-mod configuration, review its order and move settings before `enable` if the mod should override them. For ordinary assets, later independent `enable` lines now win within the same format, instead of the first one winning. Reversing those lines can restore the previous order within that format, but [directory mods still outrank ZIP mods](../../authoring-mods/vfs-and-assets.md#resolution-order).

The [configuration reference](../../generated/configuration/index.md) lists current setting names, effects, accepted values, and built-in defaults. Copy the configuration path and example from the relevant entry rather than relying on a 1.50 parameter name.

Mod authors who need records, sequential assignments, package-relative includes, and validation rules should use the [configuration override guide](../../authoring-mods/configuration-overrides.md).

A `#` starts a comment and can be used to leave a note or temporarily disable a line:

```text
# interface scaler = mmpx4;
interface scaler = pixelart;
```

## Enabling a mod

Use the package ID in an `enable` command:

```text
enable v150;
```

See [Using mods](index.md) for installation, dependencies, conflicts, and package order.

## Including another configuration file

An `include` command reads settings from another required file:

```text
include preferences/display.cfg;
```

Relative include paths are resolved from the file containing the command. Startup fails if the included file is missing, contains an error, creates an include cycle, or exceeds the supported nesting depth. Includes are useful for keeping personal display settings separate from game-rule changes, but are not required for normal use.

## Configuration errors

The configuration must parse and validate completely before the game starts. An error normally reports the file and the affected line and column. Check for:

- a missing semicolon;
- a misspelled setting or accepted value;
- a number outside the allowed range;
- a missing included file; or
- an invalid `enable` line or mod package.

If the error is unclear, close the game and temporarily rename the config file you changed. Restart Redone, then add your settings back in small groups until you find the problem. To try the built-in defaults, start without `/config` or `-config` and with none of the three config files present. Keep backups and avoid editing files inside the macOS app; use a fresh copy of the app to rule out changes there.

## Reloading settings

On the Main, Build, and Tactical Combat screens, hold Alt and type R then E to reload the full configuration. Full reload is not allowed during multiplayer games. Hold Alt and type R then I to reload interface options; this is allowed during multiplayer games.

Reloading keeps the current package list and priority, including the list restored from a save or multiplayer host. It rereads settings from those packages, then applies local configuration assignments. `enable` directives do not change the active packages during reload. Restart to apply changes to the startup package selection.

## Saves and multiplayer

Saved games record the game configuration and required package IDs and versions. Loading a save restores the configuration used by that game. Keep its required packages installed.

When restoring a save or adopting the host's configuration, the recorded package list and priority replace the local `enable` selection. Recorded packages supply the baseline, followed by local configuration assignments; local `enable` lines do not activate additional packages. Saved or synchronized gameplay values are then restored over that result, while local interface preferences remain local.

Before testing a save with another build or package set, copy the save and preserve the configuration and mods used to create it. Do not overwrite the only copy.

In multiplayer, gameplay settings and package information must be compatible between players. Local interface settings may differ, but changing gameplay rules, package contents, or scripts can prevent a session or multiplayer save from loading.