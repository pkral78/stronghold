/*
 * battle_entities.cpp: Pure headless battle entity targeting, movement,
 *                      collision grid, depth sort, stat/weapon/turn-undead,
 *                      and projectile/FX state stepping.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sim.hpp"

namespace stronghold {

namespace {

const AnimSpec *get_ent_spec(const DisplayEntity *e)
{
    return e->anim_spec();
}

} // namespace

u8 ent_any_anim_active(GameEngine &engine)
{
    return (engine.battle().entity_count != 0U || engine.view().any_visual_anim_active()) ? 1U : 0U;
}

i16 ent_clamp_x(i16 x)
{
    if (x < 0) {
        x = 0;
    }
    if (x > 210) {
        x = 210;
    }
    return x;
}

u8 ent_is_blocked(GameEngine &engine, void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);

    if ((e->y < 21 || e->flee_state == 1U) && e->x <= 210 && e->x >= 0) {
        return battle_ent_collides(engine, ent);
    }
    return 1U;
}

u8 ent_target_nonzero(u8 *p)
{
    return (*p != 0U) ? 1U : 0U;
}

/* Scans ground and air collision grids in front of ent for an enemy target. */
u8 ent_find_attack_target(GameEngine &engine, void *ent, u8 *out_id)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const i16 x = e->x;
    const i16 y = e->y;

    if (y >= 21) {
        *out_id = 0U;
        return 0U;
    }

    const u8 side = e->side;
    const AnimSpec *spr = get_ent_spec(e);
    if (spr == nullptr) {
        *out_id = 0U;
        return 0U;
    }
    const UnitDef *udef = e->unit_def;

    i16 row_base = static_cast<i16>(y >> 1);
    if (row_base < 0) row_base = 0;
    if (row_base > 9) row_base = 9;

    i8 step_x;
    i16 col_start, col_end;
    if (e->facing == 0U) {
        step_x = 1;
        col_start = static_cast<i16>(((static_cast<i16>(udef->breath_min_x) + spr->half_width + x) >> 1) - 1);
        col_end = static_cast<i16>(col_start + ((static_cast<i16>(udef->breath_max_x) - static_cast<i16>(udef->breath_min_x)) >> 1));
    } else {
        step_x = -1;
        col_start = static_cast<i16>(((-spr->half_width - static_cast<i16>(udef->breath_min_x) + x) >> 1) + 1);
        col_end = static_cast<i16>(col_start - ((static_cast<i16>(udef->breath_max_x) - static_cast<i16>(udef->breath_min_x)) >> 1));
    }

    if (col_start < 0) col_start = 0;
    if (col_end < 0) col_end = 0;
    if (col_start > 104) col_start = 104;
    if (col_end > 104) col_end = 104;

    for (;;) {
        for (i16 drow = 0; drow <= (static_cast<i16>(udef->breath_max_y) >> 1); drow++) {
            i8 step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                const i16 row = static_cast<i16>(row_base + drow * static_cast<i16>(step_y));
                if (row >= 0 && row < 10) {
                    u8 g = battle.ent_grid_gnd.at(col_start, row);
                    if (g != 0U && g <= battle.entity_count) {
                        const DisplayEntity *te = &battle.entities[g - 1U];
                        if (te->side != side && te->state == 0U) {
                            *out_id = g;
                            if (ent_target_nonzero(out_id) != 0U) {
                                return *out_id;
                            }
                        }
                    }
                    g = battle.ent_grid_air.at(col_start, row);
                    if (g != 0U && g <= battle.entity_count) {
                        const DisplayEntity *te = &battle.entities[g - 1U];
                        if (te->side != side && te->state == 0U) {
                            *out_id = g;
                            return *out_id;
                        }
                    }
                }
                step_y = static_cast<i8>(step_y + 2);
            }
        }
        if (col_start == col_end) {
            break;
        }
        col_start = static_cast<i16>(col_start + step_x);
    }

    *out_id = 0U;
    return 0U;
}

