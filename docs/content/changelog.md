# Changelog

## 2.0.5

### Interface

- The refit list now follows the same order as the galaxy fleet panel. When combat ships share a hull size and picture, both lists put the most experienced crews first.
- Pressing Enter on the ship name field now starts editing the name.
- The Info screen remembers which tab was selected when you saved the game.
- Fixed a crash when opening a research category that contains the technology you're currently researching.

### Combat and diplomacy

- Auto combat no longer wastes beam shots on planets when their shields or Damper Field would absorb all the damage. You can still fire those shots manually. Thanks to MOO_IR for the report.
- Fixed a memory write error when AI ship design rules reject a missile or torpedo for doing too little damage. Weapon selection is unchanged.
- The AI now treats any technology you pick from an offered exchange as acceptance, not just the first choice.
- AI empires count trade and research treaties separately in negotiations. When deciding how to respond to a canceled research treaty, the AI now considers its own wars and compares its fleet with the other empire's.
- AI empires no longer renew tribute while they are still paying it. They also take active tribute into account when assessing threats from other AI empires.
- AI ambassadors now name the right empire when discussing war or tribute, give the right reason for a betrayal, and announce retaliation when you cancel an agreement. In hotseat, sneak-attack dialogue now goes to the defender, and a missing betrayal record can no longer garble the message or crash the game.
- Diplomatic Blunder and Diplomatic Marriage can now pick from all other surviving empires you've contacted, instead of checking only the first empire's contact status.

### Maps and saves

- Restored the starting reveal radius on newly generated mirrored maps, including VDC-GM3.
- Reloading a save no longer shifts where future Antaran raids enter near the edge of the map.
- New saves preserve which empires have reserved unused ship slots. The save format version is unchanged, and older saves still load.
- Fixed a regression that stopped auto-backup from archiving turns after ship slot reservations were added to saves. Thanks to MOO_IR for the report.

### Multiplayer diagnostics

- The network debugger now shows the correct local player and host IDs, even between turns, and no longer labels AI empires as local. This doesn't change multiplayer gameplay.

### Modding and configuration

