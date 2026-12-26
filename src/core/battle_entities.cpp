/*
 * battle_entities.cpp: BattleSim headless battle entity targeting, movement,
 *                      collision grid, depth sort, stat/weapon/turn-undead,
 *                      and projectile/FX state stepping.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game_engine.hpp"
#include "data_tables.hpp"

namespace stronghold {

namespace {

const AnimSpec *get_ent_spec(const DisplayEntity *e)
{
    return e->anim_spec();
}

} // namespace

u8 BattleSim::any_anim_active() const
{
    return (engine_.battle().entity_count != 0U || engine_.view().any_visual_anim_active()) ? 1U : 0U;
}

u8 BattleSim::ent_is_blocked(const DisplayEntity *ent) const
{
    if ((ent->y < 21 || ent->flee_state == 1U) && ent->x <= 210 && ent->x >= 0) {
        return ent_collides(ent);
    }
    return 1U;
}

u8 BattleSim::target_nonzero(const u8 *p) noexcept
{
    return (*p != 0U) ? 1U : 0U;
}

/* Scans ground and air collision grids in front of ent for an enemy target. */
u8 BattleSim::find_attack_target(const DisplayEntity *ent, u8 *out_id) const
{
    const BattleScene &battle = engine_.battle();
    const i16 x = ent->x;
    const i16 y = ent->y;

    if (y >= 21) {
        *out_id = 0U;
        return 0U;
    }

    const u8 side = ent->side;
    const AnimSpec *spr = get_ent_spec(ent);
    if (spr == nullptr) {
        *out_id = 0U;
        return 0U;
    }
    const UnitDef *udef = ent->unit_def;

    i16 row_base = static_cast<i16>(y >> 1);
    if (row_base < 0) row_base = 0;
    if (row_base > 9) row_base = 9;

    i8 step_x;
    i16 col_start, col_end;
    if (ent->facing == 0U) {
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
                        if (te->side != side && te->state == 0U &&
                            (engine_.config().enhanced_combat == 0U ||
                             !AbilitySystem::is_reviving(te))) {
                            *out_id = g;
                            if (target_nonzero(out_id) != 0U) {
                                return *out_id;
                            }
                        }
                    }
                    g = battle.ent_grid_air.at(col_start, row);
                    if (g != 0U && g <= battle.entity_count) {
                        const DisplayEntity *te = &battle.entities[g - 1U];
                        if (te->side != side && te->state == 0U &&
                            (engine_.config().enhanced_combat == 0U ||
                             !AbilitySystem::is_reviving(te))) {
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
u8 BattleSim::find_heal_target(const DisplayEntity *ent, u8 *out_id, char self_idx) const
{
    const BattleScene &battle = engine_.battle();
    const UnitDef *udef = ent->unit_def;
    const i16 x = ent->x;
    const i16 y = ent->y;

    if (ent->cur_hp < ent->max_hp &&
        (ent->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) == 0U &&
        (udef->flags1 & UDEF1_UNDEAD) == 0U) {
        *out_id = static_cast<u8>(self_idx + 1);
        return 1U;
    }

    const u8 side = ent->side;
    const AnimSpec *spr = get_ent_spec(ent);
    if (spr == nullptr) {
        *out_id = 0U;
        return 0U;
    }

    i16 row_base = static_cast<i16>(y >> 1);
    if (row_base < 0) row_base = 0;
    if (row_base > 9) row_base = 9;

    i8 step_x;
    i16 col_start, col_end;
    if (ent->facing == 0U) {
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
                            if (target_nonzero(out_id) != 0U) {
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

u8 BattleSim::find_nearest_enemy(const DisplayEntity *ent, i16 *dx_s, i16 *dy_s, u16 *dist) const
{
    const BattleScene &battle = engine_.battle();
    const u8 side = ent->side;
    const i16 ex = ent->x;
    const i16 ey = ent->y;

    *dist = 0xFFFFU;
    for (u8 i = 0U; i < battle.entity_count; i++) {
        const DisplayEntity *oe = &battle.entities[i];
        if (oe->side != side &&
            (engine_.config().enhanced_combat == 0U ||
             !AbilitySystem::is_reviving(oe))) {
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

void BattleSim::reset_anim(DisplayEntity *ent)
{
    ent->proj_frame = 0xFFU;
    ent->target_idx = 0xFFU;
    ent->action_state = 0U;
    ent->atk_mode = 0U;
    ent->status_flags &= static_cast<u16>(~(to_raw(EntStatus::TurnPending) | to_raw(EntStatus::Healing)));
    ent->spell_id = 0U;
    engine_.battle_mut().ent_step_flag = 0U;
}

void BattleSim::clear_state(DisplayEntity *ent)
{
    ent->action_state = 0U;
    engine_.battle_mut().ent_step_flag = 0U;
}

void BattleSim::end_attack(DisplayEntity *ent)
{
    if ((ent->unit_def->flags3 & UDEF3_HOLD_ATTACK_ANIM) == 0U) {
        reset_anim(ent);
    }
}

/* Prepends active status prefix (charmed, turned, stoned, etc.) to unit name. */
const char *BattleSim::format_unit_title(const DisplayEntity *ent, char *dst)
{
    const u16 flags = ent->status_flags;
    const Unit *unit = ent->unit;
    const UnitDef *udef = ent->unit_def;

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

/* D&D ability score modifier (-3..+3). Returns 0 for orphaned/unaffiliated units (reg_idx == 0xFF). */
i8 BattleSim::get_stat_mod(u8 reg_idx, u8 stat_id) const
{
    const WorldState &world = engine_.world();
    if (reg_idx >= world.regions.size() || world.regions[reg_idx] == nullptr || stat_id >= 6U) {
        return 0;
    }
    const u8 val = world.regions[reg_idx]->abilities[stat_id];

    if (val < 4U)  return -3;
    if (val < 6U)  return -2;
    if (val < 9U)  return -1;
    if (val < 13U) return  0;
    if (val < 16U) return  1;
    if (val < 18U) return  2;
    return 3;
}

i8 BattleSim::get_unit_weapon_bonus(const Unit *unit) noexcept
{
    return unit->weapon_bonus();
}

i8 BattleSim::get_weapon_bonus(const DisplayEntity *ent) noexcept
{
    return ent->unit->weapon_bonus();
}

i8 BattleSim::get_ac_bonus(const Unit *unit) noexcept
{
    return unit->armor_bonus();
}

i8 BattleSim::get_armor_bonus(const DisplayEntity *ent) noexcept
{
    return ent->unit->armor_bonus();
}

u8 BattleSim::can_act(const DisplayEntity *ent) noexcept
{
    if (static_cast<i8>(ent->proj_frame) == -1) {
        if (static_cast<i8>(ent->action_state) < 2 || ent->action_state == 4U) {
            return 1U;
        }
    }
    return 0U;
}

u8 BattleSim::facing_other(const DisplayEntity *other, const DisplayEntity *ent) noexcept
{
    if (other->x < ent->x) {
        if (ent->facing != 0U) {
            return 1U;
        }
    } else if (ent->facing == 0U) {
        return 1U;
    }
    return 0U;
}

/* Clamps horizontal movement against walls (0xFFU), water (col_blocked),
 * and unit footprints, updating grid occupancy and screen coordinates. */
bool BattleSim::move_entity_clamped(DisplayEntity *e, u8 ent_idx, i16 target_x, bool can_pass_units)
{
    BattleScene &battle = engine_.battle_mut();
    if (e == nullptr || ent_idx >= battle.entity_count) {
        return false;
    }
    const AnimSpec *spec = get_ent_spec(e);
    if (spec == nullptr) {
        return false;
    }

    const u8 ent_id = static_cast<u8>(ent_idx + 1U);
    const i16 hw = spec->half_width;
    i16 row = static_cast<i16>(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    struct ColProbe {
        bool water;
        bool wall;
        bool unit;
    };

    auto probe = [&](i16 cx) -> ColProbe {
        ColProbe out{ false, false, false };
        if (cx < 0 || cx > 210) {
            out.wall = true;
            return out;
        }
        if (e->is_flying == 0U && col_blocked(cx) != 0U) {
            out.water = true;
        }

        i16 x1 = static_cast<i16>((cx - hw) >> 1);
        i16 x2 = static_cast<i16>((cx + hw) >> 1);
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        if (x2 < x1) {
            out.wall = true;
            return out;
        }

        if (e->is_flying == 0U) {
            for (i16 c = x1; c <= x2; c++) {
                const u8 v0 = battle.ent_grid_gnd.at(c, row);
                const u8 v1 = battle.ent_grid_gnd.at(c, static_cast<i16>(row + 1));
                if (v0 == 0xFFU || v1 == 0xFFU) {
                    out.wall = true;
                } else if ((v0 != 0U && v0 != ent_id) || (v1 != 0U && v1 != ent_id)) {
                    out.unit = true;
                }
            }
        } else {
            for (i16 c = x1; c <= x2; c++) {
                for (i16 dr = 0; dr < 3; dr++) {
                    const u8 v = battle.ent_grid_air.at(c, static_cast<i16>(row + dr));
                    if (v != 0U && v != ent_id) {
                        out.unit = true;
                    }
                }
            }
        }
        return out;
    };

    const i16 start_x = clamp_x(e->x);
    const i16 clamped_target = clamp_x(target_x);
    i16 scan_x = start_x;
    bool stopped_by_unit = false;

    if (clamped_target != start_x) {
        const i16 step = (clamped_target > start_x) ? 1 : -1;
        for (i16 cx = static_cast<i16>(start_x + step);; cx = static_cast<i16>(cx + step)) {
            const ColProbe st = probe(cx);
            if (st.water || st.wall) {
                break;
            }
            if (!can_pass_units && st.unit) {
                stopped_by_unit = true;
                break;
            }
            scan_x = cx;
            if (cx == clamped_target) {
                break;
            }
        }
    }

    i16 dest_x = scan_x;
    bool found = false;
    const ColProbe s0 = probe(scan_x);
    if (!s0.water && !s0.wall && !s0.unit) {
        dest_x = scan_x;
        found = true;
    } else {
        static constexpr i16 kMaxSearchRadius = 24;
        bool pos_ok = !(!can_pass_units && stopped_by_unit && clamped_target > start_x);
        bool neg_ok = !(!can_pass_units && stopped_by_unit && clamped_target < start_x);
        const bool prefer_pos = (clamped_target >= start_x);

        auto try_cand = [&](i16 cand, bool &dir_ok) -> bool {
            if (!dir_ok) {
                return false;
            }
            if (cand < 0 || cand > 210) {
                dir_ok = false;
                return false;
            }
            const ColProbe cp = probe(cand);
            if (cp.water || cp.wall) {
                dir_ok = false;
                return false;
            }
            if (!cp.unit) {
                dest_x = cand;
                found = true;
                return true;
            }
            if (!can_pass_units &&
                ((cand > scan_x && clamped_target > start_x) ||
                 (cand < scan_x && clamped_target < start_x))) {
                dir_ok = false;
            }
            return false;
        };

        for (i16 d = 1; d <= kMaxSearchRadius && !found; d++) {
            const i16 px = static_cast<i16>(scan_x + d);
            const i16 nx = static_cast<i16>(scan_x - d);
            if (prefer_pos) {
                if (try_cand(px, pos_ok)) break;
                if (try_cand(nx, neg_ok)) break;
            } else {
                if (try_cand(nx, neg_ok)) break;
                if (try_cand(px, pos_ok)) break;
            }
        }
    }

    if (!found || dest_x == e->x) {
        return false;
    }

    /* Clear any prior marks of ent_id without disturbing walls (0xFFU) or other entities. */
    FixedGrid2D<u8, 105U, 10U> &grid = (e->is_flying == 0U)
                                           ? battle.ent_grid_gnd
                                           : battle.ent_grid_air;
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            if (grid.at(c, r) == ent_id) {
                grid.at(c, r) = 0U;
            }
        }
    }

    e->x = dest_x;
    e->screen_x = static_cast<i16>(e->x + 0x0C);
    const i16 terr_y = static_cast<i16>(engine_.view().terrain_y_at(clamp_x(e->x)));
    const i16 fly_off = (e->unit_def != nullptr) ? static_cast<i16>(e->unit_def->fly_y_offset) : 0;
    e->screen_y = (e->is_flying == 0U)
                      ? static_cast<i16>(terr_y + e->y + 3)
                      : static_cast<i16>(terr_y + e->y + fly_off - 0x16);
    mark_ent_grid(ent_id, e);
    return true;
}

/* Advances an in-flight projectile/missile toward its target display entity. */
void BattleSim::step_projectile(DisplayEntity *ent, const AnimSpec *sp, i8 frame_dx)
{
    BattleScene &battle = engine_.battle_mut();
    const u8 tgt_idx = ent->target_idx;
    const DisplayEntity *te = &battle.entities[tgt_idx];
    const AnimSpec *tspr = get_ent_spec(te);

    if (tspr == nullptr) {
        engine_.fatal_error(0x12);
    }

    i16 dx = static_cast<i16>(te->screen_x - ent->proj_x);
    i16 dy = static_cast<i16>((te->screen_y - static_cast<i16>(ent->proj_y)) - (tspr->anchor_y >> 1));

    if (std::abs(dx) < 4 && std::abs(dy) < 4) {
        finish_attack(ent, static_cast<i16>(tgt_idx));
        battle.ent_step_flag = 3U;
        reset_anim(ent);
        return;
    }

    const i16 max_y = sp->move_dy;
    if (dy < -max_y) {
        dy = static_cast<i16>(-max_y);
    } else if (dy > max_y) {
        dy = max_y;
    }
    if (frame_dx != 0) {
        ent->proj_y = static_cast<u8>(ent->proj_y + static_cast<i8>(dy));
    }

    const i16 max_x = sp->move_dx;
    if (dx > max_x) {
        dx = max_x;
    } else if (dx < -max_x) {
        dx = static_cast<i16>(-max_x);
    }

    if ((sp->flags & ANIM_FLAG_DIRECTIONAL) == 0U &&
        (te->screen_y - static_cast<i16>(ent->proj_y) != (tspr->anchor_y >> 1) ||
         (ent->proj_facing == 0U && dx < 0) ||
         (ent->proj_facing != 0U && dx > 0))) {
        dx = (ent->proj_facing == 0U) ? max_x : static_cast<i16>(-max_x);
    }

    if (frame_dx != 0) {
        ent->proj_x = static_cast<i16>(ent->proj_x + dx);
    }

    dx = static_cast<i16>(te->screen_x - ent->proj_x);
    dy = static_cast<i16>((te->screen_y - static_cast<i16>(ent->proj_y)) - (tspr->anchor_y >> 1));

    if (std::abs(dx) < 4 && std::abs(dy) < 4) {
        finish_attack(ent, static_cast<i16>(tgt_idx));
        battle.ent_step_flag = 5U;
        reset_anim(ent);
    } else if (ent->proj_x < -14 || ent->proj_x > 224) {
        battle.ent_step_flag = 4U;
        reset_anim(ent);
    } else {
        ent->proj_frame++;
        if (ent->proj_frame >= sp->num_frames) {
            if (sp->loop_frame == -1) {
                reset_anim(ent);
                battle.ent_step_flag = 6U;
            } else {
                ent->proj_frame = static_cast<u8>(sp->loop_frame);
            }
        }
    }
}

/* Advances overlay status/spell FX frame state on display entity ent (pure core). */
void BattleSim::step_fx(DisplayEntity *ent)
{
    const u8 fx_id = ent->fx_id;
    if (fx_id == 0U) {
        ent->fx_spell_id = 0U;
        return;
    }
    if (get_ent_spec(ent) == nullptr) {
        return;
    }

    const AnimSpec *fx_spec = unit_anim_spec(ent->unit_def, fx_id);
    if (fx_spec == nullptr) {
        fx_spec = fx_anim_spec(fx_id);
    }
    if (fx_spec == nullptr) {
        return;
    }

    ent->fx_frame++;
    if (ent->fx_frame >= fx_spec->num_frames) {
        if (fx_spec->loop_frame == -1) {
            ent->fx_id = 0U;
            ent->fx_spell_id = 0U;
        } else {
            ent->fx_frame = static_cast<u8>(fx_spec->loop_frame);
        }
    }
    refresh_fx(ent);
}

/* Restarts persistent status FX loops (web = 13, sleep = 12). */
void BattleSim::refresh_fx(DisplayEntity *ent) noexcept
{
    if (ent->fx_id == 0U) {
        ent->fx_spell_id = 0U;
        const u16 flags = ent->status_flags;
        if ((flags & to_raw(EntStatus::Webbed)) != 0U) {
            ent->fx_id = 13U;
            ent->fx_frame = 5U;
        } else if ((flags & to_raw(EntStatus::Asleep)) != 0U) {
            ent->fx_id = 12U;
            ent->fx_frame = 0U;
        }
    }
}

/* Remaps entity IDs in collision grids and target slots after depth move. */
void BattleSim::reorder_grid(i16 old_idx, i16 new_idx)
{
    BattleScene &battle = engine_.battle_mut();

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
void BattleSim::clear_from_grid(i16 ent_id)
{
    BattleScene &battle = engine_.battle_mut();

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
void BattleSim::shift_grid(i16 min_id)
{
    BattleScene &battle = engine_.battle_mut();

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
u8 BattleSim::sort_depth(i16 ent_idx)
{
    BattleScene &battle = engine_.battle_mut();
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
        reorder_grid(ent_idx, target);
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
        reorder_grid(ent_idx, target);
        return 1U;
    }

    return 0U;
}

/* Marks display entities attached to unit as exiting/re-evaluating. */
void BattleSim::notify_unit_moved(const Unit *unit)
{
    BattleScene &battle = engine_.battle_mut();

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        DisplayEntity *e = &battle.entities[i];
        if (e->unit == unit) {
            if (e->flee_state < 2U) {
                e->flee_state = 1U;
            }
            e->dx = 0;
        }
    }
}

/* Maps cleric level (1..36) to turn-undead table column. */
u8 BattleSim::cleric_turn_rank(u8 level) noexcept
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

u8 BattleSim::can_turn_undead_hd(u8 undead_hd, u8 cleric_lv) noexcept
{
    if (undead_hd == 0U) {
        return 0U;
    }
    return (static_cast<u16>(cleric_turn_rank(cleric_lv) + 2U) >= static_cast<u16>(undead_hd)) ? 1U : 0U;
}

/* Scans visible entities for a turnable undead opponent. */
u8 BattleSim::find_turn_target(DisplayEntity *ent, u8 *out_id)
{
    const BattleScene &battle = engine_.battle();
    const Unit *unit = ent->unit;

    if ((ent->status_flags & to_raw(EntStatus::TurnTried)) != 0U) {
        return 0U;
    }

    for (i16 i = 0; i < static_cast<i16>(battle.entity_count); i++) {
        const DisplayEntity *te = &battle.entities[i];
        const UnitDef *tudef = te->unit_def;
        if (te->side != ent->side &&
            (te->status_flags & to_raw(EntStatus::Incapacitated)) == 0U &&
            te->state == 0U &&
            (engine_.config().enhanced_combat == 0U ||
             !AbilitySystem::is_reviving(te)) &&
            can_turn_undead_hd(tudef->undead_hd, unit->level) != 0U) {
            ent->status_flags |= (to_raw(EntStatus::TurnTried) | to_raw(EntStatus::TurnPending));
            *out_id = static_cast<u8>(i + 1);
            engine_.events().on_sfx(0x3BU, ent->x);
            return 1U;
        }
    }
    return 0U;
}

/* Checks if attacker's magical weapon bonus can damage target monster. */
u8 BattleSim::weapon_hits_target(const DisplayEntity *atk, const DisplayEntity *def) noexcept
{
    const UnitDef *audef = atk->unit_def;
    const UnitDef *dudef = def->unit_def;

    if ((audef->flags1 & UDEF1_MAGE) == 0U) {
        return 1U;
    }

    const i8 bonus = get_weapon_bonus(atk);
    if ((dudef->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U && bonus <= 1) {
        return 0U;
    }
    if ((dudef->flags2 & UDEF2_REQ_MAGIC_WPN) != 0U && bonus <= 0) {
        return 0U;
    }
    return 1U;
}

} // namespace stronghold
