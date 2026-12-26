/*
 * battle_ai.cpp: BattleSim headless entity AI, collision grid, animation
 *                selection, and step_entities() capturing pre-mutation
 *                BattleFrameSnapshot.
 */
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

u8 BattleSim::is_fleeing(const DisplayEntity *e) const
{
    if (e->flee_state < 2U &&
        ((e->status_flags & to_raw(EntStatus::Turned)) != 0U ||
         e->flee_state == 1U ||
         (e->flee_mode == 2U && engine_.battle().battle_both_sides != 0U))) {
        return 1U;
    }
    return 0U;
}

u8 BattleSim::find_spell_target(const DisplayEntity *e, u8 *out_id) const
{
    const BattleScene &battle = engine_.battle();
    const UnitDef *def = e->unit_def;
    const AnimSpec *spec;
    u8 tid;

    if (def->ranged_max_x == 0) {
        *out_id = 0U;
        return 0U;
    }
    const u8 side = e->side;
    spec = e->anim_spec();
    i16 row = static_cast<i16>(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    i8 step_x;
    i16 x_start, x_end;
    if (e->facing == 0U) {
        step_x = 1;
        x_start = static_cast<i16>(((static_cast<i16>(def->ranged_min_x) + spec->half_width + e->x) >> 1) - 1);
        x_end = static_cast<i16>(x_start + ((static_cast<i16>(def->ranged_max_x) - static_cast<i16>(def->ranged_min_x)) >> 1));
    } else {
        step_x = -1;
        x_start = static_cast<i16>((((-spec->half_width - static_cast<i16>(def->ranged_min_x)) + e->x) >> 1) + 1);
        x_end = static_cast<i16>(x_start - ((static_cast<i16>(def->ranged_max_x) - static_cast<i16>(def->ranged_min_x)) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = static_cast<i16>(x_start + static_cast<i16>(step_x))) {
        for (i16 dy = 0; dy <= (static_cast<i16>(def->ranged_max_y) >> 1); dy++) {
            i8 sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                const i16 r = static_cast<i16>(row + dy * static_cast<i16>(sgn_y));
                if (r >= 0 && r < 10) {
                    tid = battle.ent_grid_gnd.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U &&
                        (engine_.config().enhanced_combat == 0U ||
                         !AbilitySystem::is_reviving(&battle.entities[tid - 1U]))) {
                        *out_id = tid;
                        if (target_nonzero(out_id) != 0U) {
                            return *out_id;
                        }
                    }
                    tid = battle.ent_grid_air.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U &&
                        (engine_.config().enhanced_combat == 0U ||
                         !AbilitySystem::is_reviving(&battle.entities[tid - 1U]))) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = static_cast<i8>(sgn_y + 2);
            }
        }
    }
    *out_id = 0U;
    return 0U;
}

u8 BattleSim::find_melee_target(const DisplayEntity *e, u8 *out_id) const
{
    const BattleScene &battle = engine_.battle();
    const UnitDef *def = e->unit_def;
    const AnimSpec *spec;
    u8 tid;

    if (def->melee_max_x == 0) {
        *out_id = 0U;
        return 0U;
    }
    const u8 side = e->side;
    spec = e->anim_spec();
    i16 row = static_cast<i16>(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    i8 step_x;
    i16 x_start, x_end;
    if (e->facing == 0U) {
        step_x = 1;
        x_start = static_cast<i16>(((static_cast<i16>(def->melee_min_x) + spec->half_width + e->x) >> 1) - 1);
        x_end = static_cast<i16>(x_start + ((static_cast<i16>(def->melee_max_x) - static_cast<i16>(def->melee_min_x)) >> 1));
    } else {
        step_x = -1;
        x_start = static_cast<i16>((((-spec->half_width - static_cast<i16>(def->melee_min_x)) + e->x) >> 1) + 1);
        x_end = static_cast<i16>(x_start - ((static_cast<i16>(def->melee_max_x) - static_cast<i16>(def->melee_min_x)) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = static_cast<i16>(x_start + static_cast<i16>(step_x))) {
        for (i16 dy = 0; dy <= (static_cast<i16>(def->melee_max_y) >> 1); dy++) {
            i8 sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                const i16 r = static_cast<i16>(row + dy * static_cast<i16>(sgn_y));
                if (r >= 0 && r < 10) {
                    tid = battle.ent_grid_gnd.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U &&
                        (engine_.config().enhanced_combat == 0U ||
                         !AbilitySystem::is_reviving(&battle.entities[tid - 1U]))) {
                        *out_id = tid;
                        if (target_nonzero(out_id) != 0U) {
                            return *out_id;
                        }
                    }
                    tid = battle.ent_grid_air.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U &&
                        (engine_.config().enhanced_combat == 0U ||
                         !AbilitySystem::is_reviving(&battle.entities[tid - 1U]))) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = static_cast<i8>(sgn_y + 2);
            }
        }
    }
    *out_id = 0U;
    return 0U;
}

void BattleSim::think_entity(DisplayEntity *e, u8 ent_idx)
{
    BattleScene &battle = engine_.battle_mut();
    const UnitDef *def = e->unit_def;
    u8 tid = 0U;
    i16 dx_s = 0, dy_s = 0;
    u16 dist = 0U;
    char title[80];
    char msg[120];

    if (e->state != 0U || static_cast<i8>(e->proj_frame) != -1) {
        return;
    }

    /* Paralyze recovery */
    if ((e->status_flags & to_raw(EntStatus::Paralyzed)) != 0U && engine_.rand_range(0x0C) == 0U) {
        e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Paralyzed));
        (void)std::snprintf(msg, sizeof(msg), "%s is no longer paralyzed.",
                            engine_.units().capitalize_temp(format_unit_title(e, title)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        inc_unit_count(e);
        engine_.events().on_hud_dirty(kHudDirtyBottomBar);
    }

    /* Web recovery */
    if ((e->status_flags & to_raw(EntStatus::Webbed)) != 0U &&
        (engine_.rand_range(0x40) == 0U ||
         ((def->flags3 & UDEF3_STRONG_WEB_BREAK) != 0U && engine_.rand_range(0x20) == 0U))) {
        e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Webbed));
        (void)std::snprintf(msg, sizeof(msg), "%s breaks free of the web.",
                            engine_.units().capitalize_temp(format_unit_title(e, title)));
        engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        e->fx_id = 0U;
        e->fx_spell_id = 0U;
        refresh_fx(e);
        engine_.events().on_hud_dirty(kHudDirtyBottomBar);
    }

    if ((e->status_flags & to_raw(EntStatus::Immobilized)) != 0U) {
        e->dx = 0;
        e->dy = 0;
        e->action_state = 0U;
        return;
    }

    if (e->dy >= 0 && e->y >= 0x15 && is_fleeing(e) == 0U) {
        e->dy = -1;
        if (e->dx == 0) {
            e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
        }
        return;
    }

    if (is_fleeing(e) != 0U) {
        if (e->flee_state != 2U &&
            ((e->dy == 0 && e->dx == 0 && engine_.rand_range(4) == 0U) ||
             (e->dy < 0 || e->flee_state != 1U || engine_.rand_range(8) == 0U))) {
            e->flee_state = 1U;
            e->dy = static_cast<i8>(engine_.rand_range(2));
            e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
            if (e->x < 0x2A) {
                e->dx = -1;
            } else if (e->x < 0xB5) {
                e->dy = 1;
            } else {
                e->dx = 1;
            }
        }
        return;
    }

    if (engine_.config().enhanced_combat != 0U) {
        if (AbilitySystem::is_reviving(e) || e->ability_id != 0U) {
            e->dx = 0;
            e->dy = 0;
            e->action_state = 0U;
            return;
        }
        if ((e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
            e->dx = 0;
            e->dy = 0;
        }
        if (can_act(e) != 0U && e->flee_state == 0U && e->y <= 0x14 &&
            engine_.abilities().try_trigger_ability(ent_idx)) {
            return;
        }
    }

    /* Flying entity AI */
    if (e->is_flying != 0U && can_act(e) != 0U) {
        if ((def->flags1 & UDEF1_SPELLCASTER) != 0U && e->y <= 0x14 &&
            find_spell_target(e, &tid) != 0U &&
            battle.entities[tid - 1U].y <= 0x14 &&
            engine_.spells().should_cast(e, static_cast<i16>(tid - 1U)) != 0U) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 1U;
        } else if (e->y <= 0x14 &&
                   engine_.spells().roll_cast_stat(e, 3U) != 0U &&
                   find_melee_target(e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 0U;
        } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0U && e->y <= 0x14 &&
                   find_attack_target(e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 4U;
        } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0U && e->y <= 0x14 &&
                   find_attack_target(e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 5U;
        } else if (((e->dx > 0 && e->x > 0xAA) ||
                    (e->dx < 0 && e->x < 0x34)) &&
                   engine_.rand_range(8) == 0U) {
            if (find_nearest_enemy(e, &dx_s, &dy_s, &dist) == 0U) {
                e->dy = 0;
            } else {
                e->dy = static_cast<i8>(dy_s);
            }
            e->dx = static_cast<i8>(-e->dx);
            battle.entities[ent_idx].action_state = 1U;
            e->frame_num = 0U;
        }
        return;
    }

    /* Ground entity AI */
    if (e->is_flying == 0U && can_act(e) != 0U && e->flee_state == 0U &&
        static_cast<i8>(e->proj_frame) == -1) {
        if ((def->flags1 & UDEF1_CLERIC) != 0U && engine_.spells().roll_cast_stat(e, 2U) != 0U &&
            find_turn_target(e, &tid) != 0U) {
            e->action_state = 3U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 6U;
        } else if ((def->flags1 & UDEF1_CLERIC) != 0U && e->unit->level >= 2U &&
                   engine_.spells().roll_cast_stat(e, 2U) != 0U &&
                   find_heal_target(e, &tid, static_cast<char>(ent_idx)) != 0U) {
            e->action_state = 3U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->status_flags |= (to_raw(EntStatus::Healing) | to_raw(EntStatus::HealLock));
            e->atk_mode = 0U;
        } else if ((def->flags1 & UDEF1_SPELLCASTER) != 0U && e->y <= 0x14 &&
                   find_spell_target(e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14 &&
                   engine_.spells().should_cast(e, static_cast<i16>(tid - 1U)) != 0U) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 1U;
        } else if (e->y <= 0x14 && engine_.spells().roll_cast_stat(e, 3U) != 0U) {
            if (find_melee_target(e, &tid) != 0U &&
                battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 0U;
            } else if ((def->flags2 & UDEF2_RANGED_ATTACK) != 0U &&
                       find_attack_target(e, &tid) != 0U &&
                       battle.entities[tid - 1U].y <= 0x14 &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0U || engine_.rand_range(0x14) == 0U) &&
                       weapon_hits_target(e, &battle.entities[tid - 1U]) != 0U) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 2U;
            } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0U &&
                       find_attack_target(e, &tid) != 0U &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0U || engine_.rand_range(0x14) == 0U) &&
                       battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 4U;
            } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0U &&
                       find_attack_target(e, &tid) != 0U &&
                       battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 5U;
            }
        } else if (e->y <= 0x14 && engine_.rand_range(0x20) == 0U &&
                   (def->flags1 & UDEF1_HOWL) != 0U && e->action_state != 4U &&
                   e->unit->in_combat != 0U) {
            e->action_state = 4U;
            e->frame_num = 0U;
            engine_.events().on_sfx(0x32U, e->x);
        } else if (e->y <= 0x14 && engine_.rand_range(8) == 0U &&
                   (def->flags2 & UDEF2_SWALLOW_SMALL) != 0U && e->action_state != 5U &&
                   find_spell_target(e, &tid) != 0U &&
                   (battle.entities[tid - 1U].unit_def->flags2 & UDEF2_SMALL_SIZE) != 0U) {
            engine_.events().on_sfx(0x1EU, battle.entities[ent_idx].x);
            e->target_idx = static_cast<u8>(tid - 1U);
            e->action_state = 5U;
            e->frame_num = 0U;
        } else if (e->y <= 0x14 && (def->flags2 & UDEF2_PETRIFY_GAZE) != 0U &&
                   e->action_state != 6U &&
                   find_spell_target(e, &tid) != 0U &&
                   facing_other(e, &battle.entities[tid - 1U]) != 0U &&
                   (battle.entities[tid - 1U].status_flags & to_raw(EntStatus::Stoned)) == 0U &&
                   (battle.entities[tid - 1U].unit_def->flags1 & UDEF1_HUMANOID) != 0U) {
            engine_.events().on_sfx(0x1FU, battle.entities[ent_idx].x);
            e->target_idx = static_cast<u8>(tid - 1U);
            e->action_state = 6U;
            e->frame_num = 0U;
            e->atk_mode = 3U;
        } else if ((def->flags3 & UDEF3_REGENERATE) != 0U &&
                   static_cast<u16>(e->max_hp) >= static_cast<u16>(e->cur_hp) + 3U &&
                   engine_.rand_range(0x40) == 0U) {
            e->cur_hp = static_cast<u8>(e->cur_hp + 3U);
            engine_.events().on_sfx(0x4AU, e->x);
            if (engine_.config().enhanced_combat != 0U) {
                e->ability_vfx       = static_cast<u8>(AbilityVfxKind::RegenPulse);
                e->ability_vfx_timer = 6U;
                e->ability_vfx_count = 1U;
                e->ability_vfx_x[0]  = static_cast<i16>(e->x + 0x0C);
                e->ability_vfx_y[0]  = e->screen_y;
            }
            (void)std::snprintf(msg, sizeof(msg),
                                "%s regenerates 3 hitpoints to a total of %d hitpoints.",
                                engine_.units().capitalize_temp(format_unit_title(e, title)),
                                static_cast<int>(e->cur_hp));
            engine_.events().on_message(MsgTarget::ModalBanner, msg, true);
        } else if (((e->dx == 0 && e->dy == 0) ||
                    engine_.rand_range(8) == 0U) &&
                   e->action_state != 4U) {
            if (engine_.rand_range(0x0C) == 0U) {
                if (e->dx == 0 && e->dy == 0) {
                    e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                    e->dy = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
                } else {
                    e->dx = 0;
                    e->dy = 0;
                }
            } else {
                if (find_nearest_enemy(e, &dx_s, &dy_s, &dist) == 0U) {
                    if (engine_.rand_range(8) == 0U) {
                        if (e->dx == 0) {
                            e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                        } else {
                            e->dx = 0;
                        }
                    }
                    e->dy = 0;
                } else {
                    e->dy = static_cast<i8>(dy_s);
                    if (dist < 0x6EU && (def->flags3 & UDEF3_KITE_RANGED) != 0U) {
                        if (dist < 0x30U) {
                            if (static_cast<u16>(e->screen_x) < 0x14U ||
                                static_cast<u16>(e->screen_x) > 0xBEU) {
                                e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                                e->dy = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
                            } else if (dx_s == 0) {
                                e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                            } else {
                                e->dx = static_cast<i8>(-dx_s);
                            }
                        } else {
                            e->facing = (dx_s < 0) ? 1U : 0U;
                            e->dx = 0;
                            e->dy = 0;
                        }
                    } else if (dist < 6U) {
                        e->facing = (dx_s < 0) ? 1U : 0U;
                        e->dx = 0;
                        e->dy = 0;
                    } else if (dx_s == 0) {
                        e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                    } else {
                        e->dx = static_cast<i8>(dx_s);
                    }
                }
            }
            if ((e->dx > 0 && e->facing != 0U) ||
                (e->dx < 0 && e->facing == 0U)) {
                e->action_state = 1U;
            } else {
                e->action_state = 0U;
            }
        }
    }
}

