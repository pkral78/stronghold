/*
 * battle_ai.cpp: Headless entity AI, collision grid, animation selection, and
 *                battle_step_entities() capturing pre-mutation BattleFrameSnapshot.
 */
#include <cstdio>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

u8 battle_is_fleeing(GameEngine &engine, const DisplayEntity *e)
{
    if (e->flee_state < 2U &&
        ((e->status_flags & to_raw(EntStatus::Turned)) != 0U ||
         e->flee_state == 1U ||
         (e->flee_mode == 2U && engine.battle().battle_both_sides != 0U))) {
        return 1U;
    }
    return 0U;
}

u8 battle_find_spell_target(GameEngine &engine, void *ent_p, u8 *out_id)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent_p);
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
                        battle.entities[tid - 1U].state == 0U) {
                        *out_id = tid;
                        if (ent_target_nonzero(out_id) != 0U) {
                            return *out_id;
                        }
                    }
                    tid = battle.ent_grid_air.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U) {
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

u8 battle_find_melee_target(GameEngine &engine, void *ent_p, u8 *out_id)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent_p);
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
                        battle.entities[tid - 1U].state == 0U) {
                        *out_id = tid;
                        if (ent_target_nonzero(out_id) != 0U) {
                            return *out_id;
                        }
                    }
                    tid = battle.ent_grid_air.at(x_start, r);
                    if (tid != 0U && tid <= battle.entity_count &&
                        battle.entities[tid - 1U].side != side &&
                        battle.entities[tid - 1U].state == 0U) {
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

void battle_think_entity(GameEngine &engine, void *ent_p, u8 ent_idx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *e = static_cast<DisplayEntity *>(ent_p);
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
    if ((e->status_flags & to_raw(EntStatus::Paralyzed)) != 0U && engine.rand_range(0x0C) == 0U) {
        e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Paralyzed));
        (void)std::snprintf(msg, sizeof(msg), "%s is no longer paralyzed.",
                            unit_capitalize_temp(engine, ent_format_unit_title(e, title)));
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        combat_inc_unit_count(e);
        engine.events().on_hud_dirty(kHudDirtyBottomBar);
    }

    /* Web recovery */
    if ((e->status_flags & to_raw(EntStatus::Webbed)) != 0U &&
        (engine.rand_range(0x40) == 0U ||
         ((def->flags3 & UDEF3_STRONG_WEB_BREAK) != 0U && engine.rand_range(0x20) == 0U))) {
        e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Webbed));
        (void)std::snprintf(msg, sizeof(msg), "%s breaks free of the web.",
                            unit_capitalize_temp(engine, ent_format_unit_title(e, title)));
        engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        e->fx_id = 0U;
        ent_refresh_fx(e);
        engine.events().on_hud_dirty(kHudDirtyBottomBar);
    }

    if ((e->status_flags & to_raw(EntStatus::Immobilized)) != 0U) {
        e->dx = 0;
        e->dy = 0;
        e->action_state = 0U;
        return;
    }

    if (e->dy >= 0 && e->y >= 0x15 && battle_is_fleeing(engine, e) == 0U) {
        e->dy = -1;
        if (e->dx == 0) {
            e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
        }
        return;
    }

    if (battle_is_fleeing(engine, e) != 0U) {
        if (e->flee_state != 2U &&
            ((e->dy == 0 && e->dx == 0 && engine.rand_range(4) == 0U) ||
             (e->dy < 0 || e->flee_state != 1U || engine.rand_range(8) == 0U))) {
            e->flee_state = 1U;
            e->dy = static_cast<i8>(engine.rand_range(2));
            e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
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

    /* Flying entity AI */
    if (e->is_flying != 0U && ent_can_act(e) != 0U) {
        if ((def->flags1 & UDEF1_SPELLCASTER) != 0U && e->y <= 0x14 &&
            battle_find_spell_target(engine, e, &tid) != 0U &&
            battle.entities[tid - 1U].y <= 0x14 &&
            spell_should_cast(engine, e, static_cast<i16>(tid - 1U)) != 0U) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 1U;
        } else if (e->y <= 0x14 &&
                   spell_roll_cast_stat(engine, e, 3U) != 0U &&
                   battle_find_melee_target(engine, e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 0U;
        } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0U && e->y <= 0x14 &&
                   ent_find_attack_target(engine, e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 4U;
        } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0U && e->y <= 0x14 &&
                   ent_find_attack_target(engine, e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 5U;
        } else if (((e->dx > 0 && e->x > 0xAA) ||
                    (e->dx < 0 && e->x < 0x34)) &&
                   engine.rand_range(8) == 0U) {
            if (ent_find_nearest_enemy(engine, e, &dx_s, &dy_s, &dist) == 0U) {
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
    if (e->is_flying == 0U && ent_can_act(e) != 0U && e->flee_state == 0U &&
        static_cast<i8>(e->proj_frame) == -1) {
        if ((def->flags1 & UDEF1_CLERIC) != 0U && spell_roll_cast_stat(engine, e, 2U) != 0U &&
            ent_find_turn_target(engine, e, &tid) != 0U) {
            e->action_state = 3U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 6U;
        } else if ((def->flags1 & UDEF1_CLERIC) != 0U && e->unit->level >= 2U &&
                   spell_roll_cast_stat(engine, e, 2U) != 0U &&
                   ent_find_heal_target(engine, e, &tid, static_cast<char>(ent_idx)) != 0U) {
            e->action_state = 3U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->status_flags |= (to_raw(EntStatus::Healing) | to_raw(EntStatus::HealLock));
            e->atk_mode = 0U;
        } else if ((def->flags1 & UDEF1_SPELLCASTER) != 0U && e->y <= 0x14 &&
                   battle_find_spell_target(engine, e, &tid) != 0U &&
                   battle.entities[tid - 1U].y <= 0x14 &&
                   spell_should_cast(engine, e, static_cast<i16>(tid - 1U)) != 0U) {
            e->action_state = 2U;
            e->frame_num = 0U;
            e->target_idx = static_cast<u8>(tid - 1U);
            e->atk_mode = 1U;
        } else if (e->y <= 0x14 && spell_roll_cast_stat(engine, e, 3U) != 0U) {
            if (battle_find_melee_target(engine, e, &tid) != 0U &&
                battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 0U;
            } else if ((def->flags2 & UDEF2_RANGED_ATTACK) != 0U &&
                       ent_find_attack_target(engine, e, &tid) != 0U &&
                       battle.entities[tid - 1U].y <= 0x14 &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0U || engine.rand_range(0x14) == 0U) &&
                       ent_weapon_hits_target(e, &battle.entities[tid - 1U]) != 0U) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 2U;
            } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0U &&
                       ent_find_attack_target(engine, e, &tid) != 0U &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0U || engine.rand_range(0x14) == 0U) &&
                       battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 4U;
            } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0U &&
                       ent_find_attack_target(engine, e, &tid) != 0U &&
                       battle.entities[tid - 1U].y <= 0x14) {
                e->action_state = 2U;
                e->frame_num = 0U;
                e->target_idx = static_cast<u8>(tid - 1U);
                e->atk_mode = 5U;
            }
        } else if (e->y <= 0x14 && engine.rand_range(0x20) == 0U &&
                   (def->flags1 & UDEF1_HOWL) != 0U && e->action_state != 4U &&
                   e->unit->in_combat != 0U) {
            e->action_state = 4U;
            e->frame_num = 0U;
            engine.events().on_sfx(0x32U, e->x);
        } else if (e->y <= 0x14 && engine.rand_range(8) == 0U &&
                   (def->flags2 & UDEF2_SWALLOW_SMALL) != 0U && e->action_state != 5U &&
                   battle_find_spell_target(engine, e, &tid) != 0U &&
                   (battle.entities[tid - 1U].unit_def->flags2 & UDEF2_SMALL_SIZE) != 0U) {
            engine.events().on_sfx(0x1EU, battle.entities[ent_idx].x);
            e->target_idx = static_cast<u8>(tid - 1U);
            e->action_state = 5U;
            e->frame_num = 0U;
        } else if (e->y <= 0x14 && (def->flags2 & UDEF2_PETRIFY_GAZE) != 0U &&
                   e->action_state != 6U &&
                   battle_find_spell_target(engine, e, &tid) != 0U &&
                   ent_facing_other(e, &battle.entities[tid - 1U]) != 0U &&
                   (battle.entities[tid - 1U].status_flags & to_raw(EntStatus::Stoned)) == 0U &&
                   (battle.entities[tid - 1U].unit_def->flags1 & UDEF1_HUMANOID) != 0U) {
            engine.events().on_sfx(0x1FU, battle.entities[ent_idx].x);
            e->target_idx = static_cast<u8>(tid - 1U);
            e->action_state = 6U;
            e->frame_num = 0U;
            e->atk_mode = 3U;
        } else if ((def->flags3 & UDEF3_REGENERATE) != 0U &&
                   static_cast<u16>(e->max_hp) >= static_cast<u16>(e->cur_hp) + 3U &&
                   engine.rand_range(0x40) == 0U) {
            e->cur_hp = static_cast<u8>(e->cur_hp + 3U);
            engine.events().on_sfx(0x4AU, e->x);
            (void)std::snprintf(msg, sizeof(msg),
                                "%s regenerates 3 hitpoints to a total of %d hitpoints.",
                                unit_capitalize_temp(engine, ent_format_unit_title(e, title)),
                                static_cast<int>(e->cur_hp));
            engine.events().on_message(MsgTarget::ModalBanner, msg, true);
        } else if (((e->dx == 0 && e->dy == 0) ||
                    engine.rand_range(8) == 0U) &&
                   e->action_state != 4U) {
            if (engine.rand_range(0x0C) == 0U) {
                if (e->dx == 0 && e->dy == 0) {
                    e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
                    e->dy = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
                } else {
                    e->dx = 0;
                    e->dy = 0;
                }
            } else {
                if (ent_find_nearest_enemy(engine, e, &dx_s, &dy_s, &dist) == 0U) {
                    if (engine.rand_range(8) == 0U) {
                        if (e->dx == 0) {
                            e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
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
                                e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
                                e->dy = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
                            } else if (dx_s == 0) {
                                e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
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
                        e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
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

} // namespace

u8 battle_ent_collides(GameEngine &engine, void *ent_p)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent_p);
    const AnimSpec *spec = e->anim_spec();

    i16 row = static_cast<i16>(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    i16 x1 = static_cast<i16>((e->x - spec->half_width) >> 1);
    i16 x2 = static_cast<i16>((e->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    if (x2 < x1) {
        engine.fatal_error(0x1E);
    }

    if (e->is_flying == 0U) {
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

u8 battle_col_blocked(GameEngine &engine, i16 col)
{
    if (col < 0 || col > 0xD2) {
        return 0U;
    }
    return !engine.view().terrain_land_at(col) ? 1U : 0U;
}

void battle_mark_ent_grid(GameEngine &engine, u8 ent_id, void *ent_p)
{
    BattleScene &battle = engine.battle_mut();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent_p);
    const AnimSpec *spec = e->anim_spec();

    i16 row = static_cast<i16>(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    i16 x1 = static_cast<i16>((e->x - spec->half_width) >> 1);
    i16 x2 = static_cast<i16>((e->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    const u16 len = static_cast<u16>(x2 - x1 + 1);

    if (e->is_flying == 0U) {
        std::memset(battle.ent_grid_gnd.row(static_cast<size_t>(row)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_gnd.row(static_cast<size_t>(row + 1)).data() + x1, ent_id, len);
    } else {
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row + 1)).data() + x1, ent_id, len);
        std::memset(battle.ent_grid_air.row(static_cast<size_t>(row + 2)).data() + x1, ent_id, len);
    }
}

/* Selects facing & animation slot for entity, and advances/loops frame counter. */
u8 battle_update_ent_screen(GameEngine &engine, void *ent_p)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent_p);
    const UnitDef *def = e->unit_def;
    const i16 slope = engine.view().terrain_slope_at(ent_clamp_x(e->x));
    u8 flip = e->facing;
    u8 anim = 0U;

    if (e->state == 1U) {
        if ((def->flags3 & UDEF3_BURROWER) != 0U) {
            anim = 0x12U;
        } else if (e->is_flying == 0U) {
            i16 base_dir;
            if (e->dx > 0) {
                if (e->dy < 0) base_dir = 0;
                else if (e->dy == 0) base_dir = 1;
                else base_dir = 2;
            } else {
                if (e->dy < 0) base_dir = 5;
                else if (e->dy == 0) base_dir = 4;
                else base_dir = 3;
            }
            switch ((static_cast<i16>(e->action_timer) + base_dir) % 6) {
            case 0: flip = 0U; anim = 2U; break;
            case 1: flip = 0U; anim = 0U; break;
            case 2: flip = 0U; anim = 1U; break;
            case 3: flip = 1U; anim = 1U; break;
            case 4: flip = 1U; anim = 0U; break;
            case 5: flip = 1U; anim = 2U; break;
            }
        } else {
            switch (e->action_timer & 3U) {
            case 0: flip = 0U; anim = 4U; break;
            case 1: flip = 1U; anim = 5U; break;
            case 2: flip = 1U; anim = 4U; break;
            case 3: flip = 0U; anim = 5U; break;
            }
        }
    } else if (e->state == 2U) {
        if (unit_anim_spec(def, 0x12U) != nullptr) {
            anim = 0x12U;
        } else if (e->is_flying == 0U) {
            anim = 0U;
        } else {
            anim = 4U;
        }
    } else {
        if (e->dx > 0) {
            flip = 0U;
            if (e->dy > 0) anim = 1U;
            else if (e->dy < 0) anim = 2U;
            else if (slope > 7) anim = 2U;
            else if (slope < -7) anim = 1U;
            else anim = 0U;
        } else if (e->dx < 0) {
            flip = 1U;
            if (e->dy > 0) anim = 1U;
            else if (e->dy < 0) anim = 2U;
            else if (slope > 7) anim = 1U;
            else if (slope < -7) anim = 2U;
            else anim = 0U;
        } else {
            flip = e->facing;
            if (e->dy > 0) anim = 1U;
            else if (e->dy < 0) anim = 2U;
            else if ((e->status_flags & to_raw(EntStatus::Webbed)) == 0U) anim = 1U;
            else {
                const u16 r = engine.rand_range(3);
                if (r == 0U) anim = 0U;
                else if (r == 1U) anim = 2U;
                else if (r == 2U) anim = 1U;
            }
        }

        if (e->is_flying != 0U) {
            anim = 4U;
            if (e->action_state == 2U) {
                anim = 0x0FU;
            } else if (e->action_state == 1U) {
                anim = 5U;
            }
            if (unit_anim_spec(def, anim) == nullptr) {
                anim = 4U;
            }
        } else if (e->action_state == 2U) {
            if (e->atk_mode == 1U && unit_anim_spec(def, 7U) != nullptr) {
                anim = 7U;
            } else if (e->atk_mode == 2U && unit_anim_spec(def, 0x14U) != nullptr) {
                anim = 0x14U;
            } else {
                anim = 3U;
            }
        } else if (e->action_state == 3U) {
            anim = (unit_anim_spec(def, 7U) != nullptr) ? 7U : 3U;
        } else if (e->action_state == 1U) {
            if (unit_anim_spec(def, 0x11U) != nullptr) anim = 0x11U;
        } else if (e->action_state == 4U) {
            if (unit_anim_spec(def, 0x13U) != nullptr) anim = 0x13U;
        } else if (e->action_state == 5U || e->action_state == 6U) {
            if (unit_anim_spec(def, 0x15U) != nullptr) anim = 0x15U;
        }
    }

    if (unit_anim_spec(def, anim) == nullptr) {
        anim = (e->is_flying != 0U) ? 4U : 0U;
    }

    if (e->is_flying == 0U && anim != 0x12U && e->action_state == 0U &&
        e->dy == 0 && e->dx == 0) {
        e->frame_num = 0U;
    }

    e->facing = flip;
    e->frame_idx = anim;
    const AnimSpec *spec = unit_anim_spec(def, anim);

    if (spec->loop_frame == -1) {
        if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(e->frame_num) + 1) {
            if ((def->flags3 & UDEF3_HOLD_ATTACK_ANIM) != 0U) {
                if (static_cast<i8>(e->proj_frame) == -1) {
                    engine.battle_mut().ent_step_flag = 1U;
                    ent_end_attack(engine, e);
                } else {
                    e->action_state = 0U;
                }
            } else {
                e->action_state = 0U;
            }
            if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(e->frame_num)) {
                e->frame_num = 0U;
            }
        }
    } else if (static_cast<i16>(spec->num_frames) <= static_cast<i16>(e->frame_num)) {
        e->frame_num = static_cast<u16>(spec->loop_frame);
    }

    return anim;
}

/* Headless battle step: AI, movement, collision, pre-mutation BattleFrameSnapshot
 * recording, attack/spell triggers, projectile/beam stepping, and casualty cleanup. */
void battle_step_entities(GameEngine &engine)
{
    BattleScene &battle = engine.battle_mut();
    WorldState &world = engine.world_mut();
    EngineConfig &cfg = engine.config_mut();
    BattleFrameSnapshot &snap = engine.battle_snapshot_mut();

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
        battle_mark_ent_grid(engine, 0U, e);
        battle_think_entity(engine, e, static_cast<u8>(i));

        const i16 old_x = e->x;
        const i16 old_y = e->y;
        const u8 anim_id = battle_update_ent_screen(engine, e);
        const AnimSpec *spec = unit_anim_spec(e->unit_def, anim_id);
        const i8 walk_dx = engine.view().anim_frame_dx(e->unit_def->unit_id, e->anim_variant,
                                                       anim_id, static_cast<u8>(e->frame_num),
                                                       static_cast<i8>(spec->move_dx));

        if (e->dx > 0) {
            e->x = static_cast<i16>(e->x + static_cast<i16>(walk_dx));
        } else if (e->dx < 0) {
            e->x = static_cast<i16>(e->x - static_cast<i16>(walk_dx));
        }

        u8 moved = 1U;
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

        const u8 in_bounds = (e->x < 0 || e->x > 0xD2 || e->y < 0 ||
                              (e->is_flying == 0U && battle_col_blocked(engine, e->x) != 0U))
                                 ? 0U
                                 : 1U;
        const u8 in_depth = (in_bounds != 0U && e->y <= 0x14) ? 1U : 0U;

        const i16 terr_y = static_cast<i16>(engine.view().terrain_y_at(ent_clamp_x(e->x)));
        const i16 sy = (e->is_flying == 0U)
                           ? static_cast<i16>(terr_y + e->y + 3)
                           : static_cast<i16>(terr_y + e->y - 0x16);
        e->screen_y = sy;

        if (e->action_state == 5U && static_cast<i8>(e->target_idx) != -1) {
            combat_position_lunge(engine, i);
        }

        if (battle_is_fleeing(engine, e) != 0U && e->y >= 0 &&
            (e->x < 0 || e->x >= 0xD3 ||
             static_cast<u16>(e->screen_y - spec->anchor_y) >= 0x96U)) {
            e->flee_state = 2U;
        } else if (e->is_flying == 0U && battle_col_blocked(engine, e->x) != 0U) {
            e->x = old_x;
            e->y = old_y;
            if (e->dx == 0) {
                e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
            } else {
                e->dx = static_cast<i8>(-e->dx);
            }
            if (battle_is_fleeing(engine, e) == 0U) {
                e->dy = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
            } else {
                e->dy = static_cast<i8>(engine.rand_range(2));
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
            battle_update_ent_screen(engine, e);
        } else if (in_bounds == 0U ||
                   (in_depth == 0U && e->dy >= 0 && battle_is_fleeing(engine, e) == 0U)) {
            if (e->flee_state != 2U) {
                e->x = old_x;
                e->y = old_y;
                if ((e->status_flags & to_raw(EntStatus::Immobilized)) == 0U) {
                    if (e->dx == 0) {
                        e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
                    } else {
                        e->dx = static_cast<i8>(-e->dx);
                    }
                    e->dy = static_cast<i8>(static_cast<i16>(engine.rand_range(3)) - 1);
                }
                if ((e->dx > 0 && e->facing != 0U) ||
                    (e->dx < 0 && e->facing == 0U)) {
                    e->action_state = 1U;
                }
                moved = 0U;
                e->frame_num = 0U;
                battle_update_ent_screen(engine, e);
            }
        } else if (battle_ent_collides(engine, e) != 0U) {
            e->x = old_x;
            e->y = old_y;
            if (e->is_flying != 0U && e->dx == 0) {
                e->dx = static_cast<i8>(static_cast<i16>(engine.rand_range(2)) * 2 - 1);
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
            battle_update_ent_screen(engine, e);
        }

        battle_mark_ent_grid(engine, static_cast<u8>(i + 1), e);
        if (moved != 0U && ent_sort_depth(engine, i) != 0U) {
            i--;
        }
    }

    cfg.sub_err = 0x2EU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    /* Phase 2: Record pre-mutation BattleFrameSnapshot, trigger attack/spell frames, step projectiles */
    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        const u16 frame_idx = e->frame_num;
        const u8 anim_id = e->frame_idx;
        const AnimSpec *spec = unit_anim_spec(e->unit_def, anim_id);

        const i16 sx = static_cast<i16>(e->x + 0x0C);
        const i16 terr_y = static_cast<i16>(engine.view().terrain_y_at(ent_clamp_x(e->x)));
        const i16 sy = (e->is_flying == 0U)
                           ? static_cast<i16>(terr_y + e->y + 3)
                           : static_cast<i16>(terr_y + e->y + static_cast<i16>(e->unit_def->fly_y_offset) - 0x16);
        e->screen_x = sx;
        e->screen_y = sy;

        /* Capture pre-mutation draw command for EntityRenderer */
        BattleEntityDrawCmd *cmd = nullptr;
        if (snap.count < snap.cmds.size()) {
            cmd = &snap.cmds[snap.count++];
            *cmd = BattleEntityDrawCmd{};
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
                    combat_blast_spore_aoe(engine, i);
                }
            } else {
                if (e->action_timer == 0U) {
                    e->flee_state = 2U;
                    combat_blast_spore_aoe(engine, i);
                } else {
                    e->action_timer--;
                }
            }
        }

        if (e->fx_id != 0U) {
            ent_step_fx(engine, e);
        }

        if ((e->status_flags & to_raw(EntStatus::Healing)) != 0U &&
            static_cast<u16>(spec->hit_frame) == e->frame_num) {
            combat_finish_attack(engine, e, static_cast<i16>(e->target_idx));
        } else if (static_cast<u16>(spec->hit_frame) == e->frame_num &&
                   e->state == 0U && static_cast<i8>(e->proj_frame) == -1) {
            u8 tid = 0U;
            if (e->atk_mode == 0U) {
                if (battle_find_melee_target(engine, e, &tid) == 0U) {
                    if (e->frame_idx == 3U || e->frame_idx == 0x0FU) {
                        engine.events().on_sfx(0x33U, e->x);
                    }
                    battle.ent_step_flag = 9U;
                    ent_end_attack(engine, e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            } else if (e->atk_mode == 1U) {
                if (battle_find_spell_target(engine, e, &tid) == 0U ||
                    spell_can_cast_at(engine, e, static_cast<i16>(tid - 1U)) == 0U) {
                    battle.ent_step_flag = 10U;
                    ent_end_attack(engine, e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            } else if (e->atk_mode == 2U || e->atk_mode == 4U || e->atk_mode == 5U) {
                if (ent_find_attack_target(engine, e, &tid) == 0U) {
                    battle.ent_step_flag = 11U;
                    ent_end_attack(engine, e);
                } else {
                    e->target_idx = static_cast<u8>(tid - 1U);
                }
            }

            tid = static_cast<u8>(static_cast<i8>(e->target_idx) + 1);
            if (tid == 0U || battle.entities[tid - 1U].state != 0U ||
                (e->atk_mode != 6U &&
                 (e->y > 0x14 || battle.entities[tid - 1U].y > 0x14))) {
                battle.ent_step_flag = 12U;
                ent_end_attack(engine, e);
            } else if (e->atk_mode == 1U) {
                if (spell_begin_cast(engine, i) == 0U) {
                    battle.ent_step_flag = 15U;
                    ent_end_attack(engine, e);
                }
            } else if ((e->atk_mode == 2U || e->atk_mode == 4U) && static_cast<i8>(e->proj_frame) == -1) {
                engine.events().on_sfx(spec->sfx_id, e->x);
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
                engine.events().on_sfx(spec->sfx_id, e->x);
                combat_finish_attack(engine, e, static_cast<i16>(e->target_idx));
            } else if (e->atk_mode == 3U) {
                DisplayEntity *te = &battle.entities[tid - 1U];
                if (ent_facing_other(e, te) != 0U && (te->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
                    if ((te->unit->status_flags & to_raw(UnitStatus::Mirror)) == 0U ||
                        engine.rand_range(2) != 0U ||
                        (e->status_flags & to_raw(EntStatus::Stoned)) == 0U) {
                        combat_dec_if_active(engine, te);
                        te->status_flags |= to_raw(EntStatus::Stoned);
                        engine.events().on_sfx(0x1BU, te->x);
                    } else {
                        engine.events().on_sfx(0x1BU, e->x);
                        combat_dec_if_active(engine, te);
                        e->status_flags |= to_raw(EntStatus::Stoned);
                    }
                }
                battle.ent_step_flag = 13U;
                ent_end_attack(engine, e);
            } else if (e->atk_mode == 5U) {
                engine.events().on_sfx(spec->sfx_id, e->x);
                e->proj_frame = 0xF5U;
                e->spell_id = 1U;
            } else if (e->atk_mode == 6U) {
                engine.events().on_sfx(spec->sfx_id, e->x);
                combat_finish_attack(engine, e, static_cast<i16>(e->target_idx));
            } else {
                battle.ent_step_flag = 14U;
                ent_end_attack(engine, e);
            }
        }

        e->frame_num++;

        if (static_cast<i8>(e->proj_frame) != -1) {
            if (static_cast<i8>(e->target_idx) == -1) {
                ent_reset_anim(engine, e);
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
                    engine.fatal_error(0x0F);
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
                                    ? engine.view().fx_frame_dx(fx_anim, static_cast<u8>(p_frame_idx),
                                                                static_cast<i8>(p_spec->move_dx))
                                    : engine.view().anim_frame_dx(e->unit_def->unit_id, e->anim_variant,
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
                        combat_resolve_attack(engine, e, static_cast<i16>(e->target_idx));
                    }
                    if (static_cast<i16>(p_frame_idx) < static_cast<i16>(p_spec->num_frames)) {
                        e->proj_frame = static_cast<u8>(p_frame_idx);
                    } else {
                        battle.ent_step_flag = 8U;
                        ent_reset_anim(engine, e);
                    }
                } else {
                    ent_step_projectile(engine, e, p_spec, p_dx);
                }
            } else {
                spell_step_beam(engine, i, cmd);
            }
        }
    }

    cfg.sub_err = 0x2FU;
    if (cfg.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(cfg.sub_err));
    }

    if (battle.combat_dirty != 0U) {
        sim_on_entity_stoned(engine);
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
            combat_remove_entity(engine, i, 0);
            battle.combat_dirty = 1U;
        } else if (battle_over != 0U && (e->status_flags & to_raw(EntStatus::Incapacitated)) != 0U) {
            any_recovered = 1U;
            e->fx_id = 0U;
            if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0U &&
                (e->unit_def->side == 0U || has_e != 0U) &&
                (e->unit_def->side != 0U || has_f != 0U)) {
                e->status_flags &= static_cast<u16>(~to_raw(EntStatus::Incapacitated));
                e->side = e->unit_def->side;
                combat_inc_unit_count(e);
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
        sim_on_entity_stoned(engine);
        battle.combat_dirty = 0U;
    }
    if (any_recovered != 0U) {
        engine.events().on_sfx(0x3BU, 0);
    }

    /* Clean up depleted in-view units that have no remaining display entities */
    for (i16 uidx = static_cast<i16>(static_cast<i16>(world.unit_count) - 1); uidx >= 0; uidx--) {
        const Unit *u = &world.units[static_cast<u16>(uidx)];
        if (u->count == 0U && engine.construction().tile_in_view(u->x, u->y) != 0U) {
            i16 i;
            for (i = static_cast<i16>(static_cast<i16>(battle.entity_count) - 1); i >= 0; i--) {
                if (battle.entities[i].unit_idx == uidx) {
                    break;
                }
            }
            if (i < 0) {
                unit_remove(engine, static_cast<u16>(uidx));
                battle.ent_map_dirty = 1U;
            }
        }
    }
    snap.sparkle_x = battle.sel_ent_x;
    snap.sparkle_y = battle.sel_ent_y;
    snap.sparkle_active = true;
}

} // namespace stronghold
