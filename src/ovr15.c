/*
 * OVR_15: Unit animation table slicer/loader, unit/display-entity lifecycle,
 *         spatial occupancy grid, selection cycling & AD&D HP/XP rules.
 * Original STRONG.EXE overlay 15 (seg[44], 12,152 bytes, 29 functions).
 */
#include <ctype.h>
#include <mem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Slice animation sprite frames from LBM pixels according to AnimSpec array */
AnimTable far * far ovr15_slice_anim_table(byte far *pixels, AnimSpec far *specs, word count)
{
    AnimTable far *tbl;
    void far * far *link_ptr;
    byte far *frame_buf;
    word scan_x;
    word mark_x2;
    word mark_x1;
    word frame_i;
    byte far *first_step_ptr;
    word y2;
    int x2;
    int y1;
    word x1;
    word spec_i;
    int height;
    word row_off;
    word found;
    byte far *sp;

    if (g_anim_table_count < 0x4F) {
        tbl = (AnimTable far *)ovr00_norm_ptr((byte far *)g_anim_tables + g_anim_table_count * sizeof(AnimTable));
        g_anim_table_count++;
    } else {
        fatal_error(0x36);
        return NULL;
    }

    setmem(tbl, sizeof(AnimTable), 0);

    for (spec_i = 0; spec_i < count; spec_i++) {
        sp = (byte far *)&specs[spec_i];
        if (sp[0x1b] == 0) {
            break;
        }
        link_ptr = (void far * far *)&tbl->frames[sp[0]];
        tbl->specs[sp[0]] = &specs[spec_i];

        x1 = *(word far *)(sp + 1);
        y1 = *(int far *)(sp + 3);
        x2 = *(int far *)(sp + 5);
        y2 = *(word far *)(sp + 7);
        height = (int)y2 - y1;
        if (height < 0) {
            fatal_error(0x33);
        }

        first_step_ptr = NULL;
        for (frame_i = 0; frame_i < (word)sp[0x1b]; frame_i++) {
            frame_buf = ovr06_compress_rect(pixels, (int)x1, y1, x2, (int)y2, 0x15);
            frame_buf[6] = 2;
            *(word far *)(frame_buf + 7) = *(word far *)(sp + 0x0b);
            *(word far *)(frame_buf + 9) = *(word far *)(sp + 0x0d);
            *link_ptr = frame_buf;
            link_ptr = (void far * far *)(frame_buf + 1);

            if ((sp[0x1c] & 1) == 0) {
                frame_buf[5] = sp[0x0f];
            } else {
                row_off = y2 * 320U + 320U;
                if (frame_i == 0) {
                    found = 0;
                    scan_x = x1;
                    while (found < 2) {
                        if (scan_x > (word)x2 + row_off) {
                            fatal_error(9);
                        }
                        if (pixels[scan_x + row_off] == 0xFE) {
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
                    while (pixels[scan_x + row_off] != 0xFE) {
                        if (scan_x > (word)x2 + row_off) {
                            fatal_error(9);
                        }
                        scan_x++;
                    }
                    frame_buf[5] = (byte)(mark_x2 - scan_x);
                    mark_x2 = scan_x;
                }
            }

            frame_buf[0] = 4;
            *(void far * far *)(frame_buf + 1) = NULL;

            y1 += (int)sp[10];
            y2 += (word)sp[10];
            if (y2 > 199U) {
                y1 = *(int far *)(sp + 3) % (int)sp[10];
                y2 = (word)(y1 + height);
                x1 += (word)sp[9];
                x2 += (int)sp[9];
                mark_x1 += (word)sp[9];
                mark_x2 += (word)sp[9];
            }
        }

        if (first_step_ptr != NULL) {
            *first_step_ptr = (byte)(mark_x2 - mark_x1);
        }
    }

    return tbl;
}

/* 0x03ac: Load or pack one AnimTable from LBM resource or STRONG.DAT */
AnimTable far * far ovr15_load_anim_table(int lbm_id, AnimSpec far *specs, byte count, char pack_mode)
{
    LbmImage far *lbm;
    AnimTable far *tbl;

    if (!pack_mode) {
        return ovr20_build_anim_table(specs, count);
    }
    lbm = ovr03_load_lbm(lbm_id, 0, 0);
    ovr00_replace_color(lbm->pixels, 0xFF, 0);
    tbl = ovr15_slice_anim_table(lbm->pixels, specs, (word)count);
    ovr17_free(lbm->alloc);
    ovr17_free(lbm);
    ovr15_pack_anim_table(tbl, specs, (int)count);
    return tbl;
}

/* 0x0462: Allocate 79-slot AnimTable pool (0x3650 = 13,904 bytes) */
void far ovr15_alloc_anim_tables(void)
{
    g_anim_tables = (AnimTable far *)ovr17_alloc(0x3650UL);
}

/* 0x047b: Pack or bind spell FX animations & all 42 unit animation/portrait tables */
void far ovr15_load_unit_anims(char pack_mode)
{
    int i, j;
    byte far *u;
    AnimTable far * far *anim_base;
    AnimTable far * far *anim_var;
    int far *lbm_var;
    int far *port_lbm;
    DatEntry far * far *port_spr;
    DatEntry far * far *port_pal;
    LbmImage far *lbm;

    g_anim_table_count = 0;
    g_fx_anim_table = ovr15_load_anim_table(0x25, (AnimSpec far *)g_bldg_hdr, 9, pack_mode);

    for (i = 0; i < 42; i++) {
        u = (byte far *)&g_unit_defs[i];
        anim_base = (AnimTable far * far *)(u + 0x03);
        anim_var  = (AnimTable far * far *)(u + 0x0f);
        lbm_var   = (int far *)(u + 0x32);
        port_lbm  = (int far *)(u + 0x54);
        port_spr  = (DatEntry far * far *)(u + 0x60);
        port_pal  = (DatEntry far * far *)(u + 0x78);

        anim_base[0] = ovr15_load_anim_table(*(int far *)(u + 0x2c), g_unit_defs[i].anims, u[2], pack_mode);

        if (*(int far *)(u + 0x2e) == 0) {
            anim_base[1] = anim_base[0];
        } else {
            anim_base[1] = ovr15_load_anim_table(*(int far *)(u + 0x2e), g_unit_defs[i].anims, u[2], pack_mode);
        }

        if (*(int far *)(u + 0x30) == 0) {
            anim_base[2] = anim_base[1];
        } else {
            anim_base[2] = ovr15_load_anim_table(*(int far *)(u + 0x30), g_unit_defs[i].anims, u[2], pack_mode);
        }

        for (j = 0; j < 3; j++) {
            if (lbm_var[j] == 0) {
                anim_var[j] = anim_base[j];
            } else {
                anim_var[j] = ovr15_load_anim_table(lbm_var[j], g_unit_defs[i].anims, u[2], pack_mode);
            }
        }

        for (j = 0; j < 6; j++) {
            if (port_lbm[j] != 0) {
                if (!pack_mode) {
                    port_spr[j] = ovr44_next_dat_entry();
                    port_pal[j] = ovr44_next_dat_entry();
                } else {
                    lbm = ovr03_load_lbm(port_lbm[j], 0, 0);
                    ovr20_remap_lbm_palette(lbm);
                    port_spr[j] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 0x72, 0x67, 0, 0));
                    port_pal[j] = ovr20_write_dat_blob(lbm->palette, 0x300UL);
                    ovr20_free_lbm(lbm);
                }
            }
        }

        if (port_spr[1] == NULL && port_spr[0] != NULL) {
            port_spr[1] = port_spr[0];
            port_pal[1] = port_pal[0];
        }

        for (j = 2; j < 6; j += 2) {
            if (port_spr[j + 1] == NULL && port_spr[j - 1] != NULL) {
                port_spr[j + 1] = port_spr[j - 1];
                port_pal[j + 1] = port_pal[j - 1];
            }
            if (port_spr[j] == NULL && port_spr[j - 2] != NULL) {
                port_spr[j] = port_spr[j - 2];
                port_pal[j] = port_pal[j - 2];
            }
        }
    }
}

