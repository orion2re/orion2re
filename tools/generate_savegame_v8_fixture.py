"""Extend the synthetic v7 fixture with the v8 game-origin section."""

from pathlib import Path
import struct


def main():
    directory = Path(__file__).resolve().parents[1] / "tests" / "data"
    data = bytearray((directory / "savegame_v7.sav").read_bytes())
    assert struct.unpack_from("<I", data)[0] == 0xE1
    assert struct.unpack_from("<H", data, 46)[0] == 7
    offset = data.rfind(struct.pack("<I", 0x5845324F))
    assert offset >= 0
    magic, version, header_size, payload_size, count = struct.unpack_from("<IHHII", data, offset)
    assert version == 1 and header_size == 16 and count == 2
    assert offset + header_size + payload_size == len(data)
    origin = struct.pack("<HBB161s", 2026, 11, 29, b"_ir_tom")
    section = struct.pack("<IHHI", 0x4749524F, 1, 1, len(origin)) + origin
    struct.pack_into("<H", data, 46, 8)
    struct.pack_into("<IHHII", data, offset, magic, version, header_size,
                     payload_size + len(section), count + 1)
    data.extend(section)
    (directory / "savegame_v8.sav").write_bytes(data)


if __name__ == "__main__":
    main()
