# Save extensions for forks

Orion2 Redone reserves the save section type `XTRA` (`0x41525458`, bytes `58 54 52 41`) for optional metadata owned by forks or native extensions. Use a namespaced identifier within `XTRA` rather than choosing a new numeric section type. Upstream will not reuse `XTRA` for a different purpose. This convention does not expose a Lua or configuration API for adding sections.

## Wire format

Place each `XTRA` section inside the existing save extension block, not after it. Use the standard 12-byte section header (`src/game/save_sections.h`): type `XTRA`, section version `1`, flags `0`, and the total payload length. Count the section and its header in the enclosing extension's count and byte length, respectively. The existing limits of 64 sections per extension and 4 MiB per save still apply.

Starting immediately after the section header, write these fields in order with no padding:

| Field | Encoding |
| --- | --- |
| Blob version | Little-endian `u16`; `0` means unspecified. The field is always present. |
| Identifier length | Little-endian `u16`; 1–127 bytes. |
| Identifier | Exactly the stated number of ASCII bytes, with no NUL terminator. |
| Blob | The remaining payload bytes. May be empty. |

The section version describes this envelope. The blob version describes the owner's private format. The payload length is `4 + identifier length + blob length`; there is no separate blob length.

## Rules for writers and readers

- Use a stable, dot-separated identifier under a namespace you control, such as `com.example.antares.ui`. Each segment starts with a lowercase ASCII letter or digit; the remaining characters may also include `-` and `_`. Compare identifiers byte for byte. Different identifiers may coexist in any order, but write at most one section per identifier.
- Keep this data optional and local. It must not change gameplay, synchronized configuration identity, or multiplayer admission. The owner must be able to load without it. **Never mark `XTRA` as required.**
- Read a blob only for an identifier you own and a version you support. Check the identifier length against the payload before reading it. Ignore unsupported versions and malformed metadata inside a well-framed optional section. If your identifier occurs more than once, ignore all copies rather than choosing one.
- Orion2 Redone skips `XTRA` on load and does not preserve it on resave. A fork → upstream → fork round trip preserves the game state, not this metadata. Invalid outer framing, such as a section size that extends past the extension block, can still make the save unreadable.

Using `XTRA` does not require a save-version bump. Existing readers that support the save's version and its section framing can skip `XTRA` even if they do not recognize the type.

## Engine-owned ship slot reservations

Version 8 saves can contain one optional `SSRV` section (`0x56525353`, section version `1`, flags `0`). Its payload contains one signed owner byte per slot from `NUM_SHIPS` up to the 10,000-slot capacity; earlier slots already have owners in the normal ship records. Valid owners are player indices, `8` for Antaran reservations, and `-1` for unassigned slots. Readers that support the section restore these reservations instead of rebuilding them. Older saves without the section still use the rebuild path.

Version 9 writes the owners in the native ship-slot block, not in an `SSRV` section. Bit `0x8000` of the ship-slot count marks a tail immediately after the keyed ship records, with one signed owner byte per slot from the saved extent to capacity. Tail entries do not create ships or extend the live roster. Readers still import v8 `SSRV` and rebuild reservations for unflagged v9 saves. Network creation allowances remain separate.
