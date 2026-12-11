/*
 * unit_mgr.c: Unit animation table slicer/loader, unit/display-entity lifecycle,
 *             spatial occupancy grid, selection cycling & AD&D HP/XP rules.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.hpp"
#include "globals.hpp"
#include "endian.hpp"

namespace stronghold {

typedef struct PackFrameNode {
    u8 *buf;
    struct PackFrameNode *next;
} PackFrameNode;

/* Slice animation sprite frames from LBM pixels according to AnimSpec array */
AnimTable *unit_slice_anim_table(u8 *pixels, const AnimSpec *specs, u16 count)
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
    const AnimSpec *sp;

    if (engine_ctx().assets.anim_table_count < 0x4F) {
        tbl = &engine_ctx().assets.anim_tables[engine_ctx().assets.anim_table_count];
        engine_ctx().assets.anim_table_count++;
    } else {
        fatal_error(0x36);
        return NULL;
    }

    memset(tbl, 0, sizeof(AnimTable));

    for (spec_i = 0; spec_i < count; spec_i++) {
        sp = &specs[spec_i];
        if (sp->num_frames == 0) {
            break;
        }
        link_ptr = (PackFrameNode **)&tbl->frames[sp->slot];
        tbl->specs[sp->slot] = sp;

        x1 = sp->src_x1;
        y1 = sp->src_y1;
        x2 = sp->src_x2;
        y2 = sp->src_y2;
        height = (i16)((i16)y2 - y1);
        if (height < 0) {
            fatal_error(0x33);
        }

        first_step_ptr = NULL;
        for (frame_i = 0; frame_i < (u16)sp->num_frames; frame_i++) {
            frame_buf = sprite_compress_rect(pixels, (i16)x1, y1, x2, (i16)y2, 0x15);
            frame_buf[6] = 2;
            wr_u16_le(frame_buf + 7, sp->anchor_x);
            wr_u16_le(frame_buf + 9, (u16)sp->anchor_y);

            node = (PackFrameNode *)res_alloc((u32)sizeof(PackFrameNode));
            node->buf = frame_buf;
            node->next = NULL;
            *link_ptr = node;
            link_ptr = &node->next;

            if ((sp->flags & ANIM_FLAG_WALK) == 0) {
                frame_buf[5] = (u8)sp->move_dx;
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
            wr_u32_le(frame_buf + 1, 0UL);

            y1 = (i16)(y1 + (i16)sp->step_y);
            y2 = (u16)(y2 + (u16)sp->step_y);
            if (y2 > 199U) {
                y1 = (i16)(sp->src_y1 % (i16)sp->step_y);
                y2 = (u16)(y1 + height);
                x1 = (u16)(x1 + (u16)sp->step_x);
                x2 = (i16)(x2 + (i16)sp->step_x);
                mark_x1 = (u16)(mark_x1 + (u16)sp->step_x);
                mark_x2 = (u16)(mark_x2 + (u16)sp->step_x);
            }
        }

        if (first_step_ptr != NULL) {
            *first_step_ptr = (u8)(mark_x2 - mark_x1);
        }
    }

    return tbl;
}

/* Load or pack one AnimTable from LBM resource or STRONG.DAT */
AnimTable *unit_load_anim_table(i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode)
{
    LbmImage *lbm;
    AnimTable *tbl;

    if (!pack_mode) {
        return packer_build_anim_table(specs, count);
    }
    lbm = lbm_load(lbm_id, 0, 0);
    gfx_replace_color(lbm->pixels, 0xFF, 0);
    tbl = unit_slice_anim_table(lbm->pixels, specs, (u16)count);
    res_free(lbm->alloc);
    res_free(lbm);
    unit_pack_anim_table(tbl, specs, (i16)count);
    return tbl;
}

/* Allocate 79-slot AnimTable pool sized natively for 32-bit DOS or 64-bit host */
void unit_alloc_anim_tables(void)
{
    engine_ctx().assets.alloc_anim_tables();
}

