/*
 * OVR_15: Unit animation table slicer/loader, unit/display-entity lifecycle,
 *         spatial occupancy grid, selection cycling & AD&D HP/XP rules.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

#define UNIT_PTR(i) ((u8 *)g_units + (u32)(i) * 0x37U)

typedef struct PackFrameNode {
    u8 *buf;
    struct PackFrameNode *next;
} PackFrameNode;

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_i16_le(u8 *p, i16 v)
{
    write_u16_le(p, (u16)v);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

/* Slice animation sprite frames from LBM pixels according to AnimSpec array */
AnimTable *ovr15_slice_anim_table(u8 *pixels, AnimSpec *specs, u16 count)
{
    AnimTable *tbl;
    PackFrameNode **link_ptr;
    PackFrameNode *node;
    u8 *frame_buf;
    u16 scan_x;
    u16 mark_x2 = 0;
    u16 mark_x1 = 0;
    u16 frame_i;
    u8 *first_step_ptr;
    u16 y2;
    i16 x2;
    i16 y1;
    u16 x1;
    u16 spec_i;
    i16 height;
    u32 row_off;
    u16 found;
    u8 *sp;

    if (g_anim_table_count < 0x4F) {
        tbl = &g_anim_tables[g_anim_table_count];
        g_anim_table_count++;
    } else {
        fatal_error(0x36);
        return NULL;
    }

    memset(tbl, 0, sizeof(AnimTable));

    for (spec_i = 0; spec_i < count; spec_i++) {
        sp = (u8 *)&specs[spec_i];
        if (sp[0x1B] == 0) {
            break;
        }
        link_ptr = (PackFrameNode **)&tbl->frames[sp[0]];
        tbl->specs[sp[0]] = &specs[spec_i];

        x1 = read_u16_le(sp + 1);
        y1 = read_i16_le(sp + 3);
        x2 = read_i16_le(sp + 5);
        y2 = read_u16_le(sp + 7);
        height = (i16)((i16)y2 - y1);
        if (height < 0) {
            fatal_error(0x33);
        }

        first_step_ptr = NULL;
        for (frame_i = 0; frame_i < (u16)sp[0x1B]; frame_i++) {
            frame_buf = ovr06_compress_rect(pixels, (i16)x1, y1, x2, (i16)y2, 0x15);
            frame_buf[6] = 2;
            write_u16_le(frame_buf + 7, read_u16_le(sp + 0x0B));
            write_u16_le(frame_buf + 9, read_u16_le(sp + 0x0D));

            node = (PackFrameNode *)ovr17_alloc((u32)sizeof(PackFrameNode));
            node->buf = frame_buf;
            node->next = NULL;
            *link_ptr = node;
            link_ptr = &node->next;

            if ((sp[0x1C] & 1U) == 0) {
                frame_buf[5] = sp[0x0F];
            } else {
                row_off = (u32)y2 * 320U + 320U;
                if (frame_i == 0) {
                    found = 0;
                    scan_x = x1;
                    while (found < 2) {
                        if ((u32)scan_x > (u32)(u16)x2 + row_off) {
                            fatal_error(9);
                        }
                        if (pixels[row_off + scan_x] == 0xFE) {
                            if (found == 0) {
                                mark_x1 = scan_x;
                            } else {
                                mark_x2 = scan_x;
                            }
                            found++;
                        }
                        scan_x++;
                    }
                    first_step_ptr = frame_buf + 5;
                } else {
                    scan_x = x1;
                    while (pixels[row_off + scan_x] != 0xFE) {
                        if ((u32)scan_x > (u32)(u16)x2 + row_off) {
                            fatal_error(9);
                        }
                        scan_x++;
                    }
                    frame_buf[5] = (u8)(mark_x2 - scan_x);
                    mark_x2 = scan_x;
                }
            }

            frame_buf[0] = 4;
            write_u32_le(frame_buf + 1, 0UL);

            y1 = (i16)(y1 + (i16)sp[10]);
            y2 = (u16)(y2 + (u16)sp[10]);
            if (y2 > 199U) {
                y1 = (i16)(read_i16_le(sp + 3) % (i16)sp[10]);
                y2 = (u16)(y1 + height);
                x1 = (u16)(x1 + (u16)sp[9]);
                x2 = (i16)(x2 + (i16)sp[9]);
                mark_x1 = (u16)(mark_x1 + (u16)sp[9]);
                mark_x2 = (u16)(mark_x2 + (u16)sp[9]);
            }
        }

        if (first_step_ptr != NULL) {
            *first_step_ptr = (u8)(mark_x2 - mark_x1);
        }
    }

    return tbl;
}

/* Load or pack one AnimTable from LBM resource or STRONG.DAT */
AnimTable *ovr15_load_anim_table(i16 lbm_id, AnimSpec *specs, u8 count, char pack_mode)
{
    LbmImage *lbm;
    AnimTable *tbl;

    if (!pack_mode) {
        return ovr20_build_anim_table(specs, count);
    }
    lbm = ovr03_load_lbm(lbm_id, 0, 0);
    ovr00_replace_color(lbm->pixels, 0xFF, 0);
    tbl = ovr15_slice_anim_table(lbm->pixels, specs, (u16)count);
    ovr17_free(lbm->alloc);
    ovr17_free(lbm);
    ovr15_pack_anim_table(tbl, specs, (i16)count);
    return tbl;
}