/* Finds a wounded friendly entity (or self) within healing range. */
u8 ent_find_heal_target(GameEngine &engine, void *ent, u8 *out_id, char self_idx)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const UnitDef *udef = e->unit_def;
    const i16 x = e->x;
    const i16 y = e->y;

    if (e->cur_hp < e->max_hp &&
        (e->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) == 0U &&
        (udef->flags1 & UDEF1_UNDEAD) == 0U) {
        *out_id = static_cast<u8>(self_idx + 1);
        return 1U;
    }

    const u8 side = e->side;
    const AnimSpec *spr = get_ent_spec(e);
    if (spr == nullptr) {
        *out_id = 0U;
        return 0U;
    }

    i16 row_base = static_cast<i16>(y >> 1);
    if (row_base < 0) row_base = 0;
    if (row_base > 9) row_base = 9;

    i8 step_x;
    i16 col_start, col_end;
    if (e->facing == 0U) {
        step_x = 1;
        col_start = static_cast<i16>(((static_cast<i16>(udef->melee_min_x) + spr->half_width + x) >> 1) - 1);
        col_end = static_cast<i16>(col_start + ((static_cast<i16>(udef->melee_max_x) - static_cast<i16>(udef->melee_min_x)) >> 1));
    } else {
        step_x = -1;
        col_start = static_cast<i16>(((-spr->half_width - static_cast<i16>(udef->melee_min_x) + x) >> 1) + 1);
        col_end = static_cast<i16>(col_start - ((static_cast<i16>(udef->melee_max_x) - static_cast<i16>(udef->melee_min_x)) >> 1));
    }

    if (col_start < 0) col_start = 0;
    if (col_end < 0) col_end = 0;
    if (col_start > 104) col_start = 104;
    if (col_end > 104) col_end = 104;

    for (; col_start != col_end; col_start = static_cast<i16>(col_start + step_x)) {
        for (i16 drow = 0; drow <= (static_cast<i16>(udef->melee_max_y) >> 1); drow++) {
            i8 step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                const i16 row = static_cast<i16>(row_base + drow * static_cast<i16>(step_y));
                if (row >= 0 && row < 10) {
                    u8 g = battle.ent_grid_gnd.at(col_start, row);
                    if (g != 0U && g <= battle.entity_count) {
                        const DisplayEntity *te = &battle.entities[g - 1U];
                        const UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->side == side &&
                            (tudef->flags1 & UDEF1_UNDEAD) == 0U) {
                            *out_id = g;
                            if (ent_target_nonzero(out_id) != 0U) {
                                const DisplayEntity *te2 = &battle.entities[*out_id - 1U];
                                if (te2->cur_hp < te2->max_hp &&
                                    (te2->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) == 0U) {
                                    return g;
                                }
                            }
                        }
                    }
                    g = battle.ent_grid_air.at(col_start, row);
                    if (g != 0U && g <= battle.entity_count) {
                        const DisplayEntity *te = &battle.entities[g - 1U];
                        const UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->side == side &&
                            (tudef->flags1 & UDEF1_UNDEAD) == 0U) {
                            *out_id = g;
                            return g;
                        }
                    }
                }
                step_y = static_cast<i8>(step_y + 2);
            }
        }
    }

    *out_id = 0U;
    return 0U;
}

u8 ent_find_nearest_enemy(GameEngine &engine, void *ent, i16 *dx_s, i16 *dy_s, u16 *dist)
{
    const BattleScene &battle = engine.battle();
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const u8 side = e->side;
    const i16 ex = e->x;
    const i16 ey = e->y;

    *dist = 0xFFFFU;
    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *oe = &battle.entities[i];
        if (oe->side != side) {
            const i16 ox = oe->x;
            const i16 oy = oe->y;
            const u16 d = static_cast<u16>(std::abs(ox - ex) + std::abs(oy - ey));
            if (d < *dist) {
                *dist = d;
                *dx_s = geom_sign_i16(static_cast<i16>(ox - ex));
                *dy_s = geom_sign_i16(static_cast<i16>(oy - ey));
            }
        }
    }
    return (*dist != 0xFFFFU) ? 1U : 0U;
}

void ent_reset_anim(GameEngine &engine, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);

    e->proj_frame = 0xFFU;
    e->target_idx = 0xFFU;
    e->action_state = 0U;
    e->atk_mode = 0U;
    e->status_flags &= static_cast<u16>(~(to_raw(EntStatus::TurnPending) | to_raw(EntStatus::Healing)));
    e->spell_id = 0U;
    engine.battle_mut().ent_step_flag = 0U;
}

void ent_clear_state(GameEngine &engine, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    e->action_state = 0U;
    engine.battle_mut().ent_step_flag = 0U;
}