/* Pack or bind spell FX animations & all 42 unit animation/portrait tables */
void unit_load_anims(char pack_mode)
{
    i16 i, j;
    const UnitDef *def;
    UnitRuntime *rt;
    i16 lbm_id;
    LbmImage *lbm;

    engine_ctx().assets.anim_table_count = 0;
    engine_ctx().assets.fx_anim_table = unit_load_anim_table(0x25, kFxAnims, 9, pack_mode);

    for (i = 0; i < 42; i++) {
        def = &kUnitDefs[i];
        rt  = &engine_ctx().assets.unit_rt[i];
        memset(rt, 0, sizeof(*rt));

        lbm_id = def->anim_lbm_base[0];
        rt->anim_base[0] = unit_load_anim_table(lbm_id, def->anims, def->anim_count, pack_mode);

        lbm_id = def->anim_lbm_base[1];
        if (lbm_id == 0) {
            rt->anim_base[1] = rt->anim_base[0];
        } else {
            rt->anim_base[1] = unit_load_anim_table(lbm_id, def->anims, def->anim_count, pack_mode);
        }

        lbm_id = def->anim_lbm_base[2];
        if (lbm_id == 0) {
            rt->anim_base[2] = rt->anim_base[1];
        } else {
            rt->anim_base[2] = unit_load_anim_table(lbm_id, def->anims, def->anim_count, pack_mode);
        }

        for (j = 0; j < 3; j++) {
            lbm_id = def->anim_lbm_var[j];
            if (lbm_id == 0) {
                rt->anim_var[j] = rt->anim_base[j];
            } else {
                rt->anim_var[j] = unit_load_anim_table(lbm_id, def->anims, def->anim_count, pack_mode);
            }
        }

        for (j = 0; j < 6; j++) {
            lbm_id = def->port_lbm_ids[j];
            if (lbm_id != 0) {
                if (!pack_mode) {
                    rt->port_spr[j] = manifest_next_dat_entry();
                    rt->port_pal[j] = manifest_next_dat_entry();
                } else {
                    lbm = lbm_load(lbm_id, 0, 0);
                    packer_remap_lbm_palette(lbm);
                    rt->port_spr[j] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 0, 0, 0x72, 0x67, 0, 0));
                    rt->port_pal[j] = packer_write_dat_blob(lbm->palette, 0x300UL);
                    packer_free_lbm(lbm);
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
void unit_clear_entities(void)
{
    if (!engine_ctx().battle.view_ents_synced) {
        engine_ctx().battle.entity_count = 0;
        engine_ctx().battle.clear_grids();
    }
    engine_ctx().battle.entities_dirty = 1;
}

/* Mark an entire ground occupancy column as blocked (0xFF) */
void unit_block_ent_col(u16 col2)
{
    u16 row;
    u16 col;

    col = (u16)(col2 >> 1);
    if (col < 105U) {
        for (row = 0; row < 10U; row++) {
            engine_ctx().battle.ent_grid_gnd[row][col] = 0xFF;
        }
    }
}

/* Clear live-sync mark on all display entities */
void unit_unmark_entities(void)
{
    i16 i;

    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        engine_ctx().battle.entities[i].sync_mark = 0;
    }
}

/* Synchronize visible display entities with active units in viewport */
void unit_sync_view_entities(void)
{
    u16 visible[600];
    u16 cnt_b, cnt_a;
    i16 vis_count;
    u16 i;
    i16 idx_a, idx_b;
    Unit *u;

    unit_unmark_entities();
    vis_count = 0;
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if ((u16)u->x >= (u16)(engine_ctx().world.map_seed_y - 2) &&
            (u16)u->x <= (u16)(engine_ctx().world.map_seed_y + 1) &&
            u->y == engine_ctx().world.map_seed_x) {
            visible[vis_count++] = i;
        }
    }

    idx_a = 0;
    idx_b = 0;
    while (idx_b < vis_count || idx_a < vis_count) {
        while (idx_a < vis_count) {
            u = &engine_ctx().world.units[visible[idx_a]];
            if (kUnitDefs[u->unit_type].side == 1) {
                break;
            }
            idx_a++;
        }
        while (idx_b < vis_count) {
            u = &engine_ctx().world.units[visible[idx_b]];
            if (kUnitDefs[u->unit_type].side == 0) {
                break;
            }
            idx_b++;
        }

        if (idx_a < vis_count) {
            u = &engine_ctx().world.units[visible[idx_a]];
            cnt_a = (u16)(((u16)u->count + 15U) / 16U);
        } else {
            cnt_a = 0;
        }
        if (idx_b < vis_count) {
            u = &engine_ctx().world.units[visible[idx_b]];
            cnt_b = (u16)(((u16)u->count + 15U) / 16U);
        } else {
            cnt_b = 0;
        }

        while (cnt_a != 0 || cnt_b != 0) {
            if (cnt_a != 0) {
                unit_add_display_entity((i16)visible[idx_a], 0, (u8)(engine_ctx().battle.view_ents_synced == 0));
                cnt_a--;
            }
            if (cnt_b != 0) {
                unit_add_display_entity((i16)visible[idx_b], 0, (u8)(engine_ctx().battle.view_ents_synced == 0));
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

    for (i = 0; (i16)i < (i16)engine_ctx().battle.entity_count; i++) {
        if (engine_ctx().battle.entities[i].sync_mark == 0) {
            combat_remove_entity((i16)i, 0);
            i--;
        }
    }

    engine_ctx().battle.view_ents_synced = 1;
}

/* Remove a unit record from engine_ctx().world.units and fix up display entity indices */
void unit_remove(u16 unit_idx)
{
    u16 i;
    DisplayEntity *ent;
    Unit *u;
    i16 tx, ty;
    u8 is_monster;
    u8 reg_idx;

    if (engine_ctx().battle.view_ents_synced) {
        for (i = 0; i < (u16)engine_ctx().battle.entity_count; i++) {
            ent = &engine_ctx().battle.entities[i];
            if ((u16)ent->unit_idx == unit_idx && ent->state != 2) {
                ent->state = 2;
                ent->frame_num = 0;
            }
        }
    }

    u = &engine_ctx().world.units[unit_idx];
    tx = u->dest_x;
    ty = u->dest_y;
    is_monster = kUnitDefs[u->unit_type].side;
    reg_idx = u->region_idx;

    if (unit_idx < engine_ctx().world.unit_count - 1U) {
        memmove(&engine_ctx().world.units[unit_idx],
                &engine_ctx().world.units[unit_idx + 1U],
                (size_t)(engine_ctx().world.unit_count - 1U - unit_idx) * sizeof(Unit));
    }

    if (engine_ctx().battle.view_ents_synced) {
        for (i = 0; i < (u16)engine_ctx().battle.entity_count; i++) {
            ent = &engine_ctx().battle.entities[i];
            if ((u16)ent->unit_idx > unit_idx) {
                ent->unit_idx--;
                ent->unit = &engine_ctx().world.units[(u16)ent->unit_idx];
            }
        }
    }

    engine_ctx().world.unit_count--;
    if (is_monster == 0 && (tx != 0 || ty != 0)) {
        sim_update_region_unit(tx, ty, reg_idx, NULL);
    }
    sim_recount_units();
}

/* Return 1 if a friendly garrisoned guard unit already occupies (x, y) */
u8 unit_has_friendly_guard(i16 x, i16 y)
{
    i16 mx;
    u16 i;
    Unit *u;

    mx = offscreen_tile_to_map_x(x);
    for (i = 0; i < engine_ctx().world.unit_count; i++) {
        u = &engine_ctx().world.units[i];
        if ((u->order_flags & UNIT_ORDER_HOME) != 0 &&
            u->home_y == y &&
            offscreen_tile_to_map_x(u->home_x) == mx &&
            (i8)u->region_idx != -1 &&
            engine_ctx().world.regions[u->region_idx]->side == 0) {
            return 1;
        }
    }
    return 0;
}

/* Spawn a new unit record in engine_ctx().world.units and optionally create its display entity */
Unit *unit_spawn(i16 x, i16 y, i16 tx, i16 ty, u8 unit_type, u8 count, u8 region_idx)
{
    u16 idx;
    Unit *u;
    i16 hp;
    u8 hp_gain;
    u8 cls;
    u32 xp;
    u16 flags2;

    if (engine_ctx().world.unit_count > 600U) {
        fatal_error(0x26);
    }

    engine_ctx().world.units_dirty = 1;
    if (engine_ctx().world.enemy_wave < 2) {
        if (engine_ctx().world.unit_count > 0x21BU) {
            unit_remove(unit_pick_cull_unit());
            engine_ctx().world.unit_count--;
        }
    } else if (engine_ctx().world.unit_count > 599U) {
        unit_remove(unit_pick_cull_unit());
        engine_ctx().world.unit_count--;
    }

    u = &engine_ctx().world.units[engine_ctx().world.unit_count];
    memset(u, 0, sizeof(Unit));

    u->home_x = tx;
    u->home_y = ty;
    if (tx == x && ty == y) {
        u->dest_x = 0;
        u->dest_y = 0;
    } else {
        u->dest_x = tx;
        u->dest_y = ty;
    }
    u->x = x;
    u->y = y;
    u->move_dir = 0xFF;
    u->unit_type = unit_type;
    u->xp = 100UL;
    u->status_flags = 0U;
    u->count = count;
    u->region_idx = region_idx;
    u->cur_hp = kUnitDefs[unit_type].base_hp;
    u->max_hp = kUnitDefs[unit_type].base_hp;

    if (engine_ctx().world.regions[region_idx]->char_class != -1) {
        hp = (i16)((i16)kUnitDefs[unit_type].base_hp + (i16)ent_get_stat_mod(region_idx, 4));
        if (hp < 1) {
            hp = 1;
        }
        u->cur_hp = (u8)hp;
        u->max_hp = (u8)hp;
    }

    if (kUnitDefs[unit_type].side == 0) {
        if (!unit_has_friendly_guard(tx, ty)) {
            u->order_flags = UNIT_ORDER_HOME;
        }
    } else if (tx == x && ty == y) {
        u->order_flags = UNIT_ORDER_HOME;
    }

    flags2 = kUnitDefs[unit_type].flags2;
    if ((flags2 & UDEF2_MALE_ONLY) == 0) {
        if ((flags2 & UDEF2_FEMALE_ONLY) == 0) {
            if (rand() <= (RAND_MAX / 2)) {
                u->trait_flags |= UNIT_TRAIT_FEMALE;
            }
        } else {
            u->trait_flags |= UNIT_TRAIT_FEMALE;
        }
    }

    u->level = kUnitDefs[unit_type].base_level;
    if ((engine_ctx().world.regions[region_idx]->flags & REG_FLAG_START_LV5) != 0 &&
        kUnitDefs[unit_type].base_level < 5 &&
        kUnitDefs[unit_type].char_class != -1) {
        while (u->level < 5) {
            hp_gain = unit_roll_level_hp(u);
            u->cur_hp = (u8)(u->cur_hp + hp_gain);
            u->max_hp = (u8)(u->max_hp + hp_gain);
            u->level++;
        }
    }

    cls = (u8)kUnitDefs[unit_type].char_class;
    if ((i8)cls == -1) {
        xp = kXpTables[0][u->level - 1];
    } else {
        xp = kXpTables[cls][u->level - 1];
    }
    if (xp == 0UL) {
        xp = 100UL;
    }
    u->xp = xp;

    idx = engine_ctx().world.unit_count;
    engine_ctx().world.unit_count++;
    sim_recount_units();

    if (engine_ctx().battle.view_ents_synced) {
        if ((u16)u->x >= (u16)(engine_ctx().world.map_seed_y - 2) &&
            (u16)u->x <= (u16)(engine_ctx().world.map_seed_y + 1) &&
            u->y == engine_ctx().world.map_seed_x) {
            unit_add_display_entity((i16)idx, 0, 0);
        }
    }

    return &engine_ctx().world.units[idx];
}

/* Convert/promote an existing unit to a new unit type & region */
void unit_promote(i16 unit_idx, u8 new_type, char region_idx)
{
    Unit *u;
    i16 i;
    DisplayEntity *ent;
    u8 is_fem;
    u8 tier;
    AnimTable *atbl;

    if (region_idx == -1) {
        return;
    }

    engine_ctx().world.units_dirty = 1;
    u = &engine_ctx().world.units[(u16)unit_idx];
    u->move_dir = 0xFF;
    u->unit_type = new_type;
    u->level = kUnitDefs[new_type].base_level;
    u->xp = 100UL;
    u->status_flags = 0U;
    u->trait_flags = 0U;
    u->region_idx = (u8)region_idx;
    u->cur_hp = kUnitDefs[new_type].base_hp;
    u->max_hp = kUnitDefs[new_type].base_hp;

    if (rand() <= (RAND_MAX / 2)) {
        u->trait_flags |= UNIT_TRAIT_FEMALE;
    }

    sim_recount_units();

    if (engine_ctx().battle.view_ents_synced &&
        (u16)u->x >= (u16)(engine_ctx().world.map_seed_y - 2) &&
        (u16)u->x <= (u16)(engine_ctx().world.map_seed_y + 1) &&
        u->y == engine_ctx().world.map_seed_x) {
        for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
            ent = &engine_ctx().battle.entities[i];
            if (ent->unit_idx == unit_idx) {
                ent->target_idx = 0xFF;
                ent->unit_def = &kUnitDefs[u->unit_type];
                ent->cur_hp = u->cur_hp;
                ent->max_hp = u->max_hp;
                is_fem = (u8)((u->trait_flags & UNIT_TRAIT_FEMALE) != 0);
                tier = (u->level < 4) ? 0 : ((u->level < 10) ? 1 : 2);
                atbl = is_fem ? engine_ctx().assets.unit_rt[u->unit_type].anim_var[tier] : engine_ctx().assets.unit_rt[u->unit_type].anim_base[tier];
                ent->anim_tbl = atbl;
                ent->proj_frame = 0xFF;
                ent->side = ent->unit_def->side;
                if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
                    ent->is_flying = (atbl->frames[4] == NULL) ? 0 : 1;
                } else {
                    ent->is_flying = (u8)res_rand_range(2);
                }
                audio_play_sfx_pan(0x1B, 0, (u16)audio_screen_x_to_pan(&ent->x));
            }
        }
    }
}

/* Split a unit stack in half into a new engine_ctx().world.units slot */
void unit_split(i16 unit_idx)
{
    u16 new_idx;
    u16 moved;
    i16 i;
    u8 toggle;
    Unit *src;
    Unit *dst;
    DisplayEntity *ent;

    if (engine_ctx().world.unit_count > 600U) {
        fatal_error(0x26);
    }
    if (engine_ctx().world.unit_count == 600U) {
        return;
    }

    src = &engine_ctx().world.units[(u16)unit_idx];
    dst = &engine_ctx().world.units[engine_ctx().world.unit_count];
    *dst = *src;
    dst->count = (u8)(src->count >> 1);
    src->count = (u8)(src->count - dst->count);

    new_idx = engine_ctx().world.unit_count;
    moved = (u16)dst->count;
    engine_ctx().world.unit_count++;
    sim_recount_units();

    if (engine_ctx().battle.view_ents_synced) {
        toggle = 0;
        for (i = 0; i < (i16)engine_ctx().battle.entity_count && moved != 0; i++) {
            ent = &engine_ctx().battle.entities[i];
            if (ent->unit_idx == unit_idx) {
                if (!toggle) {
                    ent->unit_idx = (i16)new_idx;
                    ent->unit = &engine_ctx().world.units[new_idx];
                    moved--;
                }
                toggle = (u8)(!toggle);
            }
        }
    }
}

/* Copy string into g_capitalize_buf and capitalize first letter */
char *unit_capitalize_temp(const char *src)
{
    g_capitalize_buf = res_realloc(g_capitalize_buf, (u32)(strlen(src) + 1U));
    strcpy((char *)g_capitalize_buf, src);
    ((char *)g_capitalize_buf)[0] = (char)toupper((unsigned char)((char *)g_capitalize_buf)[0]);
    return (char *)g_capitalize_buf;
}

/* Copy lord name into dst and capitalize first letter */
char *unit_format_lord_name(char *dst, const void *lord)
{
    strcpy(dst, (char *)lord);
    dst[0] = (char)toupper((unsigned char)dst[0]);
    return dst;
}

/* Pack all linked animation frame chains in an AnimTable into STRONG.DAT */
void unit_pack_anim_table(AnimTable *tbl, const AnimSpec *specs, i16 count)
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
                wr_u32_le(cur->buf + 1, 0UL);
                if (first) {
                    tbl->frames[slot] = packer_pack_typed(cur->buf);
                } else {
                    (void)packer_pack_typed(cur->buf);
                }
                res_free(cur);
                first = 0;
                cur = next;
            }
        }
    }
}

