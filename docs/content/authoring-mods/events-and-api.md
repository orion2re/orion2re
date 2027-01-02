# Authoring Mods: Events and API Reference

This page lists the Lua API version 1 behavior implemented by Orion2 Redone. Unknown event, rule, and service names fail during package activation. Event payloads and rule contexts are immutable even when the current lifecycle permits mutation through ordinary `game` objects.

## Registration and ordering

Register behavior only from `main.lua` or a module loaded by it:

```lua
events.on("planet.generated", function(event)
    local planet = game.planets:get(event.planet_id)
    -- Validated planet operations are available in this lifecycle.
end)
```

Packages set up from lowest to highest package priority. Callbacks dispatch in that package setup order, followed by source registration order within each package. Later callbacks observe successful writes made by earlier callbacks.

The same `events.on` API is used in single-player and multiplayer. The native publisher decides when an event fires. Host events run on the peer responsible for the gameplay operation; other peers receive the resulting state rather than replaying its callbacks. Client events run on the relevant local instance, which can also be the host's own client.

## Events

| Event | Immutable payload | Mutation and execution |
| --- | --- | --- |
| `game.initialized` | Empty | May initialize `storage` and use permitted live game operations. Currently dispatched during network setup only, not for a new single-player game. |
| `game.loaded` | Empty | Read-only. Rebuild transient Lua caches; do not change game state, storage, prototypes, registrations, services, or exports. |
| `game.configuration_changed` | `reason`, `changes`, `changed_groups` | Storage migration/configuration lifecycle. See [persistence](persistence.md). |
| `new_game.technology_setup` | `setup_sequence` | May change supported global technology source state before player technology assignment. Not run when loading a save. |
| `new_game.player_setup` | `player_id` | May change supported initial player technology state. Runs once per player. Not run on load. |
| `new_game.home_system_generated` | `player_id`, `system_id` | May change supported staged home-system planet state. Not run on load. |
| `new_game.postprocess` | Empty | May transform staged galaxy topology after native map transformations and generated-planet events. Runs once on the setup host, before the initial save. Not run on load. |
| `planet.generated` | `planet_id` | May change supported staged planet fields. Runs once per generated planet and is not rerun on load. |
| `research.completed` | `player_id`, `field_id` | Runs on the gameplay host after an RP breakthrough grants a field or advances a hyper-tech level. May use supported mutable game operations and write to `storage`. |
| `ship.destroyed` | `destroyed_ship`, optional `killer`, `phase`, `sequence`, `local_only` | Tactical combat only. In single-player, supports mutable game operations as before. In multiplayer, runs as a local notification on each participating peer simulating the battle. |

For `research.completed`, `field_id` is the canonical string used by `game.technology.fields:get(field_id)`. The player already has the newly researched technology when the callback runs. The event is per breakthrough, not per application, and does not fire for trade, spying, conquest, Serendipity, or snapshot installation.

`destroyed_ship` is an immutable historical record with `id`, `owner`, `cost`, `cause`, and `name`. `killer`, when present, is a live ship proxy. The record remains usable even though the destroyed entity no longer exists.

For `ship.destroyed`, `local_only` is `true` in network games. A local handler can inspect the event and game state, but cannot change synchronized game objects or use `storage`, `game.rng`, or cross-mod exports. The same death can be observed on both battle participants, and `sequence` is local to the process, not a network event ID. Peers that only install battle results do not receive the notification. Mods that award research or write persistent history in this handler should skip that work when `event.local_only` is true. Do not use local callback data to drive later authoritative gameplay.

For `game.configuration_changed`, `reason` is `package_version_changed` or `configuration_reloaded`. `changes` is an ordered sequence whose records contain `package_id`, `old_package_version`, `new_package_version`, and, for Lua packages, `old_storage_version` and `new_storage_version`. `changed_groups` lists changed configuration groups for a reload.

## Rules

Rule modifiers receive an immutable context and the current value, and must return a replacement integer:

```lua
rules.modify("population.growth", function(context, growth)
    if context.climate == defines.climate.gaia then
        return growth * 120 // 100
    end
    return growth
end)
```

Rules compose as:

```text
native base -> package A -> package B -> validated final value
```

Rule callbacks cannot mutate game state or storage.

### `population.growth`

Context fields are:

```text
colony_id
planet_id
owner_id
race_id
race_population
total_population
population_limit
climate
housing
population_boom
plague
```