/* 0x0b05: Clear active display entity list and occupancy grids if view uninitialized */
void far ovr15_clear_entities(void)
{
    if (!g_world_flag_9096) {
        g_entity_count = 0;
        setmem(g_ent_grid_gnd, sizeof(g_ent_grid_gnd), 0);
        setmem(g_ent_grid_air, sizeof(g_ent_grid_air), 0);
    }
    g_entities_dirty = 1;
}

/* 0x0b55: Mark an entire ground occupancy column as blocked (0xFF) */
void far ovr15_block_ent_col(word col2)
{
    word row;
    word col;

    col = col2 >> 1;
    if (col < 105U) {
        for (row = 0; row < 10U; row++) {
            g_ent_grid_gnd[row][col] = 0xFF;
        }
    }
}

/* 0x0b88: Clear live-sync mark (+0x2d) on all display entities */
void far ovr15_unmark_entities(void)
{
    int i;

    for (i = 0; i < (int)g_entity_count; i++) {
        ((byte far *)&g_entities[i])[0x2d] = 0;
    }
}

/* 0x0bb7: Synchronize visible display entities with active units in viewport */
void far ovr15_sync_view_entities(void)
{
    word visible[600];
    word cnt_b, cnt_a;
    int vis_count;
    word i;
    int idx_a, idx_b;
    byte far *u;

    ovr15_unmark_entities();
    vis_count = 0;
    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if (*(word far *)(u + 0) >= (word)(g_map_seed_y - 2) &&
            *(word far *)(u + 0) <= (word)(g_map_seed_y + 1) &&
            *(int far *)(u + 2) == g_map_seed_x) {
            visible[vis_count++] = i;
        }
    }

    idx_a = 0;
    idx_b = 0;
    while (idx_b < vis_count || idx_a < vis_count) {
        while (idx_a < vis_count) {
            u = (byte far *)g_units + visible[idx_a] * 0x37;
            if (g_unit_defs[u[0x0d]].stats[0] == 1) {
                break;
            }
            idx_a++;
        }
        while (idx_b < vis_count) {
            u = (byte far *)g_units + visible[idx_b] * 0x37;
            if (g_unit_defs[u[0x0d]].stats[0] == 0) {
                break;
            }
            idx_b++;
        }

        if (idx_a < vis_count) {
            u = (byte far *)g_units + visible[idx_a] * 0x37;
            cnt_a = ((word)u[0x0e] + 15U) / 16U;
        } else {
            cnt_a = 0;
        }
        if (idx_b < vis_count) {
            u = (byte far *)g_units + visible[idx_b] * 0x37;
            cnt_b = ((word)u[0x0e] + 15U) / 16U;
        } else {
            cnt_b = 0;
        }

        while (cnt_a != 0 || cnt_b != 0) {
            if (cnt_a != 0) {
                ovr15_add_display_entity((int)visible[idx_a], 0, (byte)(g_world_flag_9096 == 0));
                cnt_a--;
            }
            if (cnt_b != 0) {
                ovr15_add_display_entity((int)visible[idx_b], 0, (byte)(g_world_flag_9096 == 0));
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

    for (i = 0; (int)i < (int)g_entity_count; i++) {
        if (((byte far *)&g_entities[i])[0x2d] == 0) {
            ovr41_remove_entity((int)i, 0);
            i--;
        }
    }

    g_world_flag_9096 = 1;
}

/* 0x0e17: Remove a unit record from g_units and fix up display entity indices */
void far ovr15_remove_unit(word unit_idx)
{
    word i;
    byte far *ent;
    byte far *u;
    int tx, ty;
    byte is_monster;
    byte reg_idx;

    if (g_world_flag_9096) {
        for (i = 0; i < (word)g_entity_count; i++) {
            ent = (byte far *)&g_entities[i];
            if (*(word far *)(ent + 0x1b) == unit_idx && ent[0x24] != 2) {
                ent[0x24] = 2;
                *(word far *)(ent + 6) = 0;
            }
        }
    }

    u = (byte far *)g_units + unit_idx * 0x37;
    tx = *(int far *)(u + 8);
    ty = *(int far *)(u + 10);
    is_monster = g_unit_defs[u[0x0d]].stats[0];
    reg_idx = u[0x1a];

    if (unit_idx < g_unit_count - 1U) {
        memmove((byte far *)g_units + unit_idx * 0x37,
                (byte far *)g_units + (unit_idx + 1U) * 0x37,
                (g_unit_count - 1U - unit_idx) * 0x37U);
    }

    if (g_world_flag_9096) {
        for (i = 0; i < (word)g_entity_count; i++) {
            ent = (byte far *)&g_entities[i];
            if (*(word far *)(ent + 0x1b) > unit_idx) {
                (*(word far *)(ent + 0x1b))--;
                *(byte far * far *)(ent + 0x17) =
                    (byte far *)g_units + (*(word far *)(ent + 0x1b)) * 0x37;
            }
        }
    }

    g_unit_count--;
    if (is_monster == 0 && (tx != 0 || ty != 0)) {
        ovr14_update_region_unit(tx, ty, reg_idx, 0, 0);
    }
    ovr14_recount_units();
}

/* 0x0ff0: Return 1 if a friendly garrisoned guard unit already occupies (x, y) */
byte far ovr15_has_friendly_guard(int x, int y)
{
    int mx;
    word i;
    byte far *u;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        if ((u[0x33] & 2) != 0 &&
            *(int far *)(u + 6) == y &&
            ovr24_tile_to_map_x(*(int far *)(u + 4)) == mx &&
            (signed char)u[0x1a] != -1 &&
            ((byte far *)g_temp_allocs[u[0x1a]])[0x3f] == 0) {
            return 1;
        }
    }
    return 0;
}

/* 0x10a3: Spawn a new unit record in g_units and optionally create its display entity */
byte far * far ovr15_spawn_unit(int x, int y, int tx, int ty, byte unit_type, byte count, byte region_idx)
{
    word idx;
    byte far *u;
    int hp;
    byte hp_gain;
    byte cls;
    dword xp;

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

    u = (byte far *)g_units + g_unit_count * 0x37;
    setmem(u, 0x37, 0);

    *(int far *)(u + 4) = tx;
    *(int far *)(u + 6) = ty;
    if (tx == x && ty == y) {
        *(int far *)(u + 8) = 0;
        *(int far *)(u + 10) = 0;
    } else {
        *(int far *)(u + 8) = tx;
        *(int far *)(u + 10) = ty;
    }
    *(int far *)(u + 0) = x;
    *(int far *)(u + 2) = y;
    u[0x0c] = 0xFF;
    u[0x0d] = unit_type;
    *(dword far *)(u + 0x10) = 100UL;
    *(word far *)(u + 0x14) = 0;
    u[0x0e] = count;
    u[0x1a] = region_idx;
    u[0x31] = g_unit_defs[unit_type].extra[0x0f];
    u[0x32] = g_unit_defs[unit_type].extra[0x0f];

    if ((signed char)((byte far *)g_temp_allocs[region_idx])[0x2f] != -1) {
        hp = (int)g_unit_defs[unit_type].extra[0x0f] + (int)ovr12_get_stat_mod(region_idx, 4);
        if (hp < 1) {
            hp = 1;
        }
        u[0x31] = (byte)hp;
        u[0x32] = (byte)hp;
    }

    if (g_unit_defs[unit_type].stats[0] == 0) {
        if (!ovr15_has_friendly_guard(tx, ty)) {
            u[0x33] = 2;
        }
    } else if (tx == x && ty == y) {
        u[0x33] = 2;
    }

    if ((*(word far *)(&g_unit_defs[unit_type].extra[0x12]) & 0x1000U) == 0) {
        if ((*(word far *)(&g_unit_defs[unit_type].extra[0x12]) & 0x2000U) == 0) {
            if (((long)rand() * 2L) / 0x8000L == 0L) {
                *(word far *)(u + 0x16) |= 1U;
            }
        } else {
            *(word far *)(u + 0x16) |= 1U;
        }
    }

    u[0x0f] = g_unit_defs[unit_type].extra[0x17];
    if ((((byte far *)g_temp_allocs[region_idx])[0x5d] & 0x10) != 0 &&
        g_unit_defs[unit_type].extra[0x17] < 5 &&
        (signed char)g_unit_defs[unit_type].extra[0x1a] != -1) {
        while (u[0x0f] < 5) {
            hp_gain = ovr15_roll_level_hp(u);
            u[0x31] = (byte)(u[0x31] + hp_gain);
            u[0x32] = (byte)(u[0x32] + hp_gain);
            u[0x0f]++;
        }
    }

    cls = g_unit_defs[unit_type].extra[0x1a];
    if ((signed char)cls == -1) {
        xp = g_xp_tables[0][u[0x0f] - 1];
    } else {
        xp = g_xp_tables[cls][u[0x0f] - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    *(dword far *)(u + 0x10) = xp;

    idx = g_unit_count;
    g_unit_count++;
    ovr14_recount_units();

    if (g_world_flag_9096) {
        if (*(word far *)(u + 0) >= (word)(g_map_seed_y - 2) &&
            *(word far *)(u + 0) <= (word)(g_map_seed_y + 1) &&
            *(int far *)(u + 2) == g_map_seed_x) {
            ovr15_add_display_entity((int)idx, 0, 0);
        }
    }

    return (byte far *)g_units + idx * 0x37;
}

/* 0x16a5: Convert/promote an existing unit to a new unit type & region */
void far ovr15_promote_unit(int unit_idx, byte new_type, char region_idx)
{
    byte far *u;
    int i;
    byte far *ent;
    byte is_fem;
    byte far *ud;
    AnimTable far *atbl;

    if (region_idx == -1) {
        return;
    }

    g_units_dirty = 1;
    u = (byte far *)g_units + unit_idx * 0x37;
    u[0x0c] = 0xFF;
    u[0x0d] = new_type;
    u[0x0f] = g_unit_defs[new_type].extra[0x17];
    *(dword far *)(u + 0x10) = 100UL;
    *(word far *)(u + 0x14) = 0;
    *(word far *)(u + 0x16) = 0;
    u[0x1a] = (byte)region_idx;
    u[0x31] = g_unit_defs[new_type].extra[0x0f];
    u[0x32] = g_unit_defs[new_type].extra[0x0f];

    if (((long)rand() * 2L) / 0x8000L == 0L) {
        *(word far *)(u + 0x16) |= 1U;
    }

    ovr14_recount_units();

    if (g_world_flag_9096 &&
        *(word far *)(u + 0) >= (word)(g_map_seed_y - 2) &&
        *(word far *)(u + 0) <= (word)(g_map_seed_y + 1) &&
        *(int far *)(u + 2) == g_map_seed_x) {
        for (i = 0; i < (int)g_entity_count; i++) {
            ent = (byte far *)&g_entities[i];
            if (*(int far *)(ent + 0x1b) == unit_idx) {
                ent[0x0c] = 0xFF;
                *(UnitDef far * far *)(ent + 0x1d) = &g_unit_defs[u[0x0d]];
                ent[0x21] = u[0x31];
                ent[0x22] = u[0x32];
                is_fem = (byte)((*(word far *)(u + 0x16) & 1U) != 0);
                ud = *(byte far * far *)(ent + 0x1d);
                if (u[0x0f] < 10) {
                    if (u[0x0f] < 4) {
                        atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 3);
                    } else {
                        atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 7);
                    }
                } else {
                    atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 11);
                }
                *(AnimTable far * far *)(ent + 0x13) = atbl;
                ent[0x0e] = 0xFF;
                ent[0x2f] = ud[0];
                if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
                    ent[0x11] = (atbl->frames[4] == NULL) ? 0 : 1;
                } else {
                    ent[0x11] = (byte)ovr17_rand_range(2);
                }
                ovr11_play_sound_pan(0x1B, 0, (word)ovr11_screen_x_to_pan((int far *)ent));
            }
        }
    }
}

