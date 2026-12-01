#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

// The original game files, save games and network packets store multi-byte
// integers in little-endian order. These helpers convert at that boundary and
// compile to plain loads and stores on little-endian hosts.
namespace little_endian {
    constexpr bool k_native = std::endian::native == std::endian::little;

    template <typename T>
    constexpr T Reverse_Bytes(T value) {
        static_assert(std::is_integral_v<T>);
        using t_unsigned = std::make_unsigned_t<T>;
        t_unsigned source = static_cast<t_unsigned>(value);
        t_unsigned result = 0;
        for (size_t i = 0; i < sizeof(T); ++i) {
            result = static_cast<t_unsigned>((result << 8) | (source & 0xFFu));
            source = static_cast<t_unsigned>(source >> 8);
        }
        return static_cast<T>(result);
    }

    // Converts a native value to little-endian order, or back; the operation
    // is its own inverse.
    template <typename T>
    constexpr T Convert(T value) {
        return k_native ? value : Reverse_Bytes(value);
    }

    // The caller must provide sizeof(T) readable/writable bytes; no alignment
    // is required.
    template <typename T>
    inline T Load(const void* address) {
        T value;
        std::memcpy(&value, address, sizeof(value));
        return Convert(value);
    }

    template <typename T>
    inline void Store(void* address, T value) {
        value = Convert(value);
        std::memcpy(address, &value, sizeof(value));
    }

    // Converts count consecutive T values in place between little-endian and
    // native order.
    template <typename T>
    inline void Convert_Array(void* address, size_t count) {
        if (k_native || sizeof(T) == 1) {
            return;
        }
        uint8_t* bytes = static_cast<uint8_t*>(address);
        for (size_t i = 0; i < count; ++i) {
            Store<T>(bytes + i * sizeof(T), Reverse_Bytes(Load<T>(bytes + i * sizeof(T))));
        }
    }

    // An integer that is always stored little-endian. It has the size of T and
    // no alignment requirement, so it can replace T in packed structs that
    // mirror file data which the game reads through direct member access.
    template <typename T>
    struct s_field {
        uint8_t bytes[sizeof(T)];

        constexpr operator T() const {
            using t_unsigned = std::make_unsigned_t<T>;
            t_unsigned value = 0;
            for (size_t i = 0; i < sizeof(T); ++i) {
                value = static_cast<t_unsigned>(value | (static_cast<t_unsigned>(bytes[i]) << (8 * i)));
            }
            return static_cast<T>(value);
        }

        constexpr s_field& operator=(T value) {
            using t_unsigned = std::make_unsigned_t<T>;
            const t_unsigned source = static_cast<t_unsigned>(value);
            for (size_t i = 0; i < sizeof(T); ++i) {
                bytes[i] = static_cast<uint8_t>(source >> (8 * i));
            }
            return *this;
        }

        constexpr s_field& operator+=(T value) {
            return *this = static_cast<T>(static_cast<T>(*this) + value);
        }

        constexpr s_field& operator-=(T value) {
            return *this = static_cast<T>(static_cast<T>(*this) - value);
        }

        constexpr s_field& operator++() {
            return *this += 1;
        }

        constexpr s_field& operator--() {
            return *this -= 1;
        }

        constexpr T operator++(int) {
            const T previous = *this;
            *this += 1;
            return previous;
        }

        constexpr T operator--(int) {
            const T previous = *this;
            *this -= 1;
            return previous;
        }
    };
} // namespace little_endian

using le_int16_t = little_endian::s_field<int16_t>;
using le_uint16_t = little_endian::s_field<uint16_t>;
using le_int32_t = little_endian::s_field<int32_t>;
using le_uint32_t = little_endian::s_field<uint32_t>;
