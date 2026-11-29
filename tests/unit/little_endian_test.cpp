#include "little_endian.h"

#include <doctest/doctest.h>

#include <cstring>

TEST_CASE("little-endian loads and stores use file byte order on every host") {
    const uint8_t bytes[] = {0x78, 0x56, 0x34, 0x12, 0xFE, 0xFF};
    CHECK(little_endian::Load<uint32_t>(bytes) == 0x12345678u);
    CHECK(little_endian::Load<uint16_t>(bytes + 1) == 0x3456u);
    CHECK(little_endian::Load<int16_t>(bytes + 4) == -2);

    uint8_t stored[5] = {0xCC, 0xCC, 0xCC, 0xCC, 0xCC};
    little_endian::Store<uint32_t>(stored + 1, 0xA1B2C3D4u);
    const uint8_t expected[] = {0xCC, 0xD4, 0xC3, 0xB2, 0xA1};
    CHECK(memcmp(stored, expected, sizeof(expected)) == 0);
}

TEST_CASE("little-endian conversion is its own inverse") {
    CHECK(little_endian::Reverse_Bytes<uint16_t>(0x1234) == 0x3412);
    CHECK(little_endian::Reverse_Bytes<uint32_t>(0x12345678u) == 0x78563412u);
    CHECK(little_endian::Reverse_Bytes<int16_t>(0x00FF) == static_cast<int16_t>(0xFF00));
    CHECK(little_endian::Convert(little_endian::Convert<uint32_t>(0x12345678u)) == 0x12345678u);
    CHECK(little_endian::Convert(little_endian::Convert<int16_t>(-12345)) == -12345);

    uint16_t values[] = {1, 0x0203};
    little_endian::Convert_Array<uint16_t>(values, 2);
    const uint8_t expected[] = {0x01, 0x00, 0x03, 0x02};
    CHECK(memcmp(values, expected, sizeof(expected)) == 0);
}

TEST_CASE("little-endian fields keep file layout without alignment") {
#pragma pack(push, 1)
    struct s_record {
        uint8_t tag;
        le_int16_t count;
        le_uint32_t offset;
    };
#pragma pack(pop)
    static_assert(sizeof(s_record) == 7);
    static_assert(alignof(le_uint32_t) == 1);

    s_record record = {};
    record.count = -2;
    record.offset = 0x12345678u;
    const uint8_t expected[] = {0x00, 0xFE, 0xFF, 0x78, 0x56, 0x34, 0x12};
    CHECK(memcmp(&record, expected, sizeof(expected)) == 0);
    CHECK(record.count == -2);
    CHECK(record.offset == 0x12345678u);

    record.count += 5;
    CHECK(record.count++ == 3);
    CHECK(--record.count == 3);
    record.offset -= 0x78u;
    CHECK(record.offset == 0x12345600u);
}