/* 0x1aae: Split a unit stack in half into a new g_units slot */
void far ovr15_split_unit(int unit_idx)
{
    word new_idx;
    word moved;
    int i;
    byte toggle;
    byte far *src;
    byte far *dst;
    byte far *ent;

    if (g_unit_count > 600U) {
        fatal_error(0x26);
    }
    if (g_unit_count == 600U) {
        return;
    }

    src = (byte far *)g_units + unit_idx * 0x37;
    dst = (byte far *)g_units + g_unit_count * 0x37;
    memcpy(dst, src, 0x37);
    dst[0x0e] = (byte)(src[0x0e] >> 1);
    src[0x0e] = (byte)(src[0x0e] - dst[0x0e]);

    new_idx = g_unit_count;
    moved = (word)dst[0x0e];
    g_unit_count++;
    ovr14_recount_units();

    if (g_world_flag_9096) {
        toggle = 0;
        for (i = 0; i < (int)g_entity_count && moved != 0; i++) {
            ent = (byte far *)&g_entities[i];
            if (*(int far *)(ent + 0x1b) == unit_idx) {
                if (!toggle) {
                    *(word far *)(ent + 0x1b) = new_idx;
                    *(byte far * far *)(ent + 0x17) = (byte far *)g_units + new_idx * 0x37;
                    moved--;
                }
                toggle = (byte)(!toggle);
            }
        }
    }
}

