/*
 * entity_anim.c: Entity animation, targeting, depth-sorting & stat helpers.
 */
#include <stdlib.h>
#include <string.h>
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

static const AnimSpec *get_ent_spec(const DisplayEntity *e)
{
    return e->anim_spec();
}

u8 ent_any_anim_active(GameApp &app)
{
    return (u8)(app.battle.entity_count != 0 || app.hud.scaffold_anim_active != 0 || app.hud.anim_dirty != 0);
}

u16 ent_get_terrain_y(GameApp &app, i16 x)
{
    if (x < 12) {
        x = 12;
    }
    if (x > 222) {
        x = 222;
    }
    return app.hud.terrain_y[x - 12];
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

u8 ent_is_blocked(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    if ((e->y < 21 || e->flee_state == 1) && e->x <= 210 && e->x >= 0) {
        return battle_ent_collides(app.engine, ent);
    }
    return 1;
}

u8 ent_target_nonzero(u8 *p)
{
    return (u8)(*p != 0);
}

/* Scans ground and air collision grids in front of ent for an enemy target. */
u8 ent_find_attack_target(GameApp &app, void *ent, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    i16 x = e->x;
    i16 y = e->y;
    u8 side;
    const AnimSpec *spr;
    const UnitDef *udef;
    i16 row_base, row, drow;
    i16 col_start, col_end;
    i8 step_x, step_y;

    if (y >= 21) {
        *out_id = 0;
        return 0;
    }

    side = e->side;
    spr = get_ent_spec(e);
    if (spr == NULL) {
        *out_id = 0;
        return 0;
    }
    udef = e->unit_def;

    row_base = (i16)(y >> 1);
    if (row_base < 0) {
        row_base = 0;
    }
    if (row_base > 9) {
        row_base = 9;
    }

    if (e->facing == 0) {
        step_x = 1;
        col_start = (i16)((((i16)udef->breath_min_x + spr->half_width + x) >> 1) - 1);
        col_end = (i16)(col_start + (((i16)udef->breath_max_x - (i16)udef->breath_min_x) >> 1));
    } else {
        step_x = -1;
        col_start = (i16)(((-spr->half_width - (i16)udef->breath_min_x + x) >> 1) + 1);
        col_end = (i16)(col_start - (((i16)udef->breath_max_x - (i16)udef->breath_min_x) >> 1));
    }

    if (col_start < 0) {
        col_start = 0;
    }
    if (col_end < 0) {
        col_end = 0;
    }
    if (col_start > 104) {
        col_start = 104;
    }
    if (col_end > 104) {
        col_end = 104;
    }

    for (;;) {
        for (drow = 0; drow <= ((i16)udef->breath_max_y >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = (i16)(row_base + drow * (i16)step_y);
                if (row >= 0 && row < 10) {
                    u8 g = app.battle.ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= app.battle.entity_count) {
                        DisplayEntity *te = &app.battle.entities[g - 1];
                        if (te->side != side && te->state == 0) {
                            *out_id = g;
                            if (ent_target_nonzero(out_id)) {
                                return *out_id;
                            }
                        }
                    }
                    g = app.battle.ent_grid_air[row][col_start];
                    if (g != 0 && g <= app.battle.entity_count) {
                        DisplayEntity *te = &app.battle.entities[g - 1];
                        if (te->side != side && te->state == 0) {
                            *out_id = g;
                            return *out_id;
                        }
                    }
                }
                step_y = (i8)(step_y + 2);
            }
        }
        if (col_start == col_end) {
            break;
        }
        col_start = (i16)(col_start + step_x);
    }

    *out_id = 0;
    return 0;
}

