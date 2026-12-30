# Game-state refactor cleanup

The current finish line is to delete `game::current_game` and
`game::current_state` after migrating their production and test callers. The
driver will own one `game::s_game` and pass it or its world to callers. Do not
replace either singleton with an ambient binding. `game::current_session` and
`game::current_combat` are outside this removal. The inventory and individual
batch receipts below record migration history, not completion of this goal.

## Behavior-preserving callback and binding cleanup

The C01–C05 queue below records the earlier callback cleanup. The remaining
state/world propagation now feeds the singleton removal described above.

Baseline: `53f223dc` (branch audit against `471ef282`). This queue supersedes
any earlier recommendation to leave a temporary gameplay callback or ambient
binding. Preserve the original rules: no new gameplay, RNG reordering,
broader prediction rollback, layout changes, or reinterpretation of legacy
indices. Pass the existing world or arena to converted callers. Leave a
genuinely unconverted path explicitly live rather than presenting it as a
detached implementation. Keep named legacy data, operation results, and actual
human decisions; do not introduce substitute state for rules or UI scratch.

**One game state, one world during the transition.** The live game always has
one authoritative world, `game::current_state`. An unconverted live caller
passes that existing singleton directly when calling a converted function.
A converted caller forwards the world it received rather than looking up the
singleton again. Passing state explicitly changes how callers access the same
world, not how many worlds the game runs. Do not introduce a second live world,
an active-world selector, or an adapter just to bridge the two call styles.

**Technical callbacks are forbidden as migration adapters.** Do not add or
retain function pointers, type-erased callables, callback bundles, or injected
services to bridge partially migrated gameplay or presentation code. Migrate
the callers together and pass the existing world, arena, and operation inputs
explicitly; call the real rules or dialogs directly. Do not add an identity
check to choose a second gameplay or service path for a supplied world.
Keep existing presentation and network work at its real operation checkpoints,
not behind a world-address test. Do not rebind the singleton. This does not
remove actual player decisions, external events, or ownership checks for save,
network, and Lua transactions.

The alternate native campaign initializer, detached whole-turn driver, and
detached battle-search runner were removed together with their dedicated tests.
This does not remove normal setup, turns, battle search, or transactional
save/Lua paths. Explicit rule parameters still forward the one world and let
tests exercise individual rules.

The first single-world cleanup also removes address-gated order prompts,
tactical loading and cloak checkpoints, bootstrap and economy service calls,
and duplicate research and invasion seed paths. It keeps codec operations free
of network servicing without testing the world's address. Turn, colony and
invasion icon refreshes check the actual icon-cache arena at the refresh
boundary rather than selecting a world by address. All 19 focused and 135
sanitizer targets passed; all 2,000 reference turns matched, and a fresh seeded
game initialized and completed its first turn with dummy audio/video.
[Local receipt](out/oracle-validation/single-world-icon-final-nyuohf1u/).

This does not close the repository-wide unwind. Remaining address-selected
paths include generation and encounter setup, strategic combat and aftermath,
officer administration, and ship creation/design. Resolve each at its actual
operation boundary rather than moving presentation into staged or rule-only
paths. Keep Lua/save ownership and rollback checks; do not change live rules
for a fixture.

- [x] **C01 — Direct rule calls.** Remove Antaran/event spawn callbacks and
      the retarget callbacks in flyer retirement, landing, merging, beam
      accounting, and retreat completion. Exercise allocation failure,
      pursuit cleanup, slot order, and the live callers.
- [x] **C02 — Explicit encounter, generation, and UI ownership.** Keep only
      the census, generation inputs, and screen-owned drafts actually used. Separate
      bombardment rules from colony presentation; remove the detached turn's
      rule-injection and mutable checkpoint seams. Preserve council decisions.
      - [x] Pass the existing conversation draft through the diplomacy screen
            handlers; remove `s_conversation_scope` and its active pointer.
      - [x] Remove `s_search_binding` and `s_scoped_combat_selection`. Keep
            single-player search local, let the network session own the
            multiplayer search and received combat data, and pass the records
            through selection, settlement, and packet callers.
      - [x] Unpack `s_combfind_star_has_player` in live combat presence.
            Replace the raw player-array copy and `sizeof`-based packet lengths
            with an explicit 11-byte record codec and one trailing nonplayer
            byte. Test literal legacy bytes; leave the handshake unchanged.
      - [x] Remove `s_map_generation_scope`. Pass the companion-star roll
            through live homeworld and layout callers, leaving standalone and
            detached fallbacks unchanged. Supply prepared names to the Lua
            generator and postprocess invocation explicitly. Candidate-world
            rebinding is separate work under C04.
      - [x] Call live or strategic bombardment directly and retain the live
            presentation checkpoints. Detached turns use the native strategic
            resolver and reject tactical mode before mutation. Remove the
            mutable council checkpoint while preserving council decisions.
- [x] **C03 — Tactical execution.** Convert production blast, destruction,
      projectile impacts, final fire, opening flight, defensive fire, motion,
      black holes, and round callers together with their rules. Remove the
      callback bundles and rule adapters named in the audit. Preserve the live
      prediction probe's partial restoration and timing, and verify full
      battle-state and RNG parity, not just callback order.
      - [x] Remove `s_impact_prediction`: the live probe still advances actual
            flyers at the old checkpoints and restores only the same four
            direct-flyer fields. Its approach record is not rolled back.
      - [x] Remove `s_ship_destruction_effects` and the unused supplied-arena
            destruction entry point. The live caller keeps its original blast
            and notification checkpoints without rule injection.
      - [x] Share spherical range, flyer damage and per-ship hits through
            explicit world and arena inputs. Keep configured eligibility
            separate from the loaded asset's explosive falloff.
      - [x] Share spherical target collection and resolve chained blast
            deaths in a supplied arena using explicit animation widths.
            The live caller still captures targets before animation, queues
            indicators, and sweeps deaths before the source is removed.
            This is a blast rule, not a complete detached round.
      - [x] Remove `s_live_motion_effects` and `s_defensive_fire_effects`.
            The unconverted work is explicitly live, with the same movement,
            impact and firing calls. Motion hooks only time or draw frames.
      - [x] Remove `clear_trace` and the write-only `ken_trace`; nebula state
            remains an ordinary damage input.
      - [x] Remove the travel, unit-impact, and ordnance-volley callback
            bundles. Call live impact and final fire directly; supplied
            arrivals handle ordinary ship ordnance and fighter sorties with
            beam point defense. Planet, shuttle, non-fighter flyer-on-flyer,
            and special final-fire paths still need their live rules.
      - [x] Remove the tactical round action adapter and black-hole destruction
            callback. The live round calls the original pass, winner, plasma,
            collapse, and maintenance checkpoints directly. Collapse still
            collects all simultaneous deaths before destroying any ship.
      - [x] Remove the pending retreat execution callback. Evaluate and cancel
            blocked retreats per ship in the supplied arena. Execute live
            retreats directly in slot order, keeping the network wait before
            the active ship changes and the eligibility recheck after rotation.
      - [x] Remove the final-fire rule callback. Keep the shared slot-mask
            rules and use direct live fire or supplied beam point defense.
      - [x] Run the tactical regressions that compare state and RNG for the
            affected operations: movement and prediction, firing and impacts,
            chained destruction, retreat, and round checkpoints.
      - [x] Compare two complete live tactical runs against `53f223dc` using
            the same two-on-two AI fleet fixture with regular side turns and
            strict ship initiative. Both battles ran through deployment, two
            rounds with missile launches, and aftermath. The tactical state
            traces (including RNG at deployment and after each round) and the
            resulting keyed saves matched byte for byte in each mode. This
            comparison covers those battles, not every tactical configuration
            or live two-peer play. The probe was limited to isolated debug
            source copies. [Receipt](out/oracle-validation/c03-live-tactical-klp3b43w/run-ag8m61hy/results.json)
- [x] **C04 — Runtime and publication.** Remove staged Lua world/identity
      rebinding by giving the real consumers explicit ownership; stage snapshot
      receive before publishing. Keep atomicity, stale-handle checks, existing
      codecs and handshake.
      - [x] Read difficulty, combat mode, stardate and Xenon availability from
            the supplied world for research and tech grants. Keep the research
            catalog and ship-design offset as explicit inputs.
      - [x] Decode native snapshots into an isolated world and stage the
            baseline bytes. Prepare ordinary Lua snapshot data before publishing
            the native world; a rejected receipt leaves the live roster and
            baseline intact.
      - [x] Pass the staged map through home-system and planet-generation
            events and synchronous exports. Remove the ambient planet pointer
            and star-table swap for those events.
      - [x] Use the draft's ship generation array directly, and pass the
            generator's ship-world epoch through Lua invocation and exports.
            Detached construction and Loknar rewards update the supplied
            world's ship generations without a temporary binding.
      - [x] Run native finalization and its Lua home-system and planet events
            on the draft without installing it as the live world. Those events
            still share RNG state with each other, and their seed changes are
            still discarded before new-game postprocess.
      - [x] Compact and validate the structural galaxy draft and refresh its
            geometry without installing it as the live world.
      - [x] Remove the whole-world and topology bindings for structural Lua
            generation and postprocess. Pass the draft world and its identity
            through the Lua invocation and synchronous exports. A rejected
            draft leaves live identities intact; its handles cannot retarget
            to a retry.
      - [x] Restore saved-game network Lua storage, migrations, and lifecycle
            events against the decoded candidate. Publish after validation,
            then refresh resources. Remove the native rollback guard without
            changing the codec or local save/load path.
- [x] **C05 — Verification.** Check the production callers against the
      committed baseline; run focused and full sanitizer tests and all 20
      pinned strategic replays with dummy drivers. Document what is verified
      and distinguish tactical parity from the strategic oracle.
      C01 plus the conversation and live probe changes: 12 focused and all
      135 macOS ASan/UBSan targets passed. All 2,000 pinned strategic turns
      matched with unchanged reference digests. Receipt and exact source diff:
      `out/oracle-validation/direct-cleanup-22fedisu/`.
      Combined checkpoint (including direct live motion, defense, and
      destruction): 14 focused and all 135 macOS ASan/UBSan targets passed,
      and all 2,000 pinned strategic turns matched with unchanged digests.
      Receipt and exact source diff: `out/oracle-validation/direct-live-motion-woloe7zc/`.
      This does not establish original-executable or full tactical parity.
      Encounter ownership and census codec: 11 focused and all 135 macOS
      ASan/UBSan targets passed, including literal legacy wire bytes and
      packet destination handling. All 2,000 pinned strategic turns matched
      with unchanged digests. No live two-peer combat run was performed.
      Receipt and exact source diff: `out/oracle-validation/explicit-presence-codec-adbwbiyd/`.
      Explicit map generation: 9 focused and all 135 macOS ASan/UBSan
      targets passed. Four fresh campaigns matched their pre-change turn-zero
      and turn-one saves except for the clock-derived default network-name
      digit. All 2,000 pinned strategic turns matched with unchanged digests.
      Receipt and exact source diff: `out/oracle-validation/explicit-map-generation-4g2sg9il/`.
      Direct colony and detached-turn rules: 9 focused and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns matched with
      unchanged digests. Tests use real strategic bombardment and encounter
      resolution. Receipt and exact source diff:
      `out/oracle-validation/direct-colony-rules-evhiymlq/`.
      Direct projectile rules: 12 focused and all 135 macOS ASan/UBSan
      targets passed. The tactical tests exercise actual fighter interception,
      enveloping damage, and live/supplied launch-to-impact parity. All 2,000
      pinned strategic turns matched with unchanged digests. Receipt and exact
      source diff: `out/oracle-validation/direct-projectile-rules-0ert65i5/`.
      Direct tactical round: 12 focused and all 135 macOS ASan/UBSan targets
      passed. The production-round regression covers Antaran-first ordering,
      Time Warp maintenance, collapse timing, and bookkeeping after an
      early win. All 2,000 pinned strategic turns matched with unchanged
      digests. Receipt and exact source diff:
      `out/oracle-validation/direct-tactical-round-l536tbkz/`.
      Spherical arena damage: 12 focused and all 135 macOS ASan/UBSan
      targets passed. The tactical regression covers supplied-world RNG,
      missile eligibility versus explosive falloff, torpedo exclusion, and
      ship damage without modifying the live arena. All 2,000 pinned strategic
      turns matched with unchanged digests. Receipt and exact source diff:
      `out/oracle-validation/spherical-arena-damage-tyjxphz1/`.
      Supplied blast execution: 12 focused and all 135 macOS ASan/UBSan
      targets passed. The chained-blast regression verifies mutual shield
      damage before source removal, the re-entry guard, stasis exclusion,
      and the supplied RNG sequence. All 2,000 pinned strategic turns
      matched with unchanged digests. Receipt and exact source diff:
      `out/oracle-validation/supplied-blast-3o5vzo3h/`.
      Direct tactical retreats: 12 focused and all 135 macOS ASan/UBSan
      targets passed. Tests cover pass and owner gating, blocked retreat
      cancellation, and live rotation and defensive-fire RNG before departure.
      All 2,000 pinned strategic turns matched with unchanged digests.
      Receipt and exact source diff:
      `out/oracle-validation/direct-tactical-retreat-pfhjw2wk/`.
      World-owned research and grant rules: 12 focused and all 135 macOS
      ASan/UBSan targets passed, including detached research catalogs and
      world-specific grant effects. All 2,000 pinned strategic turns matched
      with unchanged digests. Receipt and exact source diff:
      `out/oracle-validation/world-research-rules-555qvp_e/`.
      Staged native snapshot receive: 10 focused and all 135 macOS ASan/UBSan
      targets passed. Full and differential rejection preserve the native roster
      and baseline; the regular Lua receive test observes publication between
      prepare and commit. All 2,000 pinned strategic turns matched with unchanged
      digests. No live two-peer run was performed. Receipt and exact source diff:
      `out/oracle-validation/staged-native-snapshot-80mhy812/`.
      Explicit Lua map callbacks: 11 focused and all 135 macOS ASan/UBSan
      targets passed. Tests verify that home-system edits stay in the candidate
      and are visible to the following planet event. All 2,000 pinned strategic
      turns matched with unchanged digests. Receipt and exact source diff:
      `out/oracle-validation/explicit-lua-map-bkd97hum/`.
      Direct final fire and ship identity: 12 focused and all 135 macOS
      ASan/UBSan targets passed, including final-fire masking, galaxy rejection
      and ship-handle expiry and restoration. All 2,000 pinned strategic turns
      matched with unchanged digests. Receipt and exact source diff:
      `out/oracle-validation/direct-final-fire-ship-identity-6k2m19a9/`.
      Combined staged finalization: 15 focused and all 135 macOS ASan/UBSan
      targets passed. Regressions cover draft-only leader edits and the shared
      home-system and planet callback seed, which is not published. All 2,000
      pinned strategic turns matched with unchanged digests. Receipt and exact
      source diff: `out/oracle-validation/staged-finalization-rng-lpz34nik/`.
      Combined checkpoint with explicit galaxy validation: 15 focused and all
      135 macOS ASan/UBSan targets passed; all 2,000 pinned strategic turns
      matched with unchanged digests. The structural Lua invocation itself
      still uses its world and topology bindings. Receipt and exact source
      diff: `out/oracle-validation/staged-galaxy-validation-f7ypowmx/`.
      Explicit structural Lua and saved-game network restore: 17 focused and
      all 135 macOS ASan/UBSan targets passed with dummy audio/video. Tests
      cover rejection and retry, stale handles, restore lifecycle RNG on the
      candidate, and publication before configuration refresh. All 2,000
      pinned strategic turns matched with unchanged reference digests. This
      run was strategic; the separate C03 receipt covers the two live tactical
      scenarios. No live two-peer run was performed.
      Receipt and exact source diff:
      `out/oracle-validation/scoped-callback-verified-wqifacec/`.

## Disposition of the `471ef282`–`9a362a3d` migration review

The priority identity, queue, supplied-world and bounded robustness fixes are
in the follow-up patch. The pinned strategic replay starts from a generated
map, and is not evidence of fresh setup, UI, or live multiplayer parity.

| Remaining report item | Disposition |
| --- | --- |
| Government technology reprices queued ships and templates | Restore the fork: granting a government changes the trait but does not immediately overwrite existing design prices or refit charges. |
| AI star base, battlestation and fortress scoring | Restore row-zero pricing and queue-ordinal arrivals through the supplied roster projection. For a vacant row, use the evaluated colony's price or zero arrivals rather than treating a non-record as a colony. Other scoring inputs and draw order are unchanged. |
| Remembered orbit and owner | Keep. The fork's `Last_Colony_Selected` also reads the remembered orbit and checks ownership; in sparse rosters a missing colony must take the fallback, not be indexed. |
| Lua colony deletion order | Restore swap-with-last in the slot projection only. Do not rename the surviving colony or change its planet link. |
| Sabotage incident location | Keep the target planet in the report and its parent system in diplomacy. The fork passed a planet ordinal as a system ordinal; recreating that mismatch would point diplomacy at an unrelated or absent system. Penalty and random draws are not changed here. |
| Automatic course lines | Limit the typed location predicate to the two legacy transit kinds, with a resolvable destination row. Leave color, enemy visibility, and ETA rules alone. |
| Score icon fallback | Keep the first valid matching population icon as fallback if all matches were used. The fork compared the output pointer to `-1` rather than checking whether it found a match; don't restore that check or index a missing colony. |
| Failed-retreat attribution | Keep the captured pre-retirement location. Reading the retired ship's cleared location can put the report in the preceding player's last bucket. Do not change the retreat outcome or officer fate to restore a misattributed notice. |
| Colony layout seeding | Restore the previous colony's projected row as the build popup's visual seed; keep its existing rules-seed restore checkpoint. |
| Firing, launch and motion runners | Replaced with direct weapon-slot, launch-flight, rotation, and translation loops. Live presentation stays at its original checkpoints; supplied combat does not enter live presentation. Two paired live battles against `c2e0eed4` matched round traces, RNG, and aftermath saves. |
| Tactical fleet loading and phasing cloak | No injected service or draw functions. Live fleet loading services each requested key, even when skipped. Live cloak expiry draws modes 5 and 1 before the state transition; detached arenas do not draw. |
| Peer-order servicing | Live send and commit call `RUSS::Mox_Update()` directly at the existing checkpoints, including after each committed colony. Explicit encode, validate, and apply remain update-free. |
| Fleet and population confirmation contexts | Removed the confirmation callbacks entirely. Fleet screen and main map callers pass the live world explicitly. Fleet and population orders call their legacy dialogs directly only for the live singleton, preserving warning order, deduplication, decline behavior, and stale-order revalidation. Supplied detached worlds do not prompt. The spectral getter and post-warp grant adapter were removed in the preceding slice. |
| Hire timer and movement validation | Assert timer transitions through real `OFFICER::Apply_Hire`, and invalid/blocked/applied orders through real `SHIPMOVE::Apply_Player_Movement_Order`. The popup fake is for interaction, not rule parity. |
| Post-popup hotseat creation | Passed on macOS with the original assets and dummy audio/video. The debugger supplied menu choices, while the real `HOTPOP::Hotseat_Screen` handled race and banner selection, popup teardown, and `INITGAME::Init_New_Game`. It reached player selection with two humans and three AI players and wrote the opening autosave. [Receipt](out/oracle-validation/hotseat-live-99is7ysk/driver.log). |
| v7/v8 scrap counts, keyed fakes and singleton-mutating strength fixture | Covered by the preceding boundary patch and included in the same worktree. |
| Position-result packet | Encode/decode its four-byte signed result, including cancellation with no roster write; the separate position roster packet is unchanged. |
| Settings persistence | Use the established save settings codec for named fields. Keep the 549-byte legacy record, 211-byte prefix update, and opaque byte blocks. Removing the packed reserved-byte representation itself would require a separate schema change and is not needed to eliminate direct file I/O of native scalar fields. |
| Old/new multiplayer | No compatibility target between positional and keyed protocols; version checks deliberately reject positional peers. Two same-build macOS game processes discovered and joined the embedded LAN router, loaded the map in distinct player slots, and both completed the turn from 35000 to 35001. The debugger supplied UI choices only; both processes used dummy audio/video. [Receipt](out/oracle-validation/peers-live-ayk6m4i4/). |
| macOS LAN discovery | Retained as a separate networking change in scope, not as part of state propagation or a byte-order fix. On the test Mac the production router replied to UDP on loopback but not to limited broadcast, directed broadcast, or the host's own LAN address in a same-machine probe. The browser now sends loopback and IPv4 subnet broadcasts in addition to the existing limited broadcast, and tests require a real UDP reply without a preconfigured TCP endpoint. Same-machine discovery and play are verified. Broadcast between two physical devices is not verified; the single-address discovery code predates the migration. |
| Population transfer recalculation after a later job error | Leave unchanged. The fork can also stop on a job error after earlier transfers succeed without recalculating the colonies. Repairing that inherited behavior is a separate gameplay fix. |

Expanded verification: the postprocess test now loads a real Lua mod, copies a
leader and ship in the draft, then saves and reloads twice through `SAVEGAME`.
The copied leader keeps its catalog slot, and `game.loaded` checks that the
retained draft handle stays expired while the copied hull remains accessible by
its key. A separate fresh-generation run at seed 141 used the same RNG probe mod
on `471ef282` and the working build; both persisted postprocess seed
`0x60edcabc`. This establishes parity for the tested callback sequence, not for
every generated map. All 15 focused targets, all 135 macOS ASan/UBSan targets,
and all 2,000 pinned strategic turns passed. The pinned files were unchanged.
[Validation receipt](out/oracle-validation/migration-expanded-validation-kkl1fdnv/).

Direct-call follow-up: all 10 focused targets and all 135 macOS ASan/UBSan
targets passed, and all 2,000 pinned strategic turns matched unchanged reference
files. The separately instrumented live probes exercised real tactical combat
with flyers in classic and strict-initiative modes. Deployment and two round
snapshots per battle, RNG, and aftermath saves matched against `c2e0eed4`.
[Test and replay receipt](out/oracle-validation/direct-tactical-first-cvimx4pj/),
[live comparison receipt](out/oracle-validation/direct-tactical-live-jjcj48si/results.json).

## Follow-up: game world and arena propagation audit

Audit basis: `963a0530`. The static inventory covers all 693 tracked files in
`src/game/`. It found 3,965 direct `current_state` references in 176 files and
1,859 uses of `MOX` combat-arena aliases in 40 files. These are search hits,
not defect counts; they include declarations and intentional live adapters.
The complete per-file inventory is embedded below. The generated
[line index](out/state-audit/963a0530/singleton-sites.tsv) is local to `out/`.
The queue below comes from inspecting the caller chains,
not from treating all singleton access as a defect. This follow-up does not
reopen C01–C05 or require independent resources or fully detached battles.

### Recommended order