/* Allocate 79-slot AnimTable pool sized natively for 32-bit DOS or 64-bit host */
void ovr15_alloc_anim_tables(void)
{
    g_anim_tables = (AnimTable *)ovr17_alloc((u32)(79U * sizeof(AnimTable)));
}

/* Pack or bind spell FX animations & all 42 unit animation/portrait tables */
void ovr15_load_unit_anims(char pack_mode)
{
    i16 i, j;
    UnitDef *def;
    UnitRuntime *rt;
    i16 lbm_id;
    LbmImage *lbm;

    g_anim_table_count = 0;
    g_fx_anim_table = ovr15_load_anim_table(0x25, (AnimSpec *)(void *)g_bldg_hdr, 9, pack_mode);

    for (i = 0; i < 42; i++) {
        def = &g_unit_defs[i];
        rt  = &g_unit_rt[i];
        memset(rt, 0, sizeof(*rt));

        lbm_id = read_i16_le(def->extra + 0x00);
        rt->anim_base[0] = ovr15_load_anim_table(lbm_id, def->anims, def->stats[2], pack_mode);

        lbm_id = read_i16_le(def->extra + 0x02);
        if (lbm_id == 0) {
            rt->anim_base[1] = rt->anim_base[0];
        } else {
            rt->anim_base[1] = ovr15_load_anim_table(lbm_id, def->anims, def->stats[2], pack_mode);
        }

        lbm_id = read_i16_le(def->extra + 0x04);
        if (lbm_id == 0) {
            rt->anim_base[2] = rt->anim_base[1];
        } else {
            rt->anim_base[2] = ovr15_load_anim_table(lbm_id, def->anims, def->stats[2], pack_mode);
        }

        for (j = 0; j < 3; j++) {
            lbm_id = read_i16_le(def->extra + 0x06 + j * 2);
            if (lbm_id == 0) {
                rt->anim_var[j] = rt->anim_base[j];
            } else {
                rt->anim_var[j] = ovr15_load_anim_table(lbm_id, def->anims, def->stats[2], pack_mode);
            }
        }

        for (j = 0; j < 6; j++) {
            lbm_id = read_i16_le(def->extra + 0x28 + j * 2);
            if (lbm_id != 0) {
                if (!pack_mode) {
                    rt->port_spr[j] = ovr44_next_dat_entry();
                    rt->port_pal[j] = ovr44_next_dat_entry();
                } else {
                    lbm = ovr03_load_lbm(lbm_id, 0, 0);
                    ovr20_remap_lbm_palette(lbm);
                    rt->port_spr[j] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 0x72, 0x67, 0, 0));
                    rt->port_pal[j] = ovr20_write_dat_blob(lbm->palette, 0x300UL);
                    ovr20_free_lbm(lbm);
                }
            }
        }

        if (rt->port_spr[1] == NULL && rt->port_spr[0] != NULL) {
            rt->port_spr[1] = rt->port_spr[0];
            rt->port_pal[1] = rt->port_pal[0];
        }

        for (j = 2; j < 6; j = (i16)(j + 2)) {
            if (rt->port_spr[j + 1] == NULL && rt->port_spr[j - 1] != NULL) {
                rt->port_spr[j + 1] = rt->port_spr[j - 1];
                rt->port_pal[j + 1] = rt->port_pal[j - 1];
            }
            if (rt->port_spr[j] == NULL && rt->port_spr[j - 2] != NULL) {
                rt->port_spr[j] = rt->port_spr[j - 2];
                rt->port_pal[j] = rt->port_pal[j - 2];
            }
        }
    }
}

/* Clear active display entity list and occupancy grids if view uninitialized */
void ovr15_clear_entities(void)
{
    if (!g_world_flag_9096) {
        g_entity_count = 0;
        memset(g_ent_grid_gnd, 0, sizeof(g_ent_grid_gnd));
        memset(g_ent_grid_air, 0, sizeof(g_ent_grid_air));
    }
    g_entities_dirty = 1;
}

/* Mark an entire ground occupancy column as blocked (0xFF) */
void ovr15_block_ent_col(u16 col2)
{
    u16 row;
    u16 col;

    col = (u16)(col2 >> 1);
    if (col < 105U) {
        for (row = 0; row < 10U; row++) {
            g_ent_grid_gnd[row][col] = 0xFF;
        }
    }
}

/* Clear live-sync mark on all display entities */
void ovr15_unmark_entities(void)
{
    i16 i;

    for (i = 0; i < (i16)g_entity_count; i++) {
        g_entities[i].sync_mark = 0;
    }
}