/* Finds a wounded friendly entity (or self) within healing range. */
u8 ent_find_heal_target(GameApp &app, void *ent, u8 *out_id, char self_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *udef = e->unit_def;
    i16 x = e->x;
    i16 y = e->y;
    u8 side;
    const AnimSpec *spr;
    i16 row_base, row, drow;
    i16 col_start, col_end;
    i8 step_x, step_y;

    if (e->cur_hp < e->max_hp &&
        (e->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) == 0 &&
        (udef->flags1 & UDEF1_UNDEAD) == 0) {
        *out_id = (u8)(self_idx + 1);
        return 1;
    }

    side = e->side;
    spr = get_ent_spec(e);
    if (spr == NULL) {
        *out_id = 0;
        return 0;
    }

    row_base = (i16)(y >> 1);
    if (row_base < 0) {
        row_base = 0;
    }
    if (row_base > 9) {
        row_base = 9;
    }

    if (e->facing == 0) {
        step_x = 1;
        col_start = (i16)((((i16)udef->melee_min_x + spr->half_width + x) >> 1) - 1);
        col_end = (i16)(col_start + (((i16)udef->melee_max_x - (i16)udef->melee_min_x) >> 1));
    } else {
        step_x = -1;
        col_start = (i16)(((-spr->half_width - (i16)udef->melee_min_x + x) >> 1) + 1);
        col_end = (i16)(col_start - (((i16)udef->melee_max_x - (i16)udef->melee_min_x) >> 1));
    }

    if (col_start < 0) {
        col_start = 0;
    }
    if (col_end < 0) {
        col_end = 0;
    }
    if (col_start > 104) {
        col_start = 104;
    }
    if (col_end > 104) {
        col_end = 104;
    }

    for (; col_start != col_end; col_start = (i16)(col_start + step_x)) {
        for (drow = 0; drow <= ((i16)udef->melee_max_y >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = (i16)(row_base + drow * (i16)step_y);
                if (row >= 0 && row < 10) {
                    u8 g = app.battle.ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= app.battle.entity_count) {
                        DisplayEntity *te = &app.battle.entities[g - 1];
                        const UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->side == side &&
                            (tudef->flags1 & UDEF1_UNDEAD) == 0) {
                            *out_id = g;
                            if (ent_target_nonzero(out_id)) {
                                DisplayEntity *te2 = &app.battle.entities[*out_id - 1];
                                if (te2->cur_hp < te2->max_hp &&
                                    (te2->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) == 0) {
                                    return g;
                                }
                            }
                        }
                    }
                    g = app.battle.ent_grid_air[row][col_start];
                    if (g != 0 && g <= app.battle.entity_count) {
                        DisplayEntity *te = &app.battle.entities[g - 1];
                        const UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->side == side &&
                            (tudef->flags1 & UDEF1_UNDEAD) == 0) {
                            *out_id = g;
                            return g;
                        }
                    }
                }
                step_y = (i8)(step_y + 2);
            }
        }
    }

    *out_id = 0;
    return 0;
}

u8 ent_find_nearest_enemy(GameApp &app, void *ent, i16 *dx_s, i16 *dy_s, u16 *dist)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 side = e->side;
    i16 ex = e->x;
    i16 ey = e->y;
    u8 i;

    *dist = 0xFFFFU;
    for (i = 0; i < app.battle.entity_count; i++) {
        DisplayEntity *oe = &app.battle.entities[i];
        if (oe->side != side) {
            i16 ox = oe->x;
            i16 oy = oe->y;
            u16 d = (u16)(abs(ox - ex) + abs(oy - ey));
            if (d < *dist) {
                *dist = d;
                *dx_s = geom_sign_i16((i16)(ox - ex));
                *dy_s = geom_sign_i16((i16)(oy - ey));
            }
        }
    }
    return (u8)(*dist != 0xFFFFU);
}

void ent_reset_anim(GameEngine &engine, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    e->proj_frame = 0xFF;
    e->target_idx = 0xFF;
    e->action_state = 0;
    e->atk_mode = 0;
    e->status_flags &= (u16)~(to_raw(EntStatus::TurnPending) | to_raw(EntStatus::Healing));
    e->spell_id = 0;
    engine.battle_mut().ent_step_flag = 0;
}

