#pragma once

#include <algorithm>
#include <cstring>
#include <string_view>
#include <span>
#include "game_state.h"

namespace player_orders {
    inline bool Has_Player(const game::s_game_state& world, game::id_player player) {
        return player.id < MAX_PLAYERS && player.id < world.player_count;
    }

    inline bool Transfer_Credits(game::s_game_state& world, game::id_player giver, game::id_player recipient, int32_t amount) {
        if (!Has_Player(world, giver) || !Has_Player(world, recipient) || giver == recipient || amount <= 0) return false;
        auto& from = world.players[giver.id];
        auto& to = world.players[recipient.id];
        if (from.bc < amount || to.bc > INT32_MAX - amount) return false;
        from.bc -= amount;
        to.bc += amount;
        return true;
    }

    inline bool Set_Tribute(game::s_game_state& world, game::id_player payer, game::id_player recipient, int16_t tribute) {
        if (!Has_Player(world, payer) || !Has_Player(world, recipient) || payer == recipient || tribute < 1 || tribute > 2) return false;
        world.players[payer.id].tribute_treaty[recipient.id] = tribute;
        return true;
    }

    inline bool Pay_Proposal_Gold(game::s_game_state& world, game::id_player payer, game::id_player recipient) {
        if (!Has_Player(world, payer) || !Has_Player(world, recipient) || payer == recipient) return false;
        auto& from = world.players[payer.id];
        auto& to = world.players[recipient.id];
        const int32_t amount = from.diplomacy_proposal_gold_bribe[recipient.id];
        if (amount <= 0 || to.bc > INT32_MAX - amount) return false;
        to.bc += amount;
        from.bc = from.bc > amount ? from.bc - amount : 0;
        return true;
    }

    inline bool Set_Tax(game::s_game_state& world, game::id_player player, uint8_t rate) {
        if (!Has_Player(world, player)) return false;
        world.players[player.id].tax_rate = rate;
        return true;
    }

    inline bool Set_Occupation(game::s_game_state& world, game::id_colony colony, game::id_planet planet,
        game::id_player owner, uint8_t government, uint8_t policy) {
        const auto entry = world.colonies.find(colony);
        if (!Has_Player(world, owner) || entry == world.colonies.end() || entry->second.planet_id != planet ||
            entry->second.owner != owner || world.players[owner.id].traits[TRAIT_CURRENT_GOVERNMENT] != government ||
            (policy != 0 && policy != 3)) return false;
        if (policy == 0 && (government == GOVERNMENT_DEMOCRACY || government == GOVERNMENT_FEDERATION)) return false;
        entry->second.occupation_policy = static_cast<char>(policy);
        return true;
    }

    inline bool Rename_Star(game::s_game_state& world, game::id_star star, int32_t date,
        std::string_view expected, std::string_view name) {
        const auto entry = world.stars.find(star);
        if (date != world.stardate || entry == world.stars.end() || name.empty() || name.find('\0') != name.npos) return false;
        auto& target = entry->second.name;
        if (name.size() >= sizeof(target) || expected != std::string_view(target, strnlen(target, sizeof(target)))) return false;
        std::copy(name.begin(), name.end(), target);
        target[name.size()] = '\0';
        return true;
    }

    inline bool Acknowledge_Breakthrough(game::s_game_state& world, game::id_player player, int32_t date) {
        if (player.id >= MAX_PLAYERS || date != world.stardate) return false;
        world.players[player.id].research_breakthrough = 0;
        return true;
    }

    inline bool Select_Research(game::s_game_state& world, game::id_player player, int16_t field, int16_t application) {
        if (!Has_Player(world, player) || field < 0 || field >= TECH_FIELD_COUNT || application < 0 ||
            application >= TECH_APP_COUNT) return false;
        auto& target = world.players[player.id];
        target.current_research_field = static_cast<int8_t>(field);
        target.current_research_application = static_cast<int8_t>(application);
        return true;
    }

    inline bool Select_Evolution(game::s_game_state& world, game::id_player player, int32_t date,
        std::span<const int8_t, TRAIT_COUNT> expected, std::span<const int8_t, TRAIT_COUNT> choices) {
        if (!Has_Player(world, player) || date != world.stardate) return false;
        auto& target = world.players[player.id];
        if (target.picked_evolutionary_upgrade || target.tech_applications[TECH_APP_EVOLUTIONARY_MUTATION] != TECH_RESEARCH_STATUS_RESEARCHED ||
            !std::ranges::equal(expected, target.traits)) return false;
        std::ranges::copy(choices, target.evolutionary_upgrade_traits);
        target.picked_evolutionary_upgrade = 1;
        return true;
    }
}