/* Synchronize visible display entities with active units in viewport */
void ovr15_sync_view_entities(void)
{
    u16 visible[600];
    u16 cnt_b, cnt_a;
    i16 vis_count;
    u16 i;
    i16 idx_a, idx_b;
    u8 *u;

    ovr15_unmark_entities();
    vis_count = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if (read_u16_le(u + 0) >= (u16)(g_map_seed_y - 2) &&
            read_u16_le(u + 0) <= (u16)(g_map_seed_y + 1) &&
            read_i16_le(u + 2) == g_map_seed_x) {
            visible[vis_count++] = i;
        }
    }

    idx_a = 0;
    idx_b = 0;
    while (idx_b < vis_count || idx_a < vis_count) {
        while (idx_a < vis_count) {
            u = UNIT_PTR(visible[idx_a]);
            if (g_unit_defs[u[0x0D]].stats[0] == 1) {
                break;
            }
            idx_a++;
        }
        while (idx_b < vis_count) {
            u = UNIT_PTR(visible[idx_b]);
            if (g_unit_defs[u[0x0D]].stats[0] == 0) {
                break;
            }
            idx_b++;
        }

        if (idx_a < vis_count) {
            u = UNIT_PTR(visible[idx_a]);
            cnt_a = (u16)(((u16)u[0x0E] + 15U) / 16U);
        } else {
            cnt_a = 0;
        }
        if (idx_b < vis_count) {
            u = UNIT_PTR(visible[idx_b]);
            cnt_b = (u16)(((u16)u[0x0E] + 15U) / 16U);
        } else {
            cnt_b = 0;
        }

        while (cnt_a != 0 || cnt_b != 0) {
            if (cnt_a != 0) {
                ovr15_add_display_entity((i16)visible[idx_a], 0, (u8)(g_world_flag_9096 == 0));
                cnt_a--;
            }
            if (cnt_b != 0) {
                ovr15_add_display_entity((i16)visible[idx_b], 0, (u8)(g_world_flag_9096 == 0));
                cnt_b--;
            }
        }

        if (idx_a < vis_count) {
            idx_a++;
        }
        if (idx_b < vis_count) {
            idx_b++;
        }
    }

    for (i = 0; (i16)i < (i16)g_entity_count; i++) {
        if (g_entities[i].sync_mark == 0) {
            ovr41_remove_entity((i16)i, 0);
            i--;
        }
    }

    g_world_flag_9096 = 1;
}

/* Remove a unit record from g_units and fix up display entity indices */
void ovr15_remove_unit(u16 unit_idx)
{
    u16 i;
    DisplayEntity *ent;
    u8 *u;
    i16 tx, ty;
    u8 is_monster;
    u8 reg_idx;

    if (g_world_flag_9096) {
        for (i = 0; i < (u16)g_entity_count; i++) {
            ent = &g_entities[i];
            if ((u16)ent->unit_idx == unit_idx && ent->state != 2) {
                ent->state = 2;
                ent->frame_num = 0;
            }
        }
    }

    u = UNIT_PTR(unit_idx);
    tx = read_i16_le(u + 8);
    ty = read_i16_le(u + 10);
    is_monster = g_unit_defs[u[0x0D]].stats[0];
    reg_idx = u[0x1A];

    if (unit_idx < g_unit_count - 1U) {
        memmove(UNIT_PTR(unit_idx),
                UNIT_PTR(unit_idx + 1U),
                (size_t)(g_unit_count - 1U - unit_idx) * 0x37U);
    }

    if (g_world_flag_9096) {
        for (i = 0; i < (u16)g_entity_count; i++) {
            ent = &g_entities[i];
            if ((u16)ent->unit_idx > unit_idx) {
                ent->unit_idx--;
                ent->unit = UNIT_PTR((u16)ent->unit_idx);
            }
        }
    }

    g_unit_count--;
    if (is_monster == 0 && (tx != 0 || ty != 0)) {
        ovr14_update_region_unit(tx, ty, reg_idx, NULL);
    }
    ovr14_recount_units();
}

/* Return 1 if a friendly garrisoned guard unit already occupies (x, y) */
u8 ovr15_has_friendly_guard(i16 x, i16 y)
{
    i16 mx;
    u16 i;
    u8 *u;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_PTR(i);
        if ((u[0x33] & 2U) != 0 &&
            read_i16_le(u + 6) == y &&
            ovr24_tile_to_map_x(read_i16_le(u + 4)) == mx &&
            (i8)u[0x1A] != -1 &&
            ((u8 *)g_temp_allocs[u[0x1A]])[0x3F] == 0) {
            return 1;
        }
    }
    return 0;
}