- Mods can tune attacker and defender rolls separately for [ship raids and captures](manual/game-mechanics/raiding-and-orbital-assault.md#raiding) and [planetary invasions](manual/game-mechanics/satellites-and-ground-defenses.md#planetary-invasion-rolls). They can also change the margins for raid damage and casualties. The defaults preserve classic combat.
- Mods can set separate experience caps for [ship crews](manual/game-mechanics/ships-and-fleets.md#crew-experience) (`combat crew_xp_cap`) and [leaders](manual/game-mechanics/leaders.md#experience) (`leaders xp_cap`) without changing the thresholds for promotion.
- Set `ai sneak_attack_population_check = true;` to let a non-pacifist AI with at least 1.5 times its target's population qualify for the sneak-attack strength bonus without a large fleet advantage. The base game leaves this off.
- [Reloading settings](manual/legacy-modding/configuration.md#reloading-settings) keeps your current mods and their order, even if they came from a save. Restart the game to change which packages are enabled at startup.
- An updated mod that [declares compatibility with the saved version](authoring-mods/persistence.md#package-compatibility-and-saves) can now load the save even if its Lua scripts have changed, provided it can still restore the saved data. Multiplayer peers still need to match each other's current setup.
- The Lua docs now walk through [writing a first mod](authoring-mods/lua-modding.md) and explain why [unpacked mods take priority over ZIP mods for ordinary assets](authoring-mods/vfs-and-assets.md#resolution-order).
- Hold **Alt** and press **E** three times to [export your active settings](manual/advanced-tools/debugger.md#copy-the-effective-configuration) to `logs/effective-config.txt`. The report shows where settings came from when that information is available.
- When updating a mod, use [`technology known_fields` in CFG and `game.technology.known_fields` in Lua](authoring-mods/events-and-api.md#global-technology) for tech granted at the start of a game. `technology starting_techfield` still sets where each research branch begins.
- [Lua mods can change which projects appear in the research picker](authoring-mods/events-and-api.md#research_choices-version-1). They can set individual RP costs, let players research one technology without moving on, or offer an **Advance to next field** choice. Choices and prices are recalculated from the game state, not saved separately. Without a mod using this feature, research works as before.
- Lua mods can now [react when research finishes](authoring-mods/events-and-api.md#events). In multiplayer, the host runs that event. Mods can also observe ship destruction on each peer playing a tactical battle, without changing shared game state.

### Bundled mods

- **[Historical Research](manual/legacy-modding/included-mods.md#historical-research)**: Add `enable historical-research;` to let human empires with neither Creative nor Uncreative research technologies they skipped. Click a category heading in the research picker and look for a completed field marked `*`. Each skipped technology costs the original field's base RP, and researching it doesn't move the branch backward.
- **Improved 26.15** (also inherited by **Improved Multiplayer**):
  - Ship crews and leaders can each earn up to 32,767 XP. Classic values were 500 and 30,000 respectively.
  - Stealthy AI races can equip ships with Stealth Fields
  - Enabled the new AI sneak-attack population check.
  - System Dragons get two more Phasor Eyes, and space eels spawn offspring every 15 turns instead of 20.
  - Monster settings now live in `BEASTS.CFG`. The file `PICKS_SP.CFG` was renamed to `PICKS.CFG`.
- **ICE 36** (also inherited by **ICE-X 36**):
  - Saves made with version 35 still load.
  - Set starting cash to 20 BC in Pre-Warp and 100 BC in Post-Warp games.
  - Ship crews and leaders can each earn up to 32,767 XP. Classic values were 500 and 30,000 respectively.
  - Raised the tactical flyer limit to 1,000 per side (2,000 total).
- **VDC-GM3**:
  - Updated to version 204.75.4.

### Installation and file locations

- A new [portable output setting](manual/overview/file-locations.md#portable-output-folders) lets you choose where turn backups, logs, and Windows crash reports go. By default they stay outside `data/` so you can replace it during an upgrade. Existing files aren't moved, and regular save slots stay where they were.
- Startup skips the store-install search when a valid original game folder is already known. `-no-dialog` now sends startup errors to stderr without opening a message box or folder picker.
- Redone no longer creates a `cache/` folder for text boxes.
- The macOS app icon now fits better alongside other Dock icons, and launching the app no longer replaces a custom icon assigned in Finder.

Thanks to SeriousToni for reporting many of the diplomacy, save, and diagnostics bugs fixed in this release.

## 2.0.4

### Interface and startup

- The game window is resizable by default. Set `interface window_resizable = false;` to keep it at a fixed size. You can still move it.
- Set `interface window_x` and `interface window_y` to choose where the game window opens. Leave both unset for automatic placement. Some window managers may ignore the request. See [Windowed and Full-screen Display](manual/user-facing-changes/interface.md#windowed-and-full-screen-display).
- When you [zoom out past the classic range](manual/user-facing-changes/galaxy-setup.md#navigating-large-maps), stars and black holes stay the same size as they were at the old zoom limit.
- The Turn Summary now shows how many settlers are on their way to each destination and how many turns until they arrive.

### Fixes

- Bulk ship relocation confirmations no longer reveal the names of unexplored destination systems.
- Fixed a bug that could prevent new games from starting with bundled mirror mods, including Improved Multiplayer, when some home colony owners weren't visible to the local player. The map now updates star ownership after the mirror mod finishes setting up the galaxy.
- Auto combat no longer hangs when the AI picks a missile that's out of range of its area weapon.
- When you load a save with a damaged ship build queue, the warning now appears on the main game screen rather than over the closing Load Game dialog.
- AI treaty replies no longer thank you repeatedly for a gift or bring up gifts from past conversations. This doesn't change whether the AI accepts a treaty.
- The Turn Summary now reports scrapped colony bases even when you scrap them from the planet selection screen or another base takes the last free planet in the system. Refunds are unchanged.

### Multiplayer

- When a player disconnects, the host now sees the prompt in-game instead of in a system dialog. The choices are unchanged: let the AI take over, or autosave and end the session.

### Modding and configuration

- `colony build_queue`, `colony autobuild default`, and the in-game Autobuild prompt now use key labels. In existing config files, change the old `0` to `q` and the old `10` to `0`. Labels `1` through `9`, in-game shortcuts, and saved Autobuild assignments are unchanged.
- Ships without Transporters can bomb from up to three tactical squares away by default. Change that distance with `combat bomb_range normal`. Ships with Transporters still use `combat board_range transporters`.
- The maximum skill level that leaders in the service of non-Warlord races normally can achieve is level 5. Set `leaders progression max_level = 6;` to let them reach skill level 6 without Warlord. Even with Warlord, no leader can go past level 6. See [Leader experience](manual/game-mechanics/leaders.md#experience).
- Set `leaders instructor_xp_ratio` to give leaders a share of their empire's best eligible Instructor bonus as extra XP each turn. This is off by default and does not change XP from combat or ship-crew training.
- Lua scripts can now read more about [players, colonies, ships, ship designs, and leaders](authoring-mods/events-and-api.md#game-collections-and-objects), including spy counts, settlers in transit, and where ships are headed.
- Lua mods can set a star's `size` and `picture` during galaxy generation and `new_game.postprocess`. The game saves `picture` but doesn't use it on the galaxy map yet. Use `spectral_class` for star color instead of the old `color` alias. See [Systems](authoring-mods/events-and-api.md#systems).
- To debug a Lua mod, use [`print(...)` to write to the game log or `msgbox(...)` to show a local message](authoring-mods/lua-modding.md#debugging-with-print-and-msgbox). If the dialog can't be shown, `msgbox` writes to the log instead. The [1.50 mod migration guide](authoring-mods/migrating-150.md) covers these functions and the new game details Lua can read.
- If an AI race variant has an invalid trait value, the game now points to the setting in the configuration file before starting a new game.

### Bundled mods

These changes apply when the named mod is enabled, not to every game profile.

- **Improved** (also inherited by **Improved Multiplayer**):
  - Taking a colony by Mind Control now requires at least a ship of Battleship class instead of Cruiser class.
  - Updated Psilon and Bulrathi AI race variants on Impossible.
  - Antaran raiders and defenders now use Hyper Drives instead of Interphased Drives on Tutor and Easy.
- **Full Mirror, Full Mirror except home systems, and Home Systems Mirrored:** The current versions now accept saves that used older versions of these mods.

### Installation and file locations

- On Windows, macOS, and Linux, you can install Redone separately from Master of Orion II. Redone looks for supported Steam, GOG, and Heroic installs at startup. If it can't find the original game, choose its folder when prompted; Redone remembers your choice after a successful launch.
- The macOS app and separate or read-only installations now keep saves, settings, and logs in a [personal files folder](manual/overview/file-locations.md#find-your-saves-and-settings). Writable Windows and Linux installs beside the original game still use portable mode by default. If an old save doesn't appear, copy it to the new save folder; Redone doesn't move it for you.
- Redone loads `data/orion2re.cfg`, then `data/user.cfg`, then `user.cfg` in your personal files folder (or beside the executable in portable mode), skipping files that aren't there. Move custom settings from `orion2re.cfg` to `user.cfg` so release updates don't overwrite them. Use [`-print-paths` or `/print-paths` on Windows](manual/overview/file-locations.md#advanced-options) to see which folders Redone will use.
- The macOS download is now a Universal 2 ZIP. It runs on Intel Macs with macOS 10.15 or later and Apple Silicon Macs with macOS 11 or later.
- The macOS app now includes its own executable and game resources, so you can move it without keeping the separate executable or `data/` folder beside it. macOS ZIPs no longer include `__MACOSX` metadata entries.

### Development and testing

- The new `tools/smoke_test_mods.py` test starts a seeded game with each mod, saves it, and checks that it loads after restarting the game. If a check fails, the test keeps the logs and any save files.
- Added startup path checks to CI and regression tests for the macOS app and ZIP layout.
- Updated the PDF documentation validator to pypdf 7.4.2 to pick up a security fix. This doesn't affect the game or the HTML manual.

## 2.0.3

### Interface and startup

- Added project icons for game windows, Windows executables, macOS app bundles, and Linux launchers.
- Restored numeric-keypad input with Num Lock enabled. Keypad Enter now works like the main Enter key in dialogs and other controls.
- Added number-key shortcuts for choosing a banner color during race selection.
- Made fast screen fade-outs consistently follow the configured screen-fade speed, including diplomacy, council meetings, Antaran visits, and cinematics.
- Corrected strategic speed in the Ship Scan popup, including speeds for colony, outpost, and transport ships. Ship Scan and Design Dock now account for the configured Phase Shifter travel-speed multiplier.
- Startup save loading (`-load-save`, or `/load-save` on Windows) now skips the main-menu animation. If the save is unavailable, the game opens the menu without waiting on an invisible prompt.
- Added a `-seed` startup option (`/seed` on Windows) to reproduce new-game generation with the same settings, mods, and engine version. Loading a save still restores its saved random state. See [Startup options](manual/legacy-modding/configuration.md#startup-options).
- Added [opt-in compressed autosave backups](manual/user-facing-changes/interface.md#auto-backup), kept separately for each game. Old backups are not removed automatically.
- The colony industry breakdown now lists Robotic Factory output and pollution before recycling and mining bonuses.
- Spy, Agent, Telepath, and Spy Master bonuses now display as flat values; Ordnance bonuses display as percentages. These are display changes only.
- Restored yellow highlighting for the count, rather than the entire weapon label, when a tactical weapon is out of ammo or cannot fire again yet. Disabled weapons still display in red.
- Removed the crew rank from the Guardian's ship info panel.
- The configuration popup shown after loading a save now uses mod names instead of package IDs.
- The shipped configuration now opens a 1280×960 window instead of 640×480, without changing the game's internal resolution.

### Fixes

- Decoupled tactical movement, missile launch steps, beam missile kills, gyro spins, and retreat turns from animation speed, including super-fast resolution and network combat. Cosmetic explosion and teleport effects no longer advance the gameplay random seed. These changes can alter battle outcomes, including at normal speed; existing saves remain loadable, but multiplayer peers must use the updated build.
- Fixed a crash when firing beam weapons at the unshielded Antaran homeworld, caused by an invalid colony lookup in the shield-effect code. Corrected the same invalid lookup in its combat-map display.
- Fixed overlapping ship explosions repeatedly triggering destruction of the same ship, which could crash tactical combat.
- Fixed colony-slot reservations after loading saves so available colony ships can colonize without waiting for another turn.
- Fixed research help lists omitting unlocked Hyper-advanced technologies for Uncreative empires.
- Fixed race score modifiers being lost after a government upgrade.
- Restored ship reservations after loading saves so queued builds use the correct ship slots. Multiplayer hosts now receive a warning about damaged or overlapping saved ship queues; the game does not repair those queues automatically.
- Improved save, mod, and multiplayer compatibility errors to identify missing or incompatible mods, required and installed versions, load-order differences, and mismatched scripts or gameplay settings. Unsupported or incomplete save data now produces more specific explanations.
- Sound-effect stream errors now identify the sound entry, audio driver, and WAV format, and distinguish unsupported formats from audio-device failures.

### Multiplayer

- Fixed mixed 32-bit and 64-bit multiplayer battle results, which could show a false colony mind-control message after a retreat. Lobby sync status now uses the same packet size on both builds. All players must update to the new multiplayer build.
- Added a host prompt when a human player disconnects: continue with AI controlling that empire, or autosave and end the session for everyone. The autosave preserves human control of the disconnected empire; if the drop interrupts turn resolution, it saves from the start of resolution. Failed saves leave the prompt open. Set `multiplayer silent_player_drop = true;` on the host to restore automatic AI takeover without a prompt. See [Multiplayer](manual/multiplayer.md#disconnects-and-recovery).
- Lost connections now return players to the main menu with a notice instead of leaving them in an interrupted session. When the host chooses to autosave and end after a disconnect, the other players are notified and return to the menu too.
- Fixed turn synchronization when a player disconnects while orders are being collected, avoiding repeated counting of that player's orders or waiting for data that can no longer arrive.
- If only one connected player remains, the session and subsequent saves stay in multiplayer mode by default. Set `multiplayer auto_single_player_change = true;` to switch to single-player at the end of the turn instead.
- The current host stays in charge across turns as long as they remain eligible, including when a resumed game's host is not in the first player slot.
- Fixed a desync caused by sending duplicate AI boarding actions during Auto combat.
- Fixed human-to-human diplomacy so restricted farewells reach the other player and accepted surrenders transfer the empire during normal turn processing.
- Multiplayer configuration checks no longer reject a match solely because of unrelated local-only configuration schema changes. Synchronized gameplay settings are still checked, and older save identities remain supported.

### Modding and configuration

- Added the host-only `new_game.postprocess` Lua event after native map transformations. Bundled mirror mods now use it, restoring 1.50 ordering and preventing removed marooned heroes from becoming duplicate hiring candidates. Existing duplicated leaders in saves are not repaired.
- Fixed new-game Lua setup and custom galaxy generation on Online multiplayer hosts. The host runs setup and shares the resulting game state with guests.
- Added `colony lander_tech` lists for colony, outpost, and transport ships. Mods can equip newly created designs with a researched Phase Shifter and the strongest listed stealth device. Existing ships are not retrofitted, and the previous stealth flags remain supported as a fallback. See [Ships and fleets](manual/game-mechanics/ships-and-fleets.md#fleet-maintenance-and-landing-ships).
- Mods can declare [aliases for former package IDs](authoring-mods/packages-and-manifests.md#renaming-a-package). Basic, Improved, and Improved Multiplayer now use `basic`, `improved`, and `improved-mp`; `v150`, `v150i`, and `v150i-mp` still work in `enable` commands and existing saves. New saves record the canonical IDs.

### Bundled mods

These changes apply when the named mod is enabled, not to every game profile.

- **Basic:**
  - Preserve the player's End of Turn Wait setting in multiplayer, also inherited by mods based on Basic unless overridden.
  - Updated bundled help text, including multiplayer controls.
- **Improved:**
  - Updated mapmod: Revised satellite counts, planet placement, and climate-generation tables.
  - Raised the tactical flyer limit to 1,000 per side (2,000 total).
  - Updated Sakkra AI race variants on Hard and Impossible.
  - Updated bundled help text, including multiplayer controls.
- **Improved Multiplayer:**
  - Corrected race-creation text to show the multiplayer limit of -10 negative picks rather than the single-player limit of -12.
- **ICE:**
  - Increased the population freight limit from 50 to 100.
- **VDC-GM3:**
  - Hid enemy-spy counts on the Races screen.
  - Raised starting cash to 100 BC.
  - Allowed colonies to finish multiple ships, freighters, spies, or androids per turn.
  - Rebalanced galaxy generation, fighter behavior, defenses, and ship systems.
  - Cryogen now grants the Mauler Device as a fallback when none of its three late-game beam weapons are available.

### Installation and documentation

- New release and `main` game ZIPs, documentation ZIPs, and PDFs include GitHub build attestations so downloads can be verified against the publishing workflow.
- Added [guidance for forks on optional save extensions](development/save-extensions.md) that do not affect gameplay or multiplayer compatibility.

## 2.0.2

Happy 30th anniversary, MOO2!

### Interface and startup

- Added mouse-wheel scrolling for scrollable controls and selection lists. In selection dialogs, Enter confirms the item highlighted with the wheel.
- Fixed the Colonies list opening at the bottom. It starts at the top and remembers its scroll position when revisited, adjusting if the list shrinks.
- Added Home and End navigation to the Colonies and weapon selection lists. Corrected the `-` and `+` shortcuts in Colonies and in the Scrap Freighters dialog.
- Made classic display the default at the farthest zoom level in Maximum galaxies. Set `interface maximum_galaxy_display = overview;` to restore the large-map overview aids.
- Added `-game-dir` (`/game-dir` on Windows) to point the game at a separate directory of original game files without moving saves and settings. Without this option, `ORIONCD.INI` is now read only as an optional fallback path, such as a CD drive. See [File locations](manual/overview/file-locations.md).

### Fixes

- Fixed missing galaxy-map stars and empire statistics behind scout and leader popups after a GNN event when full screen GNN reports are disabled.
- Fixed a tactical combat crash when a Star Base or another unit with no drive self-destructs.
- Fixed out-of-range beam accuracy and damage calculations while preserving the Rangemaster Unit's accuracy bonus.
- Fixed Post-Warp starts granting tactical-only technologies in Strategic Combat instead of Tactical Combat. Also made technology grants handle invalid research fields safely.
- Fixed the cooldown of accepted stop-spying demands applying to the wrong player.
- Fixed colony build queues leaving gaps when consecutive entries are removed, population decline trying to remove a nonexistent population unit, and worker assignment cleanup running without an active colony.
- Fixed the nearby-system planet guarantee so galaxy generation converts a brown dwarf to a red star when it needs to place planets there.
- Made invalid or truncated saves fail without ending the session or replacing current settings. Improved handling of missing, invalid, or unwritable settings files.
- Added validation for incomplete or invalid multiplayer configuration and tactical action data. The multiplayer build marker was updated: all players must use 2.0.2 to play together. Save and network packet formats are unchanged.
- Sped up case-insensitive file lookups for installed games and reused resolved combat messages during tactical battles. Configuration discovery refreshes directory listings before restoring saves or preparing a multiplayer game.

### Modding and configuration

- Added optional `data/user.cfg`, loaded after the main configuration, for personal settings and build queue presets. Linux XDG installations can use `user.cfg` in their [user configuration directory](manual/overview/file-locations.md#configuration-and-mods).
- Configuration now runs from top to bottom: `enable` applies a package's dependencies and then the package's settings at that point. Put personal overrides after the relevant `enable`. Each package is applied once, and later independent enables now have higher package priority instead of the first enable winning. This affects Lua setup and ordinary asset collisions within the same package format. See [Configuration overrides](authoring-mods/configuration-overrides.md#package-order-and-collision-behavior).
- Corrected the `enemy_presence` and `allied_presence` metrics for custom AI production rules to count hostile players and treaty partners, respectively, without changing the built-in threat weights.
- Improved Lua's integer-only script validation, including checks for unsupported operations in compiled scripts and more accurate error locations.

### Bundled mods

These changes apply when the named mod is enabled, not to every game profile.

- **v1.50 (Basic) and Improved:**
  - Broadened the package compatibility declarations to accept older versions recorded in saves. Improved is now 26.12, and Improved multiplayer uses that version.
- **Improved:**
  - Set starting cash to 20 BC in Pre-Warp and 100 BC in Post-Warp games.
  - Allowed two buildings to be scrapped per colony per turn, with matching message text.
  - Increased the population freight limit from 50 to 100.
  - Updated Sakkra and Trilarian AI race variants on Hard and Impossible.
  - Updated mapmod: Revised star, satellite, and planet climate generation.
- **Improved Multiplayer and VDC-GM3:**
  - Apply the base gameplay package before the mirroring dependency so the mirroring settings take precedence over conflicting base settings.
- **Full Mirror and Full Mirror except home systems:**
  - Fixed stationary space monsters not being copied to the corresponding systems in mirrored sectors.
- **v1.20 and Improved:**
  - Corrected the package conflicts so neither can be enabled together with VDC-GM3.
- **VDC-GM3:**
  - Fixed Cryogen technology cleanup so the Bomber Bays and Heavy Fighter Bays combination no longer leaves Ground Batteries available alongside Powered Armor.

### Installation and documentation

- Release ZIPs now include the default `data/orion2re.cfg`, which enables v1.50 (Basic). Extracting a release over an existing installation can overwrite that file. Back up your configuration or move personal settings to `user.cfg` before upgrading. Development ZIPs still omit the main configuration.
- Added a separate 32-bit Windows 7 package (`orion2re-special-win7-win32-<tag>.zip`) alongside the existing Windows and macOS builds.
- Release builds keep game logging off by default. Use `-log` on Linux and macOS or `/log` on Windows to enable platform logging and a `game.<pid>.log` file. Debug builds still log by default.
- Windows builds, including the Windows 7 package, can now save a timestamped crash minidump in `crashes/` beside the executable if the installation is writable. This does not require logging and is disabled in AddressSanitizer builds. Dumps are not uploaded automatically.
- Added optional builds against system libraries and an FFmpeg alternative to libsmacker for playing Smacker cinematics. Bundled libraries remain the default.
- Reworked the README's download, installation, and source-build instructions, including the 1.31 patch requirement for CD installations. Updated the manual to use the current engine version where needed. PDF documentation builds now require Python 3.11.5 or newer for the updated dependencies.

### Development and testing

- Reworked strategic AI state and fleet planning, and optimized route lookups to avoid repeating calculations during a turn. Added a single-turn benchmark and a debug-only tool to record and replay turn histories for regression checks.
- Split major game modules into smaller components and removed unit-test linker workarounds. Expanded automated coverage for save formats 0 through 7, original game file lookup, the full release package matrix, and sanitizer builds on macOS and Windows.
- CI now checks Windows crash dump capture and archives matching executables and PDB symbols for all Windows release builds for up to 90 days. The symbol archives are not part of the player downloads.

## 2.0.1

### Interface and startup

- Added settings for the initial window size and starting in fullscreen mode.
- Added startup options to choose a configuration file, skip the intro, or load a saved-game slot directly.
- Disabled the thank-you dialog on normal exit by default, with an option to restore it; error messages still appear.
- Added an option to put serious Turn Summary messages, such as starvation and lost colonies, before routine reports without hiding any messages.
- Added a classic display option for Maximum galaxies at the farthest zoom level, restoring star names, normal star artwork, black-hole animation, and manual influence-overlay controls.
- Updated Tech Review ordering, including the placement of Galactic Currency Exchange and several ship systems.

### Fixes

- Fixed colony-ship and outpost-ship dispatch controls on the Planets screen, including button click areas and selecting the available ship type.
- Fixed recalling ships from the Planets screen so recall affects the dispatched ship rather than an idle alternative, and arrival estimates update immediately.
- Fixed Planets-screen ship icons and click areas after scrolling, sorting, or filtering, including when no idle colony or outpost ships remain.
- Fixed combat-screen crashes and invalid displays when no ship is selected, including shield arcs, movement highlights, status panels, and ship details.
- Fixed retreat animations when a ship is immobilized or captured while turning to escape.
- Made multiplayer combat messages safer when they refer to a ship or player that is no longer valid.
- Fixed ground-combat handling when one side runs out of troops, and corrected surviving-troop graphics when combat is fast-forwarded.
- Fixed fleet movement orders at the ship limit and strategic-combat target selection in very large battles.
- Fixed AI interception checks for ships already in transit.
- Fixed AI colonies considering lower-tier orbital defenses when a Star Fortress is already present.
- Prevented industrial accidents and other non-player attacks from writing into the wrong war-loss records.
- Fixed planet names in GNN reports for industrial accidents, mineral depletion, and new mineral deposits.
- Fixed the star system shown in leader-offer popups and safely handled empires without a capital.
- Fixed galaxy-map positioning when zooming all the way out or centering the view near map edges.
- Made Antaran and monster spawn positions independent of the player's map zoom, keeping subsequent random outcomes consistent too.
- Fixed corrupted colors and lingering popup frames after cinematics.
- Restored normal timing for timed dialogs even when their background animation is inactive.
- Safely recovered invalid remembered player counts when opening New Game or importing setup preferences from a save.
- Fixed a crash when formatting fractional colony values.
- Improved reliability when reading game and save data, drawing animations, opening research and leader screens, calculating scores, and running Lua mods, especially on platforms with stricter memory requirements.
- Fixed refreshing mod graphics, text, fonts, and sound effects when loading saves, reloading configuration, or returning to the main menu, so resources from the previous setup are not left behind.
- Corrected localized ship-scrapping prompts when base text overrides are active.

### Modding and configuration

- Added plain-text JSON5 replacements for individual game strings, so mods can change supported messages and labels without editing whole binary resources; see [JSON5 string overrides](authoring-mods/string-overrides.md).
- Made text replacements from multiple mods combine by string ID while respecting mod priority and complete resource replacements.
- Preserved original character and message-control bytes in text replacements, including localized strings and event messages.
- Expanded each customizable Tech Review category to 256 entries, giving mods more room to organize technologies.
- Added separate structural-hit-point settings for stationary Crystals, Hydras, and Dragons and for event Crystals and Dragons, while retaining the shared settings.
- Added an optional Displacement Device defense against Stellar Converter shots; it is off by default.
- Added a configurable Phase Shifter travel-speed multiplier; normal travel speed remains the default and combat speed is unchanged.
- Added a configurable galaxy-wide satellite-trimming threshold for maps with up to 72 stars, including an option to disable trimming; gas giants now count alongside planets and asteroid belts, matching 1.50.
- Renamed the leader-offer setting `leaders reject_declined_offers` to `leaders rejected_offer_keeps_timer`; existing configurations using the old name must be updated.
- Renamed the weapon firing-arc value `rear` to `back` and clarified the difference between firing directions and arc cost/space categories; mod configurations using `rear` must be updated.

### Bundled mods

These changes apply when the named mod is enabled, not to every game profile.

- **v1.50 (Basic):**
  - Disables VSync and uses faster screen fades
  - Now puts serious turn reports first.
  - Leaves history graphs unsmoothed.
  - Ship Design's Design button now preserves the chosen shield and computer, while Clear updates them to the best available models.
  - Now selects classic Maximum-galaxy display and zoom behavior, also inherited by mods based on Basic unless overridden.
  - Set the earliest comet, supernova, and time-space-anomaly events to turn 150.
  - Converted the bundled English text replacements to editable JSON5 files and refreshed event, interface, and help wording.
  - Updated bundled galaxy-size and enemy-presence filter help text.
- **Improved:**
  - Revised Elerian and Trilarian AI race choices on Impossible difficulty.
  - Delayed the earliest Antaran attacks to turn 150 in Pre-Warp games and turn 120 in Average-start games, and reduced attack frequency.
  - Maximum galaxies now use 90 stars; disabled satellite trimming on smaller maps and revised climate-generation chances in young and average-age galaxies.
  - Aquatic races now treat Tundra as Swamp rather than Terran, with matching help text.
  - Increased stationary Dragon structure to 600 and event Dragon structure to 3,000, and removed their Class I shields.
  - Adjusted the Colony Tech Review order for Recyclotron and Robotic Factory.
  - Updated bundled galaxy-size and enemy-presence filter help text, and refreshed race-creation wording.
- **ICE:**
  - Removed custom main-menu version-label placement to use the shared layout.
- **Mirror:**
  - Shortened the displayed name of Only Home Systems Mirrored to Home Systems Mirrored; its behavior is unchanged.
- **noreport:**
  - Removed the standalone No Diplomacy Reports mod; the Improved-multiplayer and VDC-GM3 mods retain that restriction in their own settings, while single-player Improved leaves reports available.

### Installation and documentation

- The game now finds its files relative to the executable on all platforms, so launching from a shortcut or another working directory uses the correct installation.
- Added Linux system-wide installation support and optional per-user locations for saves, settings, mods, and logs; portable installations remain supported and files are not moved automatically. See [File locations](manual/overview/file-locations.md).
- Improved missing-original-game-data errors to identify the required file and the directories searched.
- Added automated Windows and macOS game packages, plus offline HTML documentation and a standalone PDF, to development downloads and published releases.
- Update packages leave the user's configuration file intact, and release filenames identify the version they contain.
- Normal release builds no longer create diagnostic log files during ordinary play.

## 2.0.0

- Initial official release and the starting point for this changelog. See [Orion2 Redone highlights](manual/overview/highlights.md) for a general overview of the project.