The result must fit a signed 16-bit integer. In multiplayer, this rule runs only during the elected gameplay host's authoritative strategic turn; clients receive the resulting state.

### `combat.beam_damage`

Context fields are:

```text
attacker_player_id
target_player_id
weapon_id
beam_ordinal
beam_count
```

The result must be an integer from 0 through 32767. It modifies successful strategic beam damage after native weapon and attacker bonuses and before target defenses. Current network games reject this rule.

## Exclusive service

API version 1 supports exclusive services. At most one enabled package can provide each service:

```lua
services.register("galaxy_generator", 1, function()
    -- Inspect or transform the generated candidate through game objects.
end)
```

The callback takes no arguments. It runs after initial native galaxy construction, before configured map transformations and generated-planet events, and can use the topology operations listed below. Only one active package may register the service. The engine validates and atomically installs the completed candidate; callback or topology validation failure discards it, although completed RNG draws remain consumed. The service is not invoked when loading a save.

In multiplayer, the host runs the provider and clients install the authoritative result.

### `research_choices` (version 1)

```lua
services.register("research_choices", 1, function(context)
    local player = game.players:get(context.player_id)
    if player:has_trait("creative") or context.field_status ~= "completed" then return nil end
    local field = game.technology.fields:get(context.field_id)
    local choices = {}
    for _, app in ipairs(field.applications:all()) do
        if player.technologies:is_available(app.id) then
            choices[#choices + 1] = { kind = "research_application", application_id = app.id }
        end
    end
    return { choices = choices }
end)
```

The immutable context contains `player_id`, canonical `field_id`, and `field_status` (`open` or `completed`). The engine asks about ordinary fields for active human players. Return `nil` to keep the native choices or `{ choices = {} }` to hide them. Choices use canonical application IDs. The engine rejects duplicates, unavailable applications, and applications from another field.

- `native` retains a vanilla choice in an open field.
- `research_application` spends research on one application without closing the field or advancing the branch. An optional positive integer `base_cost` replaces the normal field cost; ordinary breakthrough and RP-retention rules still apply.
- `advance_field` is a free action for an open field when the result has `progression = "manual"`. Manual fields stay open until that action is selected. The action does not grant technology or fire `research.completed`.

Both native picker views use the same provider. The category popup includes actionable completed fields and still hides future research under `treeless`. In multiplayer each picker evaluates its local choices, and the host validates selections independently against authoritative state. A stale selection can be ignored. Only **Advance to next field** requires a separate action in the turn orders; choices and prices are not synchronized separately.

Providers must return the same result for the same game state. They can read game objects but cannot change game state or use persistent storage, the shared RNG, or cross-mod exports. Saves keep only the usual selected field, application, and accumulated RP. Choices and prices are reevaluated, not locked at selection; an older save's stored quote is not reused. If a choice is no longer offered, it cannot complete and banked RP is retained.

## New-game postprocessing

```lua
events.on("new_game.postprocess", function(event)
    -- Transform the completed galaxy after configured native transformations.
end)
```

This late hook runs after native transformations (including removal of marooned heroes) and home-system and generated-planet callbacks. Unlike the exclusive generator service, multiple packages may register callbacks; normal package and registration ordering applies. All callbacks share one disposable galaxy candidate. After all callbacks succeed, the engine validates, compacts, and atomically installs it, applies `map starting_reveal_radius` to the final star positions, and recalculates colony state before the initial save. The reveal pass adds to the existing `visited` flags. Failure discards the candidate, but does not undo RNG draws or Lua storage writes. In multiplayer only the setup host runs it; guests receive the resulting state.

Use this hook for legacy `newgame_postprocessor_script` behavior such as map mirroring. Both `galaxy_generator` and `new_game.postprocess` permit the topology operations below. Handles into either candidate expire when it is installed or discarded.

## `game` collections and objects

Most collections provide `get(id)` and `all()`. `all()` is a deterministic one-based sequence. Mutating properties and methods remain subject to lifecycle permissions even when listed here.

### Players

`game.players:get(id)` and `game.players:all()` return player proxies with:

| Member | Meaning |
| --- | --- |
| `kind`, `id`, `valid` | Stable identity and validity. |
| `is_human`, `government` | Read-only player properties. |
| `race_name`, `race_id`, `ruler` | Race name, numeric race ID, and ruler name. Names are UTF-8. |
| `spy_count(target_player)` | Number of this player's spies targeting the supplied player object, excluding the packed mission bits. |
| `freighted_pop` | Read-only sequence of settlers being transported. |
| `home_planet`, `home_system` | Stable related objects, or nil when absent. |
| `technologies` | Player technology interface. |
| `has_trait(id)` | Test a built-in or custom trait. |
| `add_research(amount)` | Add research when the current mutable lifecycle permits it. |
| `set_home_planet(planet)` | Galaxy-topology operation requiring an owned colony. |

`player.freighted_pop` is a snapshot in freight order. Each entry has `source_colony_id`, `source_colony`, `destination_planet`, `race_id`, `eta`, and `job` (0 farmer, 1 worker, 2 scientist). The source fields are `nil` once the settler has left its source. Missing related objects return `nil`.

These are simulation queries, not reports filtered by the local player's intelligence. Changing the local viewer does not change the results.

`player.technologies` provides:

```text
status(application_id)
is_available(application_id)
is_researched(application_id)
field_of(application_id)
alternatives(field_id)
set_available(application_id, available)
set_status(application_id, status)
replace_available(removed_id, first_id, second_id, choose_first)
set_field_application(field_id, application_id)
```

Mutation requires a compatible mutable lifecycle. `replace_available` is restricted to `new_game.player_setup`. Canonical string IDs and `defines.technology_status` replace raw status bytes and table positions.

### Ships

`game.ships:get(id)` and `game.ships:all()` return live proxies with these read-only properties:

| Members | Meaning |
| --- | --- |
| `kind`, `id`, `valid`, `owner`, `owner_id` | Identity and owner. `owner` is `nil` for non-player ships. |
| `status`, `mission`, `just_built` | Native status and mission numbers, plus a Boolean construction flag. |
| `system`, `destination`, `x`, `y` | Current system, destination system, and map coordinates. |
| `turns_left`, `travelling_speed`, `uses_jumpgate` | Remaining turns, travel speed, and Boolean jump-gate route flag. |
| `crew_quality`, `crew_experience`, `leader` | Crew level, experience points, and the assigned ship leader or `nil`. |
| `shield_damage_percent`, `drive_damage_percent`, `computer_damage`, `armor_damage`, `structural_damage` | Strategic damage values. Only the first two are percentages. |
| `design`, `damaged_specials` | Live design and a read-only snapshot of damage by special ID. |

Use `defines.ship_status.at_star`, `.departing`, or `.in_transit` to distinguish movement states. A stationary ship's destination is its current system. A departing ship still has an origin system when its coordinates match one. In transit, `system` is `nil`. Destinations outside the galaxy, including the Antares portal, return `nil`. Other named statuses include `refitting`, `building`, `retreating`, and `antaran`. Destroyed and scrap-pending ships are not live objects.

`ship.design` expires with its ship. It exposes `kind`, `valid`, `name`, `size`, `ship_type`, `picture`, `previous_owner_id`, `cost`, `date_of_design`, `speed`, `combat_speed`, `shield_type`, `ftl_type`, `computer_type`, `armor_type`, `specials`, and `weapons`.

- `design.specials[id]` and `ship.damaged_specials[id]` are separate Boolean lookups using `defines.ship_special` IDs. ID zero is not equipment. Read `ship.uses_jumpgate` separately.
- `design.weapons` contains all eight slots in order, including empty ones. Each has `type`, `count`, `current_count`, `firing_arc`, `modifications`, and `ammo`. The slots and special flags are read-only snapshots; fetch them again for updated values.

`set_system(system)` and `delete()` are structural galaxy-topology operations. `game.ships:copy(source, system)` creates a candidate generated ship during galaxy generation or postprocessing.

### Colonies

`game.colonies:get(id)` and `game.colonies:all()` return colonies whose planets link back to them. `planet.colony` is `nil` for an uncolonized planet. The following fields are read-only:

```text
kind, id, valid, planet, owner, is_outpost, population, morale, pollution
food2_per_farmer, industry_per_worker, research_per_scientist
industry, industry_upkeep, production_spent, auto_building, bought_outright, occupation_points
```

`food2_per_farmer` counts half-units of food. Production fields report cached values; reading them does not run a colony calculation.

### Planets

`game.planets:get(id)` and `game.planets:all()` return proxies with:

```text
kind, id, valid
system, colony, orbit, planet_type
size, gravity, climate, minerals, special
```