void ent_end_attack(GameEngine &engine, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    if ((e->unit_def->flags3 & UDEF3_HOLD_ATTACK_ANIM) == 0U) {
        ent_reset_anim(engine, ent);
    }
}

/* Prepends active status prefix (charmed, turned, stoned, etc.) to unit name. */
const char *ent_format_unit_title(void *ent, char *dst)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    const u16 flags = e->status_flags;
    const Unit *unit = e->unit;
    const UnitDef *udef = e->unit_def;

    if ((flags & to_raw(EntStatus::Charmed)) != 0U) {
        (void)std::snprintf(dst, 80U, "charmed %s", udef->name);
        return dst;
    }
    if ((flags & to_raw(EntStatus::Turned)) != 0U) {
        (void)std::snprintf(dst, 80U, "turned %s", udef->name);
        return dst;
    }
    if ((flags & to_raw(EntStatus::Stoned)) != 0U) {
        (void)std::snprintf(dst, 80U, "stoned %s", udef->name);
        return dst;
    }
    if ((unit->status_flags & to_raw(UnitStatus::Diseased)) != 0U) {
        (void)std::snprintf(dst, 80U, "diseased %s", udef->name);
        return dst;
    }
    if ((flags & to_raw(EntStatus::Paralyzed)) != 0U) {
        (void)std::snprintf(dst, 80U, "paralyzed %s", udef->name);
        return dst;
    }
    if ((flags & to_raw(EntStatus::Asleep)) != 0U) {
        (void)std::snprintf(dst, 80U, "sleeping %s", udef->name);
        return dst;
    }
    if ((flags & to_raw(EntStatus::Held)) != 0U) {
        (void)std::snprintf(dst, 80U, "held %s", udef->name);
        return dst;
    }
    return udef->name;
}

/* D&D ability score modifier (-3..+3). */
i8 ent_get_stat_mod(GameEngine &engine, u8 reg_idx, u8 stat_id)
{
    const u8 val = engine.world().regions[reg_idx]->abilities[stat_id];

    if (val < 4U)  return -3;
    if (val < 6U)  return -2;
    if (val < 9U)  return -1;
    if (val < 13U) return  0;
    if (val < 16U) return  1;
    if (val < 18U) return  2;
    return 3;
}

i8 ent_get_unit_weapon_bonus(void *unit)
{
    return static_cast<const Unit *>(unit)->weapon_bonus();
}

i8 ent_get_weapon_bonus(void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    return e->unit->weapon_bonus();
}

i8 ent_get_ac_bonus(void *unit)
{
    return static_cast<const Unit *>(unit)->armor_bonus();
}

i8 ent_get_armor_bonus(void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    return e->unit->armor_bonus();
}

u8 ent_can_act(void *ent)
{
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);
    if (static_cast<i8>(e->proj_frame) == -1) {
        if (static_cast<i8>(e->action_state) < 2 || e->action_state == 4U) {
            return 1U;
        }
    }
    return 0U;
}

u8 ent_facing_other(void *other, void *ent)
{
    const DisplayEntity *o = static_cast<const DisplayEntity *>(other);
    const DisplayEntity *e = static_cast<const DisplayEntity *>(ent);

    if (o->x < e->x) {
        if (e->facing != 0U) {
            return 1U;
        }
    } else if (e->facing == 0U) {
        return 1U;
    }
    return 0U;
}