/* Spawn a new unit record in g_units and optionally create its display entity */
u8 *ovr15_spawn_unit(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx)
{
    u16 idx;
    u8 *u;
    i16 hp;
    u8 hp_gain;
    u8 cls;
    u32 xp;
    u16 flags2;

    if (g_unit_count > 600U) {
        fatal_error(0x26);
    }

    g_units_dirty = 1;
    if (g_world_flag_9210 < 2) {
        if (g_unit_count > 0x21BU) {
            ovr15_remove_unit(ovr15_pick_cull_unit());
            g_unit_count--;
        }
    } else if (g_unit_count > 599U) {
        ovr15_remove_unit(ovr15_pick_cull_unit());
        g_unit_count--;
    }

    u = UNIT_PTR(g_unit_count);
    memset(u, 0, 0x37);

    write_i16_le(u + 4, tx);
    write_i16_le(u + 6, ty);
    if (tx == x && ty == y) {
        write_i16_le(u + 8, 0);
        write_i16_le(u + 10, 0);
    } else {
        write_i16_le(u + 8, tx);
        write_i16_le(u + 10, ty);
    }
    write_i16_le(u + 0, x);
    write_i16_le(u + 2, y);
    u[0x0C] = 0xFF;
    u[0x0D] = unit_type;
    write_u32_le(u + 0x10, 100UL);
    write_u16_le(u + 0x14, 0U);
    u[0x0E] = count;
    u[0x1A] = region_idx;
    u[0x31] = g_unit_defs[unit_type].extra[0x0F];
    u[0x32] = g_unit_defs[unit_type].extra[0x0F];

    if ((i8)((u8 *)g_temp_allocs[region_idx])[0x2F] != -1) {
        hp = (i16)((i16)g_unit_defs[unit_type].extra[0x0F] + (i16)ovr12_get_stat_mod(region_idx, 4));
        if (hp < 1) {
            hp = 1;
        }
        u[0x31] = (u8)hp;
        u[0x32] = (u8)hp;
    }

    if (g_unit_defs[unit_type].stats[0] == 0) {
        if (!ovr15_has_friendly_guard(tx, ty)) {
            u[0x33] = 2;
        }
    } else if (tx == x && ty == y) {
        u[0x33] = 2;
    }

    flags2 = read_u16_le(&g_unit_defs[unit_type].extra[0x12]);
    if ((flags2 & 0x1000U) == 0) {
        if ((flags2 & 0x2000U) == 0) {
            if (((i32)rand() * 2L) / 0x8000L == 0L) {
                write_u16_le(u + 0x16, (u16)(read_u16_le(u + 0x16) | 1U));
            }
        } else {
            write_u16_le(u + 0x16, (u16)(read_u16_le(u + 0x16) | 1U));
        }
    }

    u[0x0F] = g_unit_defs[unit_type].extra[0x17];
    if ((((u8 *)g_temp_allocs[region_idx])[0x5D] & 0x10U) != 0 &&
        g_unit_defs[unit_type].extra[0x17] < 5 &&
        (i8)g_unit_defs[unit_type].extra[0x1A] != -1) {
        while (u[0x0F] < 5) {
            hp_gain = ovr15_roll_level_hp(u);
            u[0x31] = (u8)(u[0x31] + hp_gain);
            u[0x32] = (u8)(u[0x32] + hp_gain);
            u[0x0F]++;
        }
    }

    cls = g_unit_defs[unit_type].extra[0x1A];
    if ((i8)cls == -1) {
        xp = g_xp_tables[0][u[0x0F] - 1];
    } else {
        xp = g_xp_tables[cls][u[0x0F] - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    write_u32_le(u + 0x10, xp);

    idx = g_unit_count;
    g_unit_count++;
    ovr14_recount_units();

    if (g_world_flag_9096) {
        if (read_u16_le(u + 0) >= (u16)(g_map_seed_y - 2) &&
            read_u16_le(u + 0) <= (u16)(g_map_seed_y + 1) &&
            read_i16_le(u + 2) == g_map_seed_x) {
            ovr15_add_display_entity((i16)idx, 0, 0);
        }
    }

    return UNIT_PTR(idx);
}

/* Convert/promote an existing unit to a new unit type & region */
void ovr15_promote_unit(i16 unit_idx, u8 new_type, char region_idx)
{
    u8 *u;
    i16 i;
    DisplayEntity *ent;
    u8 is_fem;
    u8 tier;
    AnimTable *atbl;

    if (region_idx == -1) {
        return;
    }

    g_units_dirty = 1;
    u = UNIT_PTR(unit_idx);
    u[0x0C] = 0xFF;
    u[0x0D] = new_type;
    u[0x0F] = g_unit_defs[new_type].extra[0x17];
    write_u32_le(u + 0x10, 100UL);
    write_u16_le(u + 0x14, 0U);
    write_u16_le(u + 0x16, 0U);
    u[0x1A] = (u8)region_idx;
    u[0x31] = g_unit_defs[new_type].extra[0x0F];
    u[0x32] = g_unit_defs[new_type].extra[0x0F];

    if (((i32)rand() * 2L) / 0x8000L == 0L) {
        write_u16_le(u + 0x16, (u16)(read_u16_le(u + 0x16) | 1U));
    }

    ovr14_recount_units();

    if (g_world_flag_9096 &&
        read_u16_le(u + 0) >= (u16)(g_map_seed_y - 2) &&
        read_u16_le(u + 0) <= (u16)(g_map_seed_y + 1) &&
        read_i16_le(u + 2) == g_map_seed_x) {
        for (i = 0; i < (i16)g_entity_count; i++) {
            ent = &g_entities[i];
            if (ent->unit_idx == unit_idx) {
                ent->target_idx = 0xFF;
                ent->unit_def = &g_unit_defs[u[0x0D]];
                ent->cur_hp = u[0x31];
                ent->max_hp = u[0x32];
                is_fem = (u8)((read_u16_le(u + 0x16) & 1U) != 0);
                tier = (u[0x0F] < 4) ? 0 : ((u[0x0F] < 10) ? 1 : 2);
                atbl = is_fem ? g_unit_rt[u[0x0D]].anim_var[tier] : g_unit_rt[u[0x0D]].anim_base[tier];
                ent->anim_tbl = atbl;
                ent->proj_frame = 0xFF;
                ent->side = ent->unit_def->stats[0];
                if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
                    ent->is_flying = (atbl->frames[4] == NULL) ? 0 : 1;
                } else {
                    ent->is_flying = (u8)ovr17_rand_range(2);
                }
                ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&ent->x));
            }
        }
    }
}

