#include "pch.h"

namespace COMBAT1 {
    void Seeking_Missiles(game::s_game& owner, game::owner_slot side, bool time_warp_only) {
        const auto player_idx = side.code;
        int16_t resolved_missile_idx[MAX_COMBAT_FLYERS];
        int16_t resolved_target_idx[MAX_COMBAT_FLYERS];
        int16_t is_finished;
        int16_t resolve_count;
        int16_t target_x, target_y;

        if (CMBTMIS::smarter_fighter_retargeting && !time_warp_only) {
            for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                const s_missile& fighter = owner.Combat().missile[i];
                if (fighter.type <= WEAPON_NO_WEAPONS || fighter.quantity <= 0 ||
                    fighter.fighter_count <= 0 ||
                    (MOX::combat_init == 0 && fighter.owner.get() == side) ||
                    TECHDATA::weapons[fighter.type].type != WEAPON_TYPE_FIGHTER ||
                    (!fighter.target_is_missile &&
                        fighter.target_unit_idx == fighter.source_unit_idx)) {
                    continue;
                }
                CMBTMIS::Reconsider_Fighter_Target(owner.world, owner.Combat(), i);
            }
        }

        for (int fighter_pass = 0; fighter_pass < 2; ++fighter_pass) {
            const bool fighters_chasing_missiles = fighter_pass != 0;
            do {
                is_finished = 1;
                resolve_count = 0;
                int16_t screen_updated = 0;

                for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                    s_missile* missile = &owner.Combat().missile[i];
                    int16_t target_idx = missile->target_unit_idx;
                    const bool target_is_missile = missile->target_is_missile != 0;

                    if (missile->type <= 0 || missile->travel_dist <= 0 ||
                        (target_is_missile && !fighters_chasing_missiles)) {
                        continue;
                    }

                    if (time_warp_only) {
                        if (missile->fighter_count == -1) {
                            continue;
                        }
                        if (TECHDATA::weapons[missile->type].type != WEAPON_TYPE_FIGHTER &&
                            CMBTMIS::missile_initiative != 0) {
                            continue;
                        }
                    } else if (MOX::combat_init != 0) {
                        if (missile->fighter_count == -1) {
                            continue;
                        }
                    } else if ((target_is_missile ? owner.Combat().missile[target_idx].owner.get().code
                                                  : owner.Combat().combat_data[target_idx].owner.code) != player_idx) {
                        if (player_idx != owner.Combat().defending_faction.code || missile->source_unit_idx != target_idx ||
                            owner.Combat().combat_data[missile->source_unit_idx].owner.code == player_idx) {
                            continue;
                        }
                    }

                    if (!target_is_missile) {
                        COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), target_idx, &target_x, &target_y);
                        target_x += owner.Combat().combat_data[target_idx].x * 20;
                        target_y += owner.Combat().combat_data[target_idx].y * 20;
                    } else {
                        target_x = owner.Combat().missile[target_idx].x;
                        target_y = owner.Combat().missile[target_idx].y;
                    }

                    uint8_t resolve_flag = CMBTMIS::Move_Missile(owner.Combat(), owner, i, target_x, target_y, missile->speed);

                    if (CMBTMIS::Missile_On_Combat_Screen(owner.Combat(), i)) {
                        screen_updated = 1;
                    }

                    if (missile->x != target_x || missile->y != target_y) {
                        is_finished = 0;
                    }

                    if (resolve_flag == 1) {
                        if (TECHDATA::weapons[missile->type].type != WEAPON_TYPE_FIGHTER || missile->is_active == 1) {
                            resolved_missile_idx[resolve_count] = i;
                            resolved_target_idx[resolve_count] = target_idx;
                            resolve_count++;
                        }
                    }
                }

                if (screen_updated != 0) {
                    video::Set_Page_Off();
                    CMBTDRW1::Draw_Main_Combat_Screen(owner);
                    RUSS::Mox_Sync_Update(owner);
                }

                for (int16_t j = 0; j < resolve_count; ++j) {
                    int16_t m_idx = resolved_missile_idx[j];
                    int16_t t_idx = resolved_target_idx[j];
                    s_missile* missile = &owner.Combat().missile[m_idx];

                    if (missile->target_unit_idx == t_idx) {
                        if (missile->target_is_missile != 0) {
                            target_x = owner.Combat().missile[t_idx].x;
                            target_y = owner.Combat().missile[t_idx].y;
                            CMBTMIS::Resolve_Missile(owner,
                                m_idx, target_x, target_y, true);
                            continue;
                        }

                        s_combat_data* target_ship = &owner.Combat().combat_data[t_idx];
                        if (target_ship->unit_status == 0) {
                            int16_t missile_owner = CMBTMIS::Missile_Owner(owner.Combat(), m_idx).code;
                            if (missile_owner != target_ship->owner.code || missile->source_unit_idx == t_idx) {
                                COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), t_idx, &target_x, &target_y);
                                target_x += target_ship->x * 20;
                                target_y += target_ship->y * 20;
                                owner.Combat().cur_ship = t_idx;
                                CMBTMIS::Resolve_Missile(owner,
                                    m_idx, target_x, target_y, true);
                            } else {
                                CMBTMIS::Kill_Missile(owner.world, owner.Combat(), m_idx);
                            }
                        } else {
                            if (CMBTMIS::smarter_fighter_retargeting &&
                                TECHDATA::weapons[missile->type].type == WEAPON_TYPE_FIGHTER) {
                                CMBTMIS::Retarget_Missile(owner.world, owner.Combat(), m_idx);
                            } else {
                                CMBTMIS::Kill_Missile(owner.world, owner.Combat(), m_idx);
                            }
                        }
                    }
                }
            } while (is_finished == 0);
        }

        for (int16_t k = 0; k < MAX_COMBAT_FLYERS; ++k) {
            s_missile* missile = &owner.Combat().missile[k];
            int16_t target_idx = missile->target_unit_idx;

            if (missile->type < 1 || TECHDATA::weapons[missile->type].type == WEAPON_TYPE_FIGHTER ||
                missile->fighter_count == -1 || missile->target_is_missile != 0) {
                if (missile->fighter_count == -1) {
                    missile->fighter_count = 0;
                }
            } else {
                bool should_increment = false;
                if (MOX::combat_init == 0) {
                    if (owner.Combat().combat_data[target_idx].owner.code != player_idx) {
                        if (player_idx == owner.Combat().defending_faction.code && missile->source_unit_idx == target_idx &&
                            owner.Combat().combat_data[missile->source_unit_idx].owner.code != player_idx) {
                            should_increment = true;
                        }
                    } else {
                        should_increment = true;
                    }
                } else if (!time_warp_only) {
                    should_increment = true;
                }

                if (should_increment) {
                    missile->fighter_count++;
                }
            }
        }
    }
} // namespace COMBAT1