u8 BattleSim::ent_collides(const DisplayEntity *ent) const
{
    const BattleScene &battle = engine_.battle();
    const AnimSpec *spec = ent->anim_spec();

    i16 row = static_cast<i16>(ent->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    i16 x1 = static_cast<i16>((ent->x - spec->half_width) >> 1);
    i16 x2 = static_cast<i16>((ent->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    if (x2 < x1) {
        engine_.fatal_error(0x1E);
    }

    if (ent->is_flying == 0U) {
        for (; x1 <= x2; x1++) {
            if (battle.ent_grid_gnd.at(x1, row) != 0U ||
                battle.ent_grid_gnd.at(x1, static_cast<i16>(row + 1)) != 0U) {
                return 1U;
            }
        }
    } else {
        for (; x1 <= x2; x1++) {
            if (battle.ent_grid_air.at(x1, row) != 0U ||
                battle.ent_grid_air.at(x1, static_cast<i16>(row + 1)) != 0U ||
                battle.ent_grid_air.at(x1, static_cast<i16>(row + 2)) != 0U) {
                return 1U;
            }
        }
    }
    return 0U;
}

u8 BattleSim::col_blocked(i16 col) const
{
    if (col < 0 || col > 0xD2) {
        return 0U;
    }
    return !engine_.view().terrain_land_at(col) ? 1U : 0U;
}

void BattleSim::mark_ent_grid(u8 ent_id, const DisplayEntity *ent)
{
    BattleScene &battle = engine_.battle_mut();
    const AnimSpec *spec = ent->anim_spec();

    i16 row = static_cast<i16>(ent->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    i16 x1 = static_cast<i16>((ent->x - spec->half_width) >> 1);
    i16 x2 = static_cast<i16>((ent->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    const u16 len = static_cast<u16>(x2 - x1 + 1);

    if (ent->is_flying == 0U) {
        std::memset(battle.ent_grid_gnd.row(static_cast<size_t>(row)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_gnd.row(static_cast<size_t>(row + 1)).data() + x1, ent_id, len);
    } else {
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row + 1)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row + 2)).data() + x1, ent_id, len);
    }
}

/* Selects facing & animation slot for entity, and advances/loops frame counter. */
u8 BattleSim::update_ent_screen(DisplayEntity *ent)
{
    const UnitDef *def = ent->unit_def;
    const i16 slope = engine_.view().terrain_slope_at(clamp_x(ent->x));
    u8 flip = ent->facing;
    u8 anim = 0U;

    if (ent->state == 1U) {
        if ((def->flags3 & UDEF3_BURROWER) != 0U) {
            anim = 0x12U;
        } else if (ent->is_flying == 0U) {
            i16 base_dir;
            if (ent->dx > 0) {
                if (ent->dy < 0) base_dir = 0;
                else if (ent->dy == 0) base_dir = 1;
                else base_dir = 2;
            } else {
                if (ent->dy < 0) base_dir = 5;
                else if (ent->dy == 0) base_dir = 4;
                else base_dir = 3;
            }
            switch ((static_cast<i16>(ent->action_timer) + base_dir) % 6) {
            case 0: flip = 0U; anim = 2U; break;
            case 1: flip = 0U; anim = 0U; break;
            case 2: flip = 0U; anim = 1U; break;
            case 3: flip = 1U; anim = 1U; break;
            case 4: flip = 1U; anim = 0U; break;
            case 5: flip = 1U; anim = 2U; break;
            }
        } else {
            switch (ent->action_timer & 3U) {
            case 0: flip = 0U; anim = 4U; break;
            case 1: flip = 1U; anim = 5U; break;
            case 2: flip = 1U; anim = 4U; break;
            case 3: flip = 0U; anim = 5U; break;
            }
        }
    } else if (ent->state == 2U) {
        if (unit_anim_spec(def, 0x12U) != nullptr) {
            anim = 0x12U;
        } else if (ent->is_flying == 0U) {
            anim = 0U;
        } else {
            anim = 4U;
        }
    } else {
        if (ent->dx > 0) {
            flip = 0U;
            if (ent->dy > 0) anim = 1U;
            else if (ent->dy < 0) anim = 2U;
            else if (slope > 7) anim = 2U;
            else if (slope < -7) anim = 1U;
            else anim = 0U;
        } else if (ent->dx < 0) {
            flip = 1U;
            if (ent->dy > 0) anim = 1U;
            else if (ent->dy < 0) anim = 2U;
            else if (slope > 7) anim = 1U;
            else if (slope < -7) anim = 2U;
            else anim = 0U;
        } else {
            flip = ent->facing;
            if (ent->dy > 0) anim = 1U;
            else if (ent->dy < 0) anim = 2U;
            else if ((ent->status_flags & to_raw(EntStatus::Webbed)) == 0U) anim = 1U;
            else {
                const u16 r = engine_.rand_range(3);
                if (r == 0U) anim = 0U;
                else if (r == 1U) anim = 2U;
                else if (r == 2U) anim = 1U;
            }
        }

        if (ent->is_flying != 0U) {
            anim = 4U;
            if (ent->action_state == 2U) {
                anim = 0x0FU;
            } else if (ent->action_state == 1U) {
                anim = 5U;
            }
            if (unit_anim_spec(def, anim) == nullptr) {
                anim = 4U;
            }
        } else if (ent->action_state == 2U) {
            if (ent->atk_mode == 1U && unit_anim_spec(def, 7U) != nullptr) {
                anim = 7U;
            } else if (ent->atk_mode == 2U && unit_anim_spec(def, 0x14U) != nullptr) {
                anim = 0x14U;
            } else {
                anim = 3U;
            }
        } else if (ent->action_state == 3U) {
            anim = (unit_anim_spec(def, 7U) != nullptr) ? 7U : 3U;
        } else if (ent->action_state == 1U) {
            if (unit_anim_spec(def, 0x11U) != nullptr) anim = 0x11U;
        } else if (ent->action_state == 4U) {
            if (unit_anim_spec(def, 0x13U) != nullptr) anim = 0x13U;
        } else if (ent->action_state == 5U || ent->action_state == 6U) {
            if (unit_anim_spec(def, 0x15U) != nullptr) anim = 0x15U;
        }
    }

    if (unit_anim_spec(def, anim) == nullptr) {
        anim = (ent->is_flying != 0U) ? 4U : 0U;
    }

    if (ent->is_flying == 0U && anim != 0x12U && ent->action_state == 0U &&
        ent->dy == 0 && ent->dx == 0) {
        ent->frame_num = 0U;
    }

    ent->facing = flip;
    ent->frame_idx = anim;
    const AnimSpec *spec = unit_anim_spec(def, anim);

    if (spec->loop_frame == -1) {
        if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(ent->frame_num) + 1) {
            if ((def->flags3 & UDEF3_HOLD_ATTACK_ANIM) != 0U) {
                if (static_cast<i8>(ent->proj_frame) == -1) {
                    engine_.battle_mut().ent_step_flag = 1U;
                    end_attack(ent);
                } else {
                    ent->action_state = 0U;
                }
            } else {
                ent->action_state = 0U;
            }
            if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(ent->frame_num)) {
                ent->frame_num = 0U;
            }
        }
    } else if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(ent->frame_num)) {
        ent->frame_num = static_cast<u16>(spec->loop_frame);
    }

    return anim;
}