void ent_clear_state(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    e->action_state = 0;
    app.battle.ent_step_flag = 0;
}

void ent_end_attack(GameEngine &engine, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    const UnitDef *udef = e->unit_def;

    if ((udef->flags3 & UDEF3_HOLD_ATTACK_ANIM) == 0) {
        ent_reset_anim(engine, ent);
    }
}

/* Prepends active status prefix (charmed, turned, stoned, etc.) to unit name. */
const char *ent_format_unit_title(void *ent, char *dst)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u16 flags = e->status_flags;
    Unit *unit = e->unit;
    const UnitDef *udef = e->unit_def;

    if ((flags & to_raw(EntStatus::Charmed)) != 0) {
        return AssetStore::sprintf(dst, "charmed %s", udef->name);
    }
    if ((flags & to_raw(EntStatus::Turned)) != 0) {
        return AssetStore::sprintf(dst, "turned %s", udef->name);
    }
    if ((flags & to_raw(EntStatus::Stoned)) != 0) {
        return AssetStore::sprintf(dst, "stoned %s", udef->name);
    }
    if ((unit->status_flags & to_raw(UnitStatus::Diseased)) != 0) {
        return AssetStore::sprintf(dst, "diseased %s", udef->name);
    }
    if ((flags & to_raw(EntStatus::Paralyzed)) != 0) {
        return AssetStore::sprintf(dst, "paralyzed %s", udef->name);
    }
    if ((flags & to_raw(EntStatus::Asleep)) != 0) {
        return AssetStore::sprintf(dst, "sleeping %s", udef->name);
    }
    if ((flags & to_raw(EntStatus::Held)) != 0) {
        return AssetStore::sprintf(dst, "held %s", udef->name);
    }
    return udef->name;
}

/* D&D ability score modifier (-3..+3). */
i8 ent_get_stat_mod(GameEngine &engine, u8 reg_idx, u8 stat_id)
{
    u8 val = engine.world().regions[reg_idx]->abilities[stat_id];

    if (val < 4) {
        return -3;
    }
    if (val < 6) {
        return -2;
    }
    if (val < 9) {
        return -1;
    }
    if (val < 13) {
        return 0;
    }
    if (val < 16) {
        return 1;
    }
    if (val < 18) {
        return 2;
    }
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
    DisplayEntity *e = (DisplayEntity *)ent;

    if ((i8)e->proj_frame == -1) {
        if ((i8)e->action_state < 2 || e->action_state == 4) {
            return 1;
        }
    }
    return 0;
}

u8 ent_facing_other(void *other, void *ent)
{
    DisplayEntity *o = (DisplayEntity *)other;
    DisplayEntity *e = (DisplayEntity *)ent;

    if (o->x < e->x) {
        if (e->facing != 0) {
            return 1;
        }
    } else if (e->facing == 0) {
        return 1;
    }
    return 0;
}