/* Advances an in-flight projectile/missile toward its target display entity. */
void ent_step_projectile(GameEngine &engine, void *ent, const AnimSpec *sp, i8 frame_dx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    const u8 tgt_idx = e->target_idx;
    const DisplayEntity *te = &battle.entities[tgt_idx];
    const AnimSpec *tspr = get_ent_spec(te);

    if (tspr == nullptr) {
        engine.fatal_error(0x12);
    }

    i16 dx = static_cast<i16>(te->screen_x - e->proj_x);
    i16 dy = static_cast<i16>((te->screen_y - static_cast<i16>(e->proj_y)) - (tspr->anchor_y >> 1));

    if (std::abs(dx) < 4 && std::abs(dy) < 4) {
        combat_finish_attack(engine, ent, static_cast<i16>(tgt_idx));
        battle.ent_step_flag = 3U;
        ent_reset_anim(engine, ent);
        return;
    }

    const i16 max_y = sp->move_dy;
    if (dy < -max_y) {
        dy = static_cast<i16>(-max_y);
    } else if (dy > max_y) {
        dy = max_y;
    }
    if (frame_dx != 0) {
        e->proj_y = static_cast<u8>(e->proj_y + static_cast<i8>(dy));
    }

    const i16 max_x = sp->move_dx;
    if (dx > max_x) {
        dx = max_x;
    } else if (dx < -max_x) {
        dx = static_cast<i16>(-max_x);
    }

    if ((sp->flags & ANIM_FLAG_DIRECTIONAL) == 0U &&
        (te->screen_y - static_cast<i16>(e->proj_y) != (tspr->anchor_y >> 1) ||
         (e->proj_facing == 0U && dx < 0) ||
         (e->proj_facing != 0U && dx > 0))) {
        dx = (e->proj_facing == 0U) ? max_x : static_cast<i16>(-max_x);
    }

    if (frame_dx != 0) {
        e->proj_x = static_cast<i16>(e->proj_x + dx);
    }

    dx = static_cast<i16>(te->screen_x - e->proj_x);
    dy = static_cast<i16>((te->screen_y - static_cast<i16>(e->proj_y)) - (tspr->anchor_y >> 1));

    if (std::abs(dx) < 4 && std::abs(dy) < 4) {
        combat_finish_attack(engine, ent, static_cast<i16>(tgt_idx));
        battle.ent_step_flag = 5U;
        ent_reset_anim(engine, ent);
    } else if (e->proj_x < -14 || e->proj_x > 224) {
        battle.ent_step_flag = 4U;
        ent_reset_anim(engine, ent);
    } else {
        e->proj_frame++;
        if (e->proj_frame >= sp->num_frames) {
            if (sp->loop_frame == -1) {
                ent_reset_anim(engine, ent);
                battle.ent_step_flag = 6U;
            } else {
                e->proj_frame = static_cast<u8>(sp->loop_frame);
            }
        }
    }
}

/* Advances overlay status/spell FX frame state on display entity ent (pure core). */
void ent_step_fx(GameEngine & /*engine*/, void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    const u8 fx_id = e->fx_id;
    if (fx_id == 0U || get_ent_spec(e) == nullptr) {
        return;
    }

    const AnimSpec *fx_spec = unit_anim_spec(e->unit_def, fx_id);
    if (fx_spec == nullptr) {
        fx_spec = fx_anim_spec(fx_id);
    }
    if (fx_spec == nullptr) {
        return;
    }

    e->fx_frame++;
    if (e->fx_frame >= fx_spec->num_frames) {
        if (fx_spec->loop_frame == -1) {
            e->fx_id = 0U;
        } else {
            e->fx_frame = static_cast<u8>(fx_spec->loop_frame);
        }
    }
    ent_refresh_fx(e);
}

/* Restarts persistent status FX loops (web = 13, sleep = 12). */
void ent_refresh_fx(void *ent)
{
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);

    if (e->fx_id == 0U) {
        const u16 flags = e->status_flags;
        if ((flags & to_raw(EntStatus::Webbed)) != 0U) {
            e->fx_id = 13U;
            e->fx_frame = 5U;
        } else if ((flags & to_raw(EntStatus::Asleep)) != 0U) {
            e->fx_id = 12U;
            e->fx_frame = 0U;
        }
    }
}