/* Headless battle step: AI, movement, collision, pre-mutation BattleFrameSnapshot
 * recording, attack/spell triggers, projectile/beam stepping, and casualty cleanup. */
void BattleSim::step_entities()
{
    BattleScene &battle = engine_.battle_mut();
    WorldState &world = engine_.world_mut();
    EngineConfig &cfg = engine_.config_mut();
    BattleFrameSnapshot &snap = engine_.battle_snapshot_mut();

    snap.count = 0U;
    snap.sparkle_active = false;
    battle.combat_dirty = 0U;

    u8 sides_present[2] = { 0U, 0U };
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        sides_present[battle.entities[i].side] = 1U;
    }
    battle.battle_both_sides = (sides_present[0] != 0U && sides_present[1] != 0U) ? 1U : 0U;

    cfg.sub_err = 0x2DU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Phase 1: Think, move, collide, and depth-sort entities */
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        mark_ent_grid(0U, e);
        think_entity(e, static_cast<u8>(i));

        const bool enhanced_mode = (cfg.enhanced_combat != 0U);
        if (enhanced_mode && (e->buff_flags & to_raw(BuffFlag::Rooted)) != 0U) {
            e->dx = 0;
            e->dy = 0;
        }
        const bool chill_skip_move = enhanced_mode &&
                                     ((e->buff_flags & to_raw(BuffFlag::Chilled)) != 0U) &&
                                     ((e->chill_timer & 1U) != 0U);

        const i16 old_x = e->x;
        const i16 old_y = e->y;
        const u8 anim_id = update_ent_screen(e);
        const AnimSpec *spec = unit_anim_spec(e->unit_def, anim_id);
        const i8 walk_dx = engine_.view().anim_frame_dx(e->unit_def->unit_id, e->anim_variant,
                                                        anim_id, static_cast<u8>(e->frame_num),
                                                        static_cast<i8>(spec->move_dx));

        u8 moved = 1U;
        if (!chill_skip_move) {
            if (e->dx > 0) {
                e->x = static_cast<i16>(e->x + static_cast<i16>(walk_dx));
            } else if (e->dx < 0) {
                e->x = static_cast<i16>(e->x - static_cast<i16>(walk_dx));
            }

            if (e->dy > 0) {
                e->y = static_cast<i16>(e->y + spec->move_dy);
            } else if (e->dy < 0) {
                e->y = static_cast<i16>(e->y - spec->move_dy);
            } else {
                moved = 0U;
            }

            if (e->y > 0x14) {
                if (e->dy > 0) {
                    e->y = static_cast<i16>(e->y + spec->move_dy);
                } else if (e->dy < 0) {
                    e->y = static_cast<i16>(e->y - spec->move_dy);
                }
            }
        } else {
            moved = 0U;
        }

        const u8 in_bounds = (e->x < 0 || e->x > 0xD2 || e->y < 0 ||
                              (e->is_flying == 0U && col_blocked(e->x) != 0U))
                                 ? 0U
                                 : 1U;
        const u8 in_depth = (in_bounds != 0U && e->y <= 0x14) ? 1U : 0U;

        const i16 terr_y = static_cast<i16>(engine_.view().terrain_y_at(clamp_x(e->x)));
        const i16 sy = (e->is_flying == 0U)
                           ? static_cast<i16>(terr_y + e->y + 3)
                           : static_cast<i16>(terr_y + e->y - 0x16);
        e->screen_y = sy;

        if (e->action_state == 5U && static_cast<i8>(e->target_idx) != -1) {
            position_lunge(i);
        }

        if (is_fleeing(e) != 0U && e->y >= 0 &&
            (e->x < 0 || e->x >= 0xD3 ||
             static_cast<u16>(e->screen_y - spec->anchor_y) >= 0x96U)) {
            e->flee_state = 2U;
        } else if (e->is_flying == 0U && col_blocked(e->x) != 0U) {
            e->x = old_x;
            e->y = old_y;
            if (e->dx == 0) {
                e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
            } else {
                e->dx = static_cast<i8>(-e->dx);
            }
            if (is_fleeing(e) == 0U) {
                e->dy = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
            } else {
                e->dy = static_cast<i8>(engine_.rand_range(2));
            }
            if (e->dx == 0) {
                e->dy = 0;
            }
            if ((e->dx > 0 && e->facing != 0U) ||
                (e->dx < 0 && e->facing == 0U)) {
                e->action_state = 1U;
            }
            moved = 0U;
            e->frame_num = 0U;
            update_ent_screen(e);
        } else if (in_bounds == 0U ||
                   (in_depth == 0U && e->dy >= 0 && is_fleeing(e) == 0U)) {
            if (e->flee_state != 2U) {
                e->x = old_x;
                e->y = old_y;
                if ((e->status_flags & to_raw(EntStatus::Immobilized)) == 0U) {
                    if (e->dx == 0) {
                        e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
                    } else {
                        e->dx = static_cast<i8>(-e->dx);
                    }
                    e->dy = static_cast<i8>(static_cast<i16>(engine_.rand_range(3)) - 1);
                }
                if ((e->dx > 0 && e->facing != 0U) ||
                    (e->dx < 0 && e->facing == 0U)) {
                    e->action_state = 1U;
                }
                moved = 0U;
                e->frame_num = 0U;
                update_ent_screen(e);
            }
        } else if (ent_collides(e) != 0U) {
            e->x = old_x;
            e->y = old_y;
            if (e->is_flying != 0U && e->dx == 0) {
                e->dx = static_cast<i8>(static_cast<i16>(engine_.rand_range(2)) * 2 - 1);
            } else if (e->is_flying == 0U) {
                e->dx = 0;
            } else {
                e->dx = static_cast<i8>(-e->dx);
            }
            e->dy = 0;
            e->frame_num = 0U;
            if ((e->dx > 0 && e->facing != 0U) ||
                (e->dx < 0 && e->facing == 0U)) {
                e->action_state = 1U;
            }
            moved = 0U;
            update_ent_screen(e);
        }

        mark_ent_grid(static_cast<u8>(i + 1), e);
        if (moved != 0U && sort_depth(i) != 0U) {
            i--;
        }
    }

    cfg.sub_err = 0x2EU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Phase 2: Record pre-mutation BattleFrameSnapshot, trigger attack/spell frames, step projectiles */
    std::array<i8, kMaxBattleEntities> ent_to_snap;
    ent_to_snap.fill(-1);
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        const u16 frame_idx = e->frame_num;
        const u8 anim_id = e->frame_idx;
        const AnimSpec *spec = unit_anim_spec(e->unit_def, anim_id);

        const i16 sx = static_cast<i16>(e->x + 0x0C);
        const i16 terr_y = static_cast<i16>(engine_.view().terrain_y_at(clamp_x(e->x)));
        const i16 sy = (e->is_flying == 0U)
                           ? static_cast<i16>(terr_y + e->y + 3)
                           : static_cast<i16>(terr_y + e->y + static_cast<i16>(e->unit_def->fly_y_offset) - 0x16);
        e->screen_x = sx;
        e->screen_y = sy;

        /* Capture pre-mutation draw command for EntityRenderer */
        BattleEntityDrawCmd *cmd = nullptr;
        if (snap.count < snap.cmds.size()) {
            const u8 snap_idx = snap.count++;
            ent_to_snap[static_cast<size_t>(i)] = static_cast<i8>(snap_idx);
            cmd = &snap.cmds[snap_idx];
            *cmd = BattleEntityDrawCmd{};
            cmd->vfx_uid      = e->vfx_uid;
            cmd->unit_type    = e->unit_def->unit_id;
            cmd->anim_variant = e->anim_variant;
            cmd->frame_idx    = anim_id;
            cmd->frame_num    = frame_idx;
            cmd->screen_x     = sx;
            cmd->screen_y     = sy;
            cmd->facing       = e->facing;
            cmd->is_flying    = e->is_flying;
            cmd->state        = e->state;
            cmd->flee_state   = e->flee_state;
            cmd->action_timer = e->action_timer;
            cmd->status_flags = e->status_flags;
            cmd->fx_id        = e->fx_id;
            cmd->fx_frame     = e->fx_frame;
            cmd->fx_flip      = e->fx_flip;
            cmd->hit_flash    = e->hit_flash;
            cmd->clash_spark  = e->clash_spark;
            cmd->clash_x      = e->clash_x;
            cmd->clash_y      = e->clash_y;
            cmd->fx_spell_id       = e->fx_spell_id;
            cmd->heal_glow         = e->heal_glow;
            cmd->ability_id        = e->ability_id;
            cmd->ability_frame     = e->ability_frame;
            cmd->buff_flags        = e->buff_flags;
            cmd->ability_vfx       = e->ability_vfx;
            cmd->ability_vfx_timer = e->ability_vfx_timer;
            cmd->ability_vfx_count = e->ability_vfx_count;
            for (u8 v = 0U; v < 3U; v++) {
                cmd->ability_vfx_x[v] = e->ability_vfx_x[v];
                cmd->ability_vfx_y[v] = e->ability_vfx_y[v];
            }
            cmd->combat_cue        = e->combat_cue;
            cmd->combat_cue_timer  = e->combat_cue_timer;
        }

        if ((e->status_flags & to_raw(EntStatus::Stoned)) != 0U) {
            /* No state mutation while stoned */
        } else if (e->state == 0U) {
            if ((e->status_flags & (to_raw(EntStatus::Turned) | to_raw(EntStatus::Charmed) | to_raw(EntStatus::Held))) != 0U) {
                e->action_timer--;
            }
        } else if (e->state == 1U) {
            if ((e->unit_def->flags3 & UDEF3_BURROWER) == 0U) {
                if (e->action_timer == 0U) {
                    e->state = 0U;
                } else {
                    e->action_timer--;
                }
            } else {
                if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(e->frame_num) + 1) {
                    e->state = 0U;
                }
            }
        } else if (e->state == 2U) {
            if (anim_id == 0x12U) {
                if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(e->frame_num) + 1) {
                    e->flee_state = 2U;
                    blast_spore_aoe(i);
                }
            } else {
                if (e->action_timer == 0U) {
                    e->flee_state = 2U;
                    blast_spore_aoe(i);
                } else {
                    e->action_timer--;
                }
            }
        }

        if (e->fx_id != 0U) {
            step_fx(e);
        }

        const bool ability_active = (cfg.enhanced_combat != 0U && e->ability_id != 0U);
        if (!ability_active && (e->status_flags & to_raw(EntStatus::Healing)) != 0U &&
            static_cast<u16>(spec->hit_frame) == e->frame_num) {
            finish_attack(e, static_cast<i16>(e->target_idx));
        } else if (!ability_active && static_cast<u16>(spec->hit_frame) == e->frame_num &&
                   e->state == 0U && static_cast<i8>(e->proj_frame) == -1) {
            u8 tid = 0U;
            if (e->atk_mode == 0U) {
                if (find_melee_target(e, &tid) == 0U) {
                    if (e->frame_idx == 3U || e->frame_idx == 0x0FU) {
                        engine_.events().on_sfx(0x33U, e->x);
                    }
                    battle.ent_step_flag = 9U;
                    end_attack(e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            } else if (e->atk_mode == 1U) {
                if (find_spell_target(e, &tid) == 0U ||
                    engine_.spells().can_cast_at(e, static_cast<i16>(tid - 1U)) == 0U) {
                    battle.ent_step_flag = 10U;
                    end_attack(e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            } else if (e->atk_mode == 2U || e->atk_mode == 4U || e->atk_mode == 5U) {
                if (find_attack_target(e, &tid) == 0U) {
                    battle.ent_step_flag = 11U;
                    end_attack(e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            }

            tid = static_cast<u8>(static_cast<i8>(e->target_idx) + 1);
            if (tid == 0U || battle.entities[tid - 1U].state != 0U ||
                (cfg.enhanced_combat != 0U &&
                 AbilitySystem::is_reviving(&battle.entities[tid - 1U])) ||
                (e->atk_mode != 6U &&
                 (e->y > 0x14 || battle.entities[tid - 1U].y > 0x14))) {
                battle.ent_step_flag = 12U;
                end_attack(e);
            } else if (e->atk_mode == 1U) {
                if (engine_.spells().begin_cast(i) == 0U) {
                    battle.ent_step_flag = 15U;
                    end_attack(e);
                }
            } else if ((e->atk_mode == 2U || e->atk_mode == 4U) && static_cast<i8>(e->proj_frame) == -1) {
                engine_.events().on_sfx(spec->sfx_id, e->x);
                e->proj_frame = 0U;
                e->spell_id = 0U;
                e->proj_y = static_cast<u8>(static_cast<i8>(spec->proj_off_y) + static_cast<i8>(sy));
                if (e->facing == 0U) {
                    e->proj_x = static_cast<i16>(sx + spec->proj_off_x);
                } else {
                    e->proj_x = static_cast<i16>(sx - spec->proj_off_x);
                }
                e->proj_facing = e->facing;
            } else if (e->atk_mode == 0U && (e->unit_def->flags1 & UDEF1_NO_MELEE_WPN) == 0U) {
                engine_.events().on_sfx(spec->sfx_id, e->x);
                finish_attack(e, static_cast<i16>(e->target_idx));
            } else if (e->atk_mode == 3U) {
                DisplayEntity *te = &battle.entities[tid - 1U];
                if (facing_other(e, te) != 0U && (te->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
                    if ((te->unit->status_flags & to_raw(UnitStatus::Mirror)) == 0U ||
                        engine_.rand_range(2) != 0U ||
                        (e->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
                        dec_if_active(te);
                        te->status_flags |= to_raw(EntStatus::Stoned);
                        engine_.events().on_sfx(0x1BU, te->x);
                    } else {
                        engine_.events().on_sfx(0x1BU, e->x);
                        dec_if_active(te);
                        e->status_flags |= to_raw(EntStatus::Stoned);
                    }
                }
                battle.ent_step_flag = 13U;
                end_attack(e);
            } else if (e->atk_mode == 5U) {
                engine_.events().on_sfx(spec->sfx_id, e->x);
                e->proj_frame = 0xF5U;
                e->spell_id = 1U;
            } else if (e->atk_mode == 6U) {
                engine_.events().on_sfx(spec->sfx_id, e->x);
                finish_attack(e, static_cast<i16>(e->target_idx));
            } else {
                battle.ent_step_flag = 14U;
                end_attack(e);
            }
        }

        e->frame_num++;

        if (cfg.enhanced_combat != 0U && e->ability_id != 0U) {
            engine_.abilities().step_active_ability(static_cast<u8>(i));
        }

        if (static_cast<i8>(e->proj_frame) != -1) {
            if (static_cast<i8>(e->target_idx) == -1) {
                reset_anim(e);
                battle.ent_step_flag = 7U;
            } else if (e->spell_id == 0U || kSpells[e->spell_id - 1U].fx_anim != 0U) {
                u16 p_frame_idx = e->proj_frame;
                const u8 fx_anim = (e->spell_id == 0U) ? 6U : kSpells[e->spell_id - 1U].fx_anim;
                const AnimSpec *p_spec = unit_anim_spec(e->unit_def, fx_anim);
                bool from_fx = false;
                if (p_spec == nullptr) {
                    p_spec = fx_anim_spec(fx_anim);
                    from_fx = true;
                }
                if (p_spec == nullptr) {
                    engine_.fatal_error(0x0F);
                }

                /* Capture pre-mutation projectile draw command */
                if (cmd != nullptr) {
                    cmd->spell_id    = e->spell_id;
                    cmd->proj_frame  = static_cast<u8>(p_frame_idx);
                    cmd->proj_x      = e->proj_x;
                    cmd->proj_y      = e->proj_y;
                    cmd->proj_facing = e->proj_facing;
                }

                const i8 p_dx = from_fx
                                    ? engine_.view().fx_frame_dx(fx_anim, static_cast<u8>(p_frame_idx),
                                                                 static_cast<i8>(p_spec->move_dx))
                                    : engine_.view().anim_frame_dx(e->unit_def->unit_id, e->anim_variant,
                                                                   fx_anim, static_cast<u8>(p_frame_idx),
                                                                   static_cast<i8>(p_spec->move_dx));

                if ((p_spec->flags & ANIM_FLAG_PROJECTILE) == 0U) {
                    if (e->proj_facing == 0U) {
                        e->proj_x = static_cast<i16>(e->proj_x + static_cast<i16>(p_dx));
                    } else {
                        e->proj_x = static_cast<i16>(e->proj_x - static_cast<i16>(p_dx));
                    }
                    p_frame_idx++;
                    if (static_cast<u16>(p_spec->hit_frame) + 1U == p_frame_idx) {
                        resolve_attack(e, static_cast<i16>(e->target_idx));
                    }
                    if (static_cast<i16>(p_frame_idx) < static_cast<i16>(p_spec->num_frames)) {
                        e->proj_frame = static_cast<u8>(p_frame_idx);
                    } else {
                        battle.ent_step_flag = 8U;
                        reset_anim(e);
                    }
                } else {
                    step_projectile(e, p_spec, p_dx);
                }
            } else {
                engine_.spells().step_beam(i, cmd);
            }
        }
    }

    /* Patch same-tick visual FX cues into BattleFrameSnapshot and advance countdowns */
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        const i8 snap_idx = ent_to_snap[static_cast<size_t>(i)];
        if (snap_idx >= 0) {
            BattleEntityDrawCmd *cmd = &snap.cmds[static_cast<size_t>(snap_idx)];
            cmd->hit_flash = std::max(cmd->hit_flash, e->hit_flash);
            if (e->clash_spark > cmd->clash_spark) {
                cmd->clash_spark = e->clash_spark;
                cmd->clash_x     = e->clash_x;
                cmd->clash_y     = e->clash_y;
            }
            if (e->fx_spell_id != 0U) {
                cmd->fx_spell_id = e->fx_spell_id;
            }
            cmd->heal_glow = std::max(cmd->heal_glow, e->heal_glow);
            if (cfg.enhanced_combat != 0U) {
                if (cmd->ability_id == 0U && e->ability_id != 0U) {
                    cmd->ability_id    = e->ability_id;
                    cmd->ability_frame = e->ability_frame;
                }
                cmd->buff_flags = e->buff_flags;
                if (e->ability_vfx != 0U && e->ability_vfx_timer >= cmd->ability_vfx_timer) {
                    cmd->ability_vfx       = e->ability_vfx;
                    cmd->ability_vfx_timer = e->ability_vfx_timer;
                    cmd->ability_vfx_count = e->ability_vfx_count;
                    for (u8 v = 0U; v < 3U; v++) {
                        cmd->ability_vfx_x[v] = e->ability_vfx_x[v];
                        cmd->ability_vfx_y[v] = e->ability_vfx_y[v];
                    }
                }
                if (e->combat_cue != 0U && e->combat_cue_timer >= cmd->combat_cue_timer) {
                    cmd->combat_cue       = e->combat_cue;
                    cmd->combat_cue_timer = e->combat_cue_timer;
                }
            }
        }
        if (e->hit_flash > 0U) {
            e->hit_flash--;
        }
        if (e->clash_spark > 0U) {
            e->clash_spark--;
        }
        if (e->heal_glow > 0U) {
            e->heal_glow--;
        }
        if (e->fx_id == 0U) {
            e->fx_spell_id = 0U;
        }
        if (cfg.enhanced_combat != 0U) {
            if (e->combat_cue_timer > 0U) {
                e->combat_cue_timer--;
                if (e->combat_cue_timer == 0U) {
                    e->combat_cue = 0U;
                }
            } else {
                e->combat_cue = 0U;
            }
            engine_.abilities().tick_entity_timers(static_cast<u8>(i));
        }
    }

    if (cfg.enhanced_combat != 0U) {
        engine_.abilities().tick_battle_timers();
    }

    cfg.sub_err = 0x2FU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    if (battle.combat_dirty != 0U) {
        engine_.orders().on_entity_stoned();
        battle.combat_dirty = 0U;
    }

    u8 has_f = 0U;
    u8 has_e = 0U;
    for (i16 i = static_cast<i16>(static_cast<i16>(battle.entity_count) - 1); i >= 0; i--) {
        const DisplayEntity *e = &battle.entities[i];
        if ((e->status_flags & to_raw(EntStatus::Incapacitated)) == 0U && e->flee_state != 2U) {
            if (e->side == 0U) has_f = 1U;
            else has_e = 1U;
            if (has_f != 0U && has_e != 0U) break;
        }
    }
    const u8 battle_over = (has_f == 0U || has_e == 0U) ? 1U : 0U;

    u8 any_recovered = 0U;
    for (i16 i = static_cast<i16>(static_cast<i16>(battle.entity_count) - 1); i >= 0; i--) {
        DisplayEntity *e = &battle.entities[i];
        if (e->flee_state == 2U) {
            remove_entity(i, 0);
            battle.combat_dirty = 1U;
        } else if (battle_over != 0U && (e->status_flags & to_raw(EntStatus::Incapacitated)) != 0U) {
            any_recovered = 1U;
            e->fx_id = 0U;
            e->fx_spell_id = 0U;
            if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0U &&
                (e->unit_def->side == 0U || has_e != 0U) &&
                (e->unit_def->side != 0U || has_f != 0U)) {
                e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Incapacitated));
                e->side = e->unit_def->side;
                inc_unit_count(e);
            } else {
                e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Incapacitated));
                e->cur_hp = 0U;
                e->action_timer = 10U;
                e->state = 2U;
                e->frame_num = 0U;
            }
            battle.combat_dirty = 1U;
        }
    }

    if (battle.combat_dirty != 0U) {
        engine_.orders().on_entity_stoned();
        battle.combat_dirty = 0U;
    }
    if (any_recovered != 0U) {
        engine_.events().on_sfx(0x3BU, 0);
    }

    /* Clean up depleted in-view units that have no remaining display entities */
    for (i16 uidx = static_cast<i16>(static_cast<i16>(world.unit_count) - 1); uidx >= 0; uidx--) {
        const Unit *u = &world.units[static_cast<u16>(uidx)];
        if (u->count == 0U && engine_.construction().tile_in_view(u->x, u->y) != 0U) {
            i16 i;
            for (i = static_cast<i16>(static_cast<i16>(battle.entity_count) - 1); i >= 0; i--) {
                if (battle.entities[i].unit_idx == uidx) {
                    break;
                }
            }
            if (i < 0) {
                engine_.units().remove(static_cast<u16>(uidx));
                battle.ent_map_dirty = 1U;
            }
        }
    }
    snap.sparkle_x = battle.sel_ent_x;
    snap.sparkle_y = battle.sel_ent_y;
    snap.sparkle_active = true;
}

} // namespace stronghold