/* Advances an in-flight projectile/missile toward its target display entity. */
void ent_step_projectile(GameApp &app, void *ent, const AnimSpec *sp, void *frame)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *fr = (u8 *)frame;
    u8 tgt_idx = e->target_idx;
    DisplayEntity *te = &app.battle.entities[tgt_idx];
    const AnimSpec *tspr;
    i16 dx, dy;
    i16 max_x, max_y;

    tspr = get_ent_spec(te);
    if (tspr == NULL) {
        app.fatal_error(0x12);
        return;
    }

    dx = (i16)(te->screen_x - e->proj_x);
    dy = (i16)((te->screen_y - (i16)e->proj_y) - (tspr->anchor_y >> 1));

    if (abs(dx) < 4 && abs(dy) < 4) {
        combat_finish_attack(app, ent, (i16)tgt_idx);
        app.battle.ent_step_flag = 3;
        ent_reset_anim(app.engine, ent);
        return;
    }

    max_y = sp->move_dy;
    if (dy < -max_y) {
        dy = (i16)(-max_y);
    } else if (dy > max_y) {
        dy = max_y;
    }
    if (fr[5] != 0) {
        e->proj_y = (u8)(e->proj_y + (i8)dy);
    }

    max_x = sp->move_dx;
    if (dx > max_x) {
        dx = max_x;
    } else if (dx < -max_x) {
        dx = (i16)(-max_x);
    }

    if ((sp->flags & ANIM_FLAG_DIRECTIONAL) == 0 &&
        (te->screen_y - (i16)e->proj_y != (tspr->anchor_y >> 1) ||
         (e->proj_facing == 0 && dx < 0) ||
         (e->proj_facing != 0 && dx > 0))) {
        dx = (e->proj_facing == 0) ? max_x : (i16)(-max_x);
    }

    if (fr[5] != 0) {
        e->proj_x = (i16)(e->proj_x + dx);
    }

    dx = (i16)(te->screen_x - e->proj_x);
    dy = (i16)((te->screen_y - (i16)e->proj_y) - (tspr->anchor_y >> 1));

    if (abs(dx) < 4 && abs(dy) < 4) {
        combat_finish_attack(app, ent, (i16)tgt_idx);
        app.battle.ent_step_flag = 5;
        ent_reset_anim(app.engine, ent);
    } else if (e->proj_x < -14 || e->proj_x > 224) {
        app.battle.ent_step_flag = 4;
        ent_reset_anim(app.engine, ent);
    } else {
        e->proj_frame++;
        if (e->proj_frame >= sp->num_frames) {
            if (sp->loop_frame == -1) {
                ent_reset_anim(app.engine, ent);
                app.battle.ent_step_flag = 6;
            } else {
                e->proj_frame = (u8)sp->loop_frame;
            }
        }
    }
}

/* Renders overlay status/spell FX sprite on display entity ent_idx. */
void ent_draw_fx(GameApp &app, u8 ent_idx, RectBuf *clip)
{
    DisplayEntity *e = &app.battle.entities[ent_idx];
    AnimTable *at = app.assets.resolve_anim_table(e->unit_def->unit_id, e->anim_variant);
    const AnimSpec *base_spr;
    u8 fx_id = e->fx_id;
    const AnimSpec *fx_spec;
    u8 *frame_hdr;
    i16 sy;

    base_spr = get_ent_spec(e);
    if (base_spr == NULL) {
        return;
    }

    if (at->specs[fx_id] == NULL) {
        at = app.assets.fx_anim_table;
    }
    fx_spec = at->specs[fx_id];
    frame_hdr = (u8 *)app.assets.get_frame(at->frames[fx_id], e->fx_frame);

    if (fx_id == 13) {
        sy = e->screen_y;
    } else if (fx_id == 12) {
        sy = (i16)(e->screen_y - base_spr->anchor_y);
    } else {
        sy = (i16)(e->screen_y - (base_spr->anchor_y >> 1));
    }

    sprite_blit(app, frame_hdr + 6, e->screen_x, sy, clip, 16, (char)e->fx_flip);

    e->fx_frame++;
    if (e->fx_frame >= fx_spec->num_frames) {
        if (fx_spec->loop_frame == -1) {
            e->fx_id = 0;
        } else {
            e->fx_frame = (u8)fx_spec->loop_frame;
        }
    }
    ent_refresh_fx(e);
}

/* Restarts persistent status FX loops (web = 13, sleep = 12). */
void ent_refresh_fx(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    if (e->fx_id == 0) {
        u16 flags = e->status_flags;
        if ((flags & to_raw(EntStatus::Webbed)) != 0) {
            e->fx_id = 13;
            e->fx_frame = 5;
        } else if ((flags & to_raw(EntStatus::Asleep)) != 0) {
            e->fx_id = 12;
            e->fx_frame = 0;
        }
    }
}

