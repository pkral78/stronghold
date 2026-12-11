/*
 * OVR_12: Entity animation, targeting, depth-sorting & stat helpers
 */
#include <stdlib.h>
#include <string.h>
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

#define REG_PTR(i)   ((u8 *)g_temp_allocs[(i)])

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static bool get_ent_sprite(const DisplayEntity *e, SpriteDesc *out)
{
    if (e->anim_tbl == NULL || e->anim_tbl->specs[e->frame_idx] == NULL) {
        return false;
    }
    memcpy(out, e->anim_tbl->specs[e->frame_idx], sizeof(*out));
    return true;
}

u8 ovr12_any_anim_active(void)
{
    return (u8)(g_entity_count != 0 || g_proj_active_91d6 != 0 || g_anim_dirty != 0);
}

u16 ovr12_get_terrain_y(i16 x)
{
    if (x < 12) {
        x = 12;
    }
    if (x > 222) {
        x = 222;
    }
    return g_terrain_y[x - 12];
}

i16 ovr12_clamp_ent_x(i16 x)
{
    if (x < 0) {
        x = 0;
    }
    if (x > 210) {
        x = 210;
    }
    return x;
}

u8 ovr12_ent_blocked(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    if ((e->y < 21 || e->flee_state == 1) && e->x <= 210 && e->x >= 0) {
        return ovr49_ent_collides(ent);
    }
    return 1;
}

u8 ovr12_target_nonzero(u8 *p)
{
    return (u8)(*p != 0);
}

