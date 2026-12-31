#pragma once

namespace newtech { struct s_competition_scores; }
namespace AIDATA { struct s_state; }

namespace diplomac {
    constexpr int STARTING_RELATIONS_RACE_COUNT = 14;

    extern uint8_t alternate_diplomacy;
    extern uint8_t sneak_attack_population_check;


    struct s_demand_draft {
        int8_t tribute = 0;
        int16_t gold = 0;
        uint8_t tech = 0;
        game::id_star system = game::NO_STAR;
    };

    struct s_conversation {
        game::id_player gift_giver = game::NO_PLAYER;
        game::id_player gift_recipient = game::NO_PLAYER;
    };

    extern int16_t starting_relations[STARTING_RELATIONS_RACE_COUNT][STARTING_RELATIONS_RACE_COUNT];

    extern int16_t personality_peace_duration[12];

    extern int16_t personality_break_peace_treaty_chance[8];

    extern int16_t personality_sneak_attack_modifiers[8];

    void Init_Diplomatic_Relations(game::s_game_state& state);

    void Change_Relations(game::s_game_state& state, int16_t amount, game::id_player p_a, game::id_player p_b,
        int16_t incident, int16_t system, int16_t value);

    void Declare_War(game::s_game_state& state, game::id_player player, game::id_player target);

    void Declare_Peace(game::s_game_state& state, game::id_player p1, game::id_player p2);

    int Fleet_Comparison(const game::s_game_state& world, game::id_player player_idx, game::id_player opponent_idx);

    void Break_Treaties(game::s_game_state& state, game::id_player initiator, game::id_player target);

    void Break_Trade(game::s_game_state& state, game::id_player player, game::id_player target);

    void Break_Research(game::s_game_state& state, game::id_player player, game::id_player target);

    void Break_Tribute(game::s_game_state& state, game::id_player player, game::id_player target);

    void Get_Break_Treaty_Message(game::s_game_state& world, game::id_player victim_idx, game::id_player actor_idx, int16_t* msg_id);

    void Get_Break_Trade_Message(game::s_game_state& world, game::id_player other_player_idx, game::id_player this_player_idx, int16_t* out_message_id);

    void Get_Break_Research_Message(game::s_game_state& world, game::id_player other_player_idx, game::id_player this_player_idx, int16_t* out_msg_id);

    void Get_Break_Tribute_Treaty_Message(game::s_game_state& world, game::id_player other_player_idx, game::id_player acting_player_idx, int16_t* out_msg_id);

    void Start_Trade_Treaty(game::s_game_state& world, game::id_player player_idx, game::id_player target_player_idx);

    void Start_Research_Treaty(game::s_game_state& world, game::id_player player_idx, game::id_player other_idx);

    void Clear_Diplomacy_Messages(game::s_game_state& state);
    void Prepare_Turn_Diplomacy(game::s_game_state& state, AIDATA::s_state& ai);
    void Diplomacy_Growth(game::s_game_state& state, AIDATA::s_state& ai);

    void Determine_First_Contacts(game::s_game_state& state);

    void Determine_Diplomacy_Messages(game::s_game_state& state);

    void End_Of_Turn_Diplomacy_Adjustments(game::s_game_state& state, game::id_player viewer);

    void NPC_Sneak_Attacks(game::s_game_state& state);

    int16_t Get_Player_Diplomacy_Personality(const game::s_game_state& state, game::id_player player, game::id_player target);

    /**
     * Clears the caller's draft and chooses a tribute, tech, gold, or system demand.
     * @param player_idx Demanding player index.
     * @param target_idx Player being evaluated as the demand target.
     * @param severity Demand strength from 1 to 10.
     * @param demands_tribute Nonzero to allow tribute demands.
     * @param demands_tech Nonzero to allow technology demands.
     * @param demands_gold Nonzero to allow gold demands.
     * @param demands_system Nonzero to allow system demands.
     */
    int16_t Sneak_Attack_Evaluations(game::s_game_state& world, game::id_player player, game::id_player target,
        int16_t* threshold, int16_t* message, s_demand_draft& draft);
    int16_t Get_Demands(game::s_game_state& world, game::id_player player_idx, game::id_player target_idx, int16_t severity, int16_t demands_tribute, int16_t demands_tech, int16_t demands_gold, int16_t demands_system, s_demand_draft& draft);

    void Set_Demands(game::s_game_state& world, game::id_player current_player, game::id_player target_player, const s_demand_draft& draft);

    void Start_Tribute_Treaty(game::s_game_state& state, game::id_player player, game::id_player target, int16_t amount);

    int Fleet_Strength_Comparison(const game::s_game_state& state, game::id_player player, game::id_player target);

    void Start_Treaty(game::s_game_state& state, game::id_player p1, game::id_player p2, int16_t treaty_type);

    void Adjust_Diplomat_Modifiers(game::s_game_state& state, game::id_player player, game::id_player target);

    void Get_Declare_War_Message(const game::s_game_state& world, game::id_player player_a_idx, game::id_player player_b_idx, int16_t* msg_id);


    int16_t Find_Worst_Modifier(const game::s_game_state& world, game::id_player player_idx, game::id_player target_idx);

    int16_t Valid_Treaty_Proposal(const game::s_game_state& world, game::id_player player_idx, game::id_player target_idx, int16_t treaty_type);

    /**
     * Evaluates a treaty proposal and fills any resulting counter-demand details.
     * @param player_idx Player evaluating the proposal.
     * @param target_idx Proposing player.
     * @param proposal_type Treaty or proposal type code.
     * @param response Receives the response message code.
     * @param demand_type Receives the counter-demand category when one is generated.
     * @param demand_tech Receives the demanded tech id when applicable.
     * @param demand_gold Receives the demanded gold amount when applicable.
     * @param demand_system Receives the demanded system id when applicable.
     * @param demand_tribute Receives the demanded tribute level when applicable.
     */
    int16_t Check_Treaty_Proposal(game::s_game_state& world, game::id_player player_idx, game::id_player target_idx, int16_t proposal_type, int16_t* response, int16_t* demand_type, int16_t* demand_tech, int16_t* demand_gold, int16_t* demand_system, int16_t* demand_tribute, s_conversation* conversation);

    void Get_Gift_Response(game::s_game_state& world, game::id_player plr_a, game::id_player plr_b, int16_t gift_type, int16_t gift_data, int16_t* response_code, s_conversation* conversation);

    /**
     * Evaluates whether a player accepts a diplomacy demand and selects the reply message.
     * @param player_a Demanding player index.
     * @param player_b Responding player index.
     * @param demand_type Demand category code.
     * @param demand_value Demand payload such as a target player, tech id, or system id.
     * @param accepted Receives 1 when the demand is accepted, otherwise 0.
     * @param response_code Receives the response message code.
     */
    void Get_Demand_Response(game::s_game_state& world, game::id_player player_a, game::id_player player_b, int16_t demand_type, int16_t demand_value, int16_t* accepted, int16_t* response_code,
        const newtech::s_competition_scores* competition = nullptr);

    int32_t Tech_Comparison(const game::s_game_state& world, game::id_player player_1, game::id_player player_2);

    int32_t Population_Comparison(game::s_game_state& world, game::id_player player_idx1, game::id_player player_idx2);
} // namespace diplomac