/* Remaps entity IDs in collision grids and target slots after depth move. */
void ent_reorder_grid(GameEngine &engine, i16 old_idx, i16 new_idx)
{
    BattleScene &battle = engine.battle_mut();

    if (old_idx < new_idx) {
        for (i16 r = 0; r < 10; r++) {
            for (i16 c = 0; c < 105; c++) {
                u8 v = battle.ent_grid_gnd.at(c, r);
                if (static_cast<i16>(v) > old_idx + 1 && static_cast<i16>(v) <= new_idx + 1) {
                    battle.ent_grid_gnd.at(c, r) = static_cast<u8>(v - 1U);
                } else if (static_cast<i16>(v) == old_idx + 1) {
                    battle.ent_grid_gnd.at(c, r) = static_cast<u8>(new_idx + 1);
                }

                v = battle.ent_grid_air.at(c, r);
                if (static_cast<i16>(v) > old_idx + 1 && static_cast<i16>(v) <= new_idx + 1) {
                    battle.ent_grid_air.at(c, r) = static_cast<u8>(v - 1U);
                } else if (static_cast<i16>(v) == old_idx + 1) {
                    battle.ent_grid_air.at(c, r) = static_cast<u8>(new_idx + 1);
                }
            }
        }
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
            DisplayEntity *e = &battle.entities[i];
            if (static_cast<i8>(e->target_idx) != -1) {
                const u8 t = e->target_idx;
                if (static_cast<i16>(t) > old_idx && static_cast<i16>(t) <= new_idx) {
                    e->target_idx = static_cast<u8>(t - 1U);
                } else if (static_cast<i16>(t) == old_idx) {
                    e->target_idx = static_cast<u8>(new_idx);
                }
            }
        }
    } else {
        for (i16 r = 0; r < 10; r++) {
            for (i16 c = 0; c < 105; c++) {
                u8 v = battle.ent_grid_gnd.at(c, r);
                if (static_cast<i16>(v) >= new_idx + 1 && static_cast<i16>(v) < old_idx + 1) {
                    battle.ent_grid_gnd.at(c, r) = static_cast<u8>(v + 1U);
                } else if (static_cast<i16>(v) == old_idx + 1) {
                    battle.ent_grid_gnd.at(c, r) = static_cast<u8>(new_idx + 1);
                }

                v = battle.ent_grid_air.at(c, r);
                if (static_cast<i16>(v) >= new_idx + 1 && static_cast<i16>(v) < old_idx + 1) {
                    battle.ent_grid_air.at(c, r) = static_cast<u8>(v + 1U);
                } else if (static_cast<i16>(v) == old_idx + 1) {
                    battle.ent_grid_air.at(c, r) = static_cast<u8>(new_idx + 1);
                }
            }
        }
        for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
            DisplayEntity *e = &battle.entities[i];
            if (static_cast<i8>(e->target_idx) != -1) {
                const u8 t = e->target_idx;
                if (static_cast<i16>(t) >= new_idx && static_cast<i16>(t) < old_idx) {
                    e->target_idx = static_cast<u8>(t + 1U);
                } else if (static_cast<i16>(t) == old_idx) {
                    e->target_idx = static_cast<u8>(new_idx);
                }
            }
        }
    }
}

/* Removes 1-based ent_id from both collision grids and decrements higher IDs. */
void ent_clear_from_grid(GameEngine &engine, i16 ent_id)
{
    BattleScene &battle = engine.battle_mut();

    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            u8 v = battle.ent_grid_gnd.at(c, r);
            if (v <= battle.entity_count && static_cast<i16>(v) > ent_id) {
                battle.ent_grid_gnd.at(c, r) = static_cast<u8>(v - 1U);
            } else if (static_cast<i16>(v) == ent_id) {
                battle.ent_grid_gnd.at(c, r) = 0U;
            }

            v = battle.ent_grid_air.at(c, r);
            if (v <= battle.entity_count && static_cast<i16>(v) > ent_id) {
                battle.ent_grid_air.at(c, r) = static_cast<u8>(v - 1U);
            } else if (static_cast<i16>(v) == ent_id) {
                battle.ent_grid_air.at(c, r) = 0U;
            }
        }
    }
}

/* Increments all 1-based entity IDs >= min_id in both collision grids. */
void ent_shift_grid(GameEngine &engine, i16 min_id)
{
    BattleScene &battle = engine.battle_mut();

    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            u8 v = battle.ent_grid_gnd.at(c, r);
            if (v <= battle.entity_count && static_cast<i16>(v) >= min_id) {
                battle.ent_grid_gnd.at(c, r) = static_cast<u8>(v + 1U);
            }

            v = battle.ent_grid_air.at(c, r);
            if (v <= battle.entity_count && static_cast<i16>(v) >= min_id) {
                battle.ent_grid_air.at(c, r) = static_cast<u8>(v + 1U);
            }
        }
    }
}

