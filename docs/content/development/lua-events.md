# Adding a Lua event

Lua events are synchronous notifications published by the native subsystem that owns the operation. Single-player and multiplayer use the same event name, payload, and `events.on` subscription. A hook that needs a return value is not an event; use a rule or a separate extension point with a defined return contract.

## Declare the role, publish at the native call site

1. Add the event to `RUNTIME_EVENTS_` in `src/lua/lua_mod_runtime.cpp`. Give it a stable name, a payload schema version, the narrowest game-state capability it needs, and an execution role:
   - **Host** — the peer that owns the gameplay operation, such as the setup host or the elected strategic-turn host. Other peers install the synchronized result; they do not replay the callback.
   - **Client** — the relevant local game instance, including the host's own client. Keep any effects local: no edits to synchronized game state, persistent mod storage, or shared RNG from a local notification.
2. Choose one native firing point and describe what has already happened and what hasn't. The role is metadata, not a dispatch filter or an authority check. Use the native subsystem's existing execution boundary. In single-player the same process fills both roles.
3. Give the Lua adapter a typed native input, validate it, and build an immutable payload. Expose stable semantic IDs or historical snapshots rather than raw native objects. Reuse `Dispatch_Mod_Event` and preserve package and registration order. The publishing subsystem owns the error policy and any rollback.
4. Verify the multiplayer result path. A host callback's synchronized effects must be included in the state it sends to other peers. Never add a gameplay callback to snapshot installation just to make guests see it. For a local notification, use `Dispatch_Local_Mod_Event` at the native firing point; the advisory role alone does not restrict mutation.
5. Update the [event reference](../authoring-mods/events-and-api.md#events) and test the native firing point, the Lua payload and permitted effects, and multiplayer compatibility. Test that client installation doesn't publish a duplicate if touching the receive path.

## Example: `research.completed`

`Check_For_Research_Breakthrough` in `src/game/research_completion.cpp` publishes after settling RP and calling `Give_Player_Field`. The strategic next-turn path already runs on the gameplay host, so neither the publisher nor the generic dispatcher adds a second host check. The client learns the result through the normal turn snapshot. Other callers of `Give_Player_Field`, such as Serendipity, do not publish this event.

## Example: `ship.destroyed`

`Destroy_Ship_By` in `src/game/cmbtfire.cpp` publishes a tactical death on the process simulating it. In multiplayer, each battle participant observes the notification locally; the strategic host does not replay it when installing remote casualties. The publisher explicitly chooses `Dispatch_Local_Mod_Event`, which denies synchronized mutation, hides persistent storage and detects writes through cached storage references, and blocks access to the shared RNG and cross-mod exports. Single-player still uses the original mutable dispatch.