Validated assignment to `size`, `gravity`, `climate`, and `minerals` is available in planet-mutable generation lifecycles. Use `set_special(value)` for specials. `set_orbit(system, orbit)` and `delete()` are structural galaxy-topology operations. `game.planets:copy(source, system, orbit)` creates an uncolonized candidate planet during galaxy generation or postprocessing.

### Systems

`game.systems:get(id)` and `game.systems:all()` return proxies with:

```text
kind, id, valid
name, x, y, spectral_class, special, size, picture
visited, sg_mask, jg_mask, in_nebula
wormhole, planets
```

During `galaxy_generator` or `new_game.postprocess`, you can assign `x`, `y`, `special`, and the following fields:

- `name`: a UTF-8 string of 1–14 printable CP850 characters. Invalid names are rejected, not truncated.
- `spectral_class`: the star color, an integer from `defines.star_class`. See [the yellow home systems example](lua-modding.md#mark-home-systems-with-yellow-stars).
- `size`: an integer from 0 (small) through 2 (large). The galaxy map ignores size for black holes.
- `picture`: an integer from 0 to 2. The game saves this value, but the galaxy map renderer currently ignores it.
- `visited`, `sg_mask` (stargates) and `jg_mask` (jump gates): player masks from 0 to 255. Bit `1 << player.id` represents that player. Gate masks are cached; colony recalculation can replace them from buildings. Setting a bit does not construct a gate.

`size` and `picture` are generated independently and do not change when you assign `spectral_class`.

`in_nebula` is a read-only Boolean from the last native nebula calculation. Moving a star or nebula does not refresh it mid-callback.

`system.planets:all()` returns planets in orbit order. Use `set_wormhole(system_or_nil)` for reciprocal links and `delete()` for an eligible non-home system. `game.systems:copy(source)` creates a candidate system.

`game.map_width` and `game.map_height` are read-only map bounds.

### Global technology

`game.technology` contains `applications`, `fields`, and `known_fields` collections. Application and field collections provide `get(id)` and `all()`. `known_fields:all()` returns the six configured new-game grant slots in order, regardless of the selected starting tech level; `known_fields:get(slot)` looks up a slot by its one-based position.

When migrating a mod, use `known_fields` in both CFG (`technology known_fields`) and Lua (`game.technology.known_fields`). This does not change `technology starting_techfield`, which configures research branch roots.

Applications expose `id` and `field`. Fields expose `id`, `cost`, `previous`, `next`, and ordered `applications`. During `new_game.technology_setup`, assign `application.field`, `field.previous`, or `field.next` to change the source graph. The engine validates membership, capacity, reciprocal links, branch coverage, cycles, and required starting fields after all callbacks.

### Leaders and nebulas

`game.leaders:get(id)` and `game.leaders:all()` return proxies with `kind`, `id`, `valid`, `name`, `title`, `type`, `status`, `xp`, `level`, `picture`, `eta_or_turns_unhired`, `owner`, `ship`, and `system`. Compare `type` with `defines.leader_type.ship` or `.colony`. The timer counts down for assigned leaders in transit and up for leaders offered for hire.

`owner` is a player for hired leaders, not the recipient of a hiring offer. `ship` is the assigned ship; `system` is the system of an assigned administrator or marooned leader. Missing or inconsistent assignments return `nil`. `game.leaders:copy(source, unused_target, system)` places a copied marooned leader during `galaxy_generator` or `new_game.postprocess`.

`game.nebulas:get(id)` and `game.nebulas:all()` return proxies with `kind`, `id`, `valid`, `x`, `y`, and `type`. During `galaxy_generator` or `new_game.postprocess`, `x`, `y`, and `type` are writable, `delete()` removes a candidate nebula, and `game.nebulas:create(x, y, type)` creates one.

## Capability and lifetime rules

- Event payloads and rule contexts reject assignment.
- A mutable event permits only operations implemented for its current native owner.
- Rule callbacks are read-only regardless of the ordinary object's wider API.
- Topology creation, deletion, movement, and link changes are restricted to `galaxy_generator` and `new_game.postprocess`.
- Setup technology mutations are restricted to `new_game.technology_setup`.
- Handles from a disposable galaxy candidate expire when that candidate is installed or discarded.
- Stored player references remain stable; stored ship references use a slot and generation so reuse expires old references.
- Unknown properties and operations fail rather than exposing native data accidentally.