/* 0x1c16: Copy string into g_temp_buf_1d05 and capitalize first letter */
char far * far ovr15_capitalize_temp(char far *src)
{
    g_temp_buf_1d05 = ovr17_realloc(g_temp_buf_1d05, (dword)(strlen(src) + 1));
    strcpy((char far *)g_temp_buf_1d05, src);
    ((char far *)g_temp_buf_1d05)[0] = (char)toupper(((char far *)g_temp_buf_1d05)[0]);
    return (char far *)g_temp_buf_1d05;
}

/* 0x1c79: Copy lord name into dst and capitalize first letter */
char far * far ovr15_format_lord_name(char far *dst, void far *lord)
{
    strcpy(dst, (char far *)lord);
    dst[0] = (char)toupper(dst[0]);
    return dst;
}

/* 0x1cae: Pack all linked animation frame chains in an AnimTable into STRONG.DAT */
void far ovr15_pack_anim_table(AnimTable far *tbl, AnimSpec far *specs, int count)
{
    int i;
    byte slot;
    byte far *cur;
    byte far *next;
    byte first;

    for (i = 0; i < count; i++) {
        slot = specs[i].slot;
        if (tbl->frames[slot] != NULL) {
            first = 1;
            cur = (byte far *)tbl->frames[slot];
            while (cur != NULL) {
                next = *(byte far * far *)(cur + 1);
                *(void far * far *)(cur + 1) = NULL;
                if (first) {
                    tbl->frames[slot] = ovr20_pack_typed(cur);
                } else {
                    ovr20_pack_typed(cur);
                }
                first = 0;
                cur = next;
            }
        }
    }
}