/* Remaps entity IDs in collision grids and target slots after depth move. */
void ent_reorder_grid(GameApp &app, i16 old_idx, i16 new_idx)
{
    i16 r, c, i;

    if (old_idx < new_idx) {
        for (r = 0; r < 10; r++) {
            for (c = 0; c < 105; c++) {
                u8 v = app.battle.ent_grid_gnd[r][c];
                if ((i16)v > old_idx + 1 && (i16)v <= new_idx + 1) {
                    app.battle.ent_grid_gnd[r][c] = (u8)(v - 1);
                } else if ((i16)v == old_idx + 1) {
                    app.battle.ent_grid_gnd[r][c] = (u8)(new_idx + 1);
                }

                v = app.battle.ent_grid_air[r][c];
                if ((i16)v > old_idx + 1 && (i16)v <= new_idx + 1) {
                    app.battle.ent_grid_air[r][c] = (u8)(v - 1);
                } else if ((i16)v == old_idx + 1) {
                    app.battle.ent_grid_air[r][c] = (u8)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (i16)app.battle.entity_count; i++) {
            DisplayEntity *e = &app.battle.entities[i];
            if ((i8)e->target_idx != -1) {
                u8 t = e->target_idx;
                if ((i16)t > old_idx && (i16)t <= new_idx) {
                    e->target_idx = (u8)(t - 1);
                } else if ((i16)t == old_idx) {
                    e->target_idx = (u8)new_idx;
                }
            }
        }
    } else {
        for (r = 0; r < 10; r++) {
            for (c = 0; c < 105; c++) {
                u8 v = app.battle.ent_grid_gnd[r][c];
                if ((i16)v >= new_idx + 1 && (i16)v < old_idx + 1) {
                    app.battle.ent_grid_gnd[r][c] = (u8)(v + 1);
                } else if ((i16)v == old_idx + 1) {
                    app.battle.ent_grid_gnd[r][c] = (u8)(new_idx + 1);
                }

                v = app.battle.ent_grid_air[r][c];
                if ((i16)v >= new_idx + 1 && (i16)v < old_idx + 1) {
                    app.battle.ent_grid_air[r][c] = (u8)(v + 1);
                } else if ((i16)v == old_idx + 1) {
                    app.battle.ent_grid_air[r][c] = (u8)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (i16)app.battle.entity_count; i++) {
            DisplayEntity *e = &app.battle.entities[i];
            if ((i8)e->target_idx != -1) {
                u8 t = e->target_idx;
                if ((i16)t >= new_idx && (i16)t < old_idx) {
                    e->target_idx = (u8)(t + 1);
                } else if ((i16)t == old_idx) {
                    e->target_idx = (u8)new_idx;
                }
            }
        }
    }
}

/* Removes 1-based ent_id from both collision grids and decrements higher IDs. */
void ent_clear_from_grid(GameEngine &engine, i16 ent_id)
{
    BattleScene &battle = engine.battle_mut();
    i16 r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            u8 v = battle.ent_grid_gnd[r][c];
            if (v <= battle.entity_count && (i16)v > ent_id) {
                battle.ent_grid_gnd[r][c] = (u8)(v - 1);
            } else if ((i16)v == ent_id) {
                battle.ent_grid_gnd[r][c] = 0;
            }

            v = battle.ent_grid_air[r][c];
            if (v <= battle.entity_count && (i16)v > ent_id) {
                battle.ent_grid_air[r][c] = (u8)(v - 1);
            } else if ((i16)v == ent_id) {
                battle.ent_grid_air[r][c] = 0;
            }
        }
    }
}

/* Increments all 1-based entity IDs >= min_id in both collision grids. */
void ent_shift_grid(GameEngine &engine, i16 min_id)
{
    BattleScene &battle = engine.battle_mut();
    i16 r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            u8 v = battle.ent_grid_gnd[r][c];
            if (v <= battle.entity_count && (i16)v >= min_id) {
                battle.ent_grid_gnd[r][c] = (u8)(v + 1);
            }

            v = battle.ent_grid_air[r][c];
            if (v <= battle.entity_count && (i16)v >= min_id) {
                battle.ent_grid_air[r][c] = (u8)(v + 1);
            }
        }
    }
}