/* Verify that a display entity's occupancy grid footprint matches its ID */
u8 unit_ent_grid_valid(u8 ent_idx)
{
    DisplayEntity *ent = &engine_ctx().battle.entities[ent_idx];
    i16 ex = ent->x;
    i16 ey = ent->y;
    const AnimSpec *spr;
    i16 row, x1, x2, x;

    if ((ey < 20 || ent->flee_state == 1) && ex < 0xD3 && ex >= 0) {
        spr = ent->anim_tbl->specs[ent->frame_idx];
        row = (i16)(ey >> 1);
        if (row < 0) {
            row = 0;
        }
        if (row > 8) {
            row = 8;
        }
        x1 = (i16)((ex - spr->half_width) >> 1);
        x2 = (i16)((ex + spr->half_width) >> 1);
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        if (x2 < x1) {
            fatal_error(0x25);
        }
        if (ent->is_flying == 0) {
            for (x = x1; x <= x2; x++) {
                if (engine_ctx().battle.ent_grid_gnd[row][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (engine_ctx().battle.ent_grid_gnd[row + 1][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
        } else {
            for (x = x1; x <= x2; x++) {
                if (engine_ctx().battle.ent_grid_air[row][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
            for (x = x1; x <= x2; x++) {
                if (engine_ctx().battle.ent_grid_air[row + 1][x] != (u8)(ent_idx + 1)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/* Compute default vertical screen Y coordinate for a display entity */
i16 unit_calc_ent_y(DisplayEntity *ent)
{
    AnimTable *atbl = ent->anim_tbl;
    const AnimSpec *spr;
    i16 col;

    if (ent->is_flying == 0) {
        spr = atbl->specs[0];
        col = ent_clamp_x(ent->x);
        return (i16)(spr->anchor_y - (i16)g_terrain_y[col] + 0x93);
    } else {
        spr = atbl->specs[4];
        col = ent_clamp_x(ent->x);
        return (i16)(spr->anchor_y - (i16)g_terrain_y[col] + 0xAC);
    }
}

/* Find non-colliding X/Y slot and insert display entity sorted by Y into engine_ctx().battle.entities */
u8 unit_place_entity(DisplayEntity *ent, i16 dir, u8 keep_pos, u8 random_y)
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
            ent->y = (i16)res_rand_range(20);
        } else if (dir == 0) {
            slot = (i16)(ent->unit->x - engine_ctx().world.map_seed_y + 2);
            if (slot < 0) slot = 0;
            if (slot > 3) slot = 3;
            ent->x = start_x_tbl[slot];
            if (!random_y) {
                ent->y = 0x20;
            } else {
                ent->y = (i16)res_rand_range(20);
            }
        } else {
            ent->x = 0xD2;
            ent->y = (i16)res_rand_range(20);
        }
    }

    init_x = ent->x;
    step = (init_x < 0x6A) ? 1 : -1;
    battle_update_ent_screen(ent);

    for (;;) {
        if ((ent->is_flying != 0 || !battle_col_blocked(ent->x)) &&
            !battle_ent_collides(ent)) {
            if (ent->y == 0x20) {
                ent->y = unit_calc_ent_y(ent);
            }
            ins_idx = 0;
            while (ins_idx < (i16)engine_ctx().battle.entity_count &&
                   engine_ctx().battle.entities[ins_idx].y < ent->y) {
                ins_idx++;
            }
            if (ins_idx < (i16)engine_ctx().battle.entity_count) {
                memmove(&engine_ctx().battle.entities[ins_idx + 1], &engine_ctx().battle.entities[ins_idx],
                        (size_t)((i16)engine_ctx().battle.entity_count - ins_idx) * sizeof(DisplayEntity));
            }
            ent->sync_mark = 1;
            memcpy(&engine_ctx().battle.entities[ins_idx], ent, sizeof(DisplayEntity));
            ent_shift_grid((i16)(ins_idx + 1));
            battle_mark_ent_grid((u8)(ins_idx + 1), &engine_ctx().battle.entities[ins_idx]);
            engine_ctx().battle.entity_count++;

            for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
                DisplayEntity *other = &engine_ctx().battle.entities[i];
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
            ent->y = (i16)res_rand_range(20);
        }
        battle_update_ent_screen(ent);
    }
}

/* Reuse or allocate a DisplayEntity for unit_idx in the current viewport */
u8 unit_add_display_entity(i16 unit_idx, i16 dir, u8 random_y)
{
    DisplayEntity ent;
    u8 is_fem;
    u8 tier;
    i16 i;
    Unit *u;
    DisplayEntity *cur;
    AnimTable *atbl;
    i8 vel_x;

    if (engine_ctx().battle.view_ents_synced) {
        for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
            cur = &engine_ctx().battle.entities[i];
            if (cur->sync_mark == 0 &&
                cur->unit_idx == unit_idx &&
                (cur->status_flags & ENT_STATUS_INCAPACITATED) == 0) {
                cur->sync_mark = 1;
                if ((cur->is_flying == 0 && battle_col_blocked(cur->x)) ||
                    !unit_ent_grid_valid((u8)i)) {
                    memcpy(&ent, cur, sizeof(ent));
                    ent.target_idx = 0xFF;
                    combat_remove_entity(i, 0);
                    return unit_place_entity(&ent, dir, 1, random_y);
                }
                return 1;
            }
        }
    }

    if (engine_ctx().battle.entity_count >= 24) {
        return 0;
    }

    u = &engine_ctx().world.units[(u16)unit_idx];
    memset(&ent, 0, sizeof(ent));
    ent.target_idx = 0xFF;
    ent.unit = u;
    ent.unit_idx = unit_idx;
    ent.unit_def = &kUnitDefs[u->unit_type];

    if (!unit_battle_active()) {
        u->cur_hp = u->max_hp;
    }
    ent.max_hp = u->max_hp;
    ent.cur_hp = u->cur_hp;

    is_fem = (u8)((u->trait_flags & UNIT_TRAIT_FEMALE) != 0);
    tier = (u->level < 4) ? 0 : ((u->level < 10) ? 1 : 2);
    atbl = is_fem ? engine_ctx().assets.unit_rt[u->unit_type].anim_var[tier] : engine_ctx().assets.unit_rt[u->unit_type].anim_base[tier];
    ent.anim_tbl = atbl;
    ent.proj_frame = 0xFF;
    ent.side = ent.unit_def->side;

    if (atbl->frames[4] == NULL || atbl->frames[0] == NULL) {
        if (atbl->frames[4] != NULL) {
            ent.is_flying = 1;
        }
    } else {
        ent.is_flying = (u8)res_rand_range(2);
    }

    vel_x = (i8)((i16)res_rand_range(2) * 2 - 1);
    ent.dx = vel_x;
    if (vel_x > 0) {
        ent.facing = 0;
    } else if (vel_x < 0) {
        ent.facing = 1;
    } else {
        ent.facing = (u8)res_rand_range(2);
    }

    return unit_place_entity(&ent, dir, 0, random_y);
}

/* Roll AD&D hit-point gain on level-up (1d4/1d6/1d8 + CON mod, or post-9 flat) */
u8 unit_roll_level_hp(Unit *unit)
{
    i16 hp;
    u8 cls;
    u8 post9;
    u8 die;

    cls = (u8)kUnitDefs[unit->unit_type].char_class;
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

    if (unit->level <= 9) {
        hp = (i16)((i16)lord_roll_dice(1, (i16)die) + (i16)ent_get_stat_mod(unit->region_idx, 4));
    } else {
        hp = (i16)post9;
    }
    if (hp < 1) {
        hp = 1;
    }
    return (u8)hp;
}

/* Apply AD&D Prime Requisite +5% / +10% experience point bonus */
u32 unit_apply_prime_req_xp(Unit *unit, u32 xp)
{
    Region *reg;
    u8 cls;
    i16 bonus;

    reg = engine_ctx().world.regions[unit->region_idx].get();
    cls = (u8)kUnitDefs[unit->unit_type].char_class;
    if (cls == 0xFF) {
        cls = 0;
    }

    bonus = 0;
    switch (cls) {
    case 0: /* Fighter: STR */
        if (reg->abilities[0] >= 16)      bonus = 10;
        else if (reg->abilities[0] >= 13) bonus = 5;
        break;
    case 1: /* Mage: INT */
        if (reg->abilities[1] >= 16)      bonus = 10;
        else if (reg->abilities[1] >= 13) bonus = 5;
        break;
    case 2: /* Cleric: WIS */
        if (reg->abilities[2] >= 16)      bonus = 10;
        else if (reg->abilities[2] >= 13) bonus = 5;
        break;
    case 3: /* Thief: DEX */
        if (reg->abilities[3] >= 16)      bonus = 10;
        else if (reg->abilities[3] >= 13) bonus = 5;
        break;
    case 4: /* Dwarf: STR */
        if (reg->abilities[0] >= 16)      bonus = 10;
        else if (reg->abilities[0] >= 13) bonus = 5;
        break;
    case 5: /* Elf: STR & INT */
        if (reg->abilities[0] >= 13 && reg->abilities[1] >= 16)      bonus = 10;
        else if (reg->abilities[0] >= 13 && reg->abilities[1] >= 13) bonus = 5;
        break;
    case 6: /* Halfling: STR & DEX */
        if (reg->abilities[0] >= 13 && reg->abilities[3] >= 13)      bonus = 10;
        else if (reg->abilities[0] >= 13 || reg->abilities[3] >= 13) bonus = 5;
        break;
    }

    if (xp != 0UL) {
        xp = (xp * (u32)(bonus + 100)) / 100UL;
    }
    return xp;
}

/* Return 1 if both friendly (0x1000) and enemy (0x2000) forces occupy current view */
u8 unit_battle_active(void)
{
    i16 mx;
    u16 flags;
    u8 i;

    flags = 0;
    mx = offscreen_tile_to_map_x(engine_ctx().world.map_seed_y);
    for (i = 0; i < 4; i++) {
        flags |= engine_ctx().world.map_flags[(i32)engine_ctx().world.map_seed_x * 0x94 + (mx + (i16)i) - 2] & 0x3000U;
    }
    return (flags == 0x3000U) ? 1 : 0;
}

/* Update cursor target coordinates from currently selected display entity */
void unit_update_sel_pos(void)
{
    if (engine_ctx().battle.sel_entity < engine_ctx().battle.entity_count) {
        engine_ctx().battle.sel_ent_x = engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_x;
        engine_ctx().battle.sel_ent_y = (i16)(engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_y - 16);
    }
}

/* Select the leftmost (lowest screen_x, then screen_y) display entity */
u8 unit_select_leftmost_ent(void)
{
    i16 i;
    i8 best;
    u16 best_x, best_y;

    best = -1;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        if ((u16)engine_ctx().battle.entities[i].screen_x < best_x ||
            ((u16)engine_ctx().battle.entities[i].screen_x == best_x && (u16)engine_ctx().battle.entities[i].screen_y < best_y)) {
            best = (i8)i;
            best_x = (u16)engine_ctx().battle.entities[i].screen_x;
            best_y = (u16)engine_ctx().battle.entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    engine_ctx().battle.sel_entity = (u8)best;
    return 1;
}

/* Select the rightmost (highest screen_x, then screen_y) display entity */
u8 unit_select_rightmost_ent(void)
{
    i16 i;
    i8 best;
    u16 best_x, best_y;

    best = -1;
    best_x = 0;
    best_y = 0;
    for (i = 0; i < (i16)engine_ctx().battle.entity_count; i++) {
        if ((u16)engine_ctx().battle.entities[i].screen_x > best_x ||
            ((u16)engine_ctx().battle.entities[i].screen_x == best_x && (u16)engine_ctx().battle.entities[i].screen_y > best_y)) {
            best = (i8)i;
            best_x = (u16)engine_ctx().battle.entities[i].screen_x;
            best_y = (u16)engine_ctx().battle.entities[i].screen_y;
        }
    }
    if (best == -1) {
        return 0;
    }
    engine_ctx().battle.sel_entity = (u8)best;
    return 1;
}

/* Advance selection to next display entity to the right */
u8 unit_select_next_ent(void)
{
    u16 i;
    u8 best;
    u16 best_x, best_y;

    best = 0xFF;
    best_x = 0x7FFFU;
    best_y = 0x7FFFU;
    for (i = 0; (i16)i < (i16)engine_ctx().battle.entity_count; i++) {
        if (i != (u16)engine_ctx().battle.sel_entity &&
            ((u16)engine_ctx().battle.entities[i].screen_x > (u16)engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_x ||
             (engine_ctx().battle.entities[i].screen_x == engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_x &&
              (u16)engine_ctx().battle.entities[i].screen_y > (u16)engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_y)) &&
            ((u16)engine_ctx().battle.entities[i].screen_x < best_x ||
             ((u16)engine_ctx().battle.entities[i].screen_x == best_x && (u16)engine_ctx().battle.entities[i].screen_y < best_y))) {
            best = (u8)i;
            best_x = (u16)engine_ctx().battle.entities[i].screen_x;
            best_y = (u16)engine_ctx().battle.entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    engine_ctx().battle.sel_entity = best;
    return 1;
}

/* Move selection to previous display entity to the left */
u8 unit_select_prev_ent(void)
{
    u16 i;
    u8 best;
    u16 best_x, best_y;

    best = 0xFF;
    best_x = 0;
    best_y = 0;
    for (i = 0; (i16)i < (i16)engine_ctx().battle.entity_count; i++) {
        if (i != (u16)engine_ctx().battle.sel_entity &&
            ((u16)engine_ctx().battle.entities[i].screen_x < (u16)engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_x ||
             (engine_ctx().battle.entities[i].screen_x == engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_x &&
              (u16)engine_ctx().battle.entities[i].screen_y < (u16)engine_ctx().battle.entities[engine_ctx().battle.sel_entity].screen_y)) &&
            ((u16)engine_ctx().battle.entities[i].screen_x > best_x ||
             ((u16)engine_ctx().battle.entities[i].screen_x == best_x && (u16)engine_ctx().battle.entities[i].screen_y > best_y))) {
            best = (u8)i;
            best_x = (u16)engine_ctx().battle.entities[i].screen_x;
            best_y = (u16)engine_ctx().battle.entities[i].screen_y;
        }
    }
    if (best == 0xFF) {
        return 0;
    }
    engine_ctx().battle.sel_entity = best;
    return 1;
}

/* Pick an off-screen unit to cull when engine_ctx().world.units approaches the 600-unit cap */
u16 unit_pick_cull_unit(void)
{
    u8 reg_idx;
    u8 max_enemy_reg, max_friend_reg;
    u16 max_enemy_cnt, max_friend_cnt;
    Region *reg;
    Unit *u;
    u16 start_idx, i;
    u16 cnt;

    max_friend_cnt = 0;
    max_friend_reg = 0xFF;
    max_enemy_cnt = 0;
    max_enemy_reg = 0xFF;

    for (reg_idx = 0; reg_idx < engine_ctx().world.region_count; reg_idx++) {
        reg = engine_ctx().world.regions[reg_idx].get();
        cnt = reg->total_units;
        if (reg->side == 0 && cnt > max_friend_cnt) {
            max_friend_reg = reg_idx;
            max_friend_cnt = cnt;
        }
        if (reg->side != 0 && cnt > max_enemy_cnt) {
            max_enemy_reg = reg_idx;
            max_enemy_cnt = cnt;
        }
    }

    if (max_enemy_reg != 0xFF && max_enemy_cnt > 14U) {
        start_idx = res_rand_range((i16)engine_ctx().world.unit_count);
        i = start_idx;
        do {
            u = &engine_ctx().world.units[i];
            if (u->region_idx == max_enemy_reg &&
                !build_tile_in_view(u->x, u->y)) {
                return i;
            }
            i++;
            if (i >= engine_ctx().world.unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    if (max_friend_reg != 0xFF && max_friend_cnt > 29U) {
        start_idx = res_rand_range((i16)engine_ctx().world.unit_count);
        i = start_idx;
        do {
            u = &engine_ctx().world.units[i];
            if (u->region_idx == max_friend_reg &&
                !build_tile_in_view(u->x, u->y) &&
                (u->order_flags & (UNIT_ORDER_READY | UNIT_ORDER_HOME)) == 0) {
                return i;
            }
            i++;
            if (i >= engine_ctx().world.unit_count) {
                i = 0;
            }
        } while (i != start_idx);
    }

    return res_rand_range((i16)engine_ctx().world.unit_count);
}

} // namespace stronghold