/* 0x1d87: Verify that a display entity's occupancy grid footprint matches its ID */
byte far ovr15_ent_grid_valid(byte ent_idx)
{
    byte far *ent;
    int ex, ey;
    SpriteDesc far *spr;
    int row, x1, x2, x;

    ent = (byte far *)&g_entities[ent_idx];
    ex = *(int far *)(ent + 0);
    ey = *(int far *)(ent + 2);
    if ((ey < 20 || ent[0x25] == 1) && ex < 0xD3 && ex >= 0) {
        spr = g_entities[ent_idx].frames[g_entities[ent_idx].frame_idx];
        row = ey >> 1;
        if (row < 0) {
            row = 0;
        }
        if (row > 8) {
            row = 8;
        }
        x1 = (ex - spr->half_width) >> 1;
        x2 = (ex + spr->half_width) >> 1;
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        if (x2 < x1) {
            fatal_error(0x25);
        }
        if (ent[0x11] == 0) {
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_gnd[row][x] != (byte)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_gnd[row + 1][x] != (byte)(ent_idx + 1)) {
                    return 0;
                }
            }
        } else {
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_air[row][x] != (byte)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (g_ent_grid_air[row + 1][x] != (byte)(ent_idx + 1)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/* 0x1f5b: Compute default vertical screen Y coordinate for a display entity */
int far ovr15_calc_ent_y(byte far *ent)
{
    AnimTable far *atbl;
    SpriteDesc far *spr;
    int col;

    atbl = *(AnimTable far * far *)(ent + 0x13);
    if (ent[0x11] == 0) {
        spr = (SpriteDesc far *)atbl->specs[0];
        col = ovr12_clamp_ent_x(*(int far *)ent);
        return spr->height - (int)g_terrain_y[col] + 0x93;
    } else {
        spr = (SpriteDesc far *)atbl->specs[4];
        col = ovr12_clamp_ent_x(*(int far *)ent);
        return spr->height - (int)g_terrain_y[col] + 0xAC;
    }
}

/* 0x1ffe: Find non-colliding X/Y slot and insert display entity sorted by Y into g_entities */
byte far ovr15_place_entity(byte far *ent, int dir, byte keep_pos, byte random_y)
{
    int start_x_tbl[4] = { 33, 81, 129, 177 };
    int step;
    int ins_idx;
    int init_x;
    int slot;
    int i;
    byte far *other;

    if (!keep_pos) {
        if (dir < 0) {
            *(int far *)(ent + 0) = 0;
            *(int far *)(ent + 2) = (int)ovr17_rand_range(20);
        } else if (dir == 0) {
            slot = *(int far *)(*(byte far * far *)(ent + 0x17)) - g_map_seed_y + 2;
            if (slot < 0) slot = 0;
            if (slot > 3) slot = 3;
            *(int far *)(ent + 0) = start_x_tbl[slot];
            if (!random_y) {
                *(int far *)(ent + 2) = 0x20;
            } else {
                *(int far *)(ent + 2) = (int)ovr17_rand_range(20);
            }
        } else {
            *(int far *)(ent + 0) = 0xD2;
            *(int far *)(ent + 2) = (int)ovr17_rand_range(20);
        }
    }

    init_x = *(int far *)(ent + 0);
    step = (init_x < 0x6A) ? 1 : -1;
    ovr49_update_ent_screen(ent);

    for (;;) {
        if ((ent[0x11] != 0 || !ovr49_col_blocked(*(int far *)(ent + 0))) &&
            !ovr49_ent_collides(ent)) {
            if (*(int far *)(ent + 2) == 0x20) {
                *(int far *)(ent + 2) = ovr15_calc_ent_y(ent);
            }
            ins_idx = 0;
            while (ins_idx < (int)g_entity_count &&
                   *(int far *)((byte far *)&g_entities[ins_idx] + 2) < *(int far *)(ent + 2)) {
                ins_idx++;
            }
            if (ins_idx < (int)g_entity_count) {
                memmove(&g_entities[ins_idx + 1], &g_entities[ins_idx],
                        ((int)g_entity_count - ins_idx) * sizeof(DisplayEntity));
            }
            ent[0x2d] = 1;
            memcpy(&g_entities[ins_idx], ent, sizeof(DisplayEntity));
            ovr12_shift_ent_grid(ins_idx + 1);
            ovr49_mark_ent_grid((byte)(ins_idx + 1), &g_entities[ins_idx]);
            g_entity_count++;

            for (i = 0; i < (int)g_entity_count; i++) {
                other = (byte far *)&g_entities[i];
                if ((signed char)other[0x0c] != -1 && (int)other[0x0c] >= ins_idx) {
                    other[0x0c]++;
                }
            }
            return 1;
        }

        if (step < 0) {
            if (*(int far *)(ent + 0) == 0) {
                *(int far *)(ent + 0) = 0xD2;
            } else {
                (*(int far *)(ent + 0))--;
            }
        } else {
            if (*(int far *)(ent + 0) == 0xD2) {
                *(int far *)(ent + 0) = 0;
            } else {
                (*(int far *)(ent + 0))++;
            }
        }

        if (*(int far *)(ent + 0) == init_x) {
            return 0;
        }

        if (dir == 0 && !random_y) {
            *(int far *)(ent + 2) = 0x20;
        } else {
            *(int far *)(ent + 2) = (int)ovr17_rand_range(20);
        }
        ovr49_update_ent_screen(ent);
    }
}

/* 0x2301: Reuse or allocate a DisplayEntity for unit_idx in the current viewport */
byte far ovr15_add_display_entity(int unit_idx, int dir, byte random_y)
{
    byte ent[0x34];
    byte is_fem;
    int i;
    byte far *u;
    byte far *cur;
    byte far *ud;
    AnimTable far *atbl;
    signed char vel_x;

    if (g_world_flag_9096) {
        for (i = 0; i < (int)g_entity_count; i++) {
            cur = (byte far *)&g_entities[i];
            if (cur[0x2d] == 0 &&
                *(int far *)(cur + 0x1b) == unit_idx &&
                (*(word far *)(cur + 0x2b) & 0x0AE4U) == 0) {
                cur[0x2d] = 1;
                if ((cur[0x11] == 0 && ovr49_col_blocked(*(int far *)cur)) ||
                    !ovr15_ent_grid_valid((byte)i)) {
                    memmove(ent, cur, sizeof(ent));
                    ent[0x0c] = 0xFF;
                    ovr41_remove_entity(i, 0);
                    return ovr15_place_entity(ent, dir, 1, random_y);
                }
                return 1;
            }
        }
    }

    if (g_entity_count >= 24) {
        return 0;
    }

    u = (byte far *)g_units + unit_idx * 0x37;
    memset(ent, 0, sizeof(ent));
    ent[0x0c] = 0xFF;
    *(byte far * far *)(ent + 0x17) = u;
    *(int far *)(ent + 0x1b) = unit_idx;
    *(UnitDef far * far *)(ent + 0x1d) = &g_unit_defs[u[0x0d]];

    if (!ovr15_battle_active()) {
        u[0x31] = u[0x32];
    }
    ent[0x22] = u[0x32];
    ent[0x21] = u[0x31];

    is_fem = (byte)((*(word far *)(u + 0x16) & 1U) != 0);
    ud = *(byte far * far *)(ent + 0x1d);
    if (u[0x0f] < 10) {
        if (u[0x0f] < 4) {
            atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 3);
        } else {
            atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 7);
        }
    } else {
        atbl = *(AnimTable far * far *)(ud + is_fem * 12 + 11);
    }
    *(AnimTable far * far *)(ent + 0x13) = atbl;
    ent[0x0e] = 0xFF;
    ent[0x2f] = ud[0];

    if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
        if (atbl->frames[4] != NULL) {
            ent[0x11] = 1;
        }
    } else {
        ent[0x11] = (byte)ovr17_rand_range(2);
    }

    vel_x = (signed char)((int)ovr17_rand_range(2) * 2 - 1);
    ent[0x04] = (byte)vel_x;
    if (vel_x > 0) {
        ent[0x0f] = 0;
    } else if (vel_x < 0) {
        ent[0x0f] = 1;
    } else {
        ent[0x0f] = (byte)ovr17_rand_range(2);
    }

    return ovr15_place_entity(ent, dir, 0, random_y);
}

