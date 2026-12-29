# Authoring Mods: Packages and Manifests

Every Orion2 Redone mod is a directory or ZIP package with a strict `mod.json5` manifest. Package metadata is resolved before CFG files, assets, or Lua are committed, so an invalid package fails instead of being partially activated.

The manifest uses [JSON5](https://json5.org/), a JSON-compatible format that permits conveniences such as comments, unquoted property names, and trailing commas. JSON5 syntax does not relax the manifest schema: properties and values must still follow the requirements below.

## Installation forms

A package must use exactly one of these forms:

```text
data/mods/<id>/
data/mods/<id>.zip
```

Do not install both forms for one ID. The directory name or ZIP filename must match the manifest `id`. Manifest relationships such as dependencies use that canonical ID; `enable` and save loading can also resolve declared aliases.

The package ID must match:

```text
[a-z][a-z0-9_-]*
```

Use portable lowercase paths even though public VFS asset matching is case-insensitive.

## Package layout

Directory and ZIP packages have the same internal structure:

```text
<package root>/
  mod.json5
  config/main.cfg
  main.lua                 Optional
  content/                 Optional private Lua modules
  migrations/              Optional declared migration scripts
  data/                    Optional public asset overrides
```

In a ZIP, `mod.json5` must be at archive root. Do not wrap these files in another `<id>/` directory. Public asset paths begin below `data/`; all other paths remain private to the package.

## Complete manifest shape

```json5
{
  id: "example_mod",
  aliases: ["old_example_mod"],
  name: "Example Mod",
  description: "Changes selected rules and assets.",
  version: "1.2.0",
  compatible_versions: ">=1.0.0 <1.2.0",

  requires: {
    engine: ">=2.0.0 <3.0.0",
  },

  dependencies: [
    { id: "shared_rules", version: ">=2.0.0 <3.0.0" },
  ],
  optional_dependencies: [
    { id: "portrait_pack", version: ">=1.0.0" },
  ],
  conflicts: ["other_overhaul"],
  load_after: ["shared_rules"],

  config: "config/main.cfg",

  lua: {
    api: 1,
    storage_version: 2,
    migrations: [
      { from: 1, to: 2, script: "migrations/001-002.lua" },
    ],
  },
}
```

The schema is strict. Unknown and duplicate properties are errors. Callback lists, service lists, and script entry-point paths are not manifest properties.

## Required properties

| Property | Requirement |
| --- | --- |
| `id` | Stable package ID matching the directory or ZIP name. |
| `name` | Non-empty display name. |
| `version` | One to three decimal components without leading zeroes. |
| `requires.engine` | Version range accepted by this package. |
| `config` | Safe, non-empty package-relative CFG path. The file must exist. |

`description` is optional display text. It does not affect priority or dependencies.

Versions such as `2`, `2.0`, and `2.0.0` compare as the same version. Ranges are whitespace-separated comparisons, all of which must match:

```text
2.0.0
=2.0.0
>=2.0.0 <3.0.0
```

Supported operators are `=`, `<`, `<=`, `>`, and `>=`. Caret, tilde, wildcard, logical OR, and hyphen ranges are not supported.

## Package relationships

`dependencies` are required packages. A missing package or version mismatch stops activation. Dependencies are activated automatically and loaded once even when several packages require them.

`optional_dependencies` describe integration with another installed package. If the optional package is present, its manifest, version, dependency graph, and configuration must be valid. Do not use optional dependencies for a package without which the mod cannot function.

`conflicts` lists package IDs that may not be active together. Use a conflict when combining the packages would be invalid, not merely because they override the same value or asset.

`load_after` is an ordering assertion, not a dependency and not an automatic sorter. If `patch` declares `load_after: ["overhaul"]`, list `patch` after `overhaul` in `orion2re.cfg`. The engine checks the required relation.

## Priority and application order

Configuration executes top to bottom. Each `enable` applies newly needed manifest dependencies, then executes the package CFG before returning to the next statement. Later assignments win, including assignments in the main configuration after an `enable`.

Later independent enables have higher package priority:

```text
enable shared_rules;
enable overhaul;
enable compatibility_patch;
```

Package priority is the reverse of package activation-completion order:

- Ordinary public asset lookup searches directory packages before ZIP packages, in priority order within each format. If all three packages use the same format, `compatibility_patch` supplies a colliding asset. See [VFS resolution order](vfs-and-assets.md#resolution-order).
- Lua `main.lua` setup runs lowest to highest priority, so `compatibility_patch` runs last in this example.
- Lua callbacks run in setup order, then registration order within each `main.lua`.
- A package has higher priority than its newly activated dependencies and packages enabled within its CFG.

CFG writes instead follow their exact statement order. A nested `enable` can overwrite earlier assignments in its parent; assignments after that nested enable can overwrite them again. Lua setup remains deferred until the complete candidate configuration has been evaluated and validated.

Packages activate only once per evaluation. Repeating an `enable`, explicitly or through another dependency, neither replays its CFG nor promotes its priority. Activation cycles are errors. Snapshots retain their recorded high-to-low package order rather than taking the order from the local launch file.

Earlier builds gave the first explicit enable highest priority and applied all package CFG after main/user assignments. Existing configurations may need independent enable lines reversed and assignments repositioned to preserve that behavior.

Use manifest dependencies for required relationships. An `enable` statement can appear in a package CFG, but it lacks the clear versioned relationship expressed by `dependencies`.

## Renaming a package

After renaming a package and its manifest `id`, list its former IDs in the optional `aliases` array. For example, `improved` can declare `aliases: ["v150i"]` to support `enable v150i;` and saves that require `v150i`. Aliases must use the same syntax as package IDs and cannot repeat the canonical ID or each other.

An exact installed ID takes precedence. If there is no exact match and multiple installed packages claim the alias, resolution fails. New saves use the canonical ID. An alias does not bypass package version or Lua compatibility checks.

## Save-version substitution

Saves and network setup record exact package versions. `compatible_versions` allows the installed version to stand in for specific older serialized versions of the same package:

```json5
compatible_versions: ">=1.0.0 <1.2.0",
```

Compatibility is directional. A new `1.2.0` package accepting saves from `1.1.0` does not imply that `1.1.0` can load saves made by `1.2.0`. Omit this property unless the newer package has been tested with the older serialized state and, for Lua packages, has a complete storage migration path where needed.

## Lua metadata

Add `lua` only when the package has a package-root `main.lua`:

```json5
lua: {
  api: 1,
  storage_version: 1,
  migrations: [],
},
```

API version 1 is the current supported API. `storage_version` is a positive package-owned schema number. `migrations` must form one ordered, increasing chain ending at the current storage version. Every script path must be safe, package-relative, unique, and present.

All Lua packages participate in synchronized simulation identity.

## Packaging checklist

Before publishing a ZIP, verify:

1. The archive is named `<id>.zip`.
2. `mod.json5` is at archive root and its `id` matches the filename.
3. The configured CFG entry point exists.
4. `main.lua` and `lua` metadata are either both present or both absent.
5. Every declared migration exists and the chain ends at `storage_version`.
6. Public assets are below `data/`.
7. Paths are relative, normalized, and unique after case-insensitive normalization.
8. The ZIP is not encrypted.
9. The directory form is removed before testing the ZIP form.
10. The final package starts, creates a game, saves, reloads, and reports its intended version.