- [ ] **Research and turn validation.** In [`newtech.cpp`](src/game/newtech.cpp#L592),
      compare the live and detached weighted draws, then use the existing
      supplied-world implementation in [`russ.cpp`](src/game/russ.cpp#L90)
      if the selected index and final seed agree, including boundary draws.
      [`Validate_Turn_Inputs(world)`](src/game/nextturn.cpp#L11) can reset the
      global AI cache on failure. Make that entry point explicitly live or
      pass the AI state as well. The current public caller is live; the
      detached turn already passes its own AI state.
- [ ] **New-game rule inputs.** Resolve settings once at the live setup
      boundary in [`initgame.cpp`](src/game/initgame.cpp#L112). Trace that
      selection through [roster setup](src/game/initgame_rules.cpp#L71),
      [layout](src/game/mapgen_layout.cpp#L852),
      [climate](src/game/mapgen.cpp#L358),
      [homeworld selection](src/game/homegen.cpp#L200), and
      [advanced civilization setup](src/game/advciv.cpp#L357). Remove duplicate
      sources for galaxy size, age, difficulty, and monster generation policy
      only after checking the existing projections and retry behavior. The
      audit found duplicate inputs, not a mismatched production caller. Keep
      progress rendering and service timing live. Compare fresh seeded starts;
      replaying existing maps does not exercise generation.
- [ ] **Diplomacy decisions.** Pass the world through
      [`Check_Treaty_Proposal` and `Diplomacy_Test`](src/game/diplomac.cpp#L3326),
      including modifier writes, RNG, and counter-demand evaluation. The
      separate state-taking `Get_Demands` already uses the supplied world.
      Keep the conversation, prompts, and multiplayer coordination in the
      live screen, and test rejection and acceptance with separate worlds.
- [ ] **Tactical repair.** Pass world and arena through
      [`Repair_All_Combat_Ships`](src/game/combat_lifecycle.cpp#L483) and
      [`Repair_Combat_Ship`](src/game/combat_ship_health.cpp#L129). Read the
      supplied players, leaders, ships, and units for repair eligibility,
      rates, and armor limits. Compare unit state in two arenas. This is not a
      detached battle driver. Keep the distinct live drive recovery at unload
      under test; do not change it as part of repair propagation.
- [ ] **Ship construction names.** The world-taking colony, outpost, and
      transport [design helpers](src/game/initship.cpp#L754) still take names
      from the live language and resource tables. Follow the
      [AI](src/game/ai_empire_production.cpp#L228) and
      [queue](src/game/build_queue.cpp#L192) callers and the
      [construction boundary](src/game/colbldg.cpp#L486). Supply prepared names
      where independence is needed, without changing live names or moving
      language preferences into the world. A general `TECHDATA` or resource
      migration is separate.
- [ ] **Officer assignment ETA.** Give the
      [ETA helpers](src/game/officer.cpp#L1566) the existing previous-assignment
      snapshot explicitly when called from the officer screen. Preserve the
      live snapshot path and the detached fallback; don't persist
      `prev_leaders` or change movement and arrival rules.

Leave rendering and picking, debugger views, human prompts, network waits,
and save/snapshot publication at their live boundaries. Keep thin live
wrappers where they serve a real live caller and forward to supplied-world
rules. [`Ship_Destination_Star`](src/game/shipmove.cpp#L438) has only test
callers; prefer retiring that adapter over adding another overload. Preserve
RNG draw order, iteration and tie order, and the existing save and wire
formats. The audit was read-only; no tests were run for these proposed changes.

### Inventory pass 1: rows 1–25

Reviewed against `b53bdff9`. The table below records the disposition of each
row; the inventory itself remains the original `963a0530` snapshot. Changes to
callers outside the 25 rows are limited to the affected call sites.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 1 | `advciv.cpp` | Use the supplied monster-special preference and keep direct live updates at the same five checkpoints. Keep the live trace reset. Remove the starting-ship loop: its per-player function was empty in both this tree and `471ef282`. |
| 2 | `advciv.h` | Remove declarations for the no-op fleet setup; the colony setup already takes the world and generation inputs. |
| 3 | `ai_constants.h` | Constants only; no world to pass. |
| 4 | `ai_empire_production.cpp` | Production and RNG use the supplied world. Ship-name resources remain a separate caller-chain item; do not move localization data into game state. |
| 5 | `ai_planet_values.cpp` | Valuation uses supplied records and world. `Has_Player_Colony` and `Has_Other_Colonies` read only the given star bitmap. |
| 6 | `ai_population.cpp` | Blockade and assignment use the supplied colony records and world; comparator inputs are already supplied. |
| 7 | `ai_snoops_debug.cpp` | Intentional live debugger. It shows the live roster and its AI cache and passes the singleton to converted helpers. |
| 8 | `aibomb.cpp` | Invasion estimates forward the supplied world to ground-combat calculations. |
| 9 | `aibomb.h` | Invasion API already takes the world. |
| 10 | `aibuild.cpp` | Production, purchase, and weighted-choice calls already use supplied state. Record-only capacity and cost helpers do not need another argument. |
| 11 | `aibuild.h` | Existing interfaces expose world and AI inputs where needed. |
| 12 | `aibuild_config.cpp` | Static production-rule defaults; not game-world state. |
| 13 | `aidata.cpp` | AI calculations use supplied world, cache, and planning inputs. `RUSS::Assert_Settings()` is currently empty, not a live-state read. |
| 14 | `aidata.h` | AI query and assessment APIs already receive their inputs. |
| 15 | `aidata_config.cpp` | Static planet-valuation defaults; not game-world state. |
| 16 | `aidata_routes.cpp` | Route calculations forward supplied world and cache. |
| 17 | `aidata_state.cpp` | Keep the existing live AI cache; lifecycle helpers already operate on the cache they receive. |
| 18 | `aidata_state.h` | Cache data and record-based helpers; no world lookup to propagate. |
| 19 | `aidesign.cpp` | Shield, drive, design, and RNG calculations use supplied state. Keep the guarded live Doom Star text lookup and its existing non-live resource path. |
| 20 | `aidesign.h` | State-taking design APIs already expose their world inputs. |
| 21 | `aidesign_config.cpp` | Static design-rule defaults; not game-world state. |
| 22 | `aidesign_config_validation.cpp` | Validates the supplied configuration, not a live game world. |
| 23 | `aidesign_specials.cpp` | Design legality uses only the supplied design and special records. |
| 24 | `aidudes.cpp` | Colony AI, resource estimates, and RNG forward the supplied world, including in sort contexts. |
| 25 | `aidudes.h` | Declarations and colony work context already carry the necessary state. |

**Oracle validation (`74f2cb26`):** all 2,000 strategic turns matched the
pinned `471ef282` histories (seeds 141–160, 100 turns each). Reference
checksums were unchanged. See the [local replay receipt](out/oracle-validation/oracle-74f2cb26-k5hjmsbc/replays.json).

### Inventory pass 2: rows 26–75

Reviewed against `d9927a79`. The inventory below remains a historical snapshot.
Only the affected callers and fixtures outside the slice were changed.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 26 | `aidudes_ship_upgrades.cpp` | Upgrades and RNG already use the world carried by the colony work context. |
| 27 | `aileader.cpp` | Hiring, assignments, and leader lookups use supplied state. |
| 28 | `aileader.h` | Leader APIs already expose world and AI work inputs. |
| 29 | `aileader_reassignment.cpp` | Reassignment uses supplied world and leader data. |
| 30 | `aimove.cpp` | Movement and both shuffles use the supplied world; the shuffle leaks were fixed earlier. |
| 31 | `aimove.h` | World and movement inputs are already explicit. |
| 32 | `aimove_config.cpp` | Movement configuration defaults, not world state. |
| 33 | `aimove_fleet.cpp` | Route evaluation forwards the world and the existing planning inputs. |
| 34 | `aimove_npc.cpp` | NPC fleet movement and target selection use supplied state. |
| 35 | `aipower.cpp` | Ship power calculations already pass the supplied world to shield lookup. |
| 36 | `aipower.h` | Remove the test-only implicit-world shield declaration. |
| 37 | `aipower_ground.cpp` | Remove the test-only shield wrapper; production already passed the world. |
| 38 | `aistage.cpp` | Staging uses the supplied star roster and records. |
| 39 | `aistage.h` | Staging already takes the world. |
| 40 | `aitech.cpp` | Research selection forwards world and research inputs; draws use that world's RNG. |
| 41 | `aitech.h` | Research interfaces already carry their state inputs. |
| 42 | `allocate.cpp` | Allocator and memory pools do not need the game world. |
| 43 | `allocate.h` | Allocator API and bookkeeping only. |
| 44 | `angle.cpp` | Geometry from explicit coordinates or angles. |
| 45 | `angle.h` | Geometry declarations, no world dependency. |
| 46 | `animate.cpp` | Live drawing and animation buffers remain presentation state. |
| 47 | `animate.h` | Animation/resource API; no game-world input needed. |
| 48 | `animation_frames.cpp` | Animation frame handling does not read gameplay state. |
| 49 | `antaran_progression.h` | Progression records already belong to the world. |
| 50 | `antaran_serialization.h` | Codec operates on supplied records; no wire change. |
| 51 | `antarans.cpp` | Remove singleton wrappers. Growth, construction, and attack pressure use one supplied world for timing, fleet and RNG. Turn processing passes its world and placement; the live editor still passes the live world. |
| 52 | `antarans.h` | Keep explicit progression operations and difficulty inputs; drop unused live wrappers. |
| 53 | `antarans_config.cpp` | Static rule defaults; no world dependency. |
| 54 | `antaroom.cpp` | Keep live room presentation and its existing message-selection draw. No RNG stream change. |
| 55 | `antaroom.h` | Live room entry points, not supplied-world operations. |
| 56 | `arena.cpp` | Storage allocation and handle management, not gameplay arena ownership. |
| 57 | `arena.h` | Storage API needs no game world. |
| 58 | `auto_backup.cpp` | File rotation and backup infrastructure. |
| 59 | `auto_backup.h` | Backup API, no game-world lookup. |
| 60 | `battle_results_serialization.h` | Codec consumes supplied combat results; no additional world input. |
| 61 | `beams.cpp` | Keep the live beam presentation and firing boundary. Preserve the beam effects' seed save/restore and live update timing; do not detach the renderer. |
| 62 | `beams.h` | Live beam interfaces remain unchanged. |
| 63 | `bill.cpp` | Spy rules use only the explicit APIs; live race screens pass the singleton. History was already explicit. Keep local-player UI selection and asset naming live. |
| 64 | `bill.h` | Remove implicit-world spy-rule overloads; retain the local-player UI interface. |
| 65 | `billhelp.cpp` | Help-list selection and presentation do not need game-world state. |
| 66 | `billhelp.h` | Help UI declarations only. |
| 67 | `bitmap.cpp` | Bitmap processing stays presentation-only; retain the existing seed checkpoint in jumble effects. |
| 68 | `bitmap.h` | Bitmap API does not need the game world. |
| 69 | `boarding.cpp` | Filter uses supplied world and arena for speed, range, and bearing. Capture capacity reads the supplied defender record. Keep the live prompts, rolls, and networking in their existing callers. |
| 70 | `boarding.h` | Expose explicit filter inputs and the defender record instead of an implicit live index. |
| 71 | `boarding_config.cpp` | Static boarding rules, not per-world runtime state. |
| 72 | `bolt.cpp` | Rendering and cosmetic draws remain presentation-only. |
| 73 | `bolt.h` | Rendering declarations only. |
| 74 | `bomb.cpp` | Remove singleton wrappers; unconverted live callers pass the singleton at the existing hit and commit checkpoints. Strategic callers already forward their world. |
| 75 | `bomb.h` | Keep the explicit bombardment interfaces only. |

### Inventory pass 3: rows 76–125

Reviewed against `3f6e7dbe`. This pass removes injected beam and fighter
rules and redundant singleton wrappers. The historical inventory is unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 76 | `bomb_config.cpp` | Static bombardment rules, not world state. |
| 77 | `buffer.cpp` | Resource-buffer management; does not operate on gameplay state. |
| 78 | `buffer.h` | Resource-buffer interfaces; the unused legacy context is not an injected rule. |
| 79 | `build_queue.cpp` | Remove implicit-world preset, autobuild, and refund wrappers; keep the supplied-world rules. |
| 80 | `build_queue.h` | Expose only the explicit forms of those queue operations. |
| 81 | `build_queue_config.cpp` | Static autobuild and preset configuration. |
| 82 | `build_queue_validation.cpp` | Validates queues against supplied colony and ship records. |
| 83 | `capture.cpp` | Screen and animation capture remain presentation infrastructure. |
| 84 | `capture.h` | No gameplay world required by the capture API. |
| 85 | `chat.cpp` | Live messaging uses live recipients, UI, and transport; no supplied-world rules. |
| 86 | `chat.h` | Live chat interface stays at its existing boundary. |
| 87 | `clipped.cpp` | Drawing and clipping utilities use presentation inputs. |
| 88 | `clipped.h` | No gameplay world required for clipping. |
| 89 | `cmbtai.cpp` | Keep the live tactical AI driver; it executes actions against the live arena. |
| 90 | `cmbtai.h` | Keep distinct live driver and explicit geometry/scoring interfaces. |
| 91 | `cmbtai_boarding.cpp` | Live AI boarding calls the explicit boarding filter with the live world and arena. |
| 92 | `cmbtai_damage.cpp` | Keep live weapon scoring separate from supplied missile evaluation. |
| 93 | `cmbtai_targets.cpp` | Live tactical target selection, not a supplied-world simulation. |
| 94 | `cmbtdrw1.cpp` | Live renderer, with drawing resources and screen checkpoints intact. |
| 95 | `cmbtdrw1.h` | Rendering APIs remain live; the existing explicit bearing helper is separate. |
| 96 | `cmbtdrw1_geometry.cpp` | Explicit relative bearing already uses the supplied world and arena; keep live draw offsets with presentation. |
| 97 | `cmbtdrw1_hud.cpp` | HUD reports live ship, planet, and action state. |
| 98 | `cmbtfir2.cpp` | Context-taking combat math and internal damage already use supplied inputs; retain live entry points used by the tactical driver. |
| 99 | `cmbtfir2.h` | Drop the unused implicit-world internal-target selector; keep the explicit API. |
| 100 | `cmbtfir2_boarding.cpp` | Live boarding and capture keep their UI, damage and networking order; capacity already takes the defender record. |
| 101 | `cmbtfir2_config.cpp` | Static rule flags. |
| 102 | `cmbtfir2_defensive_fire.cpp` | Keep the live defensive-fire checkpoint in the movement driver. |
| 103 | `cmbtfir2_missile_defense.cpp` | Keep live final-fire presentation and Artemis RNG save/restore. |
| 104 | `cmbtfir2_targeting.cpp` | Remove the unused live wrapper; internal targeting uses supplied world RNG and the unit record. |
| 105 | `cmbtfire.cpp` | Replace fighter damage injection with direct live or supplied calls. Prepare beam parameters once, then roll and resolve each sub-shot directly before the next draw. |
| 106 | `cmbtfire.h` | Keep callers' existing live and supplied firing contracts; no injected rule API. |
| 107 | `cmbtfire_config.cpp` | Static fire configuration. |
| 108 | `cmbtmis.cpp` | Supplied arrival forwards its arena and environment to fighter strikes; retain distinct live arrival and presentation. |
| 109 | `cmbtmis.h` | Missile rules already expose explicit arena inputs where converted. |
| 110 | `cmbtmis_config.cpp` | Static ordnance configuration. |
| 111 | `cmbtmov1.cpp` | Live movement driver; preserve pursuer advance, drawing, and resolution order. |
| 112 | `cmbtmov1.h` | Square-legality tests now call the explicit arena query. |
| 113 | `cmbtmov1_config.cpp` | Static movement configuration. |
| 114 | `cmbtmov1_cost.cpp` | Costs already have record/arena implementations; legacy entries have live callers. |
| 115 | `cmbtmov1_geometry.h` | Coordinate-only calculation. |
| 116 | `cmbtmov1_network.cpp` | Live tactical synchronization and action dispatch stay live. |
| 117 | `cmbtmov1_simulation.cpp` | Remove the test-only implicit square check. Leave the live probe and its partial flyer restore unchanged. |
| 118 | `cmbtspec.cpp` | Supplied spherical impacts already take combat inputs explicitly; preserve live effects and their checkpoints. |
| 119 | `cmbtspec.h` | Separate supplied-rule APIs from live effects. |
| 120 | `cmbtspec_config.cpp` | Static special-effect rules. |
| 121 | `colbcach.cpp` | Live building-art cache; no world rules. |
| 122 | `colbcach.h` | Cache API uses drawing and resource inputs. |
| 123 | `colbldg.cpp` | Pass the live world to preset application; remove implicit ship creation wrappers. Keep local network identity and names at their existing boundaries. |
| 124 | `colbldg.h` | Construction interfaces require world state explicitly. |
| 125 | `colbldg_config.cpp` | Static construction configuration. |

### Inventory pass 4: rows 126–175

Reviewed against `ea32dca7`; the inventory below remains a historical snapshot.
The changes keep the existing screen, settlement, and economy checkpoints.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 126 | `colbomb.cpp` | Live bombardment popup; retain messages and screen effects. |
| 127 | `colbomb.h` | Live popup interface, not a rule adapter. |
| 128 | `colcalc.cpp` | Call homeworld setup updates and economy refresh directly at their existing checkpoints. Keep the per-grant live combat-coordinate read, which can change during a turn. |
| 129 | `colcalc.h` | Drop test-only implicit base-production declarations. |
| 130 | `colcalc_base.cpp` | Base food, industry, and research now have only the explicit world APIs already used in production. |
| 131 | `colcalc_config.cpp` | Shared economy rules, not campaign state. |
| 132 | `colcalc_main.cpp` | Economy rules forward supplied world; record visitors are traversal, not injected rules. Keep live tech/UI boundaries. |
| 133 | `coldraw.cpp` | Live layout and rendering; keep decoration RNG and checkpoint order. |
| 134 | `coldraw.h` | Drawing interfaces stay live. |
| 135 | `colgcbt.cpp` | Ground battle presentation keeps its real input loop and seed restoration. |
| 136 | `colgcbt.h` | Live ground battle screen and data declarations. |
| 137 | `colland.cpp` | Landing screen passes its colony record to the occupation query. |
| 138 | `colland.h` | Landing screen entry points remain live. |
| 139 | `colmove.cpp` | Population rules already take the world and call the real dialog directly. No migration callback. |
| 140 | `colmove.h` | Retain the explicit population order API. |
| 141 | `colmove_config.cpp` | Native transfer permission is a shared rule setting. |
| 142 | `colonize.cpp` | Drop implicit-world settlement, counting, reservation and AI wrappers. Keep founding and reservation order and the debug-only entry point. |
| 143 | `colonize.h` | Settlement callers pass the world, including live setup, report, and map actions. |
| 144 | `colonize_config.cpp` | Shared first-population rule remains configuration. |
| 145 | `colony.cpp` | Production ETA uses the supplied world; occupation query uses the colony record. Screen drawing and dialogs stay live. |
| 146 | `colony.h` | Expose explicit ETA and record-based occupation queries. |
| 147 | `colony_config.cpp` | Shared colony policy defaults. |
| 148 | `colony_data.h` | Data records; keep field layout and semantics. |
| 149 | `colony_lifecycle.cpp` | Destruction and leader handling already take the world. |
| 150 | `colony_main.cpp` | Live colony screen orchestration; explicit queue operations already receive the world. |
| 151 | `colony_military_display.cpp` | Live animation selection remains presentation. |
| 152 | `colony_policy.cpp` | Native and occupation queries read the passed colony instead of looking it up globally. |
| 153 | `colony_pop.h` | Population value records. |
| 154 | `colony_pop_serialization.h` | Population codec unchanged. |
| 155 | `colony_product.h` | Product codes and value helpers. |
| 156 | `colony_production_display.cpp` | Live rendering of colony production. |
| 157 | `colony_queue.h` | Queue/refund values already receive world or records. |
| 158 | `colony_reference.h` | Serialization reference type. |
| 159 | `colony_reservations.h` | Reservation allocation uses the passed world. |
| 160 | `colony_roster_serialization.h` | Explicit roster, slots and reservation codec unchanged. |
| 161 | `colony_serialization.h` | Colony save and packet codecs unchanged. |
| 162 | `colony_slots.h` | Slot helpers work on supplied data. |
| 163 | `colrefit.cpp` | Keep live refit UI, prompts and screen selection at their existing checkpoints. |
| 164 | `colrefit.h` | Refit screen interfaces remain live. |
| 165 | `colsum.cpp` | Screen supplies world, list, mode, and existing display colony to sorting. |
| 166 | `colsum.h` | Sort inputs explicit; internal comparisons no longer need public singleton wrappers. |
| 167 | `colsum_config.cpp` | Research display setting only. |
| 168 | `colsum_details.cpp` | Sort comparisons, name lookup and ETA forward supplied inputs. Preserve legacy traversal, ties, empty markers and display name formatting. |
| 169 | `colsysdi.cpp` | Live system display and localized summaries. |
| 170 | `colsysdi.h` | Live system display interface. |
| 171 | `colxport.cpp` | Keep live transport list and count cache paired with its popup; not a supplied-world rule. |
| 172 | `colxport.h` | Transport UI and its live list interface. |
| 173 | `combat.cpp` | Existing strategic paths use direct rules and live notification calls, not injected callbacks. Keep battle order and side effects. |
| 174 | `combat.h` | No signature changes to combat in this batch. |
| 175 | `combat1.cpp` | Live tactical driver retains UI, network waits and RNG order. |

### Inventory pass 5: rows 176–225

Reviewed against `bb73ade5`; the inventory below is a historical snapshot.
This batch retains one campaign and one tactical driver. Save, Lua, and peer
packet ownership and formats remain unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 176 | `combat1.h` | Drop the implicit strict-sequence reset; callers pass the arena. |
| 177 | `combat1_boarding.cpp` | Live boarding prompts, messages, and sequencing stay in the screen action. The filter already takes world and arena. |
| 178 | `combat1_config.cpp` | Shared combat rule settings, not campaign state. |
| 179 | `combat1_fields.cpp` | Tactical input, drawing, and warnings remain at the screen boundary. |
| 180 | `combat1_missiles.cpp` | Keep live advance, draw, and impact checkpoints and their order. |
| 181 | `combat1_turn_order.cpp` | Remove the reset wrapper; comparison and order collection already accept their inputs. |
| 182 | `combat1_turn_order.h` | Keep the existing arena-taking reset and query declarations. |
| 183 | `combat_attacks.cpp` | Call the real Lua beam-damage hook at each original hit checkpoint; use its existing authority checks rather than a world-address gate. |
| 184 | `combat_config.cpp` | Shared rule config. |
| 185 | `combat_context.h` | The arena owns combat records and turn progress; no new mode or arena added. |
| 186 | `combat_firing.cpp` | Preserve direct firing, point defense, and the existing live presentation checkpoints. |
| 187 | `combat_fleets.h` | Host order validity comes from the active order and destination, not the world's address. |
| 188 | `combat_layout.cpp` | Keep live placement, grid and screen work in tactical setup. |
| 189 | `combat_lifecycle.cpp` | Repair forwards game/arena inputs. Unload uses the original single-game recovery, engineer and relation rules; remove the detached aftermath runner. |
| 190 | `combat_network.cpp` | Live send/receive and RNG synchronization are session operations. |
| 191 | `combat_range.cpp` | Supplied geometry already uses record and arena inputs. Keep live adapters used by screen callers. |
| 192 | `combat_ship_health.cpp` | Repair uses the passed ship record, strategic roster and nebula flag; retain repair sequence and arithmetic. |
| 193 | `combat_ship_queries.cpp` | Arena queries already expose explicit inputs; live drivers use the existing convenience calls. |
| 194 | `combat_ship_state.cpp` | Rule implementations already forward world and arena; preserve direct cloak presentation at expiry. |
| 195 | `combat_ship_sync.h` | Wire operations use explicit state and readers/writers. |
| 196 | `combfind.cpp` | Remove the unused alternate encounter-settlement branch. Keep original Orion rewards, colony resolution, and retreat refresh order. Older test-oriented rule paths remain separate work. |
| 197 | `combfind.h` | Keep the actual battle driver and existing rule query APIs. |
| 198 | `combfind_config.cpp` | Shared encounter and discovery rules. |
| 199 | `combfind_results.cpp` | Live result screens retain their seed checkpoint and UI work. |
| 200 | `combfind_rules.cpp` | Keep record/world rules and their actual live callers. |
| 201 | `combinit.cpp` | Fleet loading and placement keep their existing setup service checkpoints. |
| 202 | `combinit.h` | Remove detached aftermath API and carry explicit inputs into repair. |
| 203 | `combinit_config.cpp` | Static battle and repair settings. |
| 204 | `compat.cpp` | Platform and path compatibility, not gameplay-world state. |
| 205 | `compat.h` | Platform API declarations. |
| 206 | `config_debug.cpp` | Read-only config pane, not campaign rules. |
| 207 | `config_refresh.cpp` | Installed config/resource refresh lifecycle; keep its side effects. |
| 208 | `config_refresh.h` | Refresh interface, not a gameplay adapter. |
| 209 | `consts.h` | Constants only. |
| 210 | `contact.cpp` | Remove unused implicit-world contact wrapper. |
| 211 | `contact.h` | Contact rules require the passed world. |
| 212 | `council.cpp` | Remove the test-only meeting runner and injected ballot emitter. Call the ballot UI directly in the same member/nominee/player order. |
| 213 | `council.h` | Drop the detached meeting policy; retain explicit vote and outcome rules. |
| 214 | `council_config.cpp` | Shared Council schedule and rule defaults. |
| 215 | `council_progression.h` | Durable Council values remain world records. |
| 216 | `council_queries.h` | Accepted-winner query already takes supplied state. |
| 217 | `council_serialization.h` | Council codec unchanged. |
| 218 | `creation_serialization.h` | Creation allowance codec unchanged. |
| 219 | `debug_entity_editors.cpp` | Live editor applies selected edits to the singleton; popup dispatch is real UI. |
| 220 | `debug_game_editors.cpp` | Live debug tools operate on the current game, not a second campaign. |
| 221 | `debug_game_editors.h` | Editor declarations; no world rule migration. |
| 222 | `debug_game_widgets.cpp` | Record selection widgets and name display remain UI. |
| 223 | `debug_game_widgets.h` | Keep live UI and existing explicit lookup helpers. |
| 224 | `debug_overlay.cpp` | Panel registration and draw callbacks are actual overlay interfaces, not migration adapters. |
| 225 | `debug_overlay.h` | Retain panel registration API. |

### Inventory pass 6: rows 226–275

Reviewed against `39daa145`. The inventory below remains a historical snapshot.
This pass preserves the single-game design, diplomacy, and setup checkpoints.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 226 | `debug_player_editors.cpp` | Live editor applies changes to the current game; retain UI dispatch. |
| 227 | `debug_tactical_editor.cpp` | Live arena editor; retain its actual screen and tactical actions. |
| 228 | `debug_widgets.cpp` | Generic presentation widgets; no world dependency. |
| 229 | `debug_widgets.h` | Widget interfaces only. |
| 230 | `deps.h` | Dependency declarations only. |
| 231 | `desbox.cpp` | Live design editor owns its controls and selected template. |
| 232 | `desbox.h` | Live editor interfaces unchanged. |
| 233 | `design.cpp` | Price and update designs through one world-and-record calculation. Retain calculated counters without swapping the editor's template or checking the world address. |
| 234 | `design.h` | Keep existing calculation signatures for their actual callers. |
| 235 | `design_config.cpp` | Installed design-rule configuration. |
| 236 | `design_config.h` | Configuration types and declarations. |
| 237 | `design_defaults_config.cpp` | Shared defaults, not runtime campaign state. |
| 238 | `design_main.cpp` | Live design-screen orchestration and reconfiguration checkpoints. |
| 239 | `design_specials.cpp` | Current-template design-screen rules; retain their editor boundary. |
| 240 | `dip_scrn.cpp` | Pass the existing world to system-offer commits; keep consent and screen flow. |
| 241 | `dip_scrn.h` | Remove the implicit-world system-offer overload. |
| 242 | `dip_scrn_main.cpp` | Forward the current world to treaty checks and offer commits without altering the human or network path. |
| 243 | `dip_scrn_network.cpp` | Live peer messaging and surrender dispatch remain session operations. |
| 244 | `diplodef.cpp` | Eligibility and personality table storage. |
| 245 | `diplodef.h` | Diplomacy table declarations. |
| 246 | `diplomac.cpp` | Treaty eligibility, scoring, modifiers, and counter-demands use the passed world. Share the rejection sequence without changing short-circuit draws. |
| 247 | `diplomac.h` | Expose explicit treaty-check inputs; keep the scoring helper internal. |
| 248 | `dos.cpp` | File and path utilities, independent of gameplay. |
| 249 | `dos.h` | File utility interfaces only. |
| 250 | `draw.cpp` | Rendering primitives use presentation inputs. |
| 251 | `draw.h` | Drawing API only. |
| 252 | `entity_allocation.h` | Key and credit validation already operate on supplied records; no policy or format change. |
| 253 | `eric.cpp` | Live cinematics stay live; existing explicit mind-control rule stays separate. |
| 254 | `eric.h` | Keep rule and presentation declarations for their actual callers. |
| 255 | `eric_config.cpp` | Shared rule settings. |
| 256 | `erichelp.cpp` | Help UI list state and restoration are presentation. |
| 257 | `erichelp.h` | Help UI interfaces only. |
| 258 | `ericnet.cpp` | Homeworld setup forwards the same world to colony selection and no longer selects setup behavior by address. Keep placement, resource, and ship order. |
| 259 | `ericnet.h` | Remove the redundant implicit homeworld setup overload. |
| 260 | `ericnet_config.cpp` | Installed setup/experience rule configuration. |
| 261 | `ericnet_config_validation.cpp` | Validates configuration records, not a campaign. |
| 262 | `estrings.cpp` | Localized string resources and language selection. |
| 263 | `estrings.h` | Resource lookup declarations. |
| 264 | `evanhelp.cpp` | Live help lists and editor presentation, not campaign rules. |
| 265 | `evanhelp.h` | Help screen declarations. |
| 266 | `event_progression.h` | Durable event values already belong to the world. |
| 267 | `event_serialization.h` | Event codecs already receive their state; retain wire and save formats. |
| 268 | `events.cpp` | Reset the deferred event target at the existing initialization checkpoint without a world-address condition. |
| 269 | `events.h` | Retain explicit event rule APIs and their real live presentation entry points. |
| 270 | `events_config.cpp` | Shared event rule configuration. |
| 271 | `exitm.cpp` | Process-level cleanup and exit. |
| 272 | `exitm.h` | Process exit API only. |
| 273 | `faction_ids.h` | Stateless typed ID conversions. |
| 274 | `fade.cpp` | Live presentation fade state, not game rules. |
| 275 | `fade.h` | Fade declarations only. |

### Inventory pass 7: rows 276–325

Reviewed against `aff6a098`. Fleet orders retain their live screen checkpoints;
geometry callers supply the existing records without introducing a second world.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 276 | `fakebuts.cpp` | Keep live button and field rendering. |
| 277 | `fakebuts.h` | Button and field UI interface only. |
| 278 | `farload.cpp` | Keep LBX loading, resource buffers, and error handling. |
| 279 | `farload.h` | Resource loading declarations, not game state. |
| 280 | `fields.cpp` | Keep real field input, drawing and auto-function timing. |
| 281 | `fields.h` | Keep field scheduling and UI callbacks. |
| 282 | `fieldsav.cpp` | Preserve nested screen field save and restore. |
| 283 | `fieldsav.h` | Field stack interface, not a game codec. |
| 284 | `file_ani.cpp` | Keep animation/frame state and the real draw callback. |
| 285 | `file_ani.h` | Animation resource and presentation interface. |
| 286 | `file_io.h` | Paths and file utilities have no world input. |
| 287 | `filedef.cpp` | Retain authoritative load, legacy reservation migration, and UI/resource setup. |
| 288 | `filedef.h` | Save/load orchestration declarations unchanged. |
| 289 | `firepts.cpp` | Keep live beam drawing offsets and color-based sprite selection. |
| 290 | `firepts.h` | Fire point tables and visual geometry interface. |
| 291 | `flcqueue.cpp` | FLIC presentation queue and timing unchanged. |
| 292 | `flcqueue.h` | Animation queue interface only. |
| 293 | `fleet_maintenance.cpp` | Maintenance already forwards the world and refreshes icons at the real checkpoint. |
| 294 | `fleet_movement.h` | Keep existing world-taking preview and order rules. |
| 295 | `fleet_summary.cpp` | Scrap the supplied selection in the existing world; remove the test-only salvage wrapper and keep real confirmation and revalidation. |
| 296 | `fleetpop.cpp` | Keep popup and map selection state, order and eligibility together. |
| 297 | `fleetpop.h` | Popup and selection interface unchanged. |
| 298 | `flt.cpp` | Keep screen icon placement and rendering. |
| 299 | `flt.h` | Fleet drawing interface only. |
| 300 | `flt1.cpp` | Pass the existing world into fleet move and scrap actions. |
| 301 | `flt1.h` | Declare the explicit scrap action; drop the test-only salvage API. |
| 302 | `flt1_config.cpp` | Fleet screen resource binding. |
| 303 | `flt2.cpp` | Resolve the destination, evaluate, and commit against the passed world; keep selection collection, warnings, and redraw timing. |
| 304 | `flt2.h` | Require the world at the move action boundary. |
| 305 | `fmtpara.cpp` | Text layout, measurement, and drawing remain presentation. |
| 306 | `fmtpara.h` | Text formatting interface only. |
| 307 | `fontdraw.cpp` | Glyph rendering has no world dependency. |
| 308 | `fontdraw.h` | Glyph drawing declarations. |
| 309 | `fonts.cpp` | Keep font resource and style state in presentation. |
| 310 | `fonts.h` | Font and style API only. |
| 311 | `galaxy_geometry.h` | World owns the active nebula records and map dimensions. |
| 312 | `game_origin.cpp` | Preserve explicit player/date inputs and save/network origin validation. |
| 313 | `game_origin.h` | Keep origin metadata and codec interfaces. |
| 314 | `game_overview_debug.cpp` | Live debug pane reads the current campaign. |
| 315 | `game_rules.h` | Durable rules already belong to the world. |
| 316 | `game_runtime.h` | Keep runtime and Lua ownership separate from persisted records. |
| 317 | `game_state.h` | Keep the authoritative singleton and existing transaction storage. |
| 318 | `game_state_ops.h` | Roster and allocation operations already take the relevant world. |
| 319 | `game_wire_version.h` | Keep the keyed handshake and wire version unchanged. |
| 320 | `gendraw.cpp` | Keep the real live dialogs, input and display restoration. |
| 321 | `gendraw.h` | Live confirmation and warning interface unchanged. |
| 322 | `geo.cpp` | Share the first-match nebula scan over explicit records, remove unused global adapters and union scratch, and preserve mask math, route ordering and union draws. |
| 323 | `geo.h` | Require geometry inputs for nebula, distance and connectivity rules; retain live orbit display entry points. |
| 324 | `global.cpp` | Fixed text storage only. |
| 325 | `global.h` | Fixed text declaration only. |

### Inventory pass 8: rows 326–375

Reviewed against `1e14d94d`. Keep the production setup sequence, real Lua
publication, and the order and count of ground combat draws.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 326 | `graphics.cpp` | Window, clipping and rendering state are presentation. |
| 327 | `graphics.h` | Rendering interfaces unchanged. |
| 328 | `ground_combat_rolls.h` | Share the world-taking roll helper; a zero cap still consumes no draw. |
| 329 | `ground_unit_limits.cpp` | Remove unused and test-only implicit-world wrappers; retain capacity arithmetic. |
| 330 | `haccess.cpp` | Keep explicit roster/relocation queries and their live callers; no broad conversion of the UI helpers. |
| 331 | `haccess.h` | Keep existing world-taking rules and live screen declarations. |
| 332 | `harold.cpp` | Keep generation's explicit planet and wormhole queries and the live resource/dialog paths. |
| 333 | `harold.h` | Existing explicit queries and live UI surface unchanged. |
| 334 | `harold_queries.cpp` | Keep current-session visibility and coordinate queries with their live callers. |
| 335 | `history_metadata.h` | Durable state record, no lookup or service gate. |
| 336 | `history_serialization.h` | Preserve save and peer history encoding. |
| 337 | `homegen.cpp` | Remove unused implicit generation entry point. Existing progress, resource workspace, climate retry and companion handling are not consolidated in this patch. |
| 338 | `homegen.h` | Keep the generation API with explicit world and work inputs. |
| 339 | `homegen_planets.cpp` | Retain placement order and shared screen scratch/companion state until their paired generation paths are consolidated. |
| 340 | `hotpop.cpp` | Live hotseat setup owns its actual selections and prompts. |
| 341 | `hotpop.h` | Hotseat screen interface unchanged. |
| 342 | `info.cpp` | Keep live history and information screen behavior. |
| 343 | `info.h` | Information screen declarations only. |
| 344 | `info_config.cpp` | Installed screen configuration. |
| 345 | `init.cpp` | Process startup, drivers and buffers stay at the runtime boundary. |
| 346 | `init.h` | Initialization declarations unchanged. |
| 347 | `initgame.cpp` | Run encounter seeding once, with original service checkpoints and reads of session preferences; keep the Lua generation handoff. |
| 348 | `initgame.h` | Remove the detached roster API and encounter-mode inputs. |
| 349 | `initgame_config.cpp` | Installed starting settings only. |
| 350 | `initgame_rules.cpp` | Remove the alternate supplied-name roster path. Preserve actual naming, RNG, setup hooks and diplomatic initialization. |
| 351 | `initship.cpp` | Keep the original tactical setup coordinate changes without checking the world's address. |
| 352 | `initship.h` | Remove the implicit initial design entry point; callers pass the world. |
| 353 | `initship_config.cpp` | Installed ship-rule settings. |
| 354 | `initship_config_validation.cpp` | Validates configuration records; not a game-state path. |
| 355 | `internal_state_debug.cpp` | Keep live debugger state and editor actions. |
| 356 | `invasion.cpp` | Ground round uses explicit world and shared attacker/defender roll sequence. Satellite and grant-context handling unchanged. |
| 357 | `invasion.h` | Declare the explicit ground round and retain only the world-taking limit rules. |
| 358 | `invasion_config.cpp` | Installed combat caps and rules. |
| 359 | `jim.cpp` | Keep localized input and text presentation dependencies at their live UI boundary. |
| 360 | `jim.h` | Text and input interfaces unchanged. |
| 361 | `ken.cpp` | Keep resource and live diplomacy presentation; NPC setup already accepts state. |
| 362 | `ken.h` | Keep explicit roster setup and live screen declarations. |
| 363 | `key.cpp` | Real input event boundary. |
| 364 | `key.h` | Key input interface only. |
| 365 | `lbx_types.h` | Resource layout definitions. |
| 366 | `leader_data.h` | Durable leader record. |
| 367 | `leader_serialization.h` | Preserve explicit codec inputs and legacy format handling. |
| 368 | `leader_slots.h` | Typed slot conversion only. |
| 369 | `legacy_ids.h` | Keep typed ID/legacy slot conversions. |
| 370 | `legacy_ship_location_codec.h` | Preserve legacy positional import representation. |
| 371 | `legacy_sort.cpp` | Keep inherited ordering and tie behavior. |
| 372 | `legacy_sort.h` | Generic sort comparison is not a migration callback. |
| 373 | `line.cpp` | Drawing primitives and clipping. |
| 374 | `line.h` | Drawing interfaces only. |
| 375 | `list.cpp` | Keep live list rendering and selection. |

### Inventory pass 9: rows 376–425

Reviewed against `96c4679d`. Native layout follows the production setup path;
Lua candidate processing, actual UI and network servicing remain in place.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 376 | `list.h` | List rendering and selection interface. |
| 377 | `loader.cpp` | Keep resource loading, buffer lifetimes and startup service calls. |
| 378 | `loader.h` | Resource loader declarations unchanged. |
| 379 | `loadsave.cpp` | Keep live file, settings and save/load popup orchestration. |
| 380 | `loadsave.h` | Save/load screen interface unchanged. |
| 381 | `loadsave_config.cpp` | Installed popup configuration. |
| 382 | `lostship.cpp` | Remove the test-only implicit loss wrapper; next turn already passes its world. |
| 383 | `lostship.h` | Keep the world-taking loss operation. |
| 384 | `mainmenu.cpp` | Keep menu, input, animation and dialog checkpoints. |
| 385 | `mainmenu.h` | Menu UI interface unchanged. |
| 386 | `mainmenu_config.cpp` | Menu resource settings. |
| 387 | `mainpups.cpp` | Keep live dialogs, combat displays and screen restoration. |
| 388 | `mainpups.h` | Live popup and display interfaces unchanged. |
| 389 | `mainscr.cpp` | Retain map rendering, input and actual order orchestration. |
| 390 | `mainscr.h` | Keep live map and session interfaces. |
| 391 | `mainscr2.cpp` | Map presentation and existing explicit distance query unchanged. |
| 392 | `mainscr2.h` | Map screen declarations only. |
| 393 | `mainscr_config.cpp` | Installed map presentation settings. |
| 394 | `mainscr_debug.cpp` | Debug display of the authoritative game. |
| 395 | `mainscr_hotkeys.cpp` | Keep live keyboard actions. |
| 396 | `mainscr_hud.cpp` | Live player/status presentation. |
| 397 | `mainscr_main.cpp` | Keep input, saves, session transitions and redraw checkpoints. |
| 398 | `mainscr_network.cpp` | Keep packet/session dispatch and existing cache-resource check. |
| 399 | `mainscr_view.cpp` | Keep camera, zoom and map handoff state at the screen. |
| 400 | `maintain.cpp` | Use direct building eligibility rules for the three existing scrap phases; retain scans, ties and refunds. |
| 401 | `maintain.h` | Maintenance rules already take the relevant game state. |
| 402 | `maintain_config.cpp` | Installed maintenance settings. |
| 403 | `map_scale.h` | Preserve scale, rounding and coordinate helpers. |
| 404 | `mapgen.cpp` | Remove unused native-only finalization and the alternate per-system service switch. Keep Lua candidate transforms and shared planet rules. |
| 405 | `mapgen.h` | Remove detached layout and finalization APIs; retain production setup, rule and Lua interfaces. |
| 406 | `mapgen_config.cpp` | Keep installed generation settings and validation. |
| 407 | `mapgen_layout.cpp` | Remove the test-only alternate generator and nullable UI workspace. Service nebula placement directly and retain existing live retries, font measurements and draw order. |
| 408 | `mapgen_names.cpp` | Keep shuffled name data and its Lua lookup. |
| 409 | `message_data.h` | Durable message records, not a driver. |
| 410 | `misc.cpp` | Keep real rendering callbacks and transition timing. |
| 411 | `misc.h` | Live presentation/runtime interfaces unchanged. |
| 412 | `missile_rules.cpp` | Keep explicit combat calculations and their existing tactical callers. |
| 413 | `missile_tracking.cpp` | Drop implicit fighter-history clear/reset wrappers; preserve pursuit, retargeting, and motion. |
| 414 | `missile_tracking.h` | History operations take the combat arena. |
| 415 | `mouse.cpp` | Live pointer input and cursor presentation. |
| 416 | `mouse.h` | Real input and cursor API unchanged. |
| 417 | `mouse_wheel.cpp` | Keep platform event buffering. |
| 418 | `movebox.cpp` | Keep live map/fleet box hit testing and drawing. |
| 419 | `movebox.h` | Map box UI interface unchanged. |
| 420 | `mox.cpp` | Storage for runtime and presentation state. |
| 421 | `mox.h` | Retain compatibility aliases to the single session and arena. |
| 422 | `mox2.cpp` | Keep application, resource, seed setup and real UI update callbacks. |
| 423 | `mox2.h` | Keep runtime and UI lifecycle interfaces. |
| 424 | `mox2_config.cpp` | Installed exit-message setting. |
| 425 | `msg.cpp` | Keep explicit queue, notice and diplomacy rules alongside live rendering and input. |

### Inventory pass 10: rows 426–475

Reviewed against `bec48154`. Pass the existing world into research, turn
validation, and officer refreshes. Transport, codecs, and the keyed handshake
are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 426 | `msg.h` | Keep explicit notice rules and live message-screen entry points. |
| 427 | `msg_queue.cpp` | Queue allocation and insertion already take the world. |
| 428 | `msg_queue.h` | Explicit queue interface unchanged. |
| 429 | `multplay.cpp` | Keep live peer screens, input, and session transitions. |
| 430 | `multplay.h` | Keep actual multiplayer UI and runtime callbacks. |
| 431 | `multplay_config.cpp` | Installed multiplayer screen settings. |
| 432 | `multplay_fields.cpp` | Keep live player and field rendering. |
| 433 | `namestar.cpp` | Rename already forwards the current world; keep its live dialog timing. |
| 434 | `namestar.h` | Keep name-entry UI declarations. |
| 435 | `nebula_serialization.h` | Preserve the world geometry codec. |
| 436 | `net_host_selection.cpp` | Host selection is a session operation. |
| 437 | `netadapter.cpp` | Transport implementation, not gameplay state. |
| 438 | `netadapter.h` | Preserve transport interfaces. |
| 439 | `netcode.cpp` | Keep transport servicing, including the real wait predicate. |
| 440 | `netcode.h` | Network lifecycle and transport declarations unchanged. |
| 441 | `netcode_bootstrap.cpp` | Live network bootstrap unchanged. |
| 442 | `netcode_bootstrap.h` | Network bootstrap interface unchanged. |
| 443 | `netmox.cpp` | Retain explicit codecs and active session servicing with their separate ownership. |
| 444 | `netmox.h` | Keep snapshot/order transaction and session APIs. |
| 445 | `netproto.cpp` | Packet protocol implementation unchanged. |
| 446 | `netproto.h` | Keep established protocol declarations. |
| 447 | `netstart.cpp` | Keep live host/join setup and race/roster UI checkpoints. |
| 448 | `netstart.h` | Network setup declarations unchanged. |
| 449 | `netstart_position.cpp` | Keep actual selection, send/wait, and snapshot installation order. |
| 450 | `netstart_roster.h` | Keep roster setup data and interface. |
| 451 | `netstrat.cpp` | Keep live network strategic-screen state. |
| 452 | `netstrat.h` | Network strategic-screen declarations unchanged. |
| 453 | `netturn.cpp` | Keep host/guest turn and recovery checkpoints. |
| 454 | `netturn.h` | Live peer turn interface unchanged. |
| 455 | `newgame.cpp` | Keep the real new-game screen and its setting commits. |
| 456 | `newgame.h` | New-game UI declarations unchanged. |
| 457 | `newgame_options.cpp` | Keep installed option settings and their live application. |
| 458 | `newgame_options.h` | Option API unchanged. |
| 459 | `newpup.cpp` | Keep new-game popup input and presentation. |
| 460 | `newpup.h` | Popup interface unchanged. |
| 461 | `newtech.cpp` | Remove unused implicit hyper-tech and test-only application chooser wrappers. Preserve installed research inputs and draws. |
| 462 | `newtech.h` | Keep the world-taking chooser APIs and existing live scoring callers. |
| 463 | `newtech_config.cpp` | Installed research weights and priorities. |
| 464 | `nextturn.cpp` | Validate the passed world and clear its caller-supplied AI cache on failure. Invoke NPC diplomacy at the original checkpoint. |
| 465 | `nextturn.h` | Require the matching AI cache when validating a turn. |
| 466 | `nextturn_runtime.cpp` | Forward the authoritative world and AI cache before the original autosave checkpoint. |
| 467 | `notice_serialization.h` | Preserve versioned notice payloads and import rules. |
| 468 | `npcdiplo.cpp` | Drop the alternate tech-grant path. Read the design context for each grant separately in the original exchange order. |
| 469 | `npcdiplo.h` | Remove the fallback grant-context input from the NPC turn entry point. |
| 470 | `npcdiplo_rules.cpp` | Trade and proposal rules already receive the world. |
| 471 | `object_ids.h` | Keep typed ID definitions and hashes. |
| 472 | `ocpolpup.cpp` | Keep the actual occupation-policy prompt. |
| 473 | `ocpolpup.h` | Occupation-policy UI interface unchanged. |
| 474 | `officer.cpp` | Refresh colony and fleet rules after officer removal using the supplied world. Keep notification, previous-assignment snapshot, and encounter paths for separate review. |
| 475 | `officer.h` | Existing world-taking pool and kill signatures suffice. |

### Inventory pass 11: rows 476–525

Reviewed against `2d0f9693`. The changes remove implicit lookups from
player packet encoding and planet environment checks, and retire test-only
officer and race wrappers. The O2P5 byte layout and keyed handshake are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 476 | `officer_config.cpp` | Installed officer progression and hiring settings. |
| 477 | `officer_orders.h` | Keep explicit-world order inputs and stale-order checks. |
| 478 | `officer_roster.h` | Preserve typed roster access. |
| 479 | `officer_rules.cpp` | Drop the test-only slot-based XP advance wrapper; use the leader record. |
| 480 | `orion2.h` | Preserve shared records and layout. |
| 481 | `orion2_consts.h` | Constants only. |
| 482 | `orion2_str.h` | String resource IDs only. |
| 483 | `palette.cpp` | Live palette and rendering operations. |
| 484 | `palette.h` | Palette interface unchanged. |
| 485 | `palstore.cpp` | Keep palette storage and restoration with presentation. |
| 486 | `palstore.h` | Palette storage declarations. |
| 487 | `paragrph.cpp` | Presentation text state. |
| 488 | `paragrph.h` | Paragraph declarations only. |
| 489 | `planet_data.h` | Durable planet record; keep layout. |
| 490 | `planet_environment.cpp` | Environment calculations already use supplied records. |
| 491 | `planet_pruning.h` | Keep explicit pruning API and its inputs. |
| 492 | `planet_reference.h` | Planet reference types only. |
| 493 | `planet_serialization.h` | Preserve keyed and legacy import layouts. |
| 494 | `planet_summary.cpp` | Use the current planet record for gravity, mineral and food filters; preserve filter and service order. |
| 495 | `planning_context.h` | Preserve existing planning inputs. |
| 496 | `platform.cpp` | Platform input and presentation lifecycle. |
| 497 | `platform.h` | Platform API unchanged. |
| 498 | `player_bitmap.h` | State-free typed membership operations. |
| 499 | `player_data.h` | Durable player record unchanged. |
| 500 | `player_network_serialization.h` | Require the caller's world for all player codecs, including packet helpers; preserve field order, slot projection and wire size. |
| 501 | `player_orders.h` | Orders already receive the world and their action inputs. |
| 502 | `player_roster.h` | Roster lookup already takes state. |
| 503 | `plntsum.cpp` | Pass the player record when displaying the gravity penalty; leave screen sequencing in place. |
| 504 | `plntsum.h` | Declare the record-taking gravity calculation; drop internal filter wrappers. |
| 505 | `plntsum_environment.cpp` | Calculate gravity penalty from the supplied player record without a singleton lookup. |
| 506 | `pop.h` | Population record and typed helpers. |
| 507 | `production_orders.cpp` | Keep explicit-world quote, queue, purchase and scrap behavior. |
| 508 | `production_orders.h` | Keep the existing action inputs and quote surface. |
| 509 | `production_rules.cpp` | Rule evaluation already uses provided contexts and candidates. |
| 510 | `production_rules.h` | Keep the existing rule types and weights. |
| 511 | `race_display.cpp` | Live race rendering and text. |
| 512 | `racecust.cpp` | Remove the test-only implicit-world wrapper; keep difficulty, variant draw and trait update order. |
| 513 | `racecust.h` | Keep only the explicit customization signature. |
| 514 | `racecust_config.cpp` | Installed customization settings. |
| 515 | `racecust_config_validation.cpp` | Configuration validation unchanged. |
| 516 | `raceopt.cpp` | Keep race picker state, scoring and acceptance UI. |
| 517 | `raceopt.h` | Race-option interfaces unchanged. |
| 518 | `raceopt_config.cpp` | Installed pick and trait settings. |
| 519 | `raceopt_display.cpp` | Race-option presentation only. |
| 520 | `racerprt.cpp` | Keep the live race report and rendering. |
| 521 | `racerprt.h` | Report screen API unchanged. |
| 522 | `racescrn.cpp` | Keep live diplomacy, spy actions and dialogs in their existing order. |
| 523 | `racescrn.h` | Screen records and interfaces unchanged. |
| 524 | `racesel.cpp` | Keep live race selection, naming RNG and flag presentation checkpoints. |
| 525 | `racesel.h` | Race picker and popup declarations unchanged. |

### Inventory pass 12: rows 526–575

Reviewed against `2b4ccbf2`. Score rules take explicit inputs while their
callers keep the existing presentation and arena. Save codecs and transaction
ownership are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 526 | `racesel_config.cpp` | Installed race-selection settings. |
| 527 | `random.cpp` | Keep the established rules and cosmetic seed streams unchanged. |
| 528 | `random.h` | Keep the existing draw and shuffle order; removing the address dispatch needs a separate migration of scripted RNG fixtures. |
| 529 | `reduce.cpp` | Image reduction only. |
| 530 | `reduce.h` | Reduction interfaces unchanged. |
| 531 | `refit_order.cpp` | Keep explicit world inputs and quote/install sequencing. |
| 532 | `refit_order.h` | Keep existing refit transaction inputs. |
| 533 | `regions.cpp` | Rendering regions, not world records. |
| 534 | `regions.h` | Region interface unchanged. |
| 535 | `remap.cpp` | Keep presentation remapping. |
| 536 | `remap.h` | Remapping interface unchanged. |
| 537 | `replace.cpp` | Keep text replacement and formatting. |
| 538 | `replace.h` | Text replacement interface unchanged. |
| 539 | `report.cpp` | Remove the fixture-only report initialization wrapper; preserve live report prompts, acknowledgment, and save checkpoints. |
| 540 | `report.h` | Keep world-taking initialization and the existing report UI APIs. |
| 541 | `report_config.cpp` | Installed report settings. |
| 542 | `report_data.h` | Durable report records unchanged. |
| 543 | `research_completion.cpp` | Tests use the explicit breakthrough entry point; preserve chance, accumulation and grant order. |
| 544 | `resource_refresh.cpp` | Keep refresh of installed resources at its runtime boundary. |
| 545 | `runtime_snoops_debug.cpp` | Live debug inspection of runtime and session state. |
| 546 | `russ.cpp` | Resolve a combat notice's star name using the supplied roster; preserve the Antares fallback and existing runtime service paths. |
| 547 | `russ.h` | Require a world for the star-name lookup. |
| 548 | `save_load_smoke.cpp` | Keep the real save/load integration flow. |
| 549 | `save_load_smoke.h` | Smoke-test interface unchanged. |
| 550 | `save_sections.cpp` | Preserve section framing and validation. |
| 551 | `save_sections.h` | Section codec interface unchanged. |
| 552 | `savegame.cpp` | Preserve codec layout, staged reads and explicit Lua/save ownership. |
| 553 | `savegame.h` | Preserve explicit-game codec entry points and real live wrappers. |
| 554 | `savegame_config.cpp` | Save configuration only. |
| 555 | `scalers/CMakeLists.txt` | Keep scaler build configuration. |
| 556 | `scalers/dirty_regions.cpp` | Render buffer dirty-region tracking. |
| 557 | `scalers/dirty_regions.h` | Render region interface unchanged. |
| 558 | `scalers/hqx.cpp` | Pixel scaler only. |
| 559 | `scalers/hqx.h` | Pixel scaler declarations. |
| 560 | `scalers/mmpx.cpp` | Pixel scaler only. |
| 561 | `scalers/mmpx.h` | Pixel scaler declarations. |
| 562 | `scalers/scaler.cpp` | Keep rendering pipeline and buffers. |
| 563 | `scalers/scaler.h` | Render scaling interface unchanged. |
| 564 | `science.cpp` | Keep the live research screen, asset loading and animation/input checkpoints. |
| 565 | `science.h` | Live science-room interfaces unchanged. |
| 566 | `score.cpp` | Pass the world and existing score record into calculation; keep score display and arena sequencing. |
| 567 | `score.h` | Expose explicit score/population inputs and remove calculation-only declarations. |
| 568 | `score_calculation.cpp` | Read the passed world and player record; preserve component order, narrow arithmetic and modifier calculation. |
| 569 | `score_config.cpp` | Installed bonus settings. |
| 570 | `scroll.cpp` | Live scrolling and screen presentation. |
| 571 | `scroll.h` | Scrolling interfaces unchanged. |
| 572 | `serialization.cpp` | Preserve the binary I/O primitives. |
| 573 | `serialization.h` | Codec declarations unchanged. |
| 574 | `session_state.h` | Keep session and presentation ownership separate from world data. |
| 575 | `settings.h` | Settings interface only. |

### Inventory pass 13: rows 576–625

Reviewed against `410152dc`. Existing callers pass the world through settler,
ship and spy operations. Key allocation, Lua identity, save and wire formats
are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 576 | `settler.cpp` | Forward world through arrival, capacity, settlement and freighter scrap eligibility; remove implicit wrappers. |
| 577 | `settler.h` | Require state for the converted settler operations. |
| 578 | `settler_config.cpp` | Installed transport and population settings. |
| 579 | `settler_data.h` | Preserve settler record layout. |
| 580 | `settler_serialization.h` | Preserve settler import and codec behavior. |
| 581 | `setvesa.cpp` | Display setup only. |
| 582 | `setvesa.h` | Display setup declarations unchanged. |
| 583 | `sha256.cpp` | Hash implementation untouched; no world-state work. |
| 584 | `sha256.h` | Hash interface untouched. |
| 585 | `shear.cpp` | Image drawing only. |
| 586 | `shear.h` | Drawing interfaces unchanged. |
| 587 | `ship_config.cpp` | Installed ship balance settings. |
| 588 | `ship_config.h` | Configuration declarations unchanged. |
| 589 | `ship_data.h` | Preserve durable ship records. |
| 590 | `ship_ids.h` | Existing typed allocation and projection helpers take state. |
| 591 | `ship_location.h` | Preserve typed location representation. |
| 592 | `ship_location_queries.h` | Location queries already receive their records and roster. |
| 593 | `ship_reservations.cpp` | Preserve reservation order and creation budgets. |
| 594 | `ship_retirement.cpp` | Require the world for both keyed and record retirement; preserve officer release and retired records. |
| 595 | `ship_scrap.cpp` | Preserve explicit quote, validation and apply sequence. |
| 596 | `ship_scrap.h` | Existing explicit scrap interfaces unchanged. |
| 597 | `ship_serialization.h` | Preserve ship wire/save and legacy import representation. |
| 598 | `ship_slots.h` | Existing roster/slot operations take state. |
| 599 | `shipmove.cpp` | Remove test-only implicit nonplayer creation and beast-event entry points. Keep real creation and Lua epochs intact. |
| 600 | `shipmove.h` | Keep explicit versions of the two migrated entry points. |
| 601 | `shipmove_config.cpp` | Installed movement settings. |
| 602 | `ships.cpp` | Keep nonplayer placement and legacy live callers, plus live icon presentation. |
| 603 | `ships.h` | Require the relevant roster for retirement by record or key. |
| 604 | `shipstak.cpp` | Keep live stack/icon construction with the screen. |
| 605 | `shipstak.h` | Live stack declarations unchanged. |
| 606 | `shipstak_config.cpp` | Installed stack presentation settings. |
| 607 | `sizes.h` | Packed layout assertions unchanged. |
| 608 | `smack.cpp` | Playback and presentation boundary. |
| 609 | `smack.h` | Media declarations unchanged. |
| 610 | `smacker_ffmpeg/smacker.h` | Media decoder interface unchanged. |
| 611 | `smacker_ffmpeg/smacker_ffmpeg.cpp` | Media decoder implementation unchanged. |
| 612 | `smckplay.cpp` | Keep playback lifecycle and presentation. |
| 613 | `smckplay.h` | Playback declarations unchanged. |
| 614 | `sound.cpp` | Audio device and playback boundary unchanged. |
| 615 | `sound.h` | Audio interface unchanged. |
| 616 | `sound_types.h` | Audio types only. |
| 617 | `special.cpp` | Keep existing rule utilities. |
| 618 | `special.h` | Rule declarations unchanged. |
| 619 | `spy.cpp` | Keep explicit-world turn flow and draw order. |
| 620 | `spy.h` | Keep world-taking spy bonuses and recall APIs; drop their implicit wrappers. |
| 621 | `spy_actions.cpp` | Use the supplied world for recall and bonuses, including the race-screen caller. |
| 622 | `spy_bonus.cpp` | Keep record-based technology bonus calculation. |
| 623 | `spy_config.cpp` | Installed spy settings. |
| 624 | `spy_config_validation.cpp` | Spy configuration validation unchanged. |
| 625 | `star_data.h` | Preserve durable star records. |

### Inventory pass 14: rows 626–675

Reviewed against `7117eac3`. System summaries, starting technology, and treaty
starts now receive their relevant records explicitly. Layouts, networking, and
the replay comparator and references are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 626 | `star_destination.h` | Preserve typed star and Antares destinations. |
| 627 | `star_destination_serialization.h` | Preserve destination codec and legacy projection. |
| 628 | `star_queries.h` | Star lookups already use the supplied roster. |
| 629 | `star_serialization.h` | Preserve star fields and codec order. |
| 630 | `star_surrender.h` | Keep typed surrender orders. |
| 631 | `star_surrender_codec.h` | Keep surrender value conversions unchanged. |
| 632 | `star_surrender_serialization.h` | Preserve wire/save handling and explicit state. |
| 633 | `strbuild.cpp` | Text building only. |
| 634 | `strbuild.h` | Text building interface unchanged. |
| 635 | `string.cpp` | Text and memory utilities only. |
| 636 | `string.h` | Utility declarations unchanged. |
| 637 | `string_overrides.cpp` | Preserve installed text resources and their lifetimes. |
| 638 | `string_overrides.h` | Resource override interface unchanged. |
| 639 | `strings.cpp` | String tables and resources. |
| 640 | `strings.h` | String declarations unchanged. |
| 641 | `struct.cpp` | Preserve record and bit-field primitives. |
| 642 | `struct.h` | Record utility interfaces unchanged. |
| 643 | `sys.cpp` | Pass the current roster, stack nodes and existing colony record into summary helpers. Keep drawing and selection flow. |
| 644 | `sys.h` | Declare the explicit stack-count and building summary inputs. |
| 645 | `sysfont.cpp` | System-font rendering only. |
| 646 | `sysfont.h` | Font interface unchanged. |
| 647 | `sysfont_font_pixel_data.inc` | Font pixel data untouched. |
| 648 | `system_summary.cpp` | Count the supplied linked stack and read the supplied colony's buildings. Preserve traversal, hull clamp, and measure/draw order. |
| 649 | `tactical_final_fire.h` | Keep temporary weapon-slot state and final-fire eligibility. |
| 650 | `tactical_firing.h` | Already removed; direct tactical firing is implemented at its callers. |
| 651 | `tactical_launch.h` | Preserve explicit launch and target checks. |
| 652 | `tactical_motion.h` | Already removed; retain the direct motion/preview paths. |
| 653 | `tech.cpp` | Keep real research-screen input, display and selection commits. |
| 654 | `tech.h` | Research UI interface unchanged. |
| 655 | `tech_config.cpp` | Installed research-screen settings. |
| 656 | `tech_grant_context.h` | Keep the shared per-grant design input. |
| 657 | `tech_selection.cpp` | Preserve world-taking research rules and live commit behavior. |
| 658 | `techdata.cpp` | Installed technology tables. |
| 659 | `techdata.h` | Technology record and table declarations unchanged. |
| 660 | `techinit.cpp` | Remove idle singleton wrappers and the alternate cached postwarp context. Read the design context separately at each original grant. |
| 661 | `techinit.h` | Expose only the world-taking starting tech and eligibility operations. |
| 662 | `techinit_config.cpp` | Installed starting technology settings. |
| 663 | `text_format.cpp` | Text formatting only. |
| 664 | `text_format.h` | Text formatting interface unchanged. |
| 665 | `text_format_config.cpp` | Installed formatting settings. |
| 666 | `textbox.cpp` | Keep modal rendering, input and restoration. |
| 667 | `textbox.h` | Live text box interface unchanged. |
| 668 | `time.cpp` | Platform timing utilities. |
| 669 | `time.h` | Timing declarations unchanged. |
| 670 | `timer.cpp` | Runtime timer ownership unchanged. |
| 671 | `timer.h` | Timer interface unchanged. |
| 672 | `trade.cpp` | Pass the world to trade and research starts and their stat refreshes. Remove the unused implicit processing entry point. |
| 673 | `trade.h` | Require explicit world inputs for agreement starts and processing. |
| 674 | `turn_network_serialization.h` | Preserve turn packet codecs and wire formats. |
| 675 | `turn_oracle.cpp` | Leave the live replay driver and reference comparison unchanged. |

### Inventory pass 15: rows 676–693

Reviewed against `ae16778e`. This final 18-file batch completes the historical
693-row inventory. It does not close the remaining repository-wide single-world
work noted above. The popup and full turn summary use explicit message inputs
and a shared list initializer. Existing live draw callbacks and paging stay in
place. Replay history and comparison are unchanged.

| Row | File under `src/game/` | Disposition |
| ---: | --- | --- |
| 676 | `turn_oracle.h` | Keep the replay-driver interface unchanged. |
| 677 | `turn_oracle_history.cpp` | Keep history I/O and comparison behavior unchanged; no reference or normalization edits. |
| 678 | `turn_oracle_history.h` | History API unchanged. |
| 679 | `turnsum.cpp` | Forward the current world into message count, list construction and colony navigation; preserve draw, paging and screen restoration. |
| 680 | `turnsum.h` | Require the world at the popup entry point; keep the actual UI callback. |
| 681 | `types.h` | Shared type declarations only. |
| 682 | `user_paths.cpp` | Keep path routing and output protections unchanged. |
| 683 | `user_paths.h` | Path API unchanged. |
| 684 | `vfs.cpp` | Keep VFS lifecycle, layering and package ownership. |
| 685 | `vfs.h` | Public VFS interface unchanged. |
| 686 | `vfs_detail.h` | Preserve internal VFS interfaces and storage. |
| 687 | `vfs_file.cpp` | Preserve file read and seek behavior. |
| 688 | `vfs_lbx.cpp` | Keep LBX slicing and overrides at the resource boundary. |
| 689 | `vfs_path.cpp` | Preserve routing, normalization and resolution. |
| 690 | `vfs_zip.cpp` | Preserve archive entry and stream behavior. |
| 691 | `video.cpp` | Keep rendering and presentation lifecycle. |
| 692 | `video.h` | Video interface unchanged. |
| 693 | `video_scan_bounds.h` | Keep scan bounds and clipping helpers unchanged. |

### Per-file inventory (`963a0530`)

<details>
<summary>TSV snapshot: all 693 tracked files under src/game/</summary>

```tsv
file	world	game	arena	session	ai	settings	world_parameter	arena_parameter	current_combat_alias	current_session_alias	legacy_rng_calls
src/game/advciv.cpp	4	0	0	0	0	0	17	0	0	0	0
src/game/advciv.h	0	0	0	0	0	0	4	0	0	0	0
src/game/ai_constants.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ai_empire_production.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/ai_planet_values.cpp	0	0	0	0	0	0	4	0	0	0	0
src/game/ai_population.cpp	0	0	0	0	0	0	5	0	0	0	0
src/game/ai_snoops_debug.cpp	50	0	0	0	2	0	0	0	0	0	0
src/game/aibomb.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/aibomb.h	0	0	0	0	0	0	2	0	0	0	0
src/game/aibuild.cpp	0	0	0	0	0	0	13	0	0	0	0
src/game/aibuild.h	0	0	0	0	0	0	13	0	0	0	0
src/game/aibuild_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidata.cpp	0	0	0	0	0	0	9	0	0	0	0
src/game/aidata.h	0	0	0	0	0	0	15	0	0	0	0
src/game/aidata_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidata_routes.cpp	0	0	0	0	0	0	2	0	0	0	0
src/game/aidata_state.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidata_state.h	0	0	0	0	0	0	0	0	0	0	0
src/game/aidesign.cpp	1	0	0	0	0	0	11	0	0	0	0
src/game/aidesign.h	0	0	0	0	0	0	11	0	0	0	0
src/game/aidesign_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidesign_config_validation.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidesign_specials.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aidudes.cpp	0	0	0	0	0	0	15	0	0	0	0
src/game/aidudes.h	0	0	0	0	0	0	19	0	0	0	0
src/game/aidudes_ship_upgrades.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aileader.cpp	0	0	0	0	0	0	4	0	0	0	0
src/game/aileader.h	0	0	0	0	0	0	5	0	0	0	0
src/game/aileader_reassignment.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/aimove.cpp	0	0	0	0	0	0	17	0	0	0	0
src/game/aimove.h	0	0	0	0	0	0	16	0	0	0	0
src/game/aimove_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aimove_fleet.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/aimove_npc.cpp	0	0	0	0	0	0	3	0	0	0	0
src/game/aipower.cpp	0	0	0	0	0	0	15	0	0	0	0
src/game/aipower.h	0	0	0	0	0	0	16	0	0	0	0
src/game/aipower_ground.cpp	1	0	0	0	0	0	5	0	0	0	0
src/game/aistage.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/aistage.h	0	0	0	0	0	0	1	0	0	0	0
src/game/aitech.cpp	0	0	0	0	0	0	5	0	0	0	0
src/game/aitech.h	0	0	0	0	0	0	6	0	0	0	0
src/game/allocate.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/allocate.h	0	0	0	0	0	0	0	0	0	0	0
src/game/angle.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/angle.h	0	0	0	0	0	0	0	0	0	0	0
src/game/animate.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/animate.h	0	0	0	0	0	0	0	0	0	0	0
src/game/animation_frames.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/antaran_progression.h	0	0	0	0	0	0	0	0	0	0	0
src/game/antaran_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/antarans.cpp	13	0	0	0	0	0	12	0	0	0	0
src/game/antarans.h	0	0	0	0	0	0	5	0	0	0	0
src/game/antarans_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/antaroom.cpp	0	0	0	0	0	2	0	0	0	0	1
src/game/antaroom.h	0	0	0	0	0	0	0	0	0	0	0
src/game/arena.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/arena.h	0	0	0	0	0	0	0	0	0	0	0
src/game/auto_backup.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/auto_backup.h	0	0	0	0	0	0	0	0	0	0	0
src/game/battle_results_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/beams.cpp	0	0	0	0	0	0	0	0	21	0	16
src/game/beams.h	0	0	0	0	0	0	0	0	0	0	0
src/game/bill.cpp	32	0	0	0	0	0	8	0	0	18	0
src/game/bill.h	0	0	0	0	0	0	8	0	0	0	0
src/game/billhelp.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/billhelp.h	0	0	0	0	0	0	0	0	0	0	0
src/game/bitmap.cpp	0	0	0	0	0	0	0	0	0	0	2
src/game/bitmap.h	0	0	0	0	0	0	0	0	0	0	0
src/game/boarding.cpp	0	0	0	0	0	0	0	0	3	0	0
src/game/boarding.h	0	0	0	0	0	0	0	0	0	0	0
src/game/boarding_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/bolt.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/bolt.h	0	0	0	0	0	0	0	0	0	0	0
src/game/bomb.cpp	3	0	0	0	0	0	4	0	0	0	0
src/game/bomb.h	0	0	0	0	0	0	6	0	0	0	0
src/game/bomb_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/buffer.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/buffer.h	0	0	0	0	0	0	0	0	0	0	0
src/game/build_queue.cpp	4	0	0	0	0	0	15	0	0	0	0
src/game/build_queue.h	0	0	0	0	0	0	6	0	0	0	0
src/game/build_queue_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/build_queue_validation.cpp	0	0	0	0	0	0	2	0	0	0	0
src/game/capture.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/capture.h	0	0	0	0	0	0	0	0	0	0	0
src/game/chat.cpp	7	0	0	0	0	0	0	0	0	0	0
src/game/chat.h	0	0	0	0	0	0	0	0	0	0	0
src/game/clipped.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/clipped.h	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtai.cpp	8	0	0	0	0	0	0	0	172	2	1
src/game/cmbtai.h	0	0	0	0	0	0	1	1	0	0	0
src/game/cmbtai_boarding.cpp	1	0	0	0	0	0	0	0	20	0	0
src/game/cmbtai_damage.cpp	1	0	0	0	0	0	0	0	34	0	0
src/game/cmbtai_targets.cpp	0	0	0	0	0	0	0	0	24	0	0
src/game/cmbtdrw1.cpp	23	0	0	0	0	1	0	0	212	3	0
src/game/cmbtdrw1.h	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtdrw1_geometry.cpp	2	0	0	0	0	0	0	0	10	0	0
src/game/cmbtdrw1_hud.cpp	2	0	0	0	0	0	0	0	65	0	0
src/game/cmbtfir2.cpp	18	0	9	0	0	0	16	10	22	0	0
src/game/cmbtfir2.h	0	0	0	0	0	0	19	13	0	0	0
src/game/cmbtfir2_boarding.cpp	7	0	0	0	0	0	0	0	19	0	2
src/game/cmbtfir2_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtfir2_defensive_fire.cpp	1	0	1	0	0	0	0	0	0	0	0
src/game/cmbtfir2_missile_defense.cpp	1	0	1	0	0	0	1	1	8	2	4
src/game/cmbtfir2_targeting.cpp	1	0	0	0	0	0	1	0	2	0	0
src/game/cmbtfire.cpp	15	0	9	0	0	0	16	14	90	0	5
src/game/cmbtfire.h	0	0	0	0	0	0	11	11	0	0	0
src/game/cmbtfire_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtmis.cpp	11	0	9	0	0	0	15	14	58	0	5
src/game/cmbtmis.h	0	0	0	0	0	0	18	18	0	0	0
src/game/cmbtmis_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtmov1.cpp	1	0	1	0	0	0	0	0	36	0	0
src/game/cmbtmov1.h	0	0	0	0	0	0	0	2	0	0	0
src/game/cmbtmov1_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtmov1_cost.cpp	0	0	1	0	0	0	0	1	3	0	0
src/game/cmbtmov1_geometry.h	0	0	0	0	0	0	0	0	0	0	0
src/game/cmbtmov1_network.cpp	0	0	0	0	0	0	0	0	17	0	0
src/game/cmbtmov1_simulation.cpp	0	0	3	0	0	0	0	3	3	0	0
src/game/cmbtspec.cpp	1	0	2	0	0	0	5	4	116	0	6
src/game/cmbtspec.h	0	0	0	0	0	0	4	4	0	0	0
src/game/cmbtspec_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colbcach.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colbcach.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colbldg.cpp	80	0	0	0	0	0	10	0	0	17	3
src/game/colbldg.h	0	0	0	0	0	0	8	0	0	0	0
src/game/colbldg_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colbomb.cpp	4	0	0	0	0	2	0	0	0	0	0
src/game/colbomb.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colcalc.cpp	95	0	0	0	2	0	96	0	0	0	0
src/game/colcalc.h	0	0	0	0	0	0	77	0	0	0	0
src/game/colcalc_base.cpp	3	0	0	0	0	0	3	0	0	0	0
src/game/colcalc_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colcalc_main.cpp	15	0	0	0	0	0	18	0	0	0	0
src/game/coldraw.cpp	5	0	0	0	0	1	0	0	0	0	13
src/game/coldraw.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colgcbt.cpp	17	0	0	0	0	1	0	0	0	0	18
src/game/colgcbt.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colland.cpp	10	0	0	0	0	2	0	0	0	1	0
src/game/colland.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colmove.cpp	10	0	0	0	0	1	2	0	0	0	0
src/game/colmove.h	0	0	0	0	0	0	1	0	0	0	0
src/game/colmove_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colonize.cpp	12	0	0	0	0	0	12	0	0	0	0
src/game/colonize.h	0	0	0	0	0	0	10	0	0	0	0
src/game/colonize_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colony.cpp	80	0	0	0	0	1	0	0	0	16	0
src/game/colony.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_lifecycle.cpp	0	0	0	0	0	0	2	0	0	0	0
src/game/colony_main.cpp	39	0	0	0	0	0	0	0	0	11	9
src/game/colony_military_display.cpp	3	0	0	0	0	0	0	0	0	2	0
src/game/colony_policy.cpp	3	0	0	0	0	0	0	0	0	0	0
src/game/colony_pop.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_pop_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_product.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_production_display.cpp	1	0	0	0	0	0	0	0	0	0	0
src/game/colony_queue.h	0	0	0	0	0	0	1	0	0	0	0
src/game/colony_reference.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colony_reservations.h	0	0	0	0	0	0	2	0	0	0	0
src/game/colony_roster_serialization.h	0	0	0	0	0	0	5	0	0	0	0
src/game/colony_serialization.h	0	0	0	0	0	0	4	0	0	0	0
src/game/colony_slots.h	0	0	0	0	0	0	3	0	0	0	0
src/game/colrefit.cpp	14	0	0	0	0	0	0	0	0	5	0
src/game/colrefit.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colsum.cpp	45	0	0	0	0	0	0	0	0	15	0
src/game/colsum.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colsum_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/colsum_details.cpp	23	0	0	0	0	2	0	0	0	1	0
src/game/colsysdi.cpp	16	0	0	0	0	0	0	0	0	0	0
src/game/colsysdi.h	0	0	0	0	0	0	0	0	0	0	0
src/game/colxport.cpp	7	0	0	0	0	0	0	0	0	3	0
src/game/colxport.h	0	0	0	0	0	0	0	0	0	0	0
src/game/combat.cpp	14	0	4	0	0	0	16	11	19	0	0
src/game/combat.h	0	0	0	0	0	0	7	7	0	0	0
src/game/combat1.cpp	6	0	5	0	0	0	1	1	357	20	1
src/game/combat1.h	0	0	0	0	0	0	8	13	0	0	0
src/game/combat1_boarding.cpp	0	0	0	0	0	0	0	0	42	1	0
src/game/combat1_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/combat1_fields.cpp	0	0	0	0	0	0	0	0	19	0	0
src/game/combat1_missiles.cpp	0	0	0	0	0	0	0	0	19	0	0
src/game/combat1_turn_order.cpp	7	0	6	0	0	0	1	4	79	1	0
src/game/combat1_turn_order.h	0	0	1	0	0	0	2	4	0	0	0
src/game/combat_attacks.cpp	9	0	7	0	0	0	5	7	39	0	0
src/game/combat_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/combat_context.h	0	0	1	0	0	0	0	2	0	0	0
src/game/combat_firing.cpp	2	0	2	0	0	0	4	4	49	0	0
src/game/combat_fleets.h	1	0	0	0	0	0	6	0	0	0	0
src/game/combat_layout.cpp	2	0	0	0	0	0	0	0	56	0	0
src/game/combat_lifecycle.cpp	10	0	4	0	0	0	9	2	26	0	0
src/game/combat_network.cpp	1	0	0	0	0	0	0	0	2	0	1
src/game/combat_range.cpp	1	0	1	0	0	0	1	1	6	0	0
src/game/combat_ship_health.cpp	2	0	0	0	0	0	0	0	3	0	0
src/game/combat_ship_queries.cpp	1	0	3	0	0	0	1	4	4	0	0
src/game/combat_ship_state.cpp	3	0	5	0	0	0	6	7	2	0	0
src/game/combat_ship_sync.h	0	0	0	0	0	0	5	0	0	0	0
src/game/combfind.cpp	121	0	0	0	2	0	42	0	0	39	5
src/game/combfind.h	0	0	0	0	0	0	11	0	0	0	0
src/game/combfind_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/combfind_results.cpp	1	0	0	0	0	0	0	0	0	0	2
src/game/combfind_rules.cpp	2	0	0	0	0	0	2	0	0	0	0
src/game/combinit.cpp	29	0	2	0	0	11	12	1	89	2	0
src/game/combinit.h	0	0	0	0	0	0	7	4	2	0	0
src/game/combinit_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/compat.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/compat.h	0	0	0	0	0	0	0	0	0	0	0
src/game/config_debug.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/config_refresh.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/config_refresh.h	0	0	0	0	0	0	0	0	0	0	0
src/game/consts.h	0	0	0	0	0	0	0	0	0	0	0
src/game/contact.cpp	1	0	0	0	0	0	1	0	0	0	0
src/game/contact.h	0	0	0	0	0	0	2	0	0	0	0
src/game/council.cpp	21	0	0	0	0	3	13	0	0	10	1
src/game/council.h	0	0	0	0	0	0	11	0	0	0	0
src/game/council_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/council_progression.h	0	0	0	0	0	0	0	0	0	0	0
src/game/council_queries.h	0	0	0	0	0	0	1	0	0	0	0
src/game/council_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/creation_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/debug_entity_editors.cpp	44	0	0	0	0	0	0	0	0	7	0
src/game/debug_game_editors.cpp	75	0	0	0	0	0	0	0	0	0	0
src/game/debug_game_editors.h	0	0	0	0	0	0	0	0	0	0	0
src/game/debug_game_widgets.cpp	21	0	0	0	0	0	1	0	0	0	0
src/game/debug_game_widgets.h	0	0	0	0	0	0	1	0	0	0	0
src/game/debug_overlay.cpp	0	0	0	0	0	0	0	0	0	1	0
src/game/debug_overlay.h	0	0	0	0	0	0	0	0	0	0	0
src/game/debug_player_editors.cpp	19	0	0	0	0	0	0	0	0	2	0
src/game/debug_tactical_editor.cpp	4	0	0	0	0	0	0	0	109	0	0
src/game/debug_widgets.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/debug_widgets.h	0	0	0	0	0	0	0	0	0	0	0
src/game/deps.h	0	0	0	0	0	0	0	0	0	0	0
src/game/desbox.cpp	6	0	0	0	0	0	0	0	0	32	0
src/game/desbox.h	0	0	0	0	0	0	0	0	0	0	0
src/game/design.cpp	26	0	0	0	0	1	9	0	0	22	0
src/game/design.h	0	0	0	0	0	0	3	0	0	0	0
src/game/design_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/design_config.h	0	0	0	0	0	0	0	0	0	0	0
src/game/design_defaults_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/design_main.cpp	1	0	0	0	0	0	0	0	0	11	0
src/game/design_specials.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/dip_scrn.cpp	96	0	0	0	0	1	1	0	0	16	2
src/game/dip_scrn.h	0	0	0	0	0	0	2	0	0	0	0
src/game/dip_scrn_main.cpp	138	0	0	0	0	5	2	0	0	71	4
src/game/dip_scrn_network.cpp	3	0	0	0	0	0	0	0	0	0	0
src/game/diplodef.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/diplodef.h	0	0	0	0	0	0	0	0	0	0	0
src/game/diplomac.cpp	168	0	0	0	0	0	53	0	0	0	47
src/game/diplomac.h	0	0	0	0	0	0	20	0	0	0	0
src/game/dos.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/dos.h	0	0	0	0	0	0	0	0	0	0	0
src/game/draw.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/draw.h	0	0	0	0	0	0	0	0	0	0	0
src/game/entity_allocation.h	0	0	0	0	0	0	8	0	0	0	0
src/game/eric.cpp	13	0	0	0	0	10	4	0	0	0	1
src/game/eric.h	0	0	0	0	0	0	1	0	0	0	0
src/game/eric_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/erichelp.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/erichelp.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ericnet.cpp	7	0	0	0	0	1	10	0	0	0	0
src/game/ericnet.h	0	0	0	0	0	0	6	0	0	0	0
src/game/ericnet_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/ericnet_config_validation.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/estrings.cpp	0	0	0	0	0	7	0	0	0	0	0
src/game/estrings.h	0	0	0	0	0	0	0	0	0	0	0
src/game/evanhelp.cpp	0	0	0	0	0	0	0	0	0	2	0
src/game/evanhelp.h	0	0	0	0	0	0	0	0	0	0	0
src/game/event_progression.h	0	0	0	0	0	0	0	0	0	0	0
src/game/event_serialization.h	0	0	0	0	0	0	5	0	0	0	0
src/game/events.cpp	52	0	0	0	0	9	65	0	0	5	2
src/game/events.h	0	0	0	0	0	0	23	0	0	0	0
src/game/events_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/exitm.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/exitm.h	0	0	0	0	0	0	0	0	0	0	0
src/game/faction_ids.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fade.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fade.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fakebuts.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fakebuts.h	0	0	0	0	0	0	0	0	0	0	0
src/game/farload.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/farload.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fields.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fields.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fieldsav.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fieldsav.h	0	0	0	0	0	0	0	0	0	0	0
src/game/file_ani.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/file_ani.h	0	0	0	0	0	0	0	0	0	0	0
src/game/file_io.h	0	0	0	0	0	0	0	0	0	0	0
src/game/filedef.cpp	12	0	0	1	1	5	0	0	0	0	2
src/game/filedef.h	0	0	0	0	0	0	0	0	0	0	0
src/game/firepts.cpp	1	0	0	0	0	0	0	0	0	0	0
src/game/firepts.h	0	0	0	0	0	0	0	0	0	0	0
src/game/flcqueue.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/flcqueue.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fleet_maintenance.cpp	1	0	0	0	0	0	3	0	0	0	0
src/game/fleet_movement.h	0	0	0	0	0	0	8	0	0	0	0
src/game/fleet_summary.cpp	2	0	0	0	0	0	0	0	0	0	0
src/game/fleetpop.cpp	95	0	0	0	0	1	0	0	0	45	0
src/game/fleetpop.h	0	0	0	0	0	0	0	0	0	0	0
src/game/flt.cpp	3	0	0	0	0	0	0	0	0	2	0
src/game/flt.h	0	0	0	0	0	0	0	0	0	0	0
src/game/flt1.cpp	54	0	0	0	0	0	0	0	0	20	0
src/game/flt1.h	0	0	0	0	0	0	0	0	0	0	0
src/game/flt1_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/flt2.cpp	57	0	0	0	0	0	0	0	0	11	0
src/game/flt2.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fmtpara.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fmtpara.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fontdraw.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fontdraw.h	0	0	0	0	0	0	0	0	0	0	0
src/game/fonts.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/fonts.h	0	0	0	0	0	0	0	0	0	0	0
src/game/galaxy_geometry.h	0	0	0	0	0	0	0	0	0	0	0
src/game/game_origin.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/game_origin.h	0	0	0	0	0	0	0	0	0	0	0
src/game/game_overview_debug.cpp	11	0	0	0	0	0	0	0	0	0	0
src/game/game_rules.h	0	0	0	0	0	0	0	0	0	0	0
src/game/game_runtime.h	0	0	0	0	0	0	0	0	0	0	0
src/game/game_state.h	1	2	0	0	0	0	4	0	0	0	0
src/game/game_state_ops.h	0	0	0	0	0	0	9	0	0	0	0
src/game/game_wire_version.h	0	0	0	0	0	0	0	0	0	0	0
src/game/gendraw.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/gendraw.h	0	0	0	0	0	0	0	0	0	0	0
src/game/geo.cpp	12	0	0	0	0	0	10	0	0	0	0
src/game/geo.h	0	0	0	0	0	0	7	0	0	0	0
src/game/global.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/global.h	0	0	0	0	0	0	0	0	0	0	0
src/game/graphics.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/graphics.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ground_combat_rolls.h	0	0	0	0	0	0	0	0	0	0	1
src/game/ground_unit_limits.cpp	4	0	0	0	0	0	4	0	0	0	0
src/game/haccess.cpp	66	0	0	0	0	0	10	0	0	2	0
src/game/haccess.h	0	0	0	0	0	0	9	0	0	0	0
src/game/harold.cpp	76	0	0	0	0	11	10	0	0	42	0
src/game/harold.h	0	0	0	0	0	0	9	0	0	0	0
src/game/harold_queries.cpp	4	0	0	0	0	0	0	0	0	0	0
src/game/history_metadata.h	0	0	0	0	0	0	0	0	0	0	0
src/game/history_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/homegen.cpp	27	0	0	0	0	0	24	0	0	4	0
src/game/homegen.h	0	0	0	0	0	0	11	0	0	0	0
src/game/homegen_planets.cpp	9	0	0	0	0	0	9	0	0	0	0
src/game/hotpop.cpp	2	0	0	0	0	10	0	0	0	2	0
src/game/hotpop.h	0	0	0	0	0	0	0	0	0	0	0
src/game/info.cpp	29	0	0	0	0	8	0	0	0	15	0
src/game/info.h	0	0	0	0	0	0	0	0	0	0	0
src/game/info_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/init.cpp	1	0	0	0	0	0	0	0	0	0	0
src/game/init.h	0	0	0	0	0	0	0	0	0	0	0
src/game/initgame.cpp	29	0	0	0	1	45	10	0	0	15	5
src/game/initgame.h	0	0	0	0	0	0	7	0	0	0	0
src/game/initgame_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/initgame_rules.cpp	2	0	0	0	0	1	3	0	0	1	1
src/game/initship.cpp	42	0	0	0	0	4	40	0	1	0	0
src/game/initship.h	0	0	0	0	0	0	28	0	0	0	0
src/game/initship_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/initship_config_validation.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/internal_state_debug.cpp	96	0	0	0	0	0	1	0	0	2	0
src/game/invasion.cpp	19	0	0	0	0	0	23	0	0	0	1
src/game/invasion.h	0	0	0	0	0	0	14	0	0	0	0
src/game/invasion_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/jim.cpp	11	0	0	0	0	5	0	0	0	0	0
src/game/jim.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ken.cpp	5	0	0	0	0	0	3	0	0	0	0
src/game/ken.h	0	0	0	0	0	0	3	0	0	0	0
src/game/key.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/key.h	0	0	0	0	0	0	0	0	0	0	0
src/game/lbx_types.h	0	0	0	0	0	0	0	0	0	0	0
src/game/leader_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/leader_serialization.h	0	0	0	0	0	0	2	0	0	0	0
src/game/leader_slots.h	0	0	0	0	0	0	0	0	0	0	0
src/game/legacy_ids.h	0	0	0	0	0	0	0	0	0	0	0
src/game/legacy_ship_location_codec.h	0	0	0	0	0	0	0	0	0	0	0
src/game/legacy_sort.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/legacy_sort.h	0	0	0	0	0	0	0	0	0	0	0
src/game/line.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/line.h	0	0	0	0	0	0	0	0	0	0	0
src/game/list.cpp	1	0	0	0	0	0	0	0	0	1	0
src/game/list.h	0	0	0	0	0	0	0	0	0	0	0
src/game/loader.cpp	0	0	0	0	0	1	0	0	0	0	0
src/game/loader.h	0	0	0	0	0	0	0	0	0	0	0
src/game/loadsave.cpp	1	0	0	1	0	75	0	0	0	12	0
src/game/loadsave.h	0	0	0	0	0	0	0	0	0	0	0
src/game/loadsave_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/lostship.cpp	1	0	0	0	0	0	2	0	0	0	0
src/game/lostship.h	0	0	0	0	0	0	3	0	0	0	0
src/game/mainmenu.cpp	0	0	0	1	0	4	0	0	0	10	0
src/game/mainmenu.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mainmenu_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/mainpups.cpp	124	0	0	0	0	5	0	0	0	17	6
src/game/mainpups.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mainscr.cpp	162	0	0	2	0	30	1	0	0	153	6
src/game/mainscr.h	0	0	0	0	0	0	1	0	0	0	0
src/game/mainscr2.cpp	22	0	0	0	0	16	0	0	0	27	0
src/game/mainscr2.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mainscr_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/mainscr_debug.cpp	25	0	0	0	0	0	0	0	0	0	0
src/game/mainscr_hotkeys.cpp	0	0	0	0	0	0	0	0	0	3	0
src/game/mainscr_hud.cpp	5	0	0	0	0	3	0	0	0	1	0
src/game/mainscr_main.cpp	30	0	0	0	0	3	0	0	0	54	0
src/game/mainscr_network.cpp	50	0	0	0	0	9	0	0	0	7	0
src/game/mainscr_view.cpp	6	0	0	0	0	0	0	0	0	13	0
src/game/maintain.cpp	0	0	0	0	0	0	11	0	0	0	0
src/game/maintain.h	0	0	0	0	0	0	5	0	0	0	0
src/game/maintain_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/map_scale.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mapgen.cpp	50	0	0	0	0	0	38	0	0	1	0
src/game/mapgen.h	0	0	0	0	0	0	24	0	0	0	0
src/game/mapgen_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/mapgen_layout.cpp	25	0	0	0	0	0	19	0	0	5	2
src/game/mapgen_names.cpp	1	0	0	0	0	0	1	0	0	0	0
src/game/message_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/misc.cpp	0	0	0	0	0	2	0	0	0	0	0
src/game/misc.h	0	0	0	0	0	0	0	0	0	0	0
src/game/missile_rules.cpp	5	0	2	0	0	0	5	2	0	0	0
src/game/missile_tracking.cpp	5	0	9	0	0	0	8	15	0	0	0
src/game/missile_tracking.h	0	0	3	0	0	0	0	2	0	0	0
src/game/mouse.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/mouse.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mouse_wheel.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/movebox.cpp	24	0	0	0	0	0	0	0	0	59	0
src/game/movebox.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mox.cpp	2	0	0	0	0	1	0	0	0	0	0
src/game/mox.h	0	0	19	12	0	0	0	0	0	0	0
src/game/mox2.cpp	1	0	0	0	0	20	0	0	0	6	1
src/game/mox2.h	0	0	0	0	0	0	0	0	0	0	0
src/game/mox2_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/msg.cpp	44	0	0	0	0	1	5	0	0	2	0
src/game/msg.h	0	0	0	0	0	0	4	0	0	0	0
src/game/msg_queue.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/msg_queue.h	0	0	0	0	0	0	2	0	0	0	0
src/game/multplay.cpp	34	0	0	3	0	16	0	0	0	17	0
src/game/multplay.h	0	0	0	0	0	0	0	0	0	0	0
src/game/multplay_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/multplay_fields.cpp	13	0	0	0	0	2	0	0	0	3	0
src/game/namestar.cpp	7	0	0	0	0	0	0	0	0	0	0
src/game/namestar.h	0	0	0	0	0	0	0	0	0	0	0
src/game/nebula_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/net_host_selection.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/netadapter.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/netadapter.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netcode.cpp	1	0	0	0	0	0	0	0	0	2	0
src/game/netcode.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netcode_bootstrap.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/netcode_bootstrap.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netmox.cpp	179	1	0	1	0	1	12	0	1	32	1
src/game/netmox.h	0	0	0	0	0	0	4	0	0	0	0
src/game/netproto.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/netproto.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netstart.cpp	54	0	0	0	0	24	0	0	0	10	1
src/game/netstart.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netstart_position.cpp	9	0	0	0	0	0	0	0	0	3	0
src/game/netstart_roster.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netstrat.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/netstrat.h	0	0	0	0	0	0	0	0	0	0	0
src/game/netturn.cpp	41	0	0	0	0	0	0	0	0	9	1
src/game/netturn.h	0	0	0	0	0	0	0	0	0	0	0
src/game/newgame.cpp	4	0	0	0	0	12	1	0	0	9	0
src/game/newgame.h	0	0	0	0	0	0	0	0	0	0	0
src/game/newgame_options.cpp	0	0	0	0	0	18	0	0	0	0	0
src/game/newgame_options.h	0	0	0	0	0	0	0	0	0	0	0
src/game/newpup.cpp	2	0	0	0	0	0	0	0	0	1	0
src/game/newpup.h	0	0	0	0	0	0	0	0	0	0	0
src/game/newtech.cpp	6	0	0	0	0	0	7	0	0	0	0
src/game/newtech.h	0	0	0	0	0	0	4	0	0	0	0
src/game/newtech_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/nextturn.cpp	3	0	0	0	3	0	6	0	0	9	0
src/game/nextturn.h	0	0	0	0	0	0	5	0	0	0	0
src/game/nextturn_runtime.cpp	9	0	0	0	0	1	1	0	0	9	0
src/game/notice_serialization.h	0	0	0	0	0	0	5	0	0	0	0
src/game/npcdiplo.cpp	26	0	0	0	0	0	14	0	0	0	7
src/game/npcdiplo.h	0	0	0	0	0	0	7	0	0	0	0
src/game/npcdiplo_rules.cpp	3	0	0	0	0	0	3	0	0	0	0
src/game/object_ids.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ocpolpup.cpp	1	0	0	0	0	0	0	0	0	0	0
src/game/ocpolpup.h	0	0	0	0	0	0	0	0	0	0	0
src/game/officer.cpp	145	0	0	0	0	6	40	0	0	43	5
src/game/officer.h	0	0	0	0	0	0	29	0	0	0	0
src/game/officer_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/officer_orders.h	0	0	0	0	0	0	7	0	0	0	0
src/game/officer_roster.h	0	0	0	0	0	0	0	0	0	0	0
src/game/officer_rules.cpp	14	0	0	0	0	0	10	0	0	1	0
src/game/orion2.h	0	0	0	0	0	0	0	0	0	0	0
src/game/orion2_consts.h	0	0	0	0	0	0	0	0	0	0	0
src/game/orion2_str.h	0	0	0	0	0	0	0	0	0	0	0
src/game/palette.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/palette.h	0	0	0	0	0	0	0	0	0	0	0
src/game/palstore.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/palstore.h	0	0	0	0	0	0	0	0	0	0	0
src/game/paragrph.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/paragrph.h	0	0	0	0	0	0	0	0	0	0	0
src/game/planet_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/planet_environment.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/planet_pruning.h	0	0	0	0	0	0	2	0	0	0	0
src/game/planet_reference.h	0	0	0	0	0	0	0	0	0	0	0
src/game/planet_serialization.h	0	0	0	0	0	0	2	0	0	0	0
src/game/planet_summary.cpp	71	0	0	0	0	0	0	0	0	13	0
src/game/planning_context.h	0	0	0	0	0	0	0	0	0	0	0
src/game/platform.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/platform.h	0	0	0	0	0	0	0	0	0	0	0
src/game/player_bitmap.h	0	0	0	0	0	0	0	0	0	0	0
src/game/player_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/player_network_serialization.h	2	0	0	0	0	0	4	0	0	0	0
src/game/player_orders.h	0	0	0	0	0	0	10	0	0	0	0
src/game/player_roster.h	0	0	0	0	0	0	4	0	0	0	0
src/game/plntsum.cpp	49	0	0	0	0	0	0	0	0	10	0
src/game/plntsum.h	0	0	0	0	0	0	0	0	0	0	0
src/game/plntsum_environment.cpp	1	0	0	0	0	0	0	0	0	0	0
src/game/pop.h	0	0	0	0	0	0	0	0	0	0	0
src/game/production_orders.cpp	0	0	0	0	0	0	9	0	0	0	0
src/game/production_orders.h	0	0	0	0	0	0	9	0	0	0	0
src/game/production_rules.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/production_rules.h	0	0	0	0	0	0	0	0	0	0	0
src/game/race_display.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/racecust.cpp	1	0	0	0	0	1	1	0	0	0	0
src/game/racecust.h	0	0	0	0	0	0	1	0	0	0	0
src/game/racecust_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/racecust_config_validation.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/raceopt.cpp	2	0	0	0	0	4	0	0	0	0	0
src/game/raceopt.h	0	0	0	0	0	0	0	0	0	0	0
src/game/raceopt_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/raceopt_display.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/racerprt.cpp	6	0	0	0	0	0	0	0	0	1	0
src/game/racerprt.h	0	0	0	0	0	0	0	0	0	0	0
src/game/racescrn.cpp	23	0	0	0	0	3	0	0	0	22	0
src/game/racescrn.h	0	0	0	0	0	0	0	0	0	0	0
src/game/racesel.cpp	0	0	0	0	0	0	0	0	0	20	1
src/game/racesel.h	0	0	0	0	0	0	0	0	0	0	0
src/game/racesel_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/random.cpp	3	0	0	0	0	0	0	0	0	0	0
src/game/random.h	1	0	0	0	0	0	1	0	0	0	0
src/game/reduce.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/reduce.h	0	0	0	0	0	0	0	0	0	0	0
src/game/refit_order.cpp	0	0	0	0	0	0	4	0	0	0	0
src/game/refit_order.h	0	0	0	0	0	0	5	0	0	0	0
src/game/regions.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/regions.h	0	0	0	0	0	0	0	0	0	0	0
src/game/remap.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/remap.h	0	0	0	0	0	0	0	0	0	0	0
src/game/replace.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/replace.h	0	0	0	0	0	0	0	0	0	0	0
src/game/report.cpp	60	0	0	0	0	7	12	0	0	8	1
src/game/report.h	3	0	0	0	0	0	8	0	0	0	0
src/game/report_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/report_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/research_completion.cpp	1	0	0	0	0	0	1	0	0	0	0
src/game/resource_refresh.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/runtime_snoops_debug.cpp	41	0	0	0	0	0	0	0	0	0	0
src/game/russ.cpp	14	0	0	0	0	1	7	0	0	3	2
src/game/russ.h	0	0	0	0	0	0	8	0	0	0	0
src/game/save_load_smoke.cpp	2	0	0	0	0	12	0	0	0	2	0
src/game/save_load_smoke.h	0	0	0	0	0	0	0	0	0	0	0
src/game/save_sections.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/save_sections.h	0	0	0	0	0	0	0	0	0	0	0
src/game/savegame.cpp	23	2	0	7	0	2	9	0	0	0	0
src/game/savegame.h	0	0	0	0	0	0	0	0	0	0	0
src/game/savegame_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/CMakeLists.txt	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/dirty_regions.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/dirty_regions.h	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/hqx.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/hqx.h	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/mmpx.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/mmpx.h	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/scaler.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scalers/scaler.h	0	0	0	0	0	0	0	0	0	0	0
src/game/science.cpp	5	0	0	0	0	4	0	0	0	3	0
src/game/science.h	0	0	0	0	0	0	0	0	0	0	0
src/game/score.cpp	23	0	0	0	0	3	0	0	0	0	12
src/game/score.h	0	0	0	0	0	0	0	0	0	0	0
src/game/score_calculation.cpp	13	0	0	0	0	0	0	0	0	0	0
src/game/score_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scroll.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/scroll.h	0	0	0	0	0	0	0	0	0	0	0
src/game/serialization.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/session_state.h	0	0	0	1	0	0	0	0	0	0	0
src/game/settings.h	0	0	0	0	0	0	0	0	0	0	0
src/game/settler.cpp	5	0	0	0	0	0	8	0	0	0	0
src/game/settler.h	0	0	0	0	0	0	7	0	0	0	0
src/game/settler_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/settler_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/settler_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/setvesa.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/setvesa.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sha256.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/sha256.h	0	0	0	0	0	0	0	0	0	0	0
src/game/shear.cpp	0	0	0	0	0	0	0	0	0	0	1
src/game/shear.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_config.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_ids.h	0	0	0	0	0	0	21	0	0	0	0
src/game/ship_location.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_location_queries.h	0	0	0	0	0	0	0	0	0	0	0
src/game/ship_reservations.cpp	0	0	0	0	0	0	1	0	0	0	0
src/game/ship_retirement.cpp	3	0	0	0	0	0	1	0	0	0	0
src/game/ship_scrap.cpp	0	0	0	0	0	0	6	0	0	0	0
src/game/ship_scrap.h	0	0	0	0	0	0	5	0	0	0	0
src/game/ship_serialization.h	0	0	0	0	0	0	2	0	0	0	0
src/game/ship_slots.h	0	0	0	0	0	0	15	0	0	0	0
src/game/shipmove.cpp	15	0	0	0	0	0	44	0	0	5	0
src/game/shipmove.h	0	0	0	0	0	0	20	0	0	0	0
src/game/shipmove_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/ships.cpp	24	0	0	0	0	1	4	0	0	10	0
src/game/ships.h	0	0	0	0	0	0	3	0	0	0	0
src/game/shipstak.cpp	35	0	0	0	0	0	0	0	0	2	0
src/game/shipstak.h	0	0	0	0	0	0	0	0	0	0	0
src/game/shipstak_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/sizes.h	0	0	0	0	0	0	0	0	0	0	0
src/game/smack.cpp	0	0	0	0	0	2	0	0	0	0	0
src/game/smack.h	0	0	0	0	0	0	0	0	0	0	0
src/game/smacker_ffmpeg/smacker.h	0	0	0	0	0	0	0	0	0	0	0
src/game/smacker_ffmpeg/smacker_ffmpeg.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/smckplay.cpp	0	0	0	0	0	3	0	0	0	0	0
src/game/smckplay.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sound.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/sound.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sound_types.h	0	0	0	0	0	0	0	0	0	0	0
src/game/special.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/special.h	0	0	0	0	0	0	0	0	0	0	0
src/game/spy.cpp	0	0	0	0	0	0	10	0	0	0	0
src/game/spy.h	0	0	0	0	0	0	6	0	0	0	0
src/game/spy_actions.cpp	3	0	0	0	0	0	5	0	0	0	0
src/game/spy_bonus.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/spy_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/spy_config_validation.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/star_data.h	0	0	0	0	0	0	0	0	0	0	0
src/game/star_destination.h	0	0	0	0	0	0	0	0	0	0	0
src/game/star_destination_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/star_queries.h	0	0	0	0	0	0	12	0	0	0	0
src/game/star_serialization.h	0	0	0	0	0	0	2	0	0	0	0
src/game/star_surrender.h	0	0	0	0	0	0	0	0	0	0	0
src/game/star_surrender_codec.h	0	0	0	0	0	0	0	0	0	0	0
src/game/star_surrender_serialization.h	0	0	0	0	0	0	3	0	0	0	0
src/game/strbuild.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/strbuild.h	0	0	0	0	0	0	0	0	0	0	0
src/game/string.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/string.h	0	0	0	0	0	0	0	0	0	0	0
src/game/string_overrides.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/string_overrides.h	0	0	0	0	0	0	0	0	0	0	0
src/game/strings.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/strings.h	0	0	0	0	0	0	0	0	0	0	0
src/game/struct.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/struct.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sys.cpp	90	0	0	0	0	0	0	0	0	31	0
src/game/sys.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sysfont.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/sysfont.h	0	0	0	0	0	0	0	0	0	0	0
src/game/sysfont_font_pixel_data.inc	0	0	0	0	0	0	0	0	0	0	0
src/game/system_summary.cpp	2	0	0	0	0	0	0	0	0	0	0
src/game/tactical_final_fire.h	0	0	0	0	0	0	0	0	0	0	0
src/game/tactical_firing.h	0	0	0	0	0	0	1	1	0	0	0
src/game/tactical_launch.h	0	0	0	0	0	0	0	1	0	0	0
src/game/tactical_motion.h	0	0	3	0	0	0	0	0	0	0	0
src/game/tech.cpp	29	0	0	0	0	2	0	0	0	32	0
src/game/tech.h	0	0	0	0	0	0	0	0	0	0	0
src/game/tech_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/tech_grant_context.h	0	0	0	0	0	0	0	0	0	0	0
src/game/tech_selection.cpp	0	0	0	0	0	0	2	0	0	0	0
src/game/techdata.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/techdata.h	0	0	0	0	0	0	0	0	0	0	0
src/game/techinit.cpp	3	0	0	0	0	1	4	0	0	0	0
src/game/techinit.h	0	0	0	0	0	0	4	0	0	0	0
src/game/techinit_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/text_format.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/text_format.h	0	0	0	0	0	0	0	0	0	0	0
src/game/text_format_config.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/textbox.cpp	0	0	0	0	0	1	0	0	0	0	0
src/game/textbox.h	0	0	0	0	0	0	0	0	0	0	0
src/game/time.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/time.h	0	0	0	0	0	0	0	0	0	0	0
src/game/timer.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/timer.h	0	0	0	0	0	0	0	0	0	0	0
src/game/trade.cpp	3	0	0	0	0	0	11	0	0	0	0
src/game/trade.h	0	0	0	0	0	0	2	0	0	0	0
src/game/turn_network_serialization.h	0	0	0	0	0	0	0	0	0	0	0
src/game/turn_oracle.cpp	4	0	0	0	0	8	0	0	0	2	2
src/game/turn_oracle.h	0	0	0	0	0	0	0	0	0	0	0
src/game/turn_oracle_history.cpp	0	0	0	0	0	0	5	0	0	0	0
src/game/turn_oracle_history.h	0	0	0	0	0	0	0	0	0	0	0
src/game/turnsum.cpp	2	0	0	0	0	0	0	0	0	1	0
src/game/turnsum.h	0	0	0	0	0	0	0	0	0	0	0
src/game/types.h	0	0	0	0	0	0	0	0	0	0	0
src/game/user_paths.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/user_paths.h	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs.h	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs_detail.h	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs_file.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs_lbx.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs_path.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/vfs_zip.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/video.cpp	0	0	0	0	0	0	0	0	0	0	0
src/game/video.h	0	0	0	0	0	0	0	0	0	0	0
src/game/video_scan_bounds.h	0	0	0	0	0	0	0	0	0	0	0
```

</details>

## Outstanding state/world propagation work queue

Audit basis: `0233758d` plus the tested, unstaged captain/governor assignment
patch. Scanned tracked C/C++ sources and headers across `src/game`, `src/lua`,
`src/config`, `src/network`, startup, tools, and test support, then followed
gameplay call chains, including calls that reach live resources indirectly.
This is a source inventory, not a proof that every path is detached-safe. A
`current_state` match alone is not a defect: it may be the intended live entry
point, an identity check gating live effects, or a read used only to draw UI.

**Finish line for the current scope:** native main-world operations can read and
mutate the supplied `game::s_game_state` under the same installed native rules
and resources. Keep live adapters for presentation, player decisions, network
coordination, and save/load publication. Use `&` for a required mutable world,
`const &` for a read-only query, and IDs/tagged destinations for retained
identity. Keep deliberate slot traversal, local scratch rows and arena indexes,
historical codecs, RNG draw order, and live phase boundaries. Do not move UI
scratch into the world or require independent mods/tactical battles to close
this scope.

### Main-world patches, in suggested order

- [x] **W01 — Production presets and custom autobuild.** Thread the
      world through the whole [`BUILD_QUEUE::Apply` interpreter](src/game/build_queue.cpp#L361):
      orbital/buildability checks, template allocation, merge/repeat handling,
      clear/refit retirement, buy/unbuy, and final recalculation. Route the
      colony, empire, and custom-autobuild entry points through it. Preserve
      [`Prompt_For_Autobuild_Queue`](src/game/colony_main.cpp#L44) and the live
      [turn-start checkpoint](src/game/mainscr.cpp#L2657); do not move preset
      application into ordinary production just because it can take a world.
      Extend [`build_queue_test.cpp`](tests/unit/build_queue_test.cpp) with
      sparse keys, bought heads, failed replacement, and a two-world preset
      run. Reuse supplied-world hull creation,
      [`Colony_Buy_Outright`](src/game/colcalc.cpp#L1777), and
      [`Unbuy_Product`](src/game/build_queue.cpp#L509).
- [x] **W02 — AI ship design and tech-grant resource inputs.** The world-taking
      [`Auto_Design_Ship`](src/game/aidesign.cpp#L1377) still calls
      [`Get_Ship_Design_Name`](src/game/design.cpp#L1216), which uses the live
      LBX allocator, and has a special-design name from `KEN`. Supply prepared
      naming data or a resource query at the design boundary. Follow through
      [`Init_Ship_Designs` / `Update_Player_Ship_Designs`](src/game/initship.cpp#L303),
      Doom Star creation/refits, and [`Player_Gets_Tech_App`](src/game/colcalc_main.cpp#L589).
      Check native tactical design refresh as well as strategic designs, and
      test the NPC tech-grant path without live screen allocations. Preserve
      names, variant RNG, build pricing, and template selection in live play.
      Do not redo AI refit installation, which already uses [`refit_order`](src/game/refit_order.cpp).
- [x] **W03 — Player queue edits, purchases, and building disposal.** Extract
      the durable commits from [`colbldg.cpp`](src/game/colbldg.cpp#L2201) and
      [`Tested_Colony_Buys_Outright`](src/game/colony_main.cpp#L736): enqueue or
      cancel keyed hulls, publish edited order, and change treasury/paid progress
      only after approval. Include building scrap and its per-turn limit in
      [`colony_policy.cpp`](src/game/colony_policy.cpp#L4) and the screen caller.
      Reuse [`colony_queue.h`](src/game/colony_queue.h) and supplied refund,
      creation, and removal operations. Keep `current_item`, drag/repeat edits,
      confirmation, and redraw live; test queue-head changes, retained/repeated
      hulls, stale prompts, and cancellation in `colbldg_test` / `colony_queue`.
- [x] **W04 — Officer hire, release, and offer decisions.** Complete the
      lifecycle around [`Hire_Officer`, `Dismiss_Officer`, and `Move_Officer_To_Limbo`](src/game/officer.cpp#L1458)
      and [`Has_Officer_For_Hire`](src/game/report.cpp#L549). Reuse the existing
      world-taking pricing, `Set_Officer_To_Player`, `Deassign_Officer`, and
      route warning helpers. Commit cost, offer/timer, XP/status, reciprocal
      links, and any necessary fleet/colony refresh to the requested world;
      retain live notification and refresh order. Audit callers of
      [`Move_Officer_To_Pool`](src/game/officer.cpp#L2643), which clears links
      on either world but only refreshes fleets/economy immediately on live.
      Decide refresh timing at each caller rather than adding a blanket
      refresh (AI refits and retirements can have their own phase). Check
      rejected/stale offers, relocation with a navigator, and governor release.
      Captain/governor assignment was published separately in `54968122`;
      [`officer_orders.h`](src/game/officer_orders.h) now also covers hire and release.
- [x] **W05 — Player colony founding, base orders, and report decisions.**
      Separate [`REPORT::Colonization`](src/game/report.cpp#L205) and the
      planet/system selection adapters from the accepted action: issue or
      cancel a keyed settlement order, found/upgrade a colony or outpost,
      consume a ship/base, or scrap a colony base. Reuse the supplied-world
      [`COLONIZE` primitives](src/game/colonize.cpp#L188) rather than replacing
      the founding rules. Specify which report-progress bits change on accept,
      decline, or already-consumed target. Test stale keys after a prompt,
      home-system vs distant founding, and the base/ship alternatives in
      [`report_test.cpp`](tests/unit/report_test.cpp) and
      [`colonize_test.cpp`](tests/unit/colonize_test.cpp).
- [x] **W06 — Other durable player decisions.** Group the remaining commands
      by domain, not screen: proposal response/gifts/tribute and spy orders
      ([`dip_scrn_main.cpp`](src/game/dip_scrn_main.cpp#L369),
      [`spy_actions.cpp`](src/game/spy_actions.cpp)); research selection,
      breakthrough acknowledgment, and evolutionary picks
      ([`tech.cpp`](src/game/tech.cpp), [`report.cpp`](src/game/report.cpp#L580));
      tax/occupation policy and persistent renames
      ([`mainpups.cpp`](src/game/mainpups.cpp#L242),
      [`colony_policy.cpp`](src/game/colony_policy.cpp), [`namestar.cpp`](src/game/namestar.cpp#L232)).
      Extract only remaining world writes and action validation; reuse
      `diplomac`, `newtech`, and existing spy actions that already take state.
      Keep discovery/notice display, the prompt queue, and local map/edit
      buffers outside the world. Check accepted, declined, stale, and
      wrong-owner actions. Split into domain-sized patches as needed.
- [x] **W07 — Live encounter decisions and post-battle commit.**
      [`combfind.cpp`](src/game/combfind.cpp) already has a world-taking search,
      strategic resolver, retreat/discovery pass, and automated colony victory.
      Finish the residual host/local committed choices: target and colony
      outcome selection, human bombardment/invasion results, Dragon bribe,
      relation/notice updates, and the transition from result to persistent
      settlement. Reuse the existing resolvers where outcomes match. Keep
      prompts, presentation, network checkpoints, and human/tactical resolver
      policy outside; do not re-run encounters or rescan the fleet census
      after retreats. Extend [`event_notices_test.cpp`](tests/unit/event_notices_test.cpp)
      with representative chosen outcomes and canceled/stale plans.
- [x] **W08 — Event/report completion at the session edge.**
      [`events.cpp`](src/game/events.cpp#L2065) uses a live deferred-monster
      slot and clears durable event targets during display; the live turn
      [`Run_Turn`](src/game/nextturn.cpp#L25) clears the deferred target at
      its existing checkpoint. Separate report payload preparation from the
      world writes that acknowledge a notice or clear its target. Audit
      single-player/hotseat ordering and keep multiplayer notification policy
      in the live adapter. Test viewing vs acknowledgment, the hotseat
      deferral, and save/load at the affected checkpoint. Do not redo event
      scheduling, `Event_Twiddle`, or notice generation already on the world.
- [x] **W09 — Retained identity and compatibility edges.** Finish the
      `Ship_Row` / `Ship_Key_At_Row` caller pass in
      [`ship_ids.h`](src/game/ship_ids.h), AI assessment and movement, combat
      sync, Lua, and the UI retained-selection adapters. Use explicit slot
      APIs for *actual* traversal/layout; replace row identity in delayed
      work and cross-boundary references. In [`combfind.h`](src/game/combfind.h)
      and its callers, distinguish retained star/destination/colony IDs from
      search rows and the Antares sentinel. Retire legacy lookup paths only
      after proving imports and old notices no longer rely on them. Require
      sparse-key, reorder/retirement, and cross-save-version coverage; leave
      released codecs alone. Treat the record alignment and domain namespace
      follow-ups as cleanup when touching these records, not a mass rename.
- [x] **W10 — Native setup integration and end-to-end closure.**
      [`Generate_Native_Campaign_From_Preset`](src/game/initgame.cpp#L336)
      composes preset preparation and campaign generation on a private draft,
      then returns the placement inputs for future turns. It uses caller
      names/leader records and the installed native rules and resources; it
      does not bind the live game or run Lua setup. The campaign integration
      test compares the two setup paths, checks rollback, and interleaves
      three turns across matching and distinct campaigns with separate AI
      state, production, and a pending event. Dedicated tests exercise the
      scheduled encounter, Council, and NPC tech/design paths; the short
      campaign fixture is not intended to trigger every one of those paths.
      The live turn benchmark and its profiling checkpoint were removed from
      the migration changes; the campaign integration tests remain.

### Separate follow-ups when broader isolation is required

W01–W10 close the native strategic main-world scope under one installed
ruleset and asset set. The categories below are separate projects, not
unfinished W-items. The Linux GCC and live two-peer `/4` runs are
[validation gates](#closeout-checks), not conversion work. Close those gates
before expanding scope. If deeper isolation is the next goal, start with
Lua galaxy candidate binding (X03): it has a concrete live-state swap to remove.

- [ ] **X01 — Tactical execution.** Tactical fleet, ground/orbital/Antares
      loadouts and [settlement](src/game/combat_lifecycle.cpp#L723) already take
      supplied world data. A detached tactical encounter still needs an owned
      [`s_combat_context`](src/game/combat_context.h), explicit fleet/colony and
      rules inputs, and a driver for round ordering, movement, AI, damage,
      boarding/capture, Artemis interception, and result publication. Start
      with [`Tactical_Combat`](src/game/combinit.cpp) and
      [`Tactical_Bombardment`](src/game/combat_attacks.cpp#L300); trace helpers
      such as `cmbtfir2_boarding.cpp` that write persistent ship/officer state
      mid-battle. Keep tactical unit indices, drawing, audio, control input,
      and network waits separate. Only close this with native tactical
      regressions; a strategic replay or a detached loader is not sufficient.
    - [x] Run the [live tactical round](src/game/combat_lifecycle.cpp) without
          an action adapter. Preserve side ordering, initiative and Time Warp
          passes, winner probes, collapse and end-of-round timing. Initiative
          comparison, outcome evaluation, pass eligibility, missile reactivation,
          and shield recharge accept explicit inputs; collapse and complete
          round execution still belong to the live arena.
    - [x] Pass the world and arena through tactical speed, defensive range,
          and start-of-turn preparation. Use arena data for cloak timers,
          movement and turning costs, and pending retreat eligibility.
    - [x] Keep live rotation and straight-line steps in order via
          [`cmbtmov1.cpp`](src/game/cmbtmov1.cpp), without injected
          motion or defense rules. Apply retreat status and clear continuing
          links in the supplied arena after the live post-rotation recheck.
    - [x] Advance flyers in the supplied arena and compute launch speed from
          the supplied world. Preserve interceptor ordering, range decay,
          and the pre-clamp approach point. The live prediction probe restores
          the classic four direct-flyer fields, not all combat mutations.
    - [x] Land returning flyers, retire flyer slots, and clear pursuit history
          in the supplied arena. Use the supplied world's RNG for ordnance
          hit rolls. Preserve hit and shield arc
          order, temporary weapon masks, and the stop on target death.
    - [x] Apply non-planet weapon damage in the supplied arena, from shield
          absorption and armor through weighted subsystem damage, casualties,
          and movement refresh. Draw hit selection and casualties from the
          supplied world. Keep live fleet-stat refresh at the existing damage
          checkpoints.
    - [x] Compute attack, beam defense, missile evade, and fleet ordnance from
          the supplied world and arena. Refresh ratings and movement directly
          after subsystem damage, and refresh the arena and ordnance together
          after continuing effects end. Preserve stasis exclusions and jammer
          de-duplication.
    - [x] Resolve a validated ship-to-ship beam shot in the supplied world and
          arena, including autofire rolls, enveloping hits, reflected damage,
          and spending the slot shot. Live firing supplies range and shield
          arcs and still owns weapon selection, destruction, and presentation.
    - [x] Share the firing-slot sequencer with a supplied-world ship-to-ship
          beam action. Preserve eligibility, refill, cloak transitions, shot
          order, and death checkpoints. Live firing still handles geometry,
          pre-weapon effects, non-beam dispatch, and unit destruction.
    - [x] Share flyer slot allocation, launch initialization, opening flight,
          and stack merge with a supplied-arena beam and flyer action. Preserve
          torpedo cooldown and ammo spending even when allocation fails. The
          caller supplies geometry and loadout; supported arrivals resolve
          directly.
    - [x] Resolve ordinary missile and torpedo impacts on non-planet ships
          in the supplied arena: lightning, approach bearing, evasion, volley
          damage, and direct flyer retirement. Run supplied beam point defense
          directly and report ship death to the caller.
    - [x] Share final-fire slot selection and beam damage to flyers. Run
          point-defense beams in the supplied arena, preserving temporary
          weapon masks, pending kills, and impact RNG order.
    - [x] Retarget flyers and reconsider fighter pursuit in the supplied world
          and arena. Use its geometry, planetary defenses, guidance tech, and
          chase history. Retiring a flyer also reassigns or retires its
          pursuers in that arena.
    - [x] Share ordinary fighter beam and bomb strikes against ships and
          fighter beam strikes against flyers. Resolve those arrivals,
          return-to-carrier decisions, and bay landings in the supplied
          arena. Keep final-fire effects and ship destruction at the caller.
    - [x] Keep live ship destruction direct: guard re-entry, clear links,
          execute the existing blast before source removal, reassign flyers,
          and transfer Crystal escorts before notification. Occupancy rebuild
          accepts a supplied arena; blast execution is still live (C03).
    - [ ] Move the remaining action effects off the live arena: final-fire
          rockets and Spatial Compressor, non-fighter flyer-on-flyer impacts,
          pre-weapon and special-weapon effects,
          spherical blast damage and capture,
          teleportation, and post-move tractor cleanup. Preserve the live
          prediction probe's partial restoration when converting its callers.
          Convert planetary damage, boarding, and AI decisions, sharing rules
          and keeping RNG with the supplied world. Move remaining flyer
          ratings, repair, and special-state updates with their consumers.
    - [ ] Compose a caller-owned deployment and interception setup, actual
          action execution, and persistent aftermath. Validate an encounter
          that exercises real actions across separate worlds and arenas down
          to ship/officer/colony effects; test tactical bombardment and the
          remaining live network integration separately. A scripted round
          trace tests ordering, not combat resolution.
      Round-driver checkpoint: nine focused targets and all 135 macOS
      ASan/UBSan targets passed. All 1,000 pinned strategic turns matched;
      this is not end-to-end tactical parity. Receipts:
      `out/oracle-validation/tactical-round-8k8_yx_q/`.
      Turn-preparation checkpoint: 11 focused targets and all 135 macOS
      ASan/UBSan targets passed. All 1,000 pinned strategic turns matched;
      the live retreat adapter still owns rotation and its combat effects.
      Receipts: `out/oracle-validation/tactical-prepare-lcsxvwk3/`.
      Motion checkpoint: 11 focused targets and all 135 macOS ASan/UBSan
      targets passed. All 1,000 pinned strategic turns matched. The live
      adapter still resolves missiles, defensive fire, and retreat retargeting
      and stat refresh. Receipts: `out/oracle-validation/tactical-motion-xf2z_3x4/`.
      Flyer-travel checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 1,000 pinned strategic turns matched.
      Hit resolution and defensive fire still require live adapters.
      Receipts: `out/oracle-validation/tactical-pursuit-_ysfrrag/`.
      Impact-dispatch checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 1,000 pinned strategic turns matched.
      Firing and damage application still use live adapters. Receipts:
      `out/oracle-validation/tactical-impact-qdb1ke5s/`.
      Unit-damage checkpoint: 12 focused targets and all 135 macOS ASan/UBSan
      targets passed. All 2,000 pinned strategic turns from `471ef282`
      matched. Direct tests exercise real shield, armor, and subsystem
      damage in a private arena. Receipts:
      `out/oracle-validation/tactical-unit-damage-6aqs2dhd/`.
      Combat-ratings checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Private-arena tests cover officer and jammer effects,
      ordnance refresh, and ratings after computer damage. Receipts:
      `out/oracle-validation/tactical-ratings-e3sybbz7/`.
      Beam-shot checkpoint: 12 focused targets and all 135 macOS ASan/UBSan
      targets passed; all 2,000 pinned strategic turns from `471ef282`
      matched. A live/private comparison checks enveloping damage, reflected
      autofire, shot spending, and RNG order. Receipts:
      `out/oracle-validation/tactical-beam-kbsadqbz/`.
      Firing-action checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Private-arena tests exercise live-equivalent beam
      slot gating, refill, decloak, and the stop on a lethal hit. Receipts:
      `out/oracle-validation/tactical-fire-action-epa00uda/`.
      Flyer-launch checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. A live/private comparison covers mixed firing,
      opening flight, fighter-stack merging, and spending shots at capacity.
      Receipts: `out/oracle-validation/tactical-launch-q4pryp3l/`.
      Ordnance-impact checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Private-arena tests exercise a real MIRV launch
      through impact and retirement, and lightning before final fire.
      Receipts: `out/oracle-validation/tactical-ordnance-impact-8eq8c7de/`.
      Final-beam-fire checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Live/private tests compare ordinary and seeking
      interception, weapon mask restoration, surviving damage, and RNG.
      Receipts: `out/oracle-validation/tactical-final-fire-71dognas/`.
      Flyer-targeting checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Private-arena tests cover guidance-dependent
      retargeting after retirement and once-per-round chase observations.
      Receipts: `out/oracle-validation/tactical-pursuit-state-d38sh1g5/`.
      Fighter-strike checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Live/private tests cover heavy-fighter strikes
      against ships and flyers, RNG order, and landing back in the bay.
      Receipts: `out/oracle-validation/tactical-fighter-strike-kaita5cl/`.
      Ship-destruction checkpoint: 12 focused targets and all 135 macOS
      ASan/UBSan targets passed; all 2,000 pinned strategic turns from
      `471ef282` matched. Private-arena tests cover chained destruction,
      Crystal escort transfer, link cleanup, and occupancy before notification.
      Receipts: `out/oracle-validation/tactical-destruction-p81mf7qb/`.
- [ ] **X02 — Independent native rules and resources.**
      [`s_game_runtime`](src/game/game_runtime.h) owns prepared config/Lua
      metadata. It does not remove shared bindings to mutable `*_config.cpp`,
      `TECHDATA`, or assets. Extend the explicit research context pattern to
      consumers that need different rules: design and cost/buildability,
      economy/production, AI weights, movement, events/progression, combat,
      and generation. Supply resources at the actual consumer, not by swapping
      the active game during simulation. Validate two different rulesets and
      resource selections without mutating the live bindings. W02 is needed
      for the existing native path; a full per-world ruleset is not required
      to finish that path under one installed ruleset.
- [ ] **X03 — Lua execution and world ownership.** Bind registry/handles,
      dispatch and semantic state to the supplied owner/candidate rather than
      `current_state` in [`src/lua`](src/lua). Start with the generation swaps
      (`s_generated_map_scope`, `s_galaxy_candidate_scope` in
      [`mapgen.cpp`](src/game/mapgen.cpp#L861)), then population, tactical/beam,
      research and other live gameplay hooks. Audit entity lifetime over
      candidate rejection, publication, callback reentry and reload; keep
      topology and ship generation updates paired with the commit. Include the
      expired legacy ship-token re-save/reload case and sparse planet/star
      references. Do not invoke the live Lua runtime from detached native
      worlds as a shortcut. Reuse `lua_game_runtime_test`, `lua_mod_runtime_test`,
      and `new_game_postprocess_test` as regression starting points.
- [ ] **X04 — Save/load and snapshot receive.** [`Write_Game`](src/game/savegame.cpp#L1067)
      and supplied snapshot capture already have detached-owner tests.
      [`Read_Game`](src/game/savegame.cpp#L1174) and full/differential
      [snapshot receive](src/game/netmox.cpp#L1059) still install or roll back
      the active world and session. Keep those adapters live unless a detached
      receive/load API is explicitly needed. The remaining work is mainly
      verification: check that world/rules/seed/origin/CONF/LUA/session inputs
      come from the intended owner and late failure leaves the old owner,
      handles, caches, and allocation budgets intact. Extend `savegame_test`,
      `netmox_test`, and `config_lifecycle_test` rather than replacing working
      transaction code. Keep released saves v0–v8 readable, current keyed v9,
      and handshake `orion2re-keyed/1`.
      The Lua save decoder now takes the native ship-slot extent explicitly.
      Multiplayer orders can be written, validated, and applied in supplied
      worlds; live transport and update pumping remain in the adapters.
      The round-trip test covers different sender/receiver slots for the same
      ship key and verifies that rejection and preflight do not mutate either
      world. This is packet-level coverage, not the live two-peer gate.
- [ ] **X05 — UI, legacy adapters, and preferences.** Keep viewport picking
      (see the [Stars checklist](#stars)), retained map coordinates/row adapters,
      debugger/cheat editors, session flags, startup, and the [settings-format
      proposal](#settings-model-and-file-format-proposal) separate from native
      turn ownership. Where they issue a durable action, use the keyed world
      commit (W03–W08); do not propagate the world through renderer/input-only
      paths. Use keys for retained identities, but keep real slot traversal,
      tactical indices, and positional historical codecs where required.
      The transport/router and platform/startup layers were included in
      the scan, but are not owners of native campaign records.

### Closeout checks

W01–W03 were published in `0aa385c2`. The preset interpreter uses the
supplied world; ship design names use caller-owned storage and the shared
mounted resources (base-language special names for detached design); and the
player queue, purchase, and building-scrap adapters use `production_orders`.
Focused build-queue, design/resource, and player-production tests passed.
The macOS ASan/UBSan suite passed 135/135, and all ten pinned histories
matched 1,000 turns without changes to reference digests. Receipts:
`out/oracle-validation/w01-w03-a8sef85h/`.

W04–W06 were published in `311480a0`. Officer hire/offer and release
commits revalidate the captured records; colonization report outcomes and
ship dispatch use keyed world operations; durable diplomacy, research, spy,
tax, occupation, and rename choices use supplied-world services. The dialogs
and negotiation/session coordination remain live. Ten focused targets and
all 135 macOS ASan/UBSan targets passed; all 1,000 pinned turns matched with
unchanged reference digests. Receipts: `out/oracle-validation/w04-w06-8mj1x7d1/`.

W07–W09 were published in `bbfa11a7`. Chosen colony outcomes and
Dragon movement/payment commit against the supplied world. GNN preparation
returns an explicit acknowledgment; hotseat deferral stays in the live
session at the existing checkpoint, without changing its save behavior.
Reports/discoveries revalidate what was displayed before clearing it. Ship
row aliases were removed in favor of record keys or explicit slot projection;
encounter preparation retains a tagged destination. Legacy import/notice
decoders and real positional traversal remain. Eight focused targets, all
135 macOS ASan/UBSan targets, and the ten pinned histories (1,000 turns)
passed; reference digests are unchanged. Receipts:
`out/oracle-validation/w07-w09-lr0iz6_o/`.

W10 validation: Eight focused targets and all 135
macOS ASan/UBSan targets passed, and all 1,000 pinned replay turns matched
with unchanged reference digests. The live benchmark's `ai`, `precombat`,
and `turn` modes each produced identical serialized results on a warm repeat
from seed 141's turn-zero save. Receipts:
`out/oracle-validation/w10-native-nm0qbzsc/`.

Explicit Lua decode and multiplayer orders validation: seven focused targets
and all 135 macOS ASan/UBSan targets passed; all 1,000 pinned turns matched
with unchanged reference digests. The Linux x86/x64 GCC and live two-peer
checks remain open. Receipts: `out/oracle-validation/explicit-orders-7bx6zpcy/`.

- [ ] **V01 — Regression gates.** For each patch, check both the live adapter
      and the supplied-world path with dummy audio/video; use distinct worlds
      and a second RNG/roster where relevant. Run focused and full sanitizer
      tests and replay all ten pinned 100-turn histories from `c8ed2e2d`, seeds
      141–150, without changing reference files or comparisons. For new-game
      paths also compare fresh starts, because replay loads turn zero. Preserve
      historical save fixtures, snapshot validation/rollback, and negative
      oracle coverage. The latest macOS verification is 135 tests and 1,000
      matched strategic replay turns; that does not cover every detached
      branch or substitute for the historical checks below.
- [ ] **V02 — Platform and session gates.** Run the native Linux GCC build
      and tests, and the live two-peer `/4` exercise in
      [Ships: remaining work](#ships-remaining-work). Include guest join,
      different local slot projections of the same keys, combat and an
      off-battle refit, then compare the next-turn snapshot. Packet/unit tests
      alone do not close the live session check.

## Save-format compatibility after rebasing main

Released save version 8 retains the positional v7 record layout and adds game
origin metadata. This branch's keyed record layout now writes version 9; earlier
checklist references to keyed v8 describe its pre-rebase development format, not
released v8. Read released v0-v8 through their historical codecs, preserve the
origin extension, and use the keyed codecs only from v9 onward. Do not infer the
two layouts from a shared version number or silently accept the old branch v8
layout as a released save.

The active parity suite uses ten positional-v8 histories recorded from main
`c8ed2e2d`, seeds 141–150, 100 turns each. Earlier pinned sets (including
seeds 1–10) are separate historical baselines. Compare with keyed v9 using
representation-only projection. Do not accept old v7 fingerprint substitutions or strip origin
metadata: origin, gameplay, RNG, configuration, and Lua-source differences remain
visible. Empty keyed rows have no redirect history; project only their validated
`NO_STAR`/zero payload to the positional format's zero-filled metadata.
Keep temporary colony slots while checking equivalence: a new stable key may
reuse a vacant slot, but turn traversal and the v8 oracle must still observe
the original slot order.

- [ ] Remove the oracle-only equivalence for in-transit ship-scrap notices once
      positional-v8 histories are no longer needed for parity checks. Until
      then, compare a valid packed transit location with keyed v9's missing
      destination; keep checking docked locations and all other notice fields.
      Retiring this rule does not change historical save imports.

## Leaders

- [x] Roster migration is complete (`9497e7b`): no `MOX::leaders`, `leader_order`,
      or raw `s_leader_data` transfers remain. The fixed roster uses its catalog
      slot as the ID, and array order preserves legacy traversal. The commit
      passed all 119 ASan/UBSan tests and matched the 100-turn v7 oracle baseline.
- [x] Use the supplied world for AI leader pricing, hiring, and rescue, and
      for colony destruction and queue refunds. Detached operations do not
      emit live-session notifications or invoke live-world refresh routines.
- [x] Use the supplied world for officer pooling during AI refits.
      `Assign_Empire_Building` now quotes and installs refits via `refit_order`;
      W02 covers the separate indirect resource calls during AI design.
- [x] Store ship captains, star administrators, hiring offers, and combat
      officers as `id_leader`. Use `NO_LEADER` for absence and keep the
      original slot widths in the explicit save and multiplayer codecs.
- [x] Carry typed leader keys through assignment, hiring, maintenance, combat
      bonuses and casualties, XP, and marooned-leader rescue. Resolve live
      assignments by key; preserve catalog order, and use numeric positions
      for UI and historical imports.
- [x] Resolve colony administrators through the star, including Lua deletion.
      Keep the old colony officer field as opaque codec data; it does not
      drive an assignment.
- [x] Keep the narrow catalog slots used by messages, events, special-leader
      config, Lua, the officer UI, and incremental multiplayer packets while the
      roster stays fixed. No width or layout change is needed for those references.
- [ ] Pass `s_game_state` through remaining singleton callers as their entry points
      are migrated: officer rules/UI, combat and ship/colony/turn services, event
      messages, Lua and debug UI, resource reload, and the save/network entry points.
      Remove the temporary singleton swap for staged Lua galaxy generation when
      its callbacks can use the candidate state directly.
- Keep positional-v8/keyed-v9 identity projection independent of historical save
  importing. The oracle no longer promotes v7 recordings for comparison.

## Other game records

- [x] Leaders, planets, and colonies carry typed IDs as part of their records.
      v8 encodes each ID once; planet and colony lookup indexes are rebuilt
      from decoded records. Historical imports derive IDs from slots.
- [ ] Move remaining world records out of legacy globals, and separate
      packed in-memory layouts from multiplayer codecs where needed.
- [ ] When a record no longer requires packed storage, replace its
      `unaligned::field<T>` wrappers with plain `T` fields and remove the
      corresponding `.get()` calls. For example, once `s_colony` is unpacked,
      use `planets.at(colony.planet_id)` with the plain `id_planet` field.
      Keep save and network layouts independent of native field alignment.
- [x] Store plain, aligned `s_settler_info` records outside the packed player
      fields. Keep the fieldwise save and multiplayer codecs independent of
      the runtime layout.

## Players

- [x] Own the fixed eight-slot player roster and the participant count in
      `s_game_state`. Remove `MOX::player`, `MOX::NUM_PLAYERS`, and the separate
      player/count bindings in `s_view`. Keep the local player selection separate.
- [x] Give each slot an aligned `id_player` in the runtime roster. Saves
      reconstruct IDs from slot order; player packets omit them and
      preserve the destination ID. Elimination and disconnect do not remove slots.
- [x] Stage player data with the rest of the game state for save loads and
      galaxy drafts. Keep staging copies off the game thread's stack.
- [x] Store the local/hotseat selector, Lua player handles, and leader employers
      as `id_player`. Validate lookup against the participant count and the
      stored key. Keep slot positions explicit at legacy calls; neither Lua
      storage references nor the leader owner byte change format.
- [x] Pass owning state and typed player IDs to ship range, route ETA, and
      fuel-loss queries. Remove their short-ID and borrowed-view overloads.
- [x] Widen strategic and tactical owners, colony allocation, star surrender
      and colonization, diplomacy relationships, event subjects, and spy report
      players. Use `owner_slot` for players and reserved non-player owners;
      keep `id_player` for the roster. Star surrender orders hold a typed player
      recipient and distinguish direct orders from combat proposals. Save and
      multiplayer codecs preserve the original surrender byte.
- [x] Make `s_player` naturally aligned with no packed base. Encode O2P5 player
      fields explicitly (14,678 bytes with 11-byte settlers). Keep
      tech-field compatibility independent of the runtime layout. Verified on
      macOS ASan/UBSan with unchanged v0–v7 fixtures and a 100-turn replay.
- [x] Carry typed IDs in ship orders, equipment queries, surrender rules, Lua
      hook contexts, and the main officer, diplomacy, and colonization APIs.
- [x] Carry typed owners through fleet movement, ship creation, and reserved
      ship slots. Use typed identities for council votes, diplomacy screens,
      hotseat selection, notices, invasion and bombardment records, combat
      target lists, and per-peer battle state.
- [x] Require roster membership at the audited treaty and multiplayer
      participant lookups. Resolve real empire players at the audited combat
      gates; preserve faction codes for missiles and last-attack attribution.
- [x] Type the in-memory diplomacy and assassination notices, multiplayer
      routing targets, ship icon builders, and ground-combat, race, score, and
      debug screen subjects. Keep existing on-disk and packet widths.
- [x] Remove `MOX::cur_plyr_ptr` and pass the selected empire explicitly into
      tech review. Price designs without changing `MOX::local_player`.
- [x] Use `id_player` at the research chooser and valuation entry points in
      `newtech.h`. Resolve participants against the live roster and preserve
      research scoring and random choice order.
- [ ] Continue the runtime identity audit in combat session APIs (`combfind.h`)
      and narrow ship design and technology APIs (`initship.h`, `design.h`).
      Remove gameplay uses of
      `Legacy_Local_Player_Slot()` as those callers move to typed IDs. Keep
      numeric positions, connection IDs, and fixed-width codec fields separate.
- [x] Unpack `s_ship_design` and `s_ship_weapons`, use a plain faction ID for
      the previous owner, and use value copies and comparisons for designs and
      editor merges. Keep the fieldwise 99-byte codec independent of alignment.
- [x] Use `game::player_bitmap` for player membership in star visibility,
      colony presence and blockades, infrastructure, diplomacy and sync,
      reports and notifications, AI range, and map influence. Use
      `game::owner_bitmap` for combat and AI sets that also include monsters.
      Encode historical bytes explicitly in save, packet, and Lua codecs.
      The source audit distinguishes player sets from star-indexed bitmaps,
      equipment and fleet-class flags, packet fields, and per-player value
      arrays. Fleet detection computes visibility for the local player; it
      does not store a player bitmap on ships.

## Ships

**Handoff:** The live ship-state cutover is at a verified checkpoint on
`state-refactor` (`b5998c0`). Player ownership was migrated separately; the
legacy stagepoint and diplomacy field encodings are unchanged.

- [x] Move the live ship buffer, row count, and Lua generation table into
      `s_game_state`. Stage save loads and galaxy drafts with owned records.
- [x] Remove `MOX::ship` and the ship buffer/count pointers in `s_view`.
      Production and test views resolve rows from their owning state.
- [x] Allocate embedded ship IDs on creation and reuse. Keep keys in AI
      assessments, Lua handles, officer assignments, and combat participants.
- [x] Persist ship keys and the allocator in v8 saves and native snapshots.
      Import historical ship keys from their rows. Key incremental orders so
      a new peer ship cannot overwrite a different ship at the same row.
- [x] Merge combat participants and survivors by key without replacing the
      guest's unrelated ships. Keep host battle order separately for fleet
      selection, bombardment, retreat, and initiative ties. Tactical slots
      remain numeric.
- [x] Persist queued production, refit targets, and `just_produced` by ship
      key in the v8 colony sidecar. The completion entry remains meaningful
      if its ship no longer exists. Older saves retain their row-based import
      path; interim v8 live records with missing keys acquire keys on load.
- [x] Use stable ship keys in runtime production queues and pending refits.
      Resolve queued records directly for costing, AI production, completion,
      and cancellation. Import historical queue rows after loading the roster.
- [x] Save jump-gate redirect history as star keys in keyed v8 saves, while
      still reading the historical row-based records.
- [x] Keep ship keys in newly created ship-targeted events and notices, and in
      retained fleet selections and hotseat fleet boxes. Preserve old row-based
      records on import, but never fall back to a recycled row for keyed data.
- [x] Use the supplied ship roster when validating or compacting galaxy drafts
      and applying fuel-loss rules.
- [x] Separate rebuild-local fleet nodes and icon rows from retained selection,
      officer focus, and hotseat fleet box keys. Refits, planet-summary orders
      and recalls, colony and outpost founding, transport unloading, and
      Antares deployment retain the selected keys across prompts.
- [x] Unpack the native ship record without changing the fieldwise save or
      multiplayer layout. Keep the packed design layout used by legacy player
      records until those records are migrated.
- [x] Store keyed ships in the state-owned `s_ship_roster`. Resolve keys
      directly and keep a separate ordered row projection for legacy callers
      and codecs. Reordering rows does not move a keyed record.
- [x] Resolve AI routes, fleet candidates, refits, and tactical writeback by
      ship key. AI and Lua numeric lookups no longer reinterpret missing keys
      as rows in a keyed roster.
- [x] Bind matching legacy officer assignments and valid ship-targeted events
      on load. Bind legacy notices when the reserved bytes needed for their
      keys are unused; preserve notices with nonzero reserved bytes as-is.
- [x] Evaluate and apply AI and player fleet orders with ship keys and tagged
      destinations. Preserve departure order and revalidate fleet members
      after confirmation. Remove the sentinel-terminated ship-row movement
      APIs; geometry tables still use positions.
- [x] Retire ships by key or resolved record in combat and events. Revalidate
      the selected colony or outpost ship after its confirmation dialog so
      founding cannot consume a replacement.
- [x] Calculate ship armor, structure, combat bonuses, and strategic loadouts
      from ship records and supplied player data. Recalculate officer fleets
      from resolved ship records and revalidate captain targets after prompts.
- [x] Scope Lua ship handles to their game state. Expire retained handles on
      committed replacement and after galaxy candidate callbacks, restore live
      handles on rollback, and bind valid old row-and-generation references
      once at import. Runtime lookup does not infer IDs from rows.
- [x] Use the same keyed colony product codec in native snapshots, turn
      orders, and combat packets, including refits outside the combat batch.
      Production-completion notices carry both the completed and next queued
      ship keys. In-progress v8 saves use a single wide layout without
      intra-version compatibility flags. Multiplayer snapshots likewise use one
      layout, gated by the stable setup handshake (`orion2re-keyed/1`), not a separate
      native snapshot tag. v0–v7 save layouts are unchanged.
- [x] Return keys from player and nonplayer creation; keep slot allocation
      internal. Carry ordered participant keys through tactical and strategic
      combat, bombardment, and invasion; resolve damage and retirement against
      the backing records.
- [x] Traverse records directly for independent fleet totals, upkeep-related
      counts, equipment updates, and blockade flags. Preserve traversal order
      where it controls RNG, diplomacy penalties, first matches, or ties.
- [x] Repair ships directly in the supplied roster and inspect weapon mounts
      by record. Retire resolved records in maintenance, retreat, elimination,
      NPC, and multiplayer casualty processing without changing their order.
- [x] Keep fleet scrap selections by ship key through confirmation. Cancel if
      a selected ship changes or is replaced before issuing any refund.
- [x] Grow the live ship-row vector as slots are claimed and reuse retired
      rows in their previous order. Store spare-slot ownership separately;
      fixed-width save imports and snapshots do not materialize spare ships.
- [x] Store colony products as tagged values distinguishing catalog codes
      from full ship keys. Encode row-based products only at compatibility
      boundaries and keep the historical save and packet layouts.
- [x] Unpack `s_qship`, `s_combat_data`, and combat weapon slots. Use naturally
      aligned keys and arena allocations, and copy subsystem state by field
      rather than assuming adjacent offsets. Tactical packets are unchanged.
- [x] Validate this checkpoint: macOS ASan/UBSan build, all 122 CTest targets,
      100-turn replay against `/tmp/o2-pre-star-cutover-20261121`, and
      byte-for-byte v0–v7 fixture comparison against `origin/main`.

### Ships: remaining work

- [x] Remove deprecated `Ship_Row` and `Ship_Key_At_Row` aliases (W09).
      Keep explicit slot projection only at boundaries that need it.
- [x] Store ships in a plain ID-to-record map and use a separate ID vector
      with `NO_SHIP` gaps for legacy slot order. The vector length replaces
      `ship_count`; there is no reverse index. Use direct map lookups instead
      of `game::Find_Ship`. Preserve first-eligible-slot reuse.
- [x] Keep no ship records for `NO_SHIP` slots. Track reserved owners separately,
      skip gaps during traversal, and synthesize vacant rows only for codecs.
- [ ] Move state operations and queries into top-level domain namespaces
      (for example, `ships`, `stars`, and `production`), not nested under
      `game::`. Keep data records plain and compatibility conversions at
      their boundaries.
- [x] Remove `game::s_view`, `game::current`, and `legacy_world::World()`.
      Pass the supplied `s_game_state` directly to strategic AI, with explicit
      difficulty, combat mode, and date inputs where used. Keep the live
      singleton and existing session globals until the ownership pass.
- [x] Remove `ai_compat` and the `legacy_world.h` convenience bundle. Fleet
      evaluation and orders take the supplied state and a typed destination;
      stopping transit no longer converts a star key to a positional row.
- [ ] Finish the indirect call-chain audit for AI (W02/W10). Empire production
      now calls supplied-world colony recalculation and hull creation, and
      native nonplayer creation has a supplied-world path. A typed entry point
      is not evidence that every downstream resource/rule binding is detached.
- [ ] Run the Linux GCC build and tests. The designated-initializer order in
      `tests/unit/shipmove_test.cpp` was corrected and checked locally with
      Clang; Linux GCC was not rerun.
- [ ] Run a live two-peer `/4` session. Exercise a fresh guest join, different
      local rows for the same ship keys, and combat with unrelated ships and
      off-battle refits present. Check battle order, casualties, result sync,
      and the next-turn snapshot. Packet regressions pass but do not substitute
      for this run.
- [ ] Retire the remaining explicit compatibility paths when their consumers
      are migrated. `ship_ids.h` still has row-based lookups
      for old queue values, unresolved officer assignments, and historical
      notices that could not be tagged. Keep fixture bytes and retained
      notice data intact; add import coverage before removing these paths.
      Also cover re-saving and reloading an already-expired legacy Lua ship
      token across slot reuse; the existing regression covers expiry in the
      current world and rebinding a valid old token.
- [x] Remove `legacy_location` and the location codec's runtime destination
      adapters. Use typed ship locations and destinations in movement; retain
      the historical decoder and exercise it directly in tests.
- [ ] Port remaining positional combat and UI consumers to keyed destinations
      before dropping row lookups.

Keep roster order for deterministic traversal, and numeric positions for
rebuilt stack nodes, UI slots, tactical units, and historical codecs. Those
positions are not ship identities and do not need to become IDs.

## Multiplayer creation and capacity

- [x] Allocate new online colony IDs in the same interleaved peer lanes as ship
      IDs. Keep existing keys, advance high-water marks on receive, and reject
      wrong-lane and pre-grant IDs. Rebind the local allocator after loaded-game
      position selection; the peer binding is not transmitted as world data.
- [x] Separate identity from capacity with host-issued ship and colony creation
      allowances. Count queued/refitting hulls as occupied capacity and retired
      status-5 hulls as reusable. Reserve nonplayer headroom separately and retain
      demand priorities and stardate rotation when distributing grants.
- [x] Consume allowances only on successful creation and refund capacity once
      on retirement/destruction. Accept valid scrap-and-replace orders without
      allowing a player to spend another peer's grant. Keep colonization priority
      independent of ID lanes and capacity admission.
- [x] Remove online allocation's dependency on unused-row owners and colony ID
      reservation queues. Single-player uses main's strict reservation checks,
      not a separate historical append-order policy. Keep bounded retired payloads
      and reuse storage rows independently of entity identity.
      Reusing a row erases the old ship key; do not retain an unbounded history
      of ship entities or count the ID high-water mark as occupied capacity.
- [x] Send compact native snapshots containing real keyed ship records and row
      ordering hints, not `MAX_SHIPS` synthesized vacant packets. Preserve gaps
      without allocating placeholder records. Keep the unreleased handshake at
      `orion2re-keyed/1` while this protocol is being developed.
- [x] Synchronize host liveness and allowance metadata before combat so guests
      can retire stale records and accept replacements at capacity without
      spending their own grants. Reconcile participants and casualties by key,
      not row identity. Validate guest-created combat keys against the sender's
      lane; do not trust a guest to issue new capacity grants.
- [x] Persist remaining online allowances in the required `ALLO` v9 extension,
      before the origin section used by auto-backup. Restore them on failed-load
      rollback. Import older online saves by deriving allowances once, rather
      than retaining unused-record reservations. Single-player save bytes keep
      their existing native layout.
- [x] Historical allocation checkpoint passed the previous v7 histories. Those
      recordings and their behavior-preservation exceptions are now retired.
- [x] Validate the simplified implementation against all ten v8 histories
      (1,000 turns), preserving all baseline hashes and distinct initial saves.

## Stars

- [x] Move the live star roster into `s_game_state::stars`. Use unpacked
      records with a typed `id_star` and a monotonic allocator. Keep Antares
      outside the live roster. v8 saves and multiplayer snapshots serialize
      keyed records explicitly; historical saves import their implicit slots.
- [x] Encode ship locations in current v8 saves and multiplayer packets as
      separate movement and target tags plus a typed star ID. Continue to
      read the historical numeric representation. Fleet movement uses the
      typed record for departure, transit, arrival, and route evaluation.
- [x] Replace native numeric ship locations with typed movement and targets.
      Fleet and combat code no longer infer movement from the old ranges.
- [x] Admit sparse live star IDs in saves, multiplayer snapshots, Lua, and
      gameplay. Keep star identity separate from traversal positions, preserve
      surviving IDs during galaxy edits, and derive counts from the roster.
      Planet parents, star links, ship redirects, event targets, and leader
      star assignments carry typed keys. Star orders and combat destinations
      carry keys on the wire; Antares has its own tag. Position-based tables
      and UI still use dense positions and a dedicated Antares table position.
- [x] Keep canonical star keys in Lua system and orbit handles, multiplayer
      combat state, and Dragon bribe replies. Translate to positions only at
      positional combat and UI entry points.
- [x] Store keys in notices, system-box saves, and retained map and officer
      selections. Diplomacy incidents and surrender updates carry keys on
      the wire. Legacy saves import the original positions; UI rows and
      scratch tables still use positions. Star fields owned by the legacy
      player and ship records are deferred with those records.
- [x] Keep roster operations and coordinate/row queries outside the data
      models. Resolve planet parents by `star_id` and derive the live count
      from the owning roster. Decode historical event rows against that
      roster rather than casting them to keys.
- [ ] Convert remaining positional combat and movement entry points, and the
      player stagepoint/diplomacy references, to keys or tagged destinations.
      Preserve positional values at historical codec boundaries and for
      actual UI rows, bitmaps, and scratch tables.
- [ ] Verify Lua integration uses stable entity IDs across galaxy edits,
      callbacks, and state replacement. Remove workarounds that only protected
      against reuse of old positional IDs once each entity has stable IDs;
      retain invalidation for deleted entities and replaced game states.

## Colonies

- [x] Store residents as `s_colony_pop` instead of packed integers. Keep the
      42 four-byte entries in historical saves, v8 saves, and multiplayer
      packets. Ignore reserved bits on read and write them as zero. Preserve
      population sort and removal order.
- [x] Keep only meaningful fields in `s_settler_info`. Current v8 saves and
      multiplayer packets write 11 bytes per settler with no reserved suffix.
      Older branch builds that wrote padded wide settler records are not compatible.
- [x] Separate the unpacked `s_colony` record from its save and network layout.
      Its `planet_id` is a plain `id_planet`; codec lengths are independent of
      native padding.
- [x] Add the ordered colony store, monotonic allocator, and keyed block codec
      with sparse-ID tests and a historical slot decoder.
- [x] Widen freight source IDs and Lua population-growth colony IDs. Current
      v8 freight writes an explicit 32-bit source; old formats decode at the
      save boundary.
- [x] Store planet backlinks as `id_colony`, with `NO_COLONY` for an empty
      link. v8 and multiplayer write an explicit wide backlink.
- [x] Pass explicit colony IDs into production, destruction, and pop transfer
      instead of recovering IDs from record addresses. Lua galaxy deletion
      no longer moves a surviving colony into the deleted slot.
- [x] Carry the selected colony ID through initialization, including splinter
      colonies and outpost upgrades.
- [x] Pass colony IDs through economy and invasion calculations, and carry them
      in bombardment and invasion results and the explicit strategic results
      codec. Retain the selected IDs for colony bases and building scrapping.
      Colony traversal and identity no longer depend on pointer arithmetic.
- [x] Move live ownership to `s_game_state::colonies` and erase destroyed
      colonies. Reserve keys in the legacy round-robin order without inserting
      vacant records. Saves, full multiplayer snapshots, and Lua galaxy staging
      use the keyed roster. Save version remains 8.
- [x] Remove `MOX::NUM_COLONIES` and the borrowed colony-count pointer. Iterate
      the keyed roster directly and keep AI sampling positions separate from IDs.
      Incremental combat setup transmits the next colony ID, not a slot extent,
      and the targeted-colony header uses a full key.
- [x] Store colony event targets separately from numeric event payloads. Decode
      historical comet, earthquake, plague, population-boom, and monster target
      fields at the save boundary. Current v8 uses an event layout flag;
      multiplayer snapshots use the `O2NE` record tag.
- [x] Carry typed IDs through event checks, colony recalculation, queue removal,
      building removal, and home-planet selection. Slot numbers in the build
      queue itself remain positions.
- [ ] Thread state through the remaining event and colony calculation chains
      and the star and leader updates invoked by colony destruction. Event
      storage, player records, and star records still use the runtime singleton.
- [x] Carry `id_colony` through combat, production, AI, Lua, and UI. Keep row,
      orbit, and queue positions numeric. Remove the live slot conversion helpers.
- [x] Serialize combat target lists, Dragon targets, and incremental combat
      colony updates explicitly with full-width keys. The current keyed
      multiplayer protocol starts at `orion2re-keyed/1`, independent of save v8.
- [x] Persist pending player reservations in keyed snapshots and v8 saves,
      including failed-load rollback. Founding only consumes ships and colony
      bases on success. Check reciprocal colony links on load; repair stale
      links in historical slot-based saves at import.
- [x] Give online peers disjoint colony ID lanes so clients can assign keys
      without reserving individual IDs. Keep existing IDs and allocator counters,
      guard overflow and `NO_COLONY`, and enforce colonization priority and shared
      capacity separately. Single-player retains its legacy reservation policy
      and traversal order for oracle verification.
- Stable-key traversal intentionally does not reproduce reuse of a vacant
  historical slot. This can change traversal-dependent choices after deletion
  and refounding; do not use a slot number as an identity to emulate it.

## Planets

- [x] Planet topology is mutable: native galaxy generation prunes planets,
      Lua can delete and copy planets during generation, and the live debug
      editor can add, duplicate, or delete planets. The unpacked record now
      uses a shared field codec for saves and multiplayer snapshots.
- [x] Save v8 and full multiplayer snapshots write a tagged planet count,
      the next ID, and an ID before each planet record. Both readers still
      accept the earlier untagged form. The oracle projects positional-v8 implicit
      IDs into the keyed comparison view.
- [x] Remove dense-ID scratch indexing for planet exploration, settler
      arrivals, advanced starts, and Lua planet generations. Generation rules
      take records directly; regeneration no longer borrows the count as an ID.
- [x] Carry typed IDs through the Lua planet APIs and `planet.generated`.
      Freight records store full planet IDs in separate fields, including a
      field for opaque bits from legacy saves. Save v8 and network packets
      encode freight field by field. Arrivals check the keyed roster.
- [x] Store player home planets as `id_planet`, with `NO_PLANET` for absence.
      Save v8 and player packets encode the full ID, while historical saves
      decode their signed home reference at the file boundary. The unchecked
      `legacy_world::Planet_Id` factory has been removed.
- [x] Keep player sneak-attack and opportunity targets as typed IDs from AI
      selection through diplomacy and combat. Save v8 and player packets
      preserve the full IDs; older saves decode signed references.
- [x] Prune the live keyed roster in canonical order. RNG selects candidate
      positions; survivors keep their IDs and orbit/colony links.
- [x] Lua galaxy construction mutates the keyed candidate directly. Copy
      allocates a new ID and delete erases it without reusing it. Candidate
      compaction and validation use that map; publication moves the validated
      candidate into live state without remapping any planet IDs.
- [x] Native galaxy layout rolls satellites and planet specials into the live
      keyed roster, then homeworld setup operates on the same records.
- [x] Run configured generation transforms and Lua generated-event callbacks
      on a keyed roster; no callback swaps the live planet pointer.
- [x] Apply homeworld traits to planet records without looking them up again.
      The legacy gravity/mineral quirk still selects a target by player rank
      in canonical planet order.
- [x] Score and balance advanced-start candidates against the live keyed roster.
- [x] Store star orbit links as full-width `id_planet` values, in orbit order.
      Keep the rest of the star record packed for its later refactor. Saves
      and multiplayer snapshots use the explicit star codec; older saves
      decode signed orbit references. Some consumers still narrow keys for
      older interfaces.
- [x] Advanced-start candidate ranking carries `id_planet` in the score record.
      Picks use positions only within the ranked list; the home planet is not
      inserted as a candidate. Preserve the old sort's full width and the
      negative padding at the legacy home slot for deterministic tie ordering.
      Candidate discovery visits typed orbit links in orbit order.
- [x] Generate a home-system planet record without using an ID or offset.
      Callers allocate a key in the map only for a new object.
- [x] Store canonical traversal order in `s_game_state::planet_order`.
      Creation appends IDs, deletion preserves survivor order, and the keyed
      map codec restores order from the v8 record sequence without a new field.
- [x] Read and write the keyed planet map in save v8 and full snapshots.
      Save validation checks star and event references against staged keys;
      classical padding is consumed but not published as live planets.
- [x] Replace the legacy planet array with the ID-keyed roster. Remove dense
      compaction, bounds checks based on the live count, and arithmetic on
      planet pointers. Use `planet_order` for canonical and order-sensitive
      traversal, not lookup or renumbering. Use direct map iteration where
      order does not matter.
- [x] Store colony planet links as `id_planet` and pass them directly through
      AI, colony creation, and Lua homeworld assignment. Save v8 and multiplayer
      use the same explicit colony codec. Historical zero-filled unused colony
      records are recognized before clearing their planet link to `NO_PLANET`.
- [x] Remove `legacy_world::Index` and planet `Slot` conversions. Orbit and
      candidate searches select existing IDs rather than creating IDs from loop
      counters. Keep orbit order for first-match and tie-breaking rules,
      canonical planet order for order-sensitive traversal, and direct map
      iteration for independent AI values and record refreshes.
- [x] Store a dedicated `id_planet` destination for colony and outpost ships.
      Carry it through summary rows, dispatch, movement, arrival confirmation,
      and recall. Preserve orbit and row positions separately. The v8 ship
      codec and multiplayer ship packets serialize the target explicitly;
      historical saves decode the old weapon-slot marker and target.
- [x] Carry typed planet IDs through manual colony/outpost selection, system
      display, debug editors, planet naming, and Lua population-growth events.
      Orbit ordinals, summary rows, and artwork indices remain numbers.
- [x] Widen planet references in reports, messages, event targets, and combat.
      Keep non-planet event targets separate and serialize planet keys explicitly
      in v8 saves and multiplayer. Historical narrow values are converted at
      the format boundary; the v0–v7 fixtures remain unchanged.
- [ ] Thread `s_game_state` into the legacy call chains still reading
      `game::current_state` directly (UI, colony rules, combat, and turn events).

## Remaining world-state ownership

### Main integration checkpoint

- [x] Integrate main through `3b0a782`: retain animation-independent combat,
      cosmetic RNG isolation, host retention, VFS diagnostics, and late Lua
      new-game postprocessing while adapting their tests to keyed world state.
- [x] Preserve paid/damaged queues on player-facing loads and report problems
      with a read-only keyed validator. All save imports now preserve queues and
      payments; the old raw-oracle cancellation policy and opt-in flag are removed.
- [x] Validate proposed network orders before publishing any world changes,
      including duplicate or foreign construction references across colonies.
- [x] Remove historical single-player append-order emulation. All non-allowance
      creation enforces tail reservations; keyed online games use creation
      allowances. Import still restores saved reservation metadata for
      eliminated rosters, while runtime allocation terminates safely.
- [x] Run late galaxy finalization against a complete staged world and issue
      online allowances only after host-only postprocessing has finished.
- [x] Historical main-integration checkpoint passed the old v7 suite. Current
      validation uses the v8 recordings described above, with main's oracle
      reservation-rebuild boundary and its seed override behavior.

The source audit covered all 650 files under `src/game/` (366 implementations,
282 headers, the font-data include, and the scaler build file). It checked
namespace, file-local, and function-static variables against save/load, network
snapshots, and initialization. The entity collections are state-owned, but the
complete game still depends on globals in the categories below.

Use savegame contents as an ownership checklist, not as a reason to move user
preferences, camera state, or window layout into the simulation world. Keep the
existing ephemeral AI assessments out of persistent state. The suggested small
ownership boundaries start with history metadata, galaxy geometry, events,
Antarans, council progression, and pending notices; turn/RNG/rules are broader.

### History metadata

- [x] Move history metadata into `s_game_state` alongside the player roster.
      Record and scale history using the supplied world. Keep the per-player
      sample rings fixed at `HISTORY_SAMPLE_CAPACITY`.
- [x] Replace the opaque array with named fields for the ring cursor and scales.
      Preserve the first legacy word and the original six-word layout in saves,
      rollback checkpoints, and multiplayer snapshots.

### Galaxy geometry

- [x] Own the nebula records and count in `s_game_state::geometry` without
      a separate allocation. Use unpacked records and preserve the existing
      five-byte encoding in saves and multiplayer snapshots.
- [x] Own the physical map dimensions with the galaxy. Keep presentation
      limits such as `max_map_scale` and `max_zoom_count` separate.
- [x] Use the supplied world's nebula geometry for movement and planning.
      Cover detached worlds with different nebula layouts.

### Event progression

- [x] Own the unpacked event records and scheduling counters in
      `s_game_state::events`. Use the supplied world for event checks and target
      cleanup, and preserve the existing save and snapshot layouts.
- [x] Keep event configuration (`force_event_type`, delays, roll weights, and
      duration rules) separate from evolving event records. Keep event-screen
      assets, message buffers, and `deferred_monster_event_target` out of durable
      state; the latter is report-pass context.

### Antaran progression

- [x] Own the complete unpacked Antaran record in `s_game_state::antarans`.
      Preserve the existing save and snapshot layouts, including offensive
      Titan history, exhausted limits, and notification progress.
- [x] Keep `antarans::fleet_config` and other tuning separate from progression.
      Treat `attack_notified_mask` as notification progress if splitting
      presentation from simulation later.

### Council progression and outcome

- [x] Own council phase and next meeting turn in `s_game_state::council`.
      Preserve the two existing 16-bit values in saves and snapshots.
- [x] Derive the accepted winner from the unique player marked by
      `won_council_vote` after a decided vote. Refused and ambiguous rulings
      have no accepted winner. No extra field is serialized.
- [x] Keep council nominees, vote-screen working arrays, animation state, and
      temporary vote-resolution context separate from durable council progression.

### Pending notices and report progress

- [x] Own pending reports with the game. Use unpacked, enum-tagged payloads
      and preserve the legacy type/action mapping in the codec.
- [x] Own the unpacked message queue with the game. Preserve per-player
      partitioning and traversal order across save/load and snapshots.
- [x] Store only the active message payload, including each colony subtype,
      in the queue. Existing builders and formatters use an unpacked adapter;
      keep ship-key encoding and released positional import in the codec,
      without storing unused serialized bytes in the queue.
- [x] Separate notice contents from saved report-flow state:
      `REPORT::done_player_reports`, `displayed_msgs`, `displayed_gnn`,
      `done_colonize_check`, and `something_interesting_happened`.
      `Client_Initialize_Reports` resets client progress after snapshot receipt;
      preserve that distinction instead of making all clients share UI progress.
- [x] Pass named inputs to the GNN template formatter without changing LBX
      substitutions. Event-specific projections from the simulation records
      are a separate cleanup.

### Turn, RNG, and active game rules

- [x] Move the simulation clock into `s_game_state::stardate`. Update
      save-header metadata, load publication, turn advancement, and network
      snapshots without changing date arithmetic or serialized values.
- [x] Own the authoritative seed in `s_game_state::random_seed`. Pass the
      world's RNG through detached AI, research, and spy operations. Keep
      plasma-line randomness on a local seed and cosmetics on their own stream.
- [x] Split active game rules/setup out of `MOX::settings`: `random_events`,
      `xenons_exist`, `game_difficulty`, `strategic_combat_flag`, `galaxy_size`,
      `galaxy_age`, `starting_civilization_level`, `start_of_game_seed`, and the
      saved `number_of_players` setup value. Keep the latter distinct from the
      authoritative `s_game_state::player_count`.
- [x] Keep ship initiative and automatic trade-goods/housing deletion as local
      gameplay preferences. Preserve the configured initiative override and
      the existing policy of not applying either option from a save.

### Saved session and presentation state

- [x] Own the local player and execution mode in `game::current_session`,
      outside the simulation world. Preserve hotseat perspective and the
      distinction between live execution mode and saved game type.
- [x] Own saved window and camera state in `current_session.map`. Keep the
      existing save representation and restore the prior view on failed load.
      Legacy `MOX` callers alias session storage; snapshots leave it local.
- [x] Keep sound/music levels, language, help and animation preferences,
      save-slot selection, combat display options, and network endpoint/name
      preferences outside active world rules. Do not move all of `s_settings`
      into `s_game_state` as an undifferentiated blob.

### Persisted compatibility fields

- [x] Omit the two unused Antaran words from current keyed saves and skip them
      when reading released positional saves. Keep actual fleet progression in
      `s_game_state::antarans`. Earlier experimental keyed v9 saves are not a
      compatibility target.
- [x] Own the raw Save/Load UI lock code in `current_session`. Keep its disk
      encoding and existing UI checks; do not broaden it into a global save ban.

### Ruleset and Lua ownership

- [x] Bind native state, effective config and its snapshot caches, and the Lua
      registry and mod runtime set to one game owner. Capture required `CONF`
      and `LUA` sections from that owner. Keep the live load transaction and
      the existing disk and network payloads.
- [x] Pass native research tables, priorities, and hypertech thresholds through
      the research context instead of reading live bindings for a detached world.
- [ ] Migrate remaining consumers of mutable `*_config.cpp` and `TECHDATA`
      tables to explicit rule views where they need detached execution. Native
      bindings and resource mounts still serve one active game environment.

### Temporary contexts, not persistent world fields

- [x] Group tactical combat buffers, participants, grid and turn order,
      movement reserves, strict waits, time warp, and fighter tracking in a
      transient `s_combat_context`. The screen arena still owns the buffers;
      native saves do not persist in-progress encounters.
- [x] Keep research scores, diplomacy candidates, spy bonuses, and maintenance
      ship worths local to their passes. Carry prepared scores through the
      technology demand menu instead of using a shared cache.
- [x] Give `COMBFIND` search tables and client presence buffers separate scoped
      lifetimes. Do not persist either scratch context or the AI assessments.
- [x] Keep homeworld distance and progress scratch local to generation. Pass
      the current attempt's food-world selections to planet pruning and monster
      placement, and request food climates explicitly for each planet.
- [x] Keep map layout scratch local and give generation rolls and the copied
      star-name vocabulary a new-game lifetime. Pass monster and wormhole counts
      to final placement without persisting them.
- [x] Keep demand drafts in the evaluation that creates them and gift
      acknowledgments in the active conversation. Publish selected demands to
      the existing per-player proposal records.
- [x] Keep transport state and the owned snapshot baseline in the network
      session. Keep incoming arena buffers borrowed, and bind disconnect
      checkpoint bytes only for the duration of turn resolution.

### Ownership migration verification

- [ ] Update all relevant persistence paths for each ownership boundary:
      `SAVEGAME::Write_Game_State`/`Read_Game_State`, native-load rollback,
      network snapshot encode/decode and rollback, and galaxy draft publication.
      A state-taking writer must not silently combine one world's entities with
      another world's globals.
- [ ] Test two worlds with different geometry, event/Antaran/council state,
      histories, pending notices, clock, and RNG as each category moves. Verify
      operations and failed loads leave the unrelated live world unchanged.
  - [x] Save a bound detached world with distinct native state, session inputs,
        and ruleset data. Verify that writing it and a late disk-load failure
        leave the live save byte-identical, then load the same save successfully.
  - [x] Capture network snapshots from a supplied world, host ID, origin, and
        Lua runtime without borrowing another game's state or consuming the
        live session's queued Lua load payload. Keep config identity in setup.
  - [x] Reject malformed native snapshots and failed Lua payload preparation
        without changing the prior native world, transport, local session,
        settings, origin, or snapshot baseline. Cover full and differential
        payloads; receiving and Lua setup still use the active game environment.
  - [x] Restore galaxy candidate bindings and topology generation on C++
        exceptions during callbacks or geometry refresh. Verify discarded draft
        handles expire while retained live handles remain usable after callback
        failure. The temporary live-world swap remains a detached-execution bridge.
  - [x] Use the supplied world's leader assignments and anomaly events for
        empire income, research, upkeep, and command points. Cover independent
        colony production refreshes with different populations, owners, and
        buildings, including absent live colony/planet keys. Native rules tables
        remain shared; UI intermediates are unchanged.
  - [x] Advance trade and research agreements using the supplied world's
        players, leaders, piracy events, and RNG. Keep trade before research
        within each player pair and recount colony populations after the pass.
  - [x] Recompute contact and directional range from the supplied world's
        colonies. Clear disconnected agreements and recall spies in that world
        without changing first-contact dialogue or report flag behavior.
  - [x] Recompute system blockade flags from the supplied world's fleets,
        colonies, and treaties. Keep diplomatic penalties in the live turn pass.
  - [x] Advance settler freight and resolve arrivals against the supplied
        world's colonies and blockades. Queue arrival and enroute notices in
        that world's allocated message slices, preserving turn notice order.
  - [x] Queue ongoing notices from the supplied world's event records and
        recipients. Keep the April Fools calendar check in the live wrapper.
  - [x] Apply NPC treaty jealousy using the supplied world's relations,
        difficulty, and RNG. Preserve eligibility, mirror updates, and draw order.
  - [x] Run diplomacy preparation, relation growth, and finalization on the
        supplied world. Pass turn AI assessments into growth and the viewer
        into treaty-notice routing. Publish notices before saving prior treaties.
  - [x] Advance strategic fleet travel, arrivals, and wormhole relocation in
        the supplied world, including visit/report flags and turn cleanup.
        Use that world's clock for jump-gate redirects; refresh icons at the live call sites.
  - [x] Train fleets and officers from the supplied world's instructors,
        academies, and owner traits. Refresh the assigned system's colony economy
        on promotion without borrowing the live world's rosters.
  - [x] Refresh the supplied world's colony economy and advance population,
        occupation, and garrisons with its RNG and notice queues. Keep build
        completion and empty-colony cleanup interleaved at the live turn boundary.
  - [x] Resolve research breakthroughs and field grants in the supplied world,
        including Uncreative selection rolls and research-triggered design rebuilds.
  - [x] Evaluate Council eligibility and elections against the supplied world,
        from nomination and AI ballots through tally and acceptance. Preserve
        live screen timing and the existing rejection path.
  - [x] Advance Antaran reserves, construction, attack rolls, targeting, and
        deployment in the supplied world. Leave live placement and ship
        allocation at the campaign caller boundary.
  - [x] Resolve the strategic espionage turn in the supplied world: leader
        attempts, AI assignments, theft, sabotage, framing, and spy losses.
        Keep spy policy tables shared and the race-screen bonus lookup live.
  - [x] Resolve bankruptcy and deferred ship retirement in the supplied world.
        Preserve liquidation priorities, tie draws, notices, and retirement
        timing. Keep ship-icon refresh live-only.
  - [x] Advance triggered and ongoing events in the supplied world. Keep event
        selection and presentation separate, and supply damage application,
        monster spawning, and warp-beast attacks at the live boundary.
- [ ] Preserve historical save fixtures, current save/snapshot layouts, RNG
      order, and initialization behavior. Rebuild the debug game, run affected
      tests, and replay the maintained 100-turn baseline, all five 150-turn
      baselines, and the 10-turn smoke history. Confirm the corrupt history is
      rejected at turn 3; do not replace baselines to hide ownership regressions.

### Settings model and file format (proposal)

`s_settings` still combines local preferences, new-game defaults, network
preferences, and legacy layout fields. It is the live `MOX::settings` type as
well as the fixed binary record. `FILEDEF::Load_Game_Settings` and
`Save_Game_Settings` read/write `ORION2RE.SET` as raw struct bytes;
`INITGAME::Write_Game_Settings` also writes it directly.
`LOADSAVE::Save_Session_Related_Settings` updates only the first 211 bytes of
an existing file, so its name is not a reliable description of which modern
settings it owns. The savegame codec separately encodes settings field by field
and still copies some opaque ranges by offset. On save it overlays active world
rules onto the settings record; on load `Apply_Save_Settings` applies selected
setup values, not the entire preference record. Network setup and snapshots
send selected rules, not the full settings record. Ruleset CFG and Lua snapshots
are independent of these local preferences.

- [ ] Split the in-memory model into typed local preferences, new-game defaults,
      and network preferences. Keep active simulation rules in the world and
      authority and view state in the session. Treat ship initiative and automatic
      trade-goods/housing deletion as local gameplay preferences under the
      current policy. Identify the real fields the partial `.SET` update must
      preserve before replacing it.
- [ ] Move legacy record widths, offsets, and reserved bytes into codecs. Read
      released saves field by field into the new model; don't mirror padding in
      runtime objects. Keep the existing save-load preference policy explicit.
- [ ] Prefer a versioned internal preferences format instead of continuing to
      write the original-layout `.SET` record. On first use, import the existing
      `ORION2RE.SET` if no new file exists, validate the fields, and leave the old
      file untouched. Use the same portable/XDG path policy and write the new
      file atomically. Do not reuse the synchronized ruleset CFG for unsynced
      user preferences.
- [ ] Separately consider a compact, explicit settings block in future native
      saves, containing only values needed to restore the game. Do not require
      the local preferences file or its version to load a save. Test released
      imports, malformed and missing files, partial preference edits, and that
      loading a save or applying a host snapshot does not overwrite unrelated
      local preferences.