/* Keeps engine_ctx().battle.entities sorted by ascending Y depth; returns 1 if moved down. */
u8 ent_sort_depth(GameApp &app, i16 ent_idx)
{
    DisplayEntity tmp;
    i16 target;
    i16 cur_y = app.battle.entities[ent_idx].y;

    if (ent_idx > 0 && app.battle.entities[ent_idx - 1].y > cur_y) {
        target = ent_idx;
        do {
            target--;
        } while (target > 0 && app.battle.entities[target - 1].y > cur_y);

        memcpy(&tmp, &app.battle.entities[ent_idx], sizeof(DisplayEntity));
        memmove(&app.battle.entities[target + 1], &app.battle.entities[target],
                (size_t)(ent_idx - target) * sizeof(DisplayEntity));
        memcpy(&app.battle.entities[target], &tmp, sizeof(DisplayEntity));
        ent_reorder_grid(app, ent_idx, target);
        return 0;
    }

    if (ent_idx + 1 < (i16)app.battle.entity_count &&
        app.battle.entities[ent_idx + 1].y < cur_y) {
        target = (i16)(ent_idx + 1);
        while (target + 1 < (i16)app.battle.entity_count &&
               app.battle.entities[target + 1].y < cur_y) {
            target++;
        }
        memcpy(&tmp, &app.battle.entities[ent_idx], sizeof(DisplayEntity));
        memmove(&app.battle.entities[ent_idx], &app.battle.entities[ent_idx + 1],
                (size_t)(target - ent_idx) * sizeof(DisplayEntity));
        memcpy(&app.battle.entities[target], &tmp, sizeof(DisplayEntity));
        ent_reorder_grid(app, ent_idx, target);
        return 1;
    }

    return 0;
}

/* Marks display entities attached to unit as exiting/re-evaluating. */
void ent_notify_unit_moved(GameApp &app, void *unit)
{
    i16 i;

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        DisplayEntity *e = &app.battle.entities[i];
        if ((void *)e->unit == unit) {
            if (e->flee_state < 2) {
                e->flee_state = 1;
            }
            e->dx = 0;
        }
    }
}

/* Captures viewport backdrop strips, syncs visible entities, and renders them. */
void ent_draw_all(GameApp &app)
{
    if (app.hud.view_save_top != nullptr) {
        app.assets.free(app.hud.view_save_top);
        app.hud.view_save_top = nullptr;
    }
    if (app.hud.view_save_bot != nullptr) {
        app.assets.free(app.hud.view_save_bot);
        app.hud.view_save_bot = nullptr;
    }

    app.config.sub_err = 0x28;
    app.audio.purge((char)(app.config.suppress_msgs == 0));

    app.hud.view_save_top = sprite_capture_rle(app, app.hud.view_rect.fb, 12, 7, 222, 77);
    app.hud.view_save_bot = sprite_capture_rle(app, app.hud.view_rect.fb, 12, 78, 222, 150);
    app.config.sub_err = 0x29;

    if (app.battle.entities_dirty != 0) {
        unit_sync_view_entities(app);
    }
    app.battle.entities_dirty = 0;
    app.hud.combat_msg_fb = app.hud.view_rect.fb;
    app.config.sub_err = 0x2A;

    battle_render_entities(app);
    if (ent_any_anim_active(app)) {
        app.battle.ent_anim_active = 1;
    }
}