/* 0x25dd: Roll AD&D hit-point gain on level-up (1d4/1d6/1d8 + CON mod, or post-9 flat) */
byte far ovr15_roll_level_hp(byte far *unit)
{
    int hp;
    byte cls;
    byte post9;
    byte die;

    cls = g_unit_defs[unit[0x0d]].extra[0x1a];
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

    if (unit[0x0f] <= 9) {
        hp = (int)ovr21_roll_dice(1, (int)die) + (int)ovr12_get_stat_mod(unit[0x1a], 4);
    } else {
        hp = (int)post9;
    }
    if (hp < 1) {
        hp = 1;
    }
    return (byte)hp;
}

/* 0x26bc: Apply AD&D Prime Requisite +5% / +10% experience point bonus */
dword far ovr15_apply_prime_req_xp(byte far *unit, dword xp)
{
    byte far *reg;
    byte cls;
    int bonus;

    reg = (byte far *)g_temp_allocs[unit[0x1a]];
    cls = g_unit_defs[unit[0x0d]].extra[0x1a];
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
        if (reg[0x2a] >= 16)      bonus = 10;
        else if (reg[0x2a] >= 13) bonus = 5;
        break;
    case 2: /* Cleric: WIS */
        if (reg[0x2b] >= 16)      bonus = 10;
        else if (reg[0x2b] >= 13) bonus = 5;
        break;
    case 3: /* Thief: DEX */
        if (reg[0x2c] >= 16)      bonus = 10;
        else if (reg[0x2c] >= 13) bonus = 5;
        break;
    case 4: /* Dwarf: STR */
        if (reg[0x29] >= 16)      bonus = 10;
        else if (reg[0x29] >= 13) bonus = 5;
        break;
    case 5: /* Elf: STR & INT */
        if (reg[0x29] >= 13 && reg[0x2a] >= 16)      bonus = 10;
        else if (reg[0x29] >= 13 && reg[0x2a] >= 13) bonus = 5;
        break;
    case 6: /* Halfling: STR & DEX */
        if (reg[0x29] >= 13 && reg[0x2c] >= 13)      bonus = 10;
        else if (reg[0x29] >= 13 || reg[0x2c] >= 13) bonus = 5;
        break;
    }

    if (xp != 0UL) {
        xp = (xp * (dword)(bonus + 100)) / 100UL;
    }
    return xp;
}

