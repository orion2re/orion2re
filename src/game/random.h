#pragma once
#include <cstdint>
#include <span>
#include <utility>

#include "game_state.h"

namespace game_random {
    inline uint32_t Random_From_Seed(uint32_t& seed, uint32_t max_val) {
        if (max_val == 0) return 1;
        const uint32_t quotient = UINT32_MAX / max_val;
        const uint32_t limit = max_val * quotient;
        do {
            seed = seed * 0x41C64E6D + 0x3039;
        } while (seed >= limit);
        return (seed / quotient) + 1;
    }

    /** Returns the current random seed value.
     *  @param None.
     */
    uint32_t __cdecl Get_Random_Seed();

    /** Sets the current random seed.
     *  @param seed New seed value to store.
     */
    uint32_t __cdecl Set_Random_Seed(uint32_t seed);

    /** Seeds the generator from the current time value.
     *  @param None.
     */
    uint32_t __cdecl Randomize();

    /** Returns a random value in the range 1 through the supplied maximum.
     *  A zero maximum returns one without advancing the random seed.
     *  @param max_val Inclusive upper bound for the generated value.
     */
    uint32_t __cdecl Random(uint32_t max_val);

    inline uint32_t Random(game::s_game_state& world, uint32_t max_val) {
        return &world == &game::current_state ? Random(max_val) : Random_From_Seed(world.random_seed, max_val);
    }

    /** Uses an independent, advancing seed for visual and sound choices only.
     *  Returns 1 through max_val, or one for a zero maximum, without changing
     *  either the current or saved rules seed.
     */
    uint32_t __cdecl Cosmetic_Random(uint32_t max_val);
    template <class T>
    void Shuffle(game::s_game_state& world, std::span<T> values) {
        for (uint32_t i = 0; i < values.size(); ++i) {
            const auto target = i + Random(world, static_cast<uint32_t>(values.size()) - i) - 1;
            std::swap(values[i], values[target]);
        }
    }

    template <class T>
    void Shuffle(std::span<T> values) {
        Shuffle(game::current_state, values);
    }

} // namespace game_random