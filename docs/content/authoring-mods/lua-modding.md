# Make your first Lua mod

Let's make a Lua mod that tells you when it runs, then change the color of the stars on a new map. You'll need a working Orion2 Redone installation and a plain-text editor. You don't need to install Lua separately.

Lua is useful when a mod needs to react to something the game does, like generating a planet. If you only want to change a setting that's already exposed, start with [CFG overrides](configuration-overrides.md). Lua can't change everything in the game or add new UI screens. The [API reference](events-and-api.md) lists what you can use today.

## Get a message in the game log

### Create the mod files

Close Redone and open your [personal files folder](../manual/overview/file-locations.md#find-your-saves-and-settings). In portable mode, use the folder beside the Redone executable. That's where this guide puts both the mod and the setting that enables it; you don't need to edit the game's installed `data/` folder.

Create these files and folders, keeping any `user.cfg` you already have:

```text
user.cfg
mods/
  example_mod/
    mod.json5
    main.lua
    config/
      main.cfg
```

Paste this into `mods/example_mod/mod.json5`. This file tells Redone the mod's ID, which config file to read, and which Lua API version the script uses.

```json5
{
  id: "example_mod",
  name: "My First Lua Mod",
  version: "1.0.0",
  requires: {
    engine: ">=2.0.0 <3.0.0",
  },
  config: "config/main.cfg",
  lua: {
    api: 1,
    storage_version: 1,
    migrations: [],
  },
}
```

Leave `config/main.cfg` empty. Redone expects that file to exist even when the mod only uses Lua.

Paste this into `main.lua`, beside `mod.json5`:

```lua
events.on("new_game.postprocess", function()
    print("First Lua mod is working")
end)
```

Read that as: “When the new map is ready, run this function.” `print` writes to the game log, not to the screen.

### Enable it and check the log

Add this line to `user.cfg` and save it. `example_mod` is the ID from `mod.json5`, not the display name. Keep the semicolon.

```cfg
enable example_mod;
```

1. Launch Redone with logging on. Debug builds log by default. For a regular release, use the command for your platform:

   - **Windows:** Run `./orion2re.exe /log` in PowerShell from the install folder.
   - **macOS:** In Terminal, run `open -a "/path/to/Orion2 Redone.app" --args -log`, using the path to your app.
   - **Linux:** Run `./orion2re -log` from the install folder, or `orion2re -log` if it's on your path.

2. Start a **new single-player game** and wait for the galaxy map. Loading an existing save doesn't run this event.
3. Open the newest `game.<pid>.log` in `logs/` in your personal files folder. In portable mode, `logs/` is normally beside the executable; see [portable output folders](../manual/overview/file-locations.md#portable-output-folders) if you've moved it. Look for this line:

   ```text
   lua[example_mod]: First Lua mod is working
   ```

**No message?** If no new log appeared, check the launch flag and log folder. If the log exists but the message is missing, check that you started a new game, that `user.cfg` contains `enable example_mod;`, and that your editor didn't add `.txt` to the file names. If Redone reports an error, start with the first message that names `example_mod`. The [troubleshooting guide](testing.md#lua-activation-failures) covers other startup errors.

## Mark home systems with yellow stars

Now let's make a change you can see. Close the game and **replace** the contents of `main.lua` with this script. Leave `mod.json5` and `user.cfg` as they are.

```lua
events.on("new_game.postprocess", function()
    local colors = defines.star_class
    local homes = {}

    for _, player in ipairs(game.players:all()) do
        local home = player.home_system
        if home then
            homes[home.id] = true
        end
    end

    for _, system in ipairs(game.systems:all()) do
        if homes[system.id] then
            system.spectral_class = colors.g
        elseif system.spectral_class == colors.g then
            system.spectral_class = colors.k
        end
    end
end)
```

Restart Redone and start a **new game**. Look at your home star on the galaxy map: it should be yellow. The script makes every player's home star yellow, changes other yellow stars to orange, and leaves everything else alone. It runs after the planets have been generated, so it doesn't reroll them. It doesn't run on an existing map when you load a save.

The first loop records each home system's ID. The second uses those IDs to decide which stars to recolor. `spectral_class` is the color field, and `defines.star_class` gives you names for the colors: `g` is yellow and `k` is orange. To recolor the home stars without touching any other stars, remove the `elseif` line and the assignment beneath it. See [which system fields you can change](events-and-api.md#systems) for other ideas.

**Didn't see a change?** Make sure you restarted after saving `main.lua` and picked **New Game**, not **Continue**. If you're changing other fields too, check whether that field is writable during `new_game.postprocess`. Test with fresh games as you edit; changing Lua source can make earlier test saves incompatible.

## Pick the right event

At the top level of `main.lua`, `events.on` tells Redone what to run later. The function you pass in is called a *callback*. Redone reads the file while setting up the mod, but it doesn't run that function until the event happens. That's why calls such as `game.planets:all()` and reads from `storage` belong inside a callback that allows them, not at the top of the file.

| I want to… | Start here |
| --- | --- |
| Inspect planets as they're generated or change supported fields | `planet.generated`, once per generated planet |
| Change the finished map before play starts | `new_game.postprocess` |
| Inspect the game after a save loads | `game.loaded`, without editing game objects or saved mod data |
| Change a calculation such as population growth | [`rules.modify`](events-and-api.md#rules), rather than an event |

If an object or field isn't available where you expect, check both the [event](events-and-api.md#events) and the [object's fields and permissions](events-and-api.md#game-collections-and-objects). An event may let you read a field without letting you change it. If the operation isn't in the reference, don't assume a similarly named function exists.

### Inspect a saved game

To try a read-only event, add this to the end of `main.lua`. Restart with logging on, start a fresh test game with this exact script, then save and load it.

```lua
events.on("game.loaded", function()
    local planets = game.planets:all()
    print("Planets in this save:", #planets)

    for index, planet in ipairs(planets) do
        print("Planet ID:", planet.id, "size:", planet.size)
        if index == 5 then break end
    end
end)
```

The log should show the planet count, then the ID and size of up to five planets. `all()` gives you a list to loop over, and `#planets` counts the entries. Printing the fields you care about is more useful than `print(planet)`, which only tells you what type of value it is.

## Debugging with print and msgbox

Start with `print("got here")` to check whether a callback ran. Once it does, print specific values just before the line that behaves unexpectedly. Look for `lua[example_mod]:` in the same log you used for the first example.

Use `msgbox("Finished checking the map")` inside a callback if a local pop-up would help. It also writes to the log, and in cases like multiplayer it may only log. Don't use it to ask a player for input or rely on it appearing. See [debug output limits](lua-runtime-reference.md#debug-output-limits) for details.

## Where to go next

- **Change a supported calculation.** Try the [population growth rule](events-and-api.md#populationgrowth). Redone Lua uses whole numbers: for example, `growth * 120 // 100` gives 120% of `growth`, rounded down. Use `//`, not `/`.
- **Make a random choice.** Use `game.rng:integer(0, 100)` for a roll from 1 to 100. The lower bound is excluded, so `integer(1, 100)` would never roll a 1. The game and mods share the same [random number stream](lua-runtime-reference.md#random-numbers).
- **Remember something in a save.** Use [`storage`](persistence.md#using-storage) for a mod's counters or decisions. Ordinary Lua variables don't survive save/load.
- **Split a larger script into files.** See [private modules](lua-runtime-reference.md#private-modules) for how to use `require` inside a mod.

When you're done experimenting, remove the `enable example_mod;` line and restart. Keep it enabled if you want to load a test save that requires it.
