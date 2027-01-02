# Development

This section documents restored engine subsystems whose behavior is useful when changing the C++ source. It describes the current implementation rather than the interfaces exposed to players or mod packages.

The restoration deliberately preserves some original runtime models where replacing them would obscure game behavior or require a broad rewrite. Other platform-specific parts have been replaced with explicit cross-platform boundaries. The pages in this section call out both cases.

## Contents

- [Fields](fields.md) describes the global field list used for buttons, hit regions, text input, lists, help, and keyboard shortcuts.
- [Networking](networking.md) describes the router-based TCP transport, LAN discovery, session model, and game-owned disconnect handling.
- [Lua events](lua-events.md) shows how to add a native publisher to the shared single-player and multiplayer event API.
- [Save extensions for forks](save-extensions.md) defines an optional section for fork-owned metadata that does not affect gameplay.
- [Threading and SDL](threading.md) describes the two-thread arrangement inherited from `orion95.exe` and the frame, input, cursor, and exit handoffs used by the SDL port.
- [Visual identity](visual-identity.md) records the project color theme and icon guidelines.

These are implementation guides, not stable extension APIs. Mods should use the interfaces documented under [Authoring Mods](../authoring-mods/index.md) instead of depending on native structures or thread behavior.