/* Double-buffers one animation tick of the 3D viewport entities to screen. */
void ent_step_all(GameApp &app)
{
    RectBuf view_clip = { 12, 7, 222, 150, app.screen_fb() };

    app.battle.ent_map_dirty = 0;
    if (ent_any_anim_active(app)) {
        app.battle.ent_anim_active = 1;
    }

    if (app.battle.ent_anim_active != 0 && app.hud.map_overlay_mode == 0) {
        app.battle.ent_frame_skip++;
        if (app.battle.ent_frame_skip >= 3) {
            app.hud.fli_buf = app.assets.alloc(0xFA0FUL);
            app.hud.combat_msg_fb = (u8 *)app.hud.fli_buf;
            view_clip.fb = app.hud.combat_msg_fb;

            if (!ent_any_anim_active(app)) {
                app.battle.ent_anim_active = 0;
            }
            battle_render_entities(app);
            app.battle.ent_frame_skip = 0;
            ent_draw_sparkle(app);

            app.cursor.show(&view_clip);
            gfx_blit_rect(12, 7, 222, 150, app.hud.combat_msg_fb, app.screen_fb());
            app.plat.video.present_rect(12, 7, 222, 150);
            app.cursor.flush();
            app.assets.free(app.hud.fli_buf);
            app.hud.fli_buf = nullptr;

            if (app.battle.ent_map_dirty != 0) {
                render3d_refresh_2d_views(app);
            }
        }
    }
}

/* Maps cleric level (1..36) to turn-undead table column. */
u8 ent_cleric_turn_rank(u8 level)
{
    if (level > 8) {
        if (level <= 16) {
            level = (u8)((((i16)level - 9) >> 1) + 9);
        } else {
            level = (u8)((((i16)level - 17) >> 2) + 13);
        }
    }
    return level;
}

u8 ent_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv)
{
    if (undead_hd == 0) {
        return 0;
    }
    return (u8)((u16)(ent_cleric_turn_rank(cleric_lv) + 2) >= (u16)undead_hd);
}

/* Scans visible entities for a turnable undead opponent. */
u8 ent_find_turn_target(GameApp &app, void *ent, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    Unit *unit = e->unit;
    i16 i;

    if ((e->status_flags & to_raw(EntStatus::TurnTried)) != 0) {
        return 0;
    }

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        DisplayEntity *te = &app.battle.entities[i];
        const UnitDef *tudef = te->unit_def;
        if (te->side != e->side &&
            (te->status_flags & to_raw(EntStatus::Incapacitated)) == 0 &&
            te->state == 0 &&
            ent_can_turn_undead_hd(tudef->undead_hd, unit->level)) {
            e->status_flags |= (to_raw(EntStatus::TurnTried) | to_raw(EntStatus::TurnPending));
            *out_id = (u8)(i + 1);
            app.play_sfx(0x3B, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
            return 1;
        }
    }
    return 0;
}

/* Blits the active selection sparkle frame into g_combat_msg_fb. */
void ent_draw_sparkle(GameApp &app)
{
    if (app.hud.sparkle_suppress != 0 && app.hud.sparkle_frame != 0 && app.hud.sparkle_frame <= 4) {
        sprite_blit_rle(app, app.assets.star_sparkle[app.hud.sparkle_frame - 1],
                       (u16)((i32)app.battle.sel_ent_y * 320 + app.battle.sel_ent_x),
                       app.hud.combat_msg_fb);
        app.hud.sparkle_frame++;
        if (app.hud.sparkle_frame > 4) {
            app.hud.sparkle_frame = 0;
        }
    }
}

/* Checks if attacker's magical weapon bonus can damage target monster. */
u8 ent_weapon_hits_target(void *atk, void *def)
{
    DisplayEntity *ae = (DisplayEntity *)atk;
    DisplayEntity *de = (DisplayEntity *)def;
    const UnitDef *audef = ae->unit_def;
    const UnitDef *dudef = de->unit_def;
    i8 bonus;

    if ((audef->flags1 & UDEF1_MAGE) == 0) {
        return 1;
    }

    bonus = ent_get_weapon_bonus(atk);
    if ((dudef->flags3 & UDEF3_REQ_PLUS2_WPN) != 0 && bonus <= 1) {
        return 0;
    }
    if ((dudef->flags2 & UDEF2_REQ_MAGIC_WPN) != 0 && bonus <= 0) {
        return 0;
    }
    return 1;
}

} // namespace stronghold