/* Split a unit stack in half into a new g_units slot */
void ovr15_split_unit(i16 unit_idx)
{
    u16 new_idx;
    u16 moved;
    i16 i;
    u8 toggle;
    u8 *src;
    u8 *dst;
    DisplayEntity *ent;

    if (g_unit_count > 600U) {
        fatal_error(0x26);
    }
    if (g_unit_count == 600U) {
        return;
    }

    src = UNIT_PTR(unit_idx);
    dst = UNIT_PTR(g_unit_count);
    memcpy(dst, src, 0x37);
    dst[0x0E] = (u8)(src[0x0E] >> 1);
    src[0x0E] = (u8)(src[0x0E] - dst[0x0E]);

    new_idx = g_unit_count;
    moved = (u16)dst[0x0E];
    g_unit_count++;
    ovr14_recount_units();

    if (g_world_flag_9096) {
        toggle = 0;
        for (i = 0; i < (i16)g_entity_count && moved != 0; i++) {
            ent = &g_entities[i];
            if (ent->unit_idx == unit_idx) {
                if (!toggle) {
                    ent->unit_idx = (i16)new_idx;
                    ent->unit = UNIT_PTR(new_idx);
                    moved--;
                }
                toggle = (u8)(!toggle);
            }
        }
    }
}

/* Copy string into g_temp_buf_1d05 and capitalize first letter */
char *ovr15_capitalize_temp(char *src)
{
    g_temp_buf_1d05 = ovr17_realloc(g_temp_buf_1d05, (u32)(strlen(src) + 1U));
    strcpy((char *)g_temp_buf_1d05, src);
    ((char *)g_temp_buf_1d05)[0] = (char)toupper((unsigned char)((char *)g_temp_buf_1d05)[0]);
    return (char *)g_temp_buf_1d05;
}

/* Copy lord name into dst and capitalize first letter */
char *ovr15_format_lord_name(char *dst, void *lord)
{
    strcpy(dst, (char *)lord);
    dst[0] = (char)toupper((unsigned char)dst[0]);
    return dst;
}

/* Pack all linked animation frame chains in an AnimTable into STRONG.DAT */
void ovr15_pack_anim_table(AnimTable *tbl, AnimSpec *specs, i16 count)
{
    i16 i;
    u8 slot;
    PackFrameNode *cur;
    PackFrameNode *next;
    u8 first;

    for (i = 0; i < count; i++) {
        slot = specs[i].slot;
        if (tbl->frames[slot] != NULL) {
            first = 1;
            cur = (PackFrameNode *)tbl->frames[slot];
            tbl->frames[slot] = NULL;
            while (cur != NULL) {
                next = cur->next;
                write_u32_le(cur->buf + 1, 0UL);
                if (first) {
                    tbl->frames[slot] = ovr20_pack_typed(cur->buf);
                } else {
                    (void)ovr20_pack_typed(cur->buf);
                }
                ovr17_free(cur);
                first = 0;
                cur = next;
            }
        }
    }
}

