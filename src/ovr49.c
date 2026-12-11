/*
 * OVR_49: Entity AI, collision grid, animation selection & battle renderer
 */
#include <stdio.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((u8 *)g_units + (u32)(u16)(i) * 0x37U)

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static u16 udef_w3c(const UnitDef *d) { return read_u16_le(d->extra + 0x10); }
static u16 udef_w3e(const UnitDef *d) { return read_u16_le(d->extra + 0x12); }
static u16 udef_w40(const UnitDef *d) { return read_u16_le(d->extra + 0x14); }

static u8   ovr49_find_spell_target(void *ent, u8 *out_id);
static u8   ovr49_find_melee_target(void *ent, u8 *out_id);
static void ovr49_think_entity(void *ent, u8 ent_idx);
static u8   ovr49_is_fleeing(void *ent);

static u8 ovr49_find_spell_target(void *ent_p, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    UnitDef *def = e->unit_def;
    AnimTable *tbl = e->anim_tbl;
    u8 *spec;
    u8 side;
    i16 row, x_start, x_end, dy, r;
    i8 step_x, sgn_y;
    u8 tid;

    if (def->stats[0x1F] == 0) {
        *out_id = 0;
        return 0;
    }
    side = e->side;
    spec = (u8 *)tbl->specs[e->frame_idx];
    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e->facing == 0) {
        step_x = 1;
        x_start = (i16)((((i16)(i8)def->stats[0x1E] + read_i16_le(spec + 0x17) + e->x) >> 1) - 1);
        x_end = (i16)(x_start + (((i16)(i8)def->stats[0x1F] - (i16)(i8)def->stats[0x1E]) >> 1));
    } else {
        step_x = -1;
        x_start = (i16)((((-read_i16_le(spec + 0x17) - (i16)(i8)def->stats[0x1E]) + e->x) >> 1) + 1);
        x_end = (i16)(x_start - (((i16)(i8)def->stats[0x1F] - (i16)(i8)def->stats[0x1E]) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = (i16)(x_start + (i16)step_x)) {
        for (dy = 0; dy <= ((i16)(i8)def->stats[0x20] >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = (i16)(row + dy * (i16)sgn_y);
                if (r >= 0 && r < 10) {
                    tid = g_ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        g_entities[tid - 1].side != side &&
                        g_entities[tid - 1].state == 0) {
                        *out_id = tid;
                        if (ovr12_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = g_ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        g_entities[tid - 1].side != side &&
                        g_entities[tid - 1].state == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = (i8)(sgn_y + 2);
            }
        }
    }
    *out_id = 0;
    return 0;
}

static u8 ovr49_find_melee_target(void *ent_p, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    UnitDef *def = e->unit_def;
    AnimTable *tbl = e->anim_tbl;
    u8 *spec;
    u8 side;
    i16 row, x_start, x_end, dy, r;
    i8 step_x, sgn_y;
    u8 tid;

    if (def->stats[0x1C] == 0) {
        *out_id = 0;
        return 0;
    }
    side = e->side;
    spec = (u8 *)tbl->specs[e->frame_idx];
    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e->facing == 0) {
        step_x = 1;
        x_start = (i16)((((i16)(i8)def->stats[0x1B] + read_i16_le(spec + 0x17) + e->x) >> 1) - 1);
        x_end = (i16)(x_start + (((i16)(i8)def->stats[0x1C] - (i16)(i8)def->stats[0x1B]) >> 1));
    } else {
        step_x = -1;
        x_start = (i16)((((-read_i16_le(spec + 0x17) - (i16)(i8)def->stats[0x1B]) + e->x) >> 1) + 1);
        x_end = (i16)(x_start - (((i16)(i8)def->stats[0x1C] - (i16)(i8)def->stats[0x1B]) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = (i16)(x_start + (i16)step_x)) {
        for (dy = 0; dy <= ((i16)(i8)def->stats[0x1D] >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = (i16)(row + dy * (i16)sgn_y);
                if (r >= 0 && r < 10) {
                    tid = g_ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        g_entities[tid - 1].side != side &&
                        g_entities[tid - 1].state == 0) {
                        *out_id = tid;
                        if (ovr12_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = g_ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= g_entity_count &&
                        g_entities[tid - 1].side != side &&
                        g_entities[tid - 1].state == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = (i8)(sgn_y + 2);
            }
        }
    }
    *out_id = 0;
    return 0;
}

u8 ovr49_ent_collides(void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    AnimTable *tbl = e->anim_tbl;
    u8 *spec = (u8 *)tbl->specs[e->frame_idx];
    i16 row, x1, x2;

    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (i16)((e->x - read_i16_le(spec + 0x17)) >> 1);
    x2 = (i16)((e->x + read_i16_le(spec + 0x17)) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    if (x2 < x1) {
        fatal_error(0x1E);
    }

    if (e->is_flying == 0) {
        for (; x1 <= x2; x1++) {
            if (g_ent_grid_gnd[row][x1] != 0 || g_ent_grid_gnd[row + 1][x1] != 0) {
                return 1;
            }
        }
    } else {
        for (; x1 <= x2; x1++) {
            if (g_ent_grid_air[row][x1] != 0 ||
                g_ent_grid_air[row + 1][x1] != 0 ||
                g_ent_grid_air[row + 2][x1] != 0) {
                return 1;
            }
        }
    }
    return 0;
}

u8 ovr49_col_blocked(i16 col)
{
    if (col < 0 || col > 0xD2) {
        return 0;
    }
    return (g_terrain_land[col] == 0) ? 1 : 0;
}

static void ovr49_think_entity(void *ent_p, u8 ent_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    UnitDef *def = e->unit_def;
    u8 tid;
    i16 dx_s, dy_s;
    u16 dist;
    char title[80];
    char msg[80];

    if (e->state != 0 || (i8)e->proj_frame != -1) {
        return;
    }

    /* Paralyze recovery */
    if ((e->status_flags & 0x0200U) != 0 && ovr17_rand_range(0x0C) == 0) {
        e->status_flags &= 0xFDFFU;
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s is no longer paralyzed.",
                ovr15_capitalize_temp(ovr12_format_unit_title(e, title))),
            g_combat_msg_fb);
        ovr41_inc_unit_count(e);
        ovr14_refresh_bottom_bar();
    }

    /* Web recovery */
    if ((e->status_flags & 0x0100U) != 0 &&
        (ovr17_rand_range(0x40) == 0 ||
         ((udef_w40(def) & 0x2000U) != 0 && ovr17_rand_range(0x20) == 0))) {
        e->status_flags &= 0xFEFFU;
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s breaks free of the web.",
                ovr15_capitalize_temp(ovr12_format_unit_title(e, title))),
            g_combat_msg_fb);
        e->fx_id = 0;
        ovr12_refresh_ent_fx(e);
        ovr14_refresh_bottom_bar();
    }

    if ((e->status_flags & 0x0BC0U) != 0) {
        e->dx = 0;
        e->dy = 0;
        e->action_state = 0;
        return;
    }

    if (e->dy >= 0 && e->y >= 0x15 && !ovr49_is_fleeing(e)) {
        e->dy = -1;
        if (e->dx == 0) {
            e->dx = (i8)((i16)ovr17_rand_range(3) - 1);
        }
        return;
    }

    if (ovr49_is_fleeing(e)) {
        if (e->flee_state != 2 &&
            ((e->dy == 0 && e->dx == 0 && ovr17_rand_range(4) == 0) ||
             (e->dy < 0 || e->flee_state != 1 || ovr17_rand_range(8) == 0))) {
            e->flee_state = 1;
            e->dy = (i8)ovr17_rand_range(2);
            e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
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
    if (e->is_flying != 0 && ovr12_ent_can_act(e)) {
        if ((udef_w3c(def) & 0x0400U) != 0 && e->y <= 0x14 &&
            ovr49_find_spell_target(e, &tid) &&
            g_entities[tid - 1].y <= 0x14 &&
            ovr27_should_cast_spell(e, (i16)(tid - 1))) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 1;
        } else if (e->y <= 0x14 &&
                   ovr27_roll_cast_stat(e, 3) &&
                   ovr49_find_melee_target(e, &tid) &&
                   g_entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 0;
        } else if ((udef_w3e(def) & 0x0200U) != 0 && e->y <= 0x14 &&
                   ovr12_find_attack_target(e, &tid) &&
                   g_entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 4;
        } else if ((udef_w40(def) & 1U) != 0 && e->y <= 0x14 &&
                   ovr12_find_attack_target(e, &tid) &&
                   g_entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 5;
        } else if (((e->dx > 0 && e->x > 0xAA) ||
                    (e->dx < 0 && e->x < 0x34)) &&
                   ovr17_rand_range(8) == 0) {
            if (!ovr12_find_nearest_enemy(e, &dx_s, &dy_s, &dist)) {
                e->dy = 0;
            } else {
                e->dy = (i8)dy_s;
            }
            e->dx = (i8)(-e->dx);
            g_entities[ent_idx].action_state = 1;
            e->frame_num = 0;
        }
        return;
    }

    /* Ground entity AI */
    if (e->is_flying == 0 && ovr12_ent_can_act(e) && e->flee_state == 0 && (i8)e->proj_frame == -1) {
        if ((udef_w3c(def) & 1U) != 0 && ovr27_roll_cast_stat(e, 2) &&
            ovr12_find_turn_target(e, &tid)) {
            e->action_state = 3;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 6;
        } else if ((udef_w3c(def) & 1U) != 0 && e->unit[0x0F] >= 2 &&
                   ovr27_roll_cast_stat(e, 2) &&
                   ovr12_find_heal_target(e, &tid, (char)ent_idx)) {
            e->action_state = 3;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->status_flags |= 0x0018U;
            e->atk_mode = 0;
        } else if ((udef_w3c(def) & 0x0400U) != 0 && e->y <= 0x14 &&
                   ovr49_find_spell_target(e, &tid) &&
                   g_entities[tid - 1].y <= 0x14 &&
                   ovr27_should_cast_spell(e, (i16)(tid - 1))) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 1;
        } else if (e->y <= 0x14 && ovr27_roll_cast_stat(e, 3)) {
            if (ovr49_find_melee_target(e, &tid) &&
                g_entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 0;
            } else if ((udef_w3e(def) & 1U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       g_entities[tid - 1].y <= 0x14 &&
                       ((udef_w40(def) & 0x0400U) == 0 || ovr17_rand_range(0x14) == 0) &&
                       ovr12_weapon_hits_target(e, &g_entities[tid - 1])) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 2;
            } else if ((udef_w3e(def) & 0x0200U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       ((udef_w40(def) & 0x0400U) == 0 || ovr17_rand_range(0x14) == 0) &&
                       g_entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 4;
            } else if ((udef_w40(def) & 1U) != 0 &&
                       ovr12_find_attack_target(e, &tid) &&
                       g_entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 5;
            }
        } else if (e->y <= 0x14 && ovr17_rand_range(0x20) == 0 &&
                   (udef_w3c(def) & 0x4000U) != 0 && e->action_state != 4 &&
                   e->unit[0x18] != 0) {
            e->action_state = 4;
            e->frame_num = 0;
            ovr11_play_sound_pan(0x32, 0, (u16)ovr11_screen_x_to_pan(&e->x));
        } else if (e->y <= 0x14 && ovr17_rand_range(8) == 0 &&
                   (udef_w3e(def) & 0x0040U) != 0 && e->action_state != 5 &&
                   ovr49_find_spell_target(e, &tid) &&
                   (udef_w3e(g_entities[tid - 1].unit_def) & 0x0080U) != 0) {
            ovr11_play_sound_pan(0x1E, 0, (u16)ovr11_screen_x_to_pan(&g_entities[ent_idx].x));
            e->target_idx = (u8)(tid - 1U);
            e->action_state = 5;
            e->frame_num = 0;
        } else if (e->y <= 0x14 && (udef_w3e(def) & 0x0100U) != 0 &&
                   e->action_state != 6 &&
                   ovr49_find_spell_target(e, &tid) &&
                   ovr12_ent_facing_other(e, &g_entities[tid - 1]) &&
                   (g_entities[tid - 1].status_flags & 0x0800U) == 0 &&
                   (udef_w3c(g_entities[tid - 1].unit_def) & 4U) != 0) {
            ovr11_play_sound_pan(0x1F, 0, (u16)ovr11_screen_x_to_pan(&g_entities[ent_idx].x));
            e->target_idx = (u8)(tid - 1U);
            e->action_state = 6;
            e->frame_num = 0;
            e->atk_mode = 3;
        } else if ((udef_w40(def) & 0x0200U) != 0 &&
                   (u16)e->max_hp >= (u16)e->cur_hp + 3U &&
                   ovr17_rand_range(0x40) == 0) {
            e->cur_hp = (u8)(e->cur_hp + 3U);
            ovr11_play_sound_pan(0x4A, 0, (u16)ovr11_screen_x_to_pan(&e->x));
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg,
                    "%s regenerates 3 hitpoints to a total of %d hitpoints.",
                    ovr15_capitalize_temp(ovr12_format_unit_title(e, title)),
                    (int)e->cur_hp),
                g_combat_msg_fb);
        } else if (((e->dx == 0 && e->dy == 0) ||
                    ovr17_rand_range(8) == 0) &&
                   e->action_state != 4) {
            if (ovr17_rand_range(0x0C) == 0) {
                if (e->dx == 0 && e->dy == 0) {
                    e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                    e->dy = (i8)((i16)ovr17_rand_range(3) - 1);
                } else {
                    e->dx = 0;
                    e->dy = 0;
                }
            } else {
                if (!ovr12_find_nearest_enemy(e, &dx_s, &dy_s, &dist)) {
                    if (ovr17_rand_range(8) == 0) {
                        if (e->dx == 0) {
                            e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                        } else {
                            e->dx = 0;
                        }
                    }
                    e->dy = 0;
                } else {
                    e->dy = (i8)dy_s;
                    if (dist < 0x6EU && (udef_w40(def) & 0x0010U) != 0) {
                        if (dist < 0x30U) {
                            if ((u16)e->screen_x < 0x14U ||
                                (u16)e->screen_x > 0xBEU) {
                                e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                                e->dy = (i8)((i16)ovr17_rand_range(3) - 1);
                            } else if (dx_s == 0) {
                                e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                            } else {
                                e->dx = (i8)(-dx_s);
                            }
                        } else {
                            e->facing = (dx_s < 0) ? 1 : 0;
                            e->dx = 0;
                            e->dy = 0;
                        }
                    } else if (dist < 6U) {
                        e->facing = (dx_s < 0) ? 1 : 0;
                        e->dx = 0;
                        e->dy = 0;
                    } else if (dx_s == 0) {
                        e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                    } else {
                        e->dx = (i8)dx_s;
                    }
                }
            }
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            } else {
                e->action_state = 0;
            }
        }
    }
}

static u8 ovr49_is_fleeing(void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;

    if (e->flee_state < 2 &&
        ((e->status_flags & 4U) != 0 ||
         e->flee_state == 1 ||
         (e->flee_mode == 2 && g_battle_both_sides != 0))) {
        return 1;
    }
    return 0;
}

void ovr49_mark_ent_grid(u8 ent_id, void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    AnimTable *tbl = e->anim_tbl;
    u8 *spec = (u8 *)tbl->specs[e->frame_idx];
    i16 row, x1, x2;
    u16 len;

    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (i16)((e->x - read_i16_le(spec + 0x17)) >> 1);
    x2 = (i16)((e->x + read_i16_le(spec + 0x17)) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    len = (u16)(x2 - x1 + 1);

    if (e->is_flying == 0) {
        memset(&g_ent_grid_gnd[row][x1], ent_id, len);
        memset(&g_ent_grid_gnd[row + 1][x1], ent_id, len);
    } else {
        memset(&g_ent_grid_air[row][x1], ent_id, len);
        memset(&g_ent_grid_air[row + 1][x1], ent_id, len);
        memset(&g_ent_grid_air[row + 2][x1], ent_id, len);
    }
}

/* Selects facing & animation slot for entity, and advances/loops frame counter. */
u8 ovr49_update_ent_screen(void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    AnimTable *tbl = e->anim_tbl;
    u8 *spec;
    i16 slope, base_dir;
    u8 flip = e->facing;
    u8 anim = 0;

    slope = g_terrain_slope[ovr12_clamp_ent_x(e->x)];

    if (e->state == 1) {
        if ((udef_w40(e->unit_def) & 2U) != 0) {
            anim = 0x12;
        } else if (e->is_flying == 0) {
            if (e->dx > 0) {
                if (e->dy < 0) base_dir = 0;
                else if (e->dy == 0) base_dir = 1;
                else base_dir = 2;
            } else {
                if (e->dy < 0) base_dir = 5;
                else if (e->dy == 0) base_dir = 4;
                else base_dir = 3;
            }
            switch (((i16)e->action_timer + base_dir) % 6) {
            case 0: flip = 0; anim = 2; break;
            case 1: flip = 0; anim = 0; break;
            case 2: flip = 0; anim = 1; break;
            case 3: flip = 1; anim = 1; break;
            case 4: flip = 1; anim = 0; break;
            case 5: flip = 1; anim = 2; break;
            }
        } else {
            switch (e->action_timer & 3U) {
            case 0: flip = 0; anim = 4; break;
            case 1: flip = 1; anim = 5; break;
            case 2: flip = 1; anim = 4; break;
            case 3: flip = 0; anim = 5; break;
            }
        }
    } else if (e->state == 2) {
        if (tbl->frames[0x12] != NULL) {
            anim = 0x12;
        } else if (e->is_flying == 0) {
            anim = 0;
        } else {
            anim = 4;
        }
    } else {
        if (e->dx > 0) {
            flip = 0;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if (slope > 7) anim = 2;
            else if (slope < -7) anim = 1;
            else anim = 0;
        } else if (e->dx < 0) {
            flip = 1;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if (slope > 7) anim = 1;
            else if (slope < -7) anim = 2;
            else anim = 0;
        } else {
            flip = e->facing;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if ((e->status_flags & 0x0100U) == 0) anim = 1;
            else {
                u16 r = ovr17_rand_range(3);
                if (r == 0) anim = 0;
                else if (r == 1) anim = 2;
                else if (r == 2) anim = 1;
            }
        }

        if (e->is_flying != 0) {
            anim = 4;
            if (e->action_state == 2) {
                anim = 0x0F;
            } else if (e->action_state == 1) {
                anim = 5;
            }
            if (tbl->frames[anim] == NULL) {
                anim = 4;
            }
        } else if (e->action_state == 2) {
            if (e->atk_mode == 1 && tbl->frames[7] != NULL) {
                anim = 7;
            } else if (e->atk_mode == 2 && tbl->frames[0x14] != NULL) {
                anim = 0x14;
            } else {
                anim = 3;
            }
        } else if (e->action_state == 3) {
            anim = (tbl->frames[7] != NULL) ? 7 : 3;
        } else if (e->action_state == 1) {
            if (tbl->frames[0x11] != NULL) anim = 0x11;
        } else if (e->action_state == 4) {
            if (tbl->frames[0x13] != NULL) anim = 0x13;
        } else if (e->action_state == 5 || e->action_state == 6) {
            if (tbl->frames[0x15] != NULL) anim = 0x15;
        }
    }

    if (tbl->frames[anim] == NULL) {
        anim = (e->is_flying != 0) ? 4 : 0;
    }

    if (e->is_flying == 0 && anim != 0x12 && e->action_state == 0 &&
        e->dy == 0 && e->dx == 0) {
        e->frame_num = 0;
    }

    e->facing = flip;
    e->frame_idx = anim;
    spec = (u8 *)tbl->specs[anim];

    if ((i8)spec[0x1A] == -1) {
        if ((i16)spec[0x1B] <= (i16)e->frame_num + 1) {
            if ((udef_w40(e->unit_def) & 4U) != 0) {
                if ((i8)e->proj_frame == -1) {
                    g_ent_step_flag = 1;
                    ovr12_end_ent_attack(e);
                } else {
                    e->action_state = 0;
                }
            } else {
                e->action_state = 0;
            }
            if ((i16)spec[0x1B] <= (i16)e->frame_num) {
                e->frame_num = 0;
            }
        }
    } else if ((i16)spec[0x1B] <= (i16)e->frame_num) {
        e->frame_num = (u16)spec[0x1A];
    }

    return anim;
}

void ovr49_render_entities(void)
{
    RectBuf clip = { 0x000C, 0x0007, 0x00DE, 0x0096, g_screen_fb };
    i16 sy, sx, i, uidx;
    i16 old_x, old_y;
    u8 sides_present[2];
    u8 anim_id, fx_anim, tid;
    u8 moved, in_bounds, in_depth;
    u8 has_f, has_e, battle_over, any_recovered;
    u16 frame_idx;
    AnimTable *tbl;
    AnimTable *fx_tbl;
    u8 *spec;
    u8 *frame;
    DisplayEntity *e;

    g_combat_dirty = 0;
    clip.fb = g_combat_msg_fb;

    g_sub_err = 0x2B;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    ovr06_blit_rle(g_temp_buf_7e3, 0x08CCU, g_combat_msg_fb);
    ovr06_blit_rle(g_temp_buf_7e7, 0x618CU, g_combat_msg_fb);

    g_sub_err = 0x2C;
    ovr23_draw_3d_overlays(&clip);

    sides_present[0] = 0;
    sides_present[1] = 0;
    for (i = 0; i < (i16)g_entity_count; i++) {
        sides_present[g_entities[i].side] = 1;
    }
    g_battle_both_sides = (sides_present[0] != 0 && sides_present[1] != 0) ? 1 : 0;

    g_sub_err = 0x2D;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Phase 1: Think, move, collide, and depth-sort entities */
    for (i = 0; i < (i16)g_entity_count; i++) {
        e = &g_entities[i];
        tbl = e->anim_tbl;
        ovr49_mark_ent_grid(0, e);
        ovr49_think_entity(e, (u8)i);

        old_x = e->x;
        old_y = e->y;
        anim_id = ovr49_update_ent_screen(e);
        spec = (u8 *)tbl->specs[anim_id];
        frame = (u8 *)ovr17_get_frame(tbl->frames[anim_id], (u8)e->frame_num);

        if (e->dx > 0) {
            e->x = (i16)(e->x + (i16)(i8)frame[5]);
        } else if (e->dx < 0) {
            e->x = (i16)(e->x - (i16)(i8)frame[5]);
        }

        moved = 1;
        if (e->dy > 0) {
            e->y = (i16)(e->y + read_i16_le(spec + 0x11));
        } else if (e->dy < 0) {
            e->y = (i16)(e->y - read_i16_le(spec + 0x11));
        } else {
            moved = 0;
        }

        if (e->y > 0x14) {
            if (e->dy > 0) {
                e->y = (i16)(e->y + read_i16_le(spec + 0x11));
            } else if (e->dy < 0) {
                e->y = (i16)(e->y - read_i16_le(spec + 0x11));
            }
        }

        if (e->x < 0 || e->x > 0xD2 ||
            e->y < 0 ||
            (e->is_flying == 0 && ovr49_col_blocked(e->x))) {
            in_bounds = 0;
        } else {
            in_bounds = 1;
        }
        in_depth = (in_bounds != 0 && e->y <= 0x14) ? 1 : 0;

        if (e->is_flying == 0) {
            sy = (i16)((i16)g_terrain_y[ovr12_clamp_ent_x(e->x)] + e->y + 3);
        } else {
            sy = (i16)((i16)g_terrain_y[ovr12_clamp_ent_x(e->x)] + e->y - 0x16);
        }
        e->screen_y = sy;

        if (e->action_state == 5 && (i8)e->target_idx != -1) {
            ovr41_position_lunge(i);
        }

        if (ovr49_is_fleeing(e) && e->y >= 0 &&
            (e->x < 0 || e->x >= 0xD3 ||
             (u16)(e->screen_y - read_i16_le(frame + 9)) >= 0x96U)) {
            e->flee_state = 2;
        } else if (e->is_flying == 0 && ovr49_col_blocked(e->x)) {
            e->x = old_x;
            e->y = old_y;
            if (e->dx == 0) {
                e->dx = (i8)((i16)ovr17_rand_range(3) - 1);
            } else {
                e->dx = (i8)(-e->dx);
            }
            if (!ovr49_is_fleeing(e)) {
                e->dy = (i8)((i16)ovr17_rand_range(3) - 1);
            } else {
                e->dy = (i8)ovr17_rand_range(2);
            }
            if (e->dx == 0) {
                e->dy = 0;
            }
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            }
            moved = 0;
            e->frame_num = 0;
            ovr49_update_ent_screen(e);
        } else if (!in_bounds ||
                   (!in_depth && e->dy >= 0 && !ovr49_is_fleeing(e))) {
            if (e->flee_state != 2) {
                e->x = old_x;
                e->y = old_y;
                if ((e->status_flags & 0x0BC0U) == 0) {
                    if (e->dx == 0) {
                        e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
                    } else {
                        e->dx = (i8)(-e->dx);
                    }
                    e->dy = (i8)((i16)ovr17_rand_range(3) - 1);
                }
                if ((e->dx > 0 && e->facing != 0) ||
                    (e->dx < 0 && e->facing == 0)) {
                    e->action_state = 1;
                }
                moved = 0;
                e->frame_num = 0;
                ovr49_update_ent_screen(e);
            }
        } else if (ovr49_ent_collides(e)) {
            e->x = old_x;
            e->y = old_y;
            if (e->is_flying != 0 && e->dx == 0) {
                e->dx = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
            } else if (e->is_flying == 0) {
                e->dx = 0;
            } else {
                e->dx = (i8)(-e->dx);
            }
            e->dy = 0;
            e->frame_num = 0;
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            }
            moved = 0;
            ovr49_update_ent_screen(e);
        }

        ovr49_mark_ent_grid((u8)(i + 1), e);
        if (moved != 0 && ovr12_sort_ent_depth(i)) {
            i--;
        }
    }

    g_sub_err = 0x2E;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    /* Phase 2: Render entities, trigger attack/spell frames, step projectiles */
    for (i = 0; i < (i16)g_entity_count; i++) {
        e = &g_entities[i];
        tbl = e->anim_tbl;
        frame_idx = e->frame_num;
        anim_id = e->frame_idx;
        spec = (u8 *)tbl->specs[anim_id];

        g_sub_err = 0x37;
        if (g_debug_flag != 0) {
            printf("%d \r", (int)g_sub_err);
        }
        frame = (u8 *)ovr17_get_frame(tbl->frames[anim_id], (u8)frame_idx);

        g_sub_err = 0x38;
        if (g_debug_flag != 0) {
            printf("%d \r", (int)g_sub_err);
        }

        sx = (i16)(e->x + 0x0C);
        if (e->is_flying == 0) {
            sy = (i16)((i16)g_terrain_y[ovr12_clamp_ent_x(e->x)] + e->y + 3);
        } else {
            sy = (i16)((i16)g_terrain_y[ovr12_clamp_ent_x(e->x)] + e->y +
                       (i16)(i8)e->unit_def->extra[0x26] - 0x16);
        }
        e->screen_x = sx;
        e->screen_y = sy;

        if ((e->status_flags & 0x0800U) != 0) {
            ovr06_blit_tinted(frame + 6, sx, sy, &clip, 0x10, (char)e->facing, 0xFF, 0, 0);
        } else if (e->state == 0) {
            g_sub_err = 0x32;
            ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
            g_sub_err = 0x33;
            if ((e->status_flags & 100U) != 0) {
                u8 st = e->action_timer;
                e->action_timer--;
                ovr06_blit(g_ui_strip_8b65[st & 3U], sx, (i16)(sy - read_i16_le(spec + 0x0D)),
                           &clip, 0x10, 0);
            }
        } else if (e->state == 1) {
            if ((udef_w40(e->unit_def) & 2U) == 0) {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                ovr06_blit(g_ui_strip_8b65[e->action_timer & 3U], sx,
                           (i16)(sy - read_i16_le(spec + 0x0D)),
                           &clip, 0x10, 0);
                if (e->action_timer == 0) {
                    e->state = 0;
                } else {
                    e->action_timer--;
                }
            } else {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                if ((i16)spec[0x1B] <= (i16)e->frame_num + 1) {
                    e->state = 0;
                }
            }
        } else if (e->state == 2) {
            if (anim_id == 0x12U) {
                ovr06_blit(frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                if ((i16)spec[0x1B] <= (i16)e->frame_num + 1) {
                    e->flee_state = 2;
                    ovr41_blast_spore_aoe(i);
                }
            } else {
                ovr06_blit_tinted(frame + 6, sx, sy, &clip, 0x10, (char)e->facing,
                                  1, (u8)(e->action_timer * 25U), (u8)ovr17_rand_range(0x100));
                if (e->action_timer == 0) {
                    e->flee_state = 2;
                    ovr41_blast_spore_aoe(i);
                } else {
                    e->action_timer--;
                }
            }
        }

        if (e->fx_id != 0) {
            ovr12_draw_ent_fx((u8)i, &clip);
        }

        if ((e->status_flags & 8U) != 0 && (u16)spec[0x19] == e->frame_num) {
            ovr41_finish_attack(e, (i16)e->target_idx);
        } else if ((u16)spec[0x19] == e->frame_num &&
                   e->state == 0 && (i8)e->proj_frame == -1) {
            if (e->atk_mode == 0) {
                if (!ovr49_find_melee_target(e, &tid)) {
                    if (e->frame_idx == 3 || e->frame_idx == 0x0F) {
                        ovr11_play_sound_pan(0x33, 0, (u16)ovr11_screen_x_to_pan(&e->x));
                    }
                    g_ent_step_flag = 9;
                    ovr12_end_ent_attack(e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            } else if (e->atk_mode == 1) {
                if (!ovr49_find_spell_target(e, &tid) ||
                    !ovr27_can_cast_at(e, (i16)(tid - 1))) {
                    g_ent_step_flag = 10;
                    ovr12_end_ent_attack(e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            } else if (e->atk_mode == 2 || e->atk_mode == 4 || e->atk_mode == 5) {
                if (!ovr12_find_attack_target(e, &tid)) {
                    g_ent_step_flag = 11;
                    ovr12_end_ent_attack(e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            }

            tid = (u8)((i8)e->target_idx + 1);
            if (tid == 0 || g_entities[tid - 1].state != 0 ||
                (e->atk_mode != 6 &&
                 (e->y > 0x14 || g_entities[tid - 1].y > 0x14))) {
                g_ent_step_flag = 12;
                ovr12_end_ent_attack(e);
            } else if (e->atk_mode == 1) {
                if (!ovr27_begin_spell_cast(i)) {
                    g_ent_step_flag = 15;
                    ovr12_end_ent_attack(e);
                }
            } else if ((e->atk_mode == 2 || e->atk_mode == 4) && (i8)e->proj_frame == -1) {
                ovr11_play_sound_pan(spec[0x1D], 0, (u16)ovr11_screen_x_to_pan(&e->x));
                e->proj_frame = 0;
                e->spell_id = 0;
                e->proj_y = (u8)((i8)spec[0x15] + (i8)sy);
                if (e->facing == 0) {
                    e->proj_x = (i16)(sx + read_i16_le(spec + 0x13));
                } else {
                    e->proj_x = (i16)(sx - read_i16_le(spec + 0x13));
                }
                e->proj_facing = e->facing;
            } else if (e->atk_mode == 0 && (udef_w3c(e->unit_def) & 8U) == 0) {
                ovr11_play_sound_pan(spec[0x1D], 0, (u16)ovr11_screen_x_to_pan(&e->x));
                ovr41_finish_attack(e, (i16)e->target_idx);
            } else if (e->atk_mode == 3) {
                DisplayEntity *te = &g_entities[tid - 1];
                if (ovr12_ent_facing_other(e, te) && (te->status_flags & 0x0800U) == 0) {
                    if ((read_u16_le(te->unit + 0x14) & 2U) == 0 ||
                        ovr17_rand_range(2) != 0 ||
                        (e->status_flags & 0x0800U) == 0) {
                        ovr41_dec_if_active(te);
                        te->status_flags |= 0x0800U;
                        ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&te->x));
                    } else {
                        ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&e->x));
                        ovr41_dec_if_active(te);
                        e->status_flags |= 0x0800U;
                    }
                }
                g_ent_step_flag = 13;
                ovr12_end_ent_attack(e);
            } else if (e->atk_mode == 5) {
                ovr11_play_sound_pan(spec[0x1D], 0, (u16)ovr11_screen_x_to_pan(&e->x));
                e->proj_frame = 0xF5;
                e->spell_id = 1;
            } else if (e->atk_mode == 6) {
                ovr11_play_sound_pan(spec[0x1D], 0, (u16)ovr11_screen_x_to_pan(&e->x));
                ovr41_finish_attack(e, (i16)e->target_idx);
            } else {
                g_ent_step_flag = 14;
                ovr12_end_ent_attack(e);
            }
        }

        g_sub_err = 0x39;
        if (g_debug_flag != 0) {
            printf("%d \r", (int)g_sub_err);
        }

        e->frame_num++;

        if ((i8)e->proj_frame != -1) {
            if ((i8)e->target_idx == -1) {
                ovr12_reset_ent_anim(e);
                g_ent_step_flag = 7;
            } else if (e->spell_id == 0 || g_spells[e->spell_id - 1].props[3] != 0) {
                frame_idx = e->proj_frame;
                fx_tbl = tbl;
                fx_anim = (e->spell_id == 0) ? 6 : g_spells[e->spell_id - 1].props[3];
                if (tbl->specs[fx_anim] == NULL) {
                    fx_tbl = g_fx_anim_table;
                }
                spec = (u8 *)fx_tbl->specs[fx_anim];
                if (spec == NULL) {
                    fatal_error(0x0F);
                    return;
                }
                frame = (u8 *)ovr17_get_frame(fx_tbl->frames[fx_anim], (u8)frame_idx);
                g_sub_err = 0x30;
                ovr06_blit(frame + 6, e->proj_x, (i16)e->proj_y, &clip, 0x10, (char)e->proj_facing);
                g_sub_err = 0x31;
                if ((spec[0x1C] & 2U) == 0) {
                    if (e->proj_facing == 0) {
                        e->proj_x = (i16)(e->proj_x + (i16)(i8)frame[5]);
                    } else {
                        e->proj_x = (i16)(e->proj_x - (i16)(i8)frame[5]);
                    }
                    frame_idx++;
                    if ((u16)spec[0x19] + 1U == frame_idx) {
                        ovr41_resolve_attack(e, (i16)e->target_idx);
                    }
                    if ((i16)frame_idx < (i16)spec[0x1B]) {
                        e->proj_frame = (u8)frame_idx;
                    } else {
                        g_ent_step_flag = 8;
                        ovr12_reset_ent_anim(e);
                    }
                } else {
                    ovr12_step_projectile(e, spec, frame);
                }
            } else {
                ovr27_step_spell_beam(i, &clip);
            }
        }
    }

    g_sub_err = 0x3A;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }
    ovr10_draw_front_walls(&clip);

    g_sub_err = 0x2F;
    if (g_debug_flag != 0) {
        printf("%d \r", (int)g_sub_err);
    }

    if (g_combat_dirty != 0) {
        ovr14_on_entity_stoned();
        g_combat_dirty = 0;
    }

    has_f = 0;
    has_e = 0;
    for (i = (i16)((i16)g_entity_count - 1); i >= 0; i--) {
        e = &g_entities[i];
        if ((e->status_flags & 0x0AE4U) == 0 && e->flee_state != 2) {
            if (e->side == 0) has_f = 1;
            else has_e = 1;
            if (has_f && has_e) break;
        }
    }
    battle_over = (!has_f || !has_e) ? 1 : 0;

    any_recovered = 0;
    for (i = (i16)((i16)g_entity_count - 1); i >= 0; i--) {
        e = &g_entities[i];
        if (e->flee_state == 2) {
            ovr41_remove_entity(i, 0);
            g_combat_dirty = 1;
        } else if (battle_over && (e->status_flags & 0x0AE4U) != 0) {
            any_recovered = 1;
            e->fx_id = 0;
            if ((e->status_flags & 0x0800U) == 0 &&
                (e->unit_def->stats[0] == 0 || has_e != 0) &&
                (e->unit_def->stats[0] != 0 || has_f != 0)) {
                e->status_flags &= 0xF51BU;
                e->side = e->unit_def->stats[0];
                ovr41_inc_unit_count(e);
            } else {
                e->status_flags &= 0xF51BU;
                e->cur_hp = 0;
                e->action_timer = 10;
                e->state = 2;
                e->frame_num = 0;
            }
            g_combat_dirty = 1;
        }
    }

    if (g_combat_dirty != 0) {
        ovr14_on_entity_stoned();
        g_combat_dirty = 0;
    }
    if (any_recovered != 0) {
        ovr11_play_sound_pan(0x3B, 0, 0x80);
    }

    /* Clean up depleted in-view units that have no remaining display entities */
    for (uidx = (i16)((i16)g_unit_count - 1); uidx >= 0; uidx--) {
        u8 *u = UNIT_PTR(uidx);
        if (u[0x0E] == 0 && ovr23_tile_in_view(read_i16_le(u + 0), read_i16_le(u + 2))) {
            for (i = (i16)((i16)g_entity_count - 1); i >= 0; i--) {
                if (g_entities[i].unit_idx == uidx) {
                    break;
                }
            }
            if (i < 0) {
                ovr15_remove_unit((u16)uidx);
                g_ent_map_dirty = 1;
            }
        }
    }
    ovr41_debug_draw_grids();
}
