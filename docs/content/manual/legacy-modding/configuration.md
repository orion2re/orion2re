# Manual: Configuration

The `data/orion2re.cfg` file contains player settings and the list of enabled mods. It is a plain text file and can be edited with a text editor while the game is closed.

The game automatically loads `data/user.cfg` after the main configuration if it exists. Put personal settings and build queue presets there to keep them separate from the shipped `orion2re.cfg` when upgrading. You create this optional file yourself; it uses the same syntax and supports settings, `enable`, and `include` commands just like the main file.

Both files execute top to bottom: an `enable` applies the package's dependencies and then its configuration at that point, and an `include` executes its contents at that point. Later assignments to the same field win. Cross-field validation checks the combined final state, and loading commits only if the complete configuration succeeds. File boundaries do not change these rules.

Missing optional configuration files are skipped. If neither file exists, Orion2 Redone uses its built-in defaults. The game does not rewrite either file. To restore all defaults, close the game and temporarily rename or remove both `data/orion2re.cfg` and `data/user.cfg`.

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

Configuration paths use forward slashes on all platforms and are VFS paths, not absolute filesystem paths; for example, `configs/test.cfg` normally selects `data/configs/test.cfg`. An explicitly selected configuration must exist. The implicit `orion2re.cfg` may be missing; `user.cfg` is still loaded if present. Configuration selection does not create separate saved games or `ORION2RE.SET` files. Reloading configuration uses the selected file followed by the optional `user.cfg` at the VFS root, not beside the selected file.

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

This replaces the older behavior where all mod settings overrode main/user settings regardless of statement position. Later independent `enable` lines now also have higher resource priority, instead of the first one winning. When upgrading an existing multi-mod configuration, review its order; reverse independent `enable` lines to retain their previous resource priority, and move settings before `enable` if the mod should override them.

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

If the error is unclear, close the game, rename both `data/orion2re.cfg` and `data/user.cfg`, and start with built-in defaults. Restore the files and add their settings back in small groups until the invalid entry is found. User settings are not automatically migrated between versions; update any entries that a newer version rejects.

## Reloading settings

On the Main, Build, and Tactical Combat screens, hold Alt and type R then E to reload the full configuration. Full reload is not allowed during multiplayer games. Hold Alt and type R then I to reload interface options; this is allowed during multiplayer games.

Restarting the game is safer after changing enabled packages or gameplay rules. Reloading does not make an incompatible mod safe for an existing saved game.

## Saves and multiplayer

Saved games record the game configuration and required package IDs and versions. Loading a save restores the configuration used by that game. Keep its required packages installed.

When restoring a save or adopting the host's configuration, the recorded package list and priority replace the local `enable` selection. Recorded packages supply the baseline, followed by local configuration assignments; local `enable` lines do not activate additional packages. Saved or synchronized gameplay values are then restored over that result, while local interface preferences remain local.

Before testing a save with another build or package set, copy the save and preserve the configuration and mods used to create it. Do not overwrite the only copy.

In multiplayer, gameplay settings and package information must be compatible between players. Local interface settings may differ, but changing gameplay rules, package contents, or scripts can prevent a session or multiplayer save from loading.