/* Verify that a display entity's occupancy grid footprint matches its ID */
u8 ovr15_ent_grid_valid(u8 ent_idx)
{
    DisplayEntity *ent = &g_entities[ent_idx];
    i16 ex = ent->x;
    i16 ey = ent->y;
    SpriteDesc spr;
    i16 row, x1, x2, x;

    if ((ey < 20 || ent->flee_state == 1) && ex < 0xD3 && ex >= 0) {
        memcpy(&spr, ent->anim_tbl->specs[ent->frame_idx], sizeof(spr));
        row = (i16)(ey >> 1);
        if (row < 0) {
            row = 0;
        }
        if (row > 8) {
            row = 8;
        }
        x1 = (i16)((ex - spr.half_width) >> 1);
        x2 = (i16)((ex + spr.half_width) >> 1);
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        if (x2 < x1) {
            fatal_error(0x25);
        }
        if (ent->is_flying == 0) {
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_gnd[row][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_gnd[row + 1][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
        } else {
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_air[row][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_air[row + 1][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/* Compute default vertical screen Y coordinate for a display entity */
i16 ovr15_calc_ent_y(DisplayEntity *ent)
{
    AnimTable *atbl = ent->anim_tbl;
    SpriteDesc spr;
    i16 col;

    if (ent->is_flying == 0) {
        memcpy(&spr, atbl->specs[0], sizeof(spr));
        col = ovr12_clamp_ent_x(ent->x);
        return (i16)(spr.height - (i16)g_terrain_y[col] + 0x93);
    } else {
        memcpy(&spr, atbl->specs[4], sizeof(spr));
        col = ovr12_clamp_ent_x(ent->x);
        return (i16)(spr.height - (i16)g_terrain_y[col] + 0xAC);
    }
}

/* Find non-colliding X/Y slot and insert display entity sorted by Y into g_entities */
u8 ovr15_place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y)
{
    i16 start_x_tbl[4] = { 33, 81, 129, 177 };
    i16 step;
    i16 ins_idx;
    i16 init_x;
    i16 slot;
    i16 i;

    if (!keep_pos) {
        if (dir < 0) {
            ent->x = 0;
            ent->y = (i16)ovr17_rand_range(20);
        } else if (dir == 0) {
            slot = (i16)(read_i16_le(ent->unit + 0) - g_map_seed_y + 2);
            if (slot < 0) slot = 0;
            if (slot > 3) slot = 3;
            ent->x = start_x_tbl[slot];
            if (!random_y) {
                ent->y = 0x20;
            } else {
                ent->y = (i16)ovr17_rand_range(20);
            }
        } else {
            ent->x = 0xD2;
            ent->y = (i16)ovr17_rand_range(20);
        }
    }

    init_x = ent->x;
    step = (init_x < 0x6A) ? 1 : -1;
    ovr49_update_ent_screen(ent);

    for (;;) {
        if ((ent->is_flying != 0 || !ovr49_col_blocked(ent->x)) &&
            !ovr49_ent_collides(ent)) {
            if (ent->y == 0x20) {
                ent->y = ovr15_calc_ent_y(ent);
            }
            ins_idx = 0;
            while (ins_idx < (i16)g_entity_count &&
                   g_entities[ins_idx].y < ent->y) {
                ins_idx++;
            }
            if (ins_idx < (i16)g_entity_count) {
                memmove(&g_entities[ins_idx + 1], &g_entities[ins_idx],
                        (size_t)((i16)g_entity_count - ins_idx) * sizeof(DisplayEntity));
            }
            ent->sync_mark = 1;
            memcpy(&g_entities[ins_idx], ent, sizeof(DisplayEntity));
            ovr12_shift_ent_grid((i16)(ins_idx + 1));
            ovr49_mark_ent_grid((u8)(ins_idx + 1), &g_entities[ins_idx]);
            g_entity_count++;

            for (i = 0; i < (i16)g_entity_count; i++) {
                DisplayEntity *other = &g_entities[i];
                if ((i8)other->target_idx != -1 && (i16)other->target_idx >= ins_idx) {
                    other->target_idx++;
                }
            }
            return 1;
        }

        if (step < 0) {
            if (ent->x == 0) {
                ent->x = 0xD2;
            } else {
                ent->x--;
            }
        } else {
            if (ent->x == 0xD2) {
                ent->x = 0;
            } else {
                ent->x++;
            }
        }

        if (ent->x == init_x) {
            return 0;
        }

        if (dir == 0 && !random_y) {
            ent->y = 0x20;
        } else {
            ent->y = (i16)ovr17_rand_range(20);
        }
        ovr49_update_ent_screen(ent);
    }
}

/* Reuse or allocate a DisplayEntity for unit_idx in the current viewport */
u8 ovr15_add_display_entity(i16 unit_idx, i16 dir, u8 random_y)
{
    DisplayEntity ent;
    u8 is_fem;
    u8 tier;
    i16 i;
    u8 *u;
    DisplayEntity *cur;
    AnimTable *atbl;
    i8 vel_x;

    if (g_world_flag_9096) {
        for (i = 0; i < (i16)g_entity_count; i++) {
            cur = &g_entities[i];
            if (cur->sync_mark == 0 &&
                cur->unit_idx == unit_idx &&
                (cur->status_flags & 0x0AE4U) == 0) {
                cur->sync_mark = 1;
                if ((cur->is_flying == 0 && ovr49_col_blocked(cur->x)) ||
                    !ovr15_ent_grid_valid((u8)i)) {
                    memcpy(&ent, cur, sizeof(ent));
                    ent.target_idx = 0xFF;
                    ovr41_remove_entity(i, 0);
                    return ovr15_place_entity(&ent, dir, 1, random_y);
                }
                return 1;
            }
        }
    }

    if (g_entity_count >= 24) {
        return 0;
    }

    u = UNIT_PTR(unit_idx);
    memset(&ent, 0, sizeof(ent));
    ent.target_idx = 0xFF;
    ent.unit = u;
    ent.unit_idx = unit_idx;
    ent.unit_def = &g_unit_defs[u[0x0D]];

    if (!ovr15_battle_active()) {
        u[0x31] = u[0x32];
    }
    ent.max_hp = u[0x32];
    ent.cur_hp = u[0x31];

    is_fem = (u8)((read_u16_le(u + 0x16) & 1U) != 0);
    tier = (u[0x0F] < 4) ? 0 : ((u[0x0F] < 10) ? 1 : 2);
    atbl = is_fem ? g_unit_rt[u[0x0D]].anim_var[tier] : g_unit_rt[u[0x0D]].anim_base[tier];
    ent.anim_tbl = atbl;
    ent.proj_frame = 0xFF;
    ent.side = ent.unit_def->stats[0];

    if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
        if (atbl->frames[4] != NULL) {
            ent.is_flying = 1;
        }
    } else {
        ent.is_flying = (u8)ovr17_rand_range(2);
    }

    vel_x = (i8)((i16)ovr17_rand_range(2) * 2 - 1);
    ent.dx = vel_x;
    if (vel_x > 0) {
        ent.facing = 0;
    } else if (vel_x < 0) {
        ent.facing = 1;
    } else {
        ent.facing = (u8)ovr17_rand_range(2);
    }

    return ovr15_place_entity(&ent, dir, 0, random_y);
}

/* Roll AD&D hit-point gain on level-up (1d4/1d6/1d8 + CON mod, or post-9 flat) */
u8 ovr15_roll_level_hp(u8 *unit)
{
    i16 hp;
    u8 cls;
    u8 post9;
    u8 die;

    cls = g_unit_defs[unit[0x0D]].extra[0x1A];
    if (cls == 0xFF) {
        cls = 0;
    }

    switch (cls) {
    case 1:  die = 4; post9 = 1; break;
    case 2:  die = 6; post9 = 1; break;
    case 3:  die = 4; post9 = 2; break;
    case 4:  die = 8; post9 = 3; break;
    case 5:  die = 6; post9 = 1; break;
    case 6:  die = 6; post9 = 1; break;
    default: die = 8; post9 = 2; break;
    }

    if (unit[0x0F] <= 9) {
        hp = (i16)((i16)ovr21_roll_dice(1, (i16)die) + (i16)ovr12_get_stat_mod(unit[0x1A], 4));
    } else {
        hp = (i16)post9;
    }
    if (hp < 1) {
        hp = 1;
    }
    return (u8)hp;
}

/* Apply AD&D Prime Requisite +5% / +10% experience point bonus */
u32 ovr15_apply_prime_req_xp(u8 *unit, u32 xp)
{
    u8 *reg;
    u8 cls;
    i16 bonus;

    reg = (u8 *)g_temp_allocs[unit[0x1A]];
    cls = g_unit_defs[unit[0x0D]].extra[0x1A];
    if (cls == 0xFF) {
        cls = 0;
    }

    bonus = 0;
    switch (cls) {
    case 0: /* Fighter: STR */
        if (reg[0x29] >= 16)      bonus = 10;
        else if (reg[0x29] >= 13) bonus = 5;
        break;
    case 1: /* Mage: INT */
        if (reg[0x2A] >= 16)      bonus = 10;
        else if (reg[0x2A] >= 13) bonus = 5;
        break;
    case 2: /* Cleric: WIS */
        if (reg[0x2B] >= 16)      bonus = 10;
        else if (reg[0x2B] >= 13) bonus = 5;
        break;
    case 3: /* Thief: DEX */
        if (reg[0x2C] >= 16)      bonus = 10;
        else if (reg[0x2C] >= 13) bonus = 5;
        break;
    case 4: /* Dwarf: STR */
        if (reg[0x29] >= 16)      bonus = 10;
        else if (reg[0x29] >= 13) bonus = 5;
        break;
    case 5: /* Elf: STR & INT */
        if (reg[0x29] >= 13 && reg[0x2A] >= 16)      bonus = 10;
        else if (reg[0x29] >= 13 && reg[0x2A] >= 13) bonus = 5;
        break;
    case 6: /* Halfling: STR & DEX */
        if (reg[0x29] >= 13 && reg[0x2C] >= 13)      bonus = 10;
        else if (reg[0x29] >= 13 || reg[0x2C] >= 13) bonus = 5;
        break;
    }

    if (xp != 0UL) {
        xp = (xp * (u32)(bonus + 100)) / 100UL;
    }
    return xp;
}

/* Return 1 if both friendly (0x1000) and enemy (0x2000) forces occupy current view */
u8 ovr15_battle_active(void)
{
    i16 mx;
    u16 flags;
    u8 i;

    flags = 0;
    mx = ovr24_tile_to_map_x(g_map_seed_y);
    for (i = 0; i < 4; i++) {
        flags |= g_map_flags[(i32)g_map_seed_x * 0x94 + (mx + (i16)i) - 2] & 0x3000U;
    }
    return (flags == 0x3000U) ? 1 : 0;
}

/* Update cursor target coordinates from currently selected display entity */
void ovr15_update_sel_pos(void)
{
    if (g_sel_entity < g_entity_count) {
        g_sel_ent_x = g_entities[g_sel_entity].screen_x;
        g_sel_ent_y = (i16)(g_entities[g_sel_entity].screen_y - 16);
    }
}

/* Select the leftmost (lowest screen_x, then screen_y) display entity */
u8 ovr15_select_leftmost_ent(void)
{
    i16 i;
    i8 best;
    u16 best_x, best_y;

    best = -1;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; i < (i16)g_entity_count; i++) {
        if ((u16)g_entities[i].screen_x < best_x ||
            ((u16)g_entities[i].screen_x == best_x && (u16)g_entities[i].screen_y < best_y)) {
            best = (i8)i;
            best_x = (u16)g_entities[i].screen_x;
            best_y = (u16)g_entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    g_sel_entity = (u8)best;
    return 1;
}

/* Select the rightmost (highest screen_x, then screen_y) display entity */
u8 ovr15_select_rightmost_ent(void)
{
    i16 i;
    i8 best;
    u16 best_x, best_y;

    best = -1;
    best_x = 0;
    best_y = 0;
    for (i = 0; i < (i16)g_entity_count; i++) {
        if ((u16)g_entities[i].screen_x > best_x ||
            ((u16)g_entities[i].screen_x == best_x && (u16)g_entities[i].screen_y > best_y)) {
            best = (i8)i;
            best_x = (u16)g_entities[i].screen_x;
            best_y = (u16)g_entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    g_sel_entity = (u8)best;
    return 1;
}

/* Advance selection to next display entity to the right */
u8 ovr15_select_next_ent(void)
{
    u16 i;
    u8 best;
    u16 best_x, best_y;

    best = 0xFF;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; (i16)i < (i16)g_entity_count; i++) {
        if (i != (u16)g_sel_entity &&
            ((u16)g_entities[i].screen_x > (u16)g_entities[g_sel_entity].screen_x ||
             (g_entities[i].screen_x == g_entities[g_sel_entity].screen_x &&
              (u16)g_entities[i].screen_y > (u16)g_entities[g_sel_entity].screen_y)) &&
            ((u16)g_entities[i].screen_x < best_x ||
             ((u16)g_entities[i].screen_x == best_x && (u16)g_entities[i].screen_y < best_y))) {
            best = (u8)i;
            best_x = (u16)g_entities[i].screen_x;
            best_y = (u16)g_entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    g_sel_entity = best;
    return 1;
}

/* Move selection to previous display entity to the left */
u8 ovr15_select_prev_ent(void)
{
    u16 i;
    u8 best;
    u16 best_x, best_y;

    best = 0xFF;
    best_x = 0;
    best_y = 0;
    for (i = 0; (i16)i < (i16)g_entity_count; i++) {
        if (i != (u16)g_sel_entity &&
            ((u16)g_entities[i].screen_x < (u16)g_entities[g_sel_entity].screen_x ||
             (g_entities[i].screen_x == g_entities[g_sel_entity].screen_x &&
              (u16)g_entities[i].screen_y < (u16)g_entities[g_sel_entity].screen_y)) &&
            ((u16)g_entities[i].screen_x > best_x ||
             ((u16)g_entities[i].screen_x == best_x && (u16)g_entities[i].screen_y > best_y))) {
            best = (u8)i;
            best_x = (u16)g_entities[i].screen_x;
            best_y = (u16)g_entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    g_sel_entity = best;
    return 1;
}

/* Pick an off-screen unit to cull when g_units approaches the 600-unit cap */
u16 ovr15_pick_cull_unit(void)
{
    u8 reg_idx;
    u8 max_enemy_reg, max_friend_reg;
    u16 max_enemy_cnt, max_friend_cnt;
    u8 *reg;
    u8 *u;
    u16 start_idx, i;
    u16 cnt;

    max_friend_cnt = 0;
    max_friend_reg = 0xFF;
    max_enemy_cnt = 0;
    max_enemy_reg = 0xFF;

    for (reg_idx = 0; reg_idx < g_temp_alloc_count; reg_idx++) {
        reg = (u8 *)g_temp_allocs[reg_idx];
        cnt = read_u16_le(reg + 0x45);
        if (reg[0x3F] == 0 && cnt > max_friend_cnt) {
            max_friend_reg = reg_idx;
            max_friend_cnt = cnt;
        }
        if (reg[0x3F] != 0 && cnt > max_enemy_cnt) {
            max_enemy_reg = reg_idx;
            max_enemy_cnt = cnt;
        }
    }

    if (max_enemy_reg != 0xFF && max_enemy_cnt > 14U) {
        start_idx = ovr17_rand_range((i16)g_unit_count);
        i = start_idx;
        do {
            u = UNIT_PTR(i);
            if (u[0x1A] == max_enemy_reg &&
                !ovr23_tile_in_view(read_i16_le(u + 0), read_i16_le(u + 2))) {
                return i;
            }
            i++;
            if (i >= g_unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    if (max_friend_reg != 0xFF && max_friend_cnt > 29U) {
        start_idx = ovr17_rand_range((i16)g_unit_count);
        i = start_idx;
        do {
            u = UNIT_PTR(i);
            if (u[0x1A] == max_friend_reg &&
                !ovr23_tile_in_view(read_i16_le(u + 0), read_i16_le(u + 2)) &&
                (u[0x33] & 3U) == 0) {
                return i;
            }
            i++;
            if (i >= g_unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    return ovr17_rand_range((i16)g_unit_count);
}
