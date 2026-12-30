#include "pch.h"
#include "player_orders.h"

namespace OCPOLPUP {
    uint16_t occupation_policy_value;

    MOX2::action_func_t saved_autofunction;

    void Occupation_Policy_Popup(game::s_game& game_owner, game::id_colony colony) {
        auto& state = game_owner.world;
        s_colors font_colors = {{0x9f, 0xa0, 0xa1, 0xa2, 0, 0, 0, 0}};
        const auto initial = state.colonies.find(colony);
        if (initial == state.colonies.end()) return;
        const auto planet = initial->second.planet_id;
        const auto owner = initial->second.owner;
        const auto date = state.stardate;
        if (owner.id >= MAX_PLAYERS) return;
        occupation_policy_value = (uint16_t)(uint8_t)initial->second.occupation_policy;

        fonts::Set_Font_Style_Shadow_Down(1, &font_colors);
        video::Copy_Off_To_Back();
        ERICHELP::Set_Occupation_Policy_Popup_Help_List();
        MOX2::Get_Auto_Function(&saved_autofunction);
        fields::Deactivate_Auto_Function();

        const auto government = state.players[owner.id].traits[TRAIT_CURRENT_GOVERNMENT];
        if (government != GOVERNMENT_DEMOCRACY && government != GOVERNMENT_FEDERATION) {
            if (GENDRAW::Do_Confirmation_Box(game_owner, ESTRINGS::E_Strings(0xB4)) != 0) {
                occupation_policy_value = 0;
            } else {
                occupation_policy_value = 3;
            }
        } else {
            occupation_policy_value = 3;
        }

        if (state.stardate == date) player_orders::Set_Occupation(state, colony, planet, owner, government, occupation_policy_value);

        fields::Deactivate_Help_List();
        MOX2::Put_Auto_Function(&saved_autofunction);
        video::Copy_Back_To_Off();
    }
} // namespace OCPOLPUP
