# Manual: Using mods

Mods are optional packages that change game rules, replace game data, or add scripts. Orion2 Redone includes several mods, and other compatible packages can be installed without replacing the original game files.

## Installing a mod

You do not need to install the [included mods](included-mods.md) again. For a mod you downloaded:

1. Close the game and open your [personal files folder](../overview/file-locations.md#find-your-saves-and-settings).
2. Open `mods/` inside it, or create the folder if it isn't there yet.
3. Put the mod's ZIP file or its unpacked folder there, following the mod author's instructions. Use one form, not both. The package must be made for Orion2 Redone and contain `mod.json5`.

Leave Redone's `data/mods/` folder alone: it holds the included packages. If your own copy uses the same package ID as an included mod, Redone uses your copy instead. A loose file from a 1.50 mod is not a Redone package.

## Enabling a mod

Close the game and add an `enable` line to [your `user.cfg`](configuration.md#change-a-setting-without-editing-the-shipped-files). For example, to use the included `v150` package, add this line, save the file, and reopen the game:

```text
enable v150;
```

The name after `enable` is the package ID, not necessarily the title displayed in the game. IDs use lowercase letters, numbers, underscores, and hyphens. End each line with a semicolon.

Installing a package does not enable it. See [Included game mods](included-mods.md) for the IDs and purposes of packages shipped with Orion2 Redone.

If you want to create or convert a package, see [Authoring Mods](../../authoring-mods/index.md). That section documents manifests, configuration overrides, asset replacement, and the Lua API. The instructions on this page are only for installing and selecting completed mods.

## Disabling or removing a mod

To disable a mod, remove or comment out its `enable` line in the file you used to turn it on, then restart the game. A `#` tells the game to skip that line:

```text
# enable v150;
```

To remove a mod you added, first disable it, then remove its folder or ZIP file from `mods/` in your personal files folder. To stop using an included mod, just disable it; you do not need to delete any files.

Do not remove a package needed by a saved game. Orion2 Redone records the required package IDs and versions and may refuse to load the game if a required package is missing or incompatible.

## Dependencies, conflicts, and load order

A mod can require another package. Enabling the mod also requires its dependencies to be installed at compatible versions. For example, `v150i` requires `v150`.

Dependencies are activated automatically. You do not need a separate `enable` line for a package that is already required by the mod you selected.

Some packages conflict because they change the same rules in incompatible ways. The game reports the conflict and stops loading rather than combining them unpredictably.

Configuration executes top to bottom: an `enable` applies newly needed dependencies and the package's settings before continuing with the next line. Put personal setting overrides after the relevant `enable`. Later independent enables have higher priority when packages provide the same game resource. Packages activate only once; repeated enables do not reset settings or change priority. A package may also require another active package to appear before or after it. The game checks this order but does not reorder the lines for you; list packages in the order required by their authors.

## Mods that replace game data

A package can provide replacement graphics, text, sounds, or other game data. These replacements are active only while the package is enabled; the original game files remain unchanged.

If a replacement is missing or the package is malformed, the game may report an error during startup or when the affected resource is first used. Remove the package's `enable` line or reinstall a complete copy of the package.

## Mods that contain scripts

Some mods use scripts to change galaxy setup, technology, game rules, or other state. These scripts run as part of the package; the numbered `MAIN0.LUA` through `MAIN9.LUA` script-launch shortcuts from 1.50 are not supported.

A script error stops the package from loading. Use the exact package version intended for the current game. Script-bearing mods can store their own data in a saved game, and changing or removing their scripts can make that save incompatible.

For multiplayer, all players must use compatible copies of the same script-bearing packages. Orion2 Redone compares package, script, and game-configuration information before play.

## Troubleshooting

Configuration and package errors identify the source and usually the affected line or package. Common causes are:

- a missing semicolon or misspelled package ID;
- both the directory and ZIP form of one package being installed;
- a missing or incompatible dependency;
- two enabled packages that conflict;
- incorrect package order; or
- an incomplete package, missing resource, or script failure.

Disable the most recently added package and restart. If the game starts, check the mod author's instructions before enabling it again. If it still does not start, follow the [config troubleshooting steps](configuration.md#configuration-errors).