/* Scans ground and air collision grids in front of ent for an enemy target. */
u8 ovr12_find_attack_target(void *ent, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    i16 x = e->x;
    i16 y = e->y;
    u8 side;
    SpriteDesc spr;
    UnitDef *udef;
    i16 row_base, row, drow;
    i16 col_start, col_end;
    i8 step_x, step_y;

    if (y >= 21) {
        *out_id = 0;
        return 0;
    }

    side = e->side;
    if (!get_ent_sprite(e, &spr)) {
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
        col_start = (i16)((((i16)(i8)udef->stats[0x21] + spr.half_width + x) >> 1) - 1);
        col_end = (i16)(col_start + (((i16)(i8)udef->stats[0x22] - (i16)(i8)udef->stats[0x21]) >> 1));
    } else {
        step_x = -1;
        col_start = (i16)(((-spr.half_width - (i16)(i8)udef->stats[0x21] + x) >> 1) + 1);
        col_end = (i16)(col_start - (((i16)(i8)udef->stats[0x22] - (i16)(i8)udef->stats[0x21]) >> 1));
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
        for (drow = 0; drow <= ((i16)(i8)udef->stats[0x23] >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = (i16)(row_base + drow * (i16)step_y);
                if (row >= 0 && row < 10) {
                    u8 g = g_ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        DisplayEntity *te = &g_entities[g - 1];
                        if (te->side != side && te->state == 0) {
                            *out_id = g;
                            if (ovr12_target_nonzero(out_id)) {
                                return *out_id;
                            }
                        }
                    }
                    g = g_ent_grid_air[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        DisplayEntity *te = &g_entities[g - 1];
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
u8 ovr12_find_heal_target(void *ent, u8 *out_id, char self_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *udef = e->unit_def;
    i16 x = e->x;
    i16 y = e->y;
    u8 side;
    SpriteDesc spr;
    i16 row_base, row, drow;
    i16 col_start, col_end;
    i8 step_x, step_y;

    if (e->cur_hp < e->max_hp &&
        (e->status_flags & 0x0820U) == 0 &&
        (read_u16_le(udef->extra + 0x10) & 0x0020U) == 0) {
        *out_id = (u8)(self_idx + 1);
        return 1;
    }

    side = e->side;
    if (!get_ent_sprite(e, &spr)) {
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
        col_start = (i16)((((i16)(i8)udef->stats[0x1B] + spr.half_width + x) >> 1) - 1);
        col_end = (i16)(col_start + (((i16)(i8)udef->stats[0x1C] - (i16)(i8)udef->stats[0x1B]) >> 1));
    } else {
        step_x = -1;
        col_start = (i16)(((-spr.half_width - (i16)(i8)udef->stats[0x1B] + x) >> 1) + 1);
        col_end = (i16)(col_start - (((i16)(i8)udef->stats[0x1C] - (i16)(i8)udef->stats[0x1B]) >> 1));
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
        for (drow = 0; drow <= ((i16)(i8)udef->stats[0x1D] >> 1); drow++) {
            step_y = -1;
            while ((step_y < 2 && drow != 0) || (step_y == -1 && drow == 0)) {
                row = (i16)(row_base + drow * (i16)step_y);
                if (row >= 0 && row < 10) {
                    u8 g = g_ent_grid_gnd[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        DisplayEntity *te = &g_entities[g - 1];
                        UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->stats[0x00] == side &&
                            (read_u16_le(tudef->extra + 0x10) & 0x0020U) == 0) {
                            *out_id = g;
                            if (ovr12_target_nonzero(out_id)) {
                                DisplayEntity *te2 = &g_entities[*out_id - 1];
                                if (te2->cur_hp < te2->max_hp &&
                                    (te2->status_flags & 0x0820U) == 0) {
                                    return g;
                                }
                            }
                        }
                    }
                    g = g_ent_grid_air[row][col_start];
                    if (g != 0 && g <= g_entity_count) {
                        DisplayEntity *te = &g_entities[g - 1];
                        UnitDef *tudef = te->unit_def;
                        if (te->cur_hp < te->max_hp &&
                            te->side == side &&
                            tudef->stats[0x00] == side &&
                            (read_u16_le(tudef->extra + 0x10) & 0x0020U) == 0) {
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

u8 ovr12_find_nearest_enemy(void *ent, i16 *dx_s, i16 *dy_s, u16 *dist)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 side = e->side;
    i16 ex = e->x;
    i16 ey = e->y;
    u8 i;

    *dist = 0xFFFFU;
    for (i = 0; i < g_entity_count; i++) {
        DisplayEntity *oe = &g_entities[i];
        if (oe->side != side) {
            i16 ox = oe->x;
            i16 oy = oe->y;
            u16 d = (u16)(abs(ox - ex) + abs(oy - ey));
            if (d < *dist) {
                *dist = d;
                *dx_s = ovr07_sign((i16)(ox - ex));
                *dy_s = ovr07_sign((i16)(oy - ey));
            }
        }
    }
    return (u8)(*dist != 0xFFFFU);
}

void ovr12_reset_ent_anim(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    e->proj_frame = 0xFF;
    e->target_idx = 0xFF;
    e->action_state = 0;
    e->atk_mode = 0;
    e->status_flags &= 0xFFF5U;
    e->spell_id = 0;
    g_ent_step_flag = 0;
}

void ovr12_clear_ent_state(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    e->action_state = 0;
    g_ent_step_flag = 0;
}

void ovr12_end_ent_attack(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    UnitDef *udef = e->unit_def;

    if ((read_u16_le(udef->extra + 0x14) & 4U) == 0) {
        ovr12_reset_ent_anim(ent);
    }
}

/* Prepends active status prefix (charmed, turned, stoned, etc.) to unit name. */
char *ovr12_format_unit_title(void *ent, char *dst)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u16 flags = e->status_flags;
    u8 *unit = e->unit;
    UnitDef *udef = e->unit_def;

    if ((flags & 0x0020U) != 0) {
        return ovr17_vsprintf_ret(dst, "charmed %s", udef->name);
    }
    if ((flags & 0x0004U) != 0) {
        return ovr17_vsprintf_ret(dst, "turned %s", udef->name);
    }
    if ((flags & 0x0800U) != 0) {
        return ovr17_vsprintf_ret(dst, "stoned %s", udef->name);
    }
    if ((read_u16_le(unit + 0x14) & 0x0001U) != 0) {
        return ovr17_vsprintf_ret(dst, "diseased %s", udef->name);
    }
    if ((flags & 0x0200U) != 0) {
        return ovr17_vsprintf_ret(dst, "paralyzed %s", udef->name);
    }
    if ((flags & 0x0080U) != 0) {
        return ovr17_vsprintf_ret(dst, "sleeping %s", udef->name);
    }
    if ((flags & 0x0040U) != 0) {
        return ovr17_vsprintf_ret(dst, "held %s", udef->name);
    }
    return udef->name;
}

/* D&D ability score modifier (-3..+3). */
i8 ovr12_get_stat_mod(u8 reg_idx, u8 stat_id)
{
    u8 val = REG_PTR(reg_idx)[0x29 + stat_id];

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

i8 ovr12_get_unit_weapon_bonus(void *unit)
{
    i8 v = (i8)(((u8 *)unit)[0x36] % 6);

    if (v > 3) {
        v = (i8)(v - 6);
    }
    return v;
}

i8 ovr12_get_weapon_bonus(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *unit = e->unit;
    i8 v = (i8)(unit[0x36] % 6);

    if (v > 3) {
        v = (i8)(v - 6);
    }
    return v;
}

i8 ovr12_get_ac_bonus(void *unit)
{
    i8 v = (i8)((((u8 *)unit)[0x36] / 6) % 6);

    if (v > 4) {
        v = (i8)(v - 6);
    }
    return v;
}

i8 ovr12_get_armor_bonus(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *unit = e->unit;
    i8 v = (i8)((unit[0x36] / 6) % 6);

    if (v > 4) {
        v = (i8)(v - 6);
    }
    return v;
}

u8 ovr12_ent_can_act(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    if ((i8)e->proj_frame == -1) {
        if ((i8)e->action_state < 2 || e->action_state == 4) {
            return 1;
        }
    }
    return 0;
}

u8 ovr12_ent_facing_other(void *other, void *ent)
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
void ovr12_step_projectile(void *ent, void *spec, void *frame)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *sp = (u8 *)spec;
    u8 *fr = (u8 *)frame;
    u8 tgt_idx = e->target_idx;
    DisplayEntity *te = &g_entities[tgt_idx];
    SpriteDesc tspr;
    i16 dx, dy;
    i16 max_x, max_y;

    if (!get_ent_sprite(te, &tspr)) {
        fatal_error(0x12);
        return;
    }

    dx = (i16)(te->screen_x - e->proj_x);
    dy = (i16)((te->screen_y - (i16)e->proj_y) - (tspr.height >> 1));

    if (abs(dx) < 4 && abs(dy) < 4) {
        ovr41_finish_attack(ent, (i16)tgt_idx);
        g_ent_step_flag = 3;
        ovr12_reset_ent_anim(ent);
        return;
    }

    max_y = read_i16_le(sp + 0x11);
    if (dy < -max_y) {
        dy = (i16)(-max_y);
    } else if (dy > max_y) {
        dy = max_y;
    }
    if (fr[5] != 0) {
        e->proj_y = (u8)(e->proj_y + (i8)dy);
    }

    max_x = read_i16_le(sp + 0x0F);
    if (dx > max_x) {
        dx = max_x;
    } else if (dx < -max_x) {
        dx = (i16)(-max_x);
    }

    if ((sp[0x1C] & 4U) == 0 &&
        (te->screen_y - (i16)e->proj_y != (tspr.height >> 1) ||
         (e->proj_facing == 0 && dx < 0) ||
         (e->proj_facing != 0 && dx > 0))) {
        dx = (e->proj_facing == 0) ? max_x : (i16)(-max_x);
    }

    if (fr[5] != 0) {
        e->proj_x = (i16)(e->proj_x + dx);
    }

    dx = (i16)(te->screen_x - e->proj_x);
    dy = (i16)((te->screen_y - (i16)e->proj_y) - (tspr.height >> 1));

    if (abs(dx) < 4 && abs(dy) < 4) {
        ovr41_finish_attack(ent, (i16)tgt_idx);
        g_ent_step_flag = 5;
        ovr12_reset_ent_anim(ent);
    } else if (e->proj_x < -14 || e->proj_x > 224) {
        g_ent_step_flag = 4;
        ovr12_reset_ent_anim(ent);
    } else {
        e->proj_frame++;
        if (e->proj_frame >= sp[0x1B]) {
            if ((i8)sp[0x1A] == -1) {
                ovr12_reset_ent_anim(ent);
                g_ent_step_flag = 6;
            } else {
                e->proj_frame = sp[0x1A];
            }
        }
    }
}

/* Renders overlay status/spell FX sprite on display entity ent_idx. */
void ovr12_draw_ent_fx(u8 ent_idx, RectBuf *clip)
{
    DisplayEntity *e = &g_entities[ent_idx];
    AnimTable *at = e->anim_tbl;
    SpriteDesc base_spr;
    u8 fx_id = e->fx_id;
    u8 *fx_spec;
    u8 *frame_hdr;
    i16 sy;

    if (!get_ent_sprite(e, &base_spr)) {
        return;
    }

    if (at->specs[fx_id] == NULL) {
        at = g_fx_anim_table;
    }
    fx_spec = (u8 *)at->specs[fx_id];
    frame_hdr = (u8 *)ovr17_get_frame(at->frames[fx_id], e->fx_frame);

    if (fx_id == 13) {
        sy = e->screen_y;
    } else if (fx_id == 12) {
        sy = (i16)(e->screen_y - base_spr.height);
    } else {
        sy = (i16)(e->screen_y - (base_spr.height >> 1));
    }

    ovr06_blit(frame_hdr + 6, e->screen_x, sy, clip, 16, (char)e->fx_flip);

    e->fx_frame++;
    if (e->fx_frame >= fx_spec[0x1B]) {
        if ((i8)fx_spec[0x1A] == -1) {
            e->fx_id = 0;
        } else {
            e->fx_frame = fx_spec[0x1A];
        }
    }
    ovr12_refresh_ent_fx(e);
}

/* Restarts persistent status FX loops (web = 13, sleep = 12). */
void ovr12_refresh_ent_fx(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;

    if (e->fx_id == 0) {
        u16 flags = e->status_flags;
        if ((flags & 0x0100U) != 0) {
            e->fx_id = 13;
            e->fx_frame = 5;
        } else if ((flags & 0x0080U) != 0) {
            e->fx_id = 12;
            e->fx_frame = 0;
        }
    }
}

/* Remaps entity IDs in collision grids and target slots after depth move. */
void ovr12_reorder_ent_grid(i16 old_idx, i16 new_idx)
{
    i16 r, c, i;

    if (old_idx < new_idx) {
        for (r = 0; r < 10; r++) {
            for (c = 0; c < 105; c++) {
                u8 v = g_ent_grid_gnd[r][c];
                if ((i16)v > old_idx + 1 && (i16)v <= new_idx + 1) {
                    g_ent_grid_gnd[r][c] = (u8)(v - 1);
                } else if ((i16)v == old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (u8)(new_idx + 1);
                }

                v = g_ent_grid_air[r][c];
                if ((i16)v > old_idx + 1 && (i16)v <= new_idx + 1) {
                    g_ent_grid_air[r][c] = (u8)(v - 1);
                } else if ((i16)v == old_idx + 1) {
                    g_ent_grid_air[r][c] = (u8)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (i16)g_entity_count; i++) {
            DisplayEntity *e = &g_entities[i];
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
                u8 v = g_ent_grid_gnd[r][c];
                if ((i16)v >= new_idx + 1 && (i16)v < old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (u8)(v + 1);
                } else if ((i16)v == old_idx + 1) {
                    g_ent_grid_gnd[r][c] = (u8)(new_idx + 1);
                }

                v = g_ent_grid_air[r][c];
                if ((i16)v >= new_idx + 1 && (i16)v < old_idx + 1) {
                    g_ent_grid_air[r][c] = (u8)(v + 1);
                } else if ((i16)v == old_idx + 1) {
                    g_ent_grid_air[r][c] = (u8)(new_idx + 1);
                }
            }
        }
        for (i = 0; i < (i16)g_entity_count; i++) {
            DisplayEntity *e = &g_entities[i];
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
void ovr12_clear_ent_from_grid(i16 ent_id)
{
    i16 r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            u8 v = g_ent_grid_gnd[r][c];
            if (v <= g_entity_count && (i16)v > ent_id) {
                g_ent_grid_gnd[r][c] = (u8)(v - 1);
            } else if ((i16)v == ent_id) {
                g_ent_grid_gnd[r][c] = 0;
            }

            v = g_ent_grid_air[r][c];
            if (v <= g_entity_count && (i16)v > ent_id) {
                g_ent_grid_air[r][c] = (u8)(v - 1);
            } else if ((i16)v == ent_id) {
                g_ent_grid_air[r][c] = 0;
            }
        }
    }
}

/* Increments all 1-based entity IDs >= min_id in both collision grids. */
void ovr12_shift_ent_grid(i16 min_id)
{
    i16 r, c;

    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            u8 v = g_ent_grid_gnd[r][c];
            if (v <= g_entity_count && (i16)v >= min_id) {
                g_ent_grid_gnd[r][c] = (u8)(v + 1);
            }

            v = g_ent_grid_air[r][c];
            if (v <= g_entity_count && (i16)v >= min_id) {
                g_ent_grid_air[r][c] = (u8)(v + 1);
            }
        }
    }
}

/* Keeps g_entities sorted by ascending Y depth; returns 1 if moved down. */
u8 ovr12_sort_ent_depth(i16 ent_idx)
{
    DisplayEntity tmp;
    i16 target;
    i16 cur_y = g_entities[ent_idx].y;

    if (ent_idx > 0 && g_entities[ent_idx - 1].y > cur_y) {
        target = ent_idx;
        do {
            target--;
        } while (target > 0 && g_entities[target - 1].y > cur_y);

        memcpy(&tmp, &g_entities[ent_idx], sizeof(DisplayEntity));
        memmove(&g_entities[target + 1], &g_entities[target],
                (size_t)(ent_idx - target) * sizeof(DisplayEntity));
        memcpy(&g_entities[target], &tmp, sizeof(DisplayEntity));
        ovr12_reorder_ent_grid(ent_idx, target);
        return 0;
    }

    if (ent_idx + 1 < (i16)g_entity_count &&
        g_entities[ent_idx + 1].y < cur_y) {
        target = (i16)(ent_idx + 1);
        while (target + 1 < (i16)g_entity_count &&
               g_entities[target + 1].y < cur_y) {
            target++;
        }
        memcpy(&tmp, &g_entities[ent_idx], sizeof(DisplayEntity));
        memmove(&g_entities[ent_idx], &g_entities[ent_idx + 1],
                (size_t)(target - ent_idx) * sizeof(DisplayEntity));
        memcpy(&g_entities[target], &tmp, sizeof(DisplayEntity));
        ovr12_reorder_ent_grid(ent_idx, target);
        return 1;
    }

    return 0;
}

/* Marks display entities attached to unit as exiting/re-evaluating. */
void ovr12_notify_unit_moved(void *unit)
{
    i16 i;

    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *e = &g_entities[i];
        if ((void *)e->unit == unit) {
            if (e->flee_state < 2) {
                e->flee_state = 1;
            }
            e->dx = 0;
        }
    }
}

/* Captures viewport backdrop strips, syncs visible entities, and renders them. */
void ovr12_draw_entities(void)
{
    if (g_temp_buf_7e3 != NULL) {
        ovr17_free(g_temp_buf_7e3);
    }
    if (g_temp_buf_7e7 != NULL) {
        ovr17_free(g_temp_buf_7e7);
    }

    g_sub_err = 0x28;
    ovr11_purge_sound((char)(g_suppress_msgs == 0));

    g_temp_buf_7e3 = ovr06_capture_rle(g_view_rect.fb, 12, 7, 222, 77);
    g_temp_buf_7e7 = ovr06_capture_rle(g_view_rect.fb, 12, 78, 222, 150);
    g_sub_err = 0x29;

    if (g_entities_dirty != 0) {
        ovr15_sync_view_entities();
    }
    g_entities_dirty = 0;
    g_combat_msg_fb = g_view_rect.fb;
    g_sub_err = 0x2A;

    ovr49_render_entities();
    if (ovr12_any_anim_active()) {
        g_ent_anim_active = 1;
    }
}

/* Double-buffers one animation tick of the 3D viewport entities to screen. */
void ovr12_step_entities(void)
{
    RectBuf view_clip = { 12, 7, 222, 150, g_screen_fb };

    g_ent_map_dirty = 0;
    if (ovr12_any_anim_active()) {
        g_ent_anim_active = 1;
    }

    if (g_ent_anim_active != 0 && g_map_overlay_mode == 0) {
        g_ent_frame_skip++;
        if (g_ent_frame_skip >= 3) {
            g_fli_buf = ovr17_alloc(0xFA0FUL);
            g_combat_msg_fb = (u8 *)g_fli_buf;
            view_clip.fb = g_combat_msg_fb;

            if (!ovr12_any_anim_active()) {
                g_ent_anim_active = 0;
            }
            ovr49_render_entities();
            g_ent_frame_skip = 0;
            ovr12_draw_sparkle();

            ovr08_show_cursor(&view_clip);
            ovr00_vga_blit_rect(12, 7, 222, 150, g_combat_msg_fb, g_screen_fb);
            plat_video_present_rect(12, 7, 222, 150);
            ovr08_flush_cursor();
            ovr17_free(g_fli_buf);

            if (g_ent_map_dirty != 0) {
                ovr10_refresh_2d_views();
            }
        }
    }
}

/* Maps cleric level (1..36) to turn-undead table column. */
u8 ovr12_cleric_turn_rank(u8 level)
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

u8 ovr12_can_turn_undead_hd(u8 undead_hd, u8 cleric_lv)
{
    if (undead_hd == 0) {
        return 0;
    }
    return (u8)((u16)(ovr12_cleric_turn_rank(cleric_lv) + 2) >= (u16)undead_hd);
}

/* Scans visible entities for a turnable undead opponent. */
u8 ovr12_find_turn_target(void *ent, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *unit = e->unit;
    i16 i;

    if ((e->status_flags & 1U) != 0) {
        return 0;
    }

    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *te = &g_entities[i];
        UnitDef *tudef = te->unit_def;
        if (te->side != e->side &&
            (te->status_flags & 0x0AE4U) == 0 &&
            te->state == 0 &&
            ovr12_can_turn_undead_hd(tudef->extra[0x16], unit[0x0F])) {
            e->status_flags |= 3U;
            *out_id = (u8)(i + 1);
            ovr11_play_sound_pan(0x3B, 0, (u16)ovr11_screen_x_to_pan(&e->x));
            return 1;
        }
    }
    return 0;
}

/* Blits the active selection sparkle frame into g_combat_msg_fb. */
void ovr12_draw_sparkle(void)
{
    if (g_sparkle_suppress != 0 && g_sparkle_frame != 0 && g_sparkle_frame <= 4) {
        ovr06_blit_rle(g_ui_strip_8b75[g_sparkle_frame - 1],
                       (u16)((i32)g_sel_ent_y * 320 + g_sel_ent_x),
                       g_combat_msg_fb);
        g_sparkle_frame++;
        if (g_sparkle_frame > 4) {
            g_sparkle_frame = 0;
        }
    }
}

/* Checks if attacker's magical weapon bonus can damage target monster. */
u8 ovr12_weapon_hits_target(void *atk, void *def)
{
    DisplayEntity *ae = (DisplayEntity *)atk;
    DisplayEntity *de = (DisplayEntity *)def;
    UnitDef *audef = ae->unit_def;
    UnitDef *dudef = de->unit_def;
    i8 bonus;

    if ((read_u16_le(audef->extra + 0x10) & 2U) == 0) {
        return 1;
    }

    bonus = ovr12_get_weapon_bonus(atk);
    if ((read_u16_le(dudef->extra + 0x14) & 0x0040U) != 0 && bonus <= 1) {
        return 0;
    }
    if ((read_u16_le(dudef->extra + 0x12) & 0x0008U) != 0 && bonus <= 0) {
        return 0;
    }
    return 1;
}