/* Keeps battle.entities sorted by ascending Y depth; returns 1 if moved down. */
u8 ent_sort_depth(GameEngine &engine, i16 ent_idx)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity tmp;
    const i16 cur_y = battle.entities[ent_idx].y;

    if (ent_idx > 0 && battle.entities[ent_idx - 1].y > cur_y) {
        i16 target = ent_idx;
        do {
            target--;
        } while (target > 0 && battle.entities[target - 1].y > cur_y);

        std::memcpy(&tmp, &battle.entities[ent_idx], sizeof(DisplayEntity));
        std::memmove(&battle.entities[target + 1], &battle.entities[target],
                     static_cast<size_t>(ent_idx - target) * sizeof(DisplayEntity));
        std::memcpy(&battle.entities[target], &tmp, sizeof(DisplayEntity));
        ent_reorder_grid(engine, ent_idx, target);
        return 0U;
    }

    if (ent_idx + 1 < static_cast<i16>(battle.entity_count) &&
        battle.entities[ent_idx + 1].y < cur_y) {
        i16 target = static_cast<i16>(ent_idx + 1);
        while (target + 1 < static_cast<i16>(battle.entity_count) &&
               battle.entities[target + 1].y < cur_y) {
            target++;
        }
        std::memcpy(&tmp, &battle.entities[ent_idx], sizeof(DisplayEntity));
        std::memmove(&battle.entities[ent_idx], &battle.entities[ent_idx + 1],
                     static_cast<size_t>(target - ent_idx) * sizeof(DisplayEntity));
        std::memcpy(&battle.entities[target], &tmp, sizeof(DisplayEntity));
        ent_reorder_grid(engine, ent_idx, target);
        return 1U;
    }

    return 0U;
}

/* Marks display entities attached to unit as exiting/re-evaluating. */
void ent_notify_unit_moved(GameEngine &engine, void *unit)
{
    BattleScene &battle = engine.battle_mut();

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        if (static_cast<void *>(e->unit) == unit) {
            if (e->flee_state < 2U) {
                e->flee_state = 1U;
            }
            e->dx = 0;
        }
    }
}

/* Maps cleric level (1..36) to turn-undead table column. */
u8 ent_cleric_turn_rank(u8 level)
{
    if (level > 8U) {
        if (level <= 16U) {
            level = static_cast<u8>(((static_cast<i16>(level) - 9) >> 1) + 9);
        } else {
            level = static_cast<u8>(((static_cast<i16>(level) - 17) >> 2) + 13);
        }
    }
    return level;
}

u8 ent_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv)
{
    if (undead_hd == 0U) {
        return 0U;
    }
    return (static_cast<u16>(ent_cleric_turn_rank(cleric_lv) + 2U) >= static_cast<u16>(undead_hd)) ? 1U : 0U;
}

/* Scans visible entities for a turnable undead opponent. */
u8 ent_find_turn_target(GameEngine &engine, void *ent, u8 *out_id)
{
    const BattleScene &battle = engine.battle();
    DisplayEntity *e = static_cast<DisplayEntity *>(ent);
    const Unit *unit = e->unit;

    if ((e->status_flags & to_raw(EntStatus::TurnTried)) != 0U) {
        return 0U;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        const DisplayEntity *te = &battle.entities[i];
        const UnitDef *tudef = te->unit_def;
        if (te->side != e->side &&
            (te->status_flags & to_raw(EntStatus::Incapacitated)) == 0U &&
            te->state == 0U &&
            ent_can_turn_undead_hd(tudef->undead_hd, unit->level) != 0U) {
            e->status_flags |= (to_raw(EntStatus::TurnTried) | to_raw(EntStatus::TurnPending));
            *out_id = static_cast<u8>(i + 1);
            engine.events().on_sfx(0x3BU, e->x);
            return 1U;
        }
    }
    return 0U;
}

/* Checks if attacker's magical weapon bonus can damage target monster. */
u8 ent_weapon_hits_target(void *atk, void *def)
{
    const DisplayEntity *ae = static_cast<const DisplayEntity *>(atk);
    const DisplayEntity *de = static_cast<const DisplayEntity *>(def);
    const UnitDef *audef = ae->unit_def;
    const UnitDef *dudef = de->unit_def;

    if ((audef->flags1 & UDEF1_MAGE) == 0U) {
        return 1U;
    }

    const i8 bonus = ent_get_weapon_bonus(atk);
    if ((dudef->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U && bonus <= 1) {
        return 0U;
    }
    if ((dudef->flags2 & UDEF2_REQ_MAGIC_WPN) != 0U && bonus <= 0) {
        return 0U;
    }
    return 1U;
}

} // namespace stronghold