/* 0x288b: Return 1 if both friendly (0x1000) and enemy (0x2000) forces occupy current view */
byte far ovr15_battle_active(void)
{
    int mx;
    word flags;
    byte i;

    flags = 0;
    mx = ovr24_tile_to_map_x(g_map_seed_y);
    for (i = 0; i < 4; i++) {
        flags |= g_map_flags[g_map_seed_x * 0x94 + (mx + (int)i) - 2] & 0x3000U;
    }
    return (flags == 0x3000U) ? 1 : 0;
}

/* 0x28fa: Update cursor target coordinates from currently selected display entity */
void far ovr15_update_sel_pos(void)
{
    if (g_sel_entity < g_entity_count) {
        g_sel_ent_x = g_entities[g_sel_entity].screen_x;
        g_sel_ent_y = g_entities[g_sel_entity].screen_y - 16;
    }
}

/* 0x2961: Select the leftmost (lowest screen_x, then screen_y) display entity */
byte far ovr15_select_leftmost_ent(void)
{
    int i;
    signed char best;
    word best_x, best_y;

    best = -1;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; i < (int)g_entity_count; i++) {
        if ((word)g_entities[i].screen_x < best_x ||
            ((word)g_entities[i].screen_x == best_x && (word)g_entities[i].screen_y < best_y)) {
            best = (signed char)i;
            best_x = (word)g_entities[i].screen_x;
            best_y = (word)g_entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    g_sel_entity = (byte)best;
    return 1;
}

/* 0x2a0e: Select the rightmost (highest screen_x, then screen_y) display entity */
byte far ovr15_select_rightmost_ent(void)
{
    int i;
    signed char best;
    word best_x, best_y;

    best = -1;
    best_x = 0;
    best_y = 0;
    for (i = 0; i < (int)g_entity_count; i++) {
        if ((word)g_entities[i].screen_x > best_x ||
            ((word)g_entities[i].screen_x == best_x && (word)g_entities[i].screen_y > best_y)) {
            best = (signed char)i;
            best_x = (word)g_entities[i].screen_x;
            best_y = (word)g_entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    g_sel_entity = (byte)best;
    return 1;
}

/* 0x2ab9: Advance selection to next display entity to the right */
byte far ovr15_select_next_ent(void)
{
    word i;
    byte best;
    word best_x, best_y;

    best = 0xFF;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; (int)i < (int)g_entity_count; i++) {
        if (i != (word)g_sel_entity &&
            ((word)g_entities[i].screen_x > (word)g_entities[g_sel_entity].screen_x ||
             (g_entities[i].screen_x == g_entities[g_sel_entity].screen_x &&
              (word)g_entities[i].screen_y > (word)g_entities[g_sel_entity].screen_y)) &&
            ((word)g_entities[i].screen_x < best_x ||
             ((word)g_entities[i].screen_x == best_x && (word)g_entities[i].screen_y < best_y))) {
            best = (byte)i;
            best_x = (word)g_entities[i].screen_x;
            best_y = (word)g_entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    g_sel_entity = best;
    return 1;
}

/* 0x2c18: Move selection to previous display entity to the left */
byte far ovr15_select_prev_ent(void)
{
    word i;
    byte best;
    word best_x, best_y;

    best = 0xFF;
    best_x = 0;
    best_y = 0;
    for (i = 0; (int)i < (int)g_entity_count; i++) {
        if (i != (word)g_sel_entity &&
            ((word)g_entities[i].screen_x < (word)g_entities[g_sel_entity].screen_x ||
             (g_entities[i].screen_x == g_entities[g_sel_entity].screen_x &&
              (word)g_entities[i].screen_y < (word)g_entities[g_sel_entity].screen_y)) &&
            ((word)g_entities[i].screen_x > best_x ||
             ((word)g_entities[i].screen_x == best_x && (word)g_entities[i].screen_y > best_y))) {
            best = (byte)i;
            best_x = (word)g_entities[i].screen_x;
            best_y = (word)g_entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    g_sel_entity = best;
    return 1;
}

/* 0x2d75: Pick an off-screen unit to cull when g_units approaches the 600-unit cap */
word far ovr15_pick_cull_unit(void)
{
    byte reg_idx;
    byte max_enemy_reg, max_friend_reg;
    word max_enemy_cnt, max_friend_cnt;
    byte far *reg;
    byte far *u;
    word start_idx, i;

    max_friend_cnt = 0;
    max_friend_reg = 0xFF;
    max_enemy_cnt = 0;
    max_enemy_reg = 0xFF;

    for (reg_idx = 0; reg_idx < g_temp_alloc_count; reg_idx++) {
        reg = (byte far *)g_temp_allocs[reg_idx];
        if (reg[0x3f] == 0 && *(word far *)(reg + 0x45) > max_friend_cnt) {
            max_friend_reg = reg_idx;
            max_friend_cnt = *(word far *)(reg + 0x45);
        }
        if (reg[0x3f] != 0 && *(word far *)(reg + 0x45) > max_enemy_cnt) {
            max_enemy_reg = reg_idx;
            max_enemy_cnt = *(word far *)(reg + 0x45);
        }
    }

    if (max_enemy_reg != 0xFF && max_enemy_cnt > 14U) {
        start_idx = ovr17_rand_range((int)g_unit_count);
        i = start_idx;
        do {
            u = (byte far *)g_units + i * 0x37;
            if (u[0x1a] == max_enemy_reg &&
                !ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2))) {
                return i;
            }
            i++;
            if (i >= g_unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    if (max_friend_reg != 0xFF && max_friend_cnt > 29U) {
        start_idx = ovr17_rand_range((int)g_unit_count);
        i = start_idx;
        do {
            u = (byte far *)g_units + i * 0x37;
            if (u[0x1a] == max_friend_reg &&
                !ovr23_tile_in_view(*(int far *)(u + 0), *(int far *)(u + 2)) &&
                (u[0x33] & 3) == 0) {
                return i;
            }
            i++;
            if (i >= g_unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    return ovr17_rand_range((int)g_unit_count);
}
