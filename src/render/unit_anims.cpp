/*
 * unit_anims.cpp: Unit & spell FX sprite-sheet animation table slicing,
 *                 packing, and STRONG.DAT loading into AssetStore.
 */
#include <cstring>

#include "data_tables.hpp"
#include "endian.hpp"
#include "gfx.hpp"

namespace stronghold {

/* Slice animation sprite frames from LBM pixels according to AnimSpec array */
AnimTable *unit_slice_anim_table(AssetStore &assets, u8 *pixels, const AnimSpec *specs, u16 count)
{
    AnimTable *tbl;
    u16 mark_x2 = 0U;
    u16 mark_x1 = 0U;

    if (assets.anim_table_count < 0x4FU) {
        tbl = &assets.anim_tables[assets.anim_table_count];
        assets.anim_table_count++;
    } else {
        assets.fatal_error(0x36);
    }

    std::memset(tbl, 0, sizeof(AnimTable));

    for (u16 spec_i = 0U; spec_i < count; spec_i++) {
        const AnimSpec *sp = &specs[spec_i];
        if (sp->num_frames == 0U) {
            break;
        }
        PackFrameNode **link_ptr = reinterpret_cast<PackFrameNode **>(&tbl->frames[sp->slot]);
        tbl->specs[sp->slot] = sp;

        u16 x1 = sp->src_x1;
        i16 y1 = sp->src_y1;
        i16 x2 = sp->src_x2;
        u16 y2 = sp->src_y2;
        const i16 height = static_cast<i16>(static_cast<i16>(y2) - y1);
        if (height < 0) {
            assets.fatal_error(0x33);
        }

        u8 *first_step_ptr = nullptr;
        for (u16 frame_i = 0U; frame_i < static_cast<u16>(sp->num_frames); frame_i++) {
            u8 *frame_buf = sprite_compress_rect(assets, pixels, static_cast<i16>(x1), y1, x2, static_cast<i16>(y2), 0x15U);
            frame_buf[6] = 2U;
            wr_u16_le(frame_buf + 7, sp->anchor_x);
            wr_u16_le(frame_buf + 9, static_cast<u16>(sp->anchor_y));

            PackFrameNode *node = static_cast<PackFrameNode *>(assets.alloc(static_cast<u32>(sizeof(PackFrameNode))));
            node->buf = frame_buf;
            node->next = nullptr;
            *link_ptr = node;
            link_ptr = &node->next;

            if ((sp->flags & ANIM_FLAG_WALK) == 0U) {
                frame_buf[5] = static_cast<u8>(sp->move_dx);
            } else {
                const u32 row_off = static_cast<u32>(y2) * 320U + 320U;
                if (frame_i == 0U) {
                    u16 found = 0U;
                    u16 scan_x = x1;
                    while (found < 2U) {
                        if (static_cast<u32>(scan_x) > static_cast<u32>(static_cast<u16>(x2)) + row_off) {
                            assets.fatal_error(9);
                        }
                        if (pixels[row_off + scan_x] == 0xFEU) {
                            if (found == 0U) {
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
                    u16 scan_x = x1;
                    while (pixels[row_off + scan_x] != 0xFEU) {
                        if (static_cast<u32>(scan_x) > static_cast<u32>(static_cast<u16>(x2)) + row_off) {
                            assets.fatal_error(9);
                        }
                        scan_x++;
                    }
                    frame_buf[5] = static_cast<u8>(mark_x2 - scan_x);
                    mark_x2 = scan_x;
                }
            }

            frame_buf[0] = 4U;
            wr_u32_le(frame_buf + 1, 0UL);

            y1 = static_cast<i16>(y1 + static_cast<i16>(sp->step_y));
            y2 = static_cast<u16>(y2 + static_cast<u16>(sp->step_y));
            if (y2 > 199U) {
                y1 = static_cast<i16>(sp->src_y1 % static_cast<i16>(sp->step_y));
                y2 = static_cast<u16>(y1 + height);
                x1 = static_cast<u16>(x1 + static_cast<u16>(sp->step_x));
                x2 = static_cast<i16>(x2 + static_cast<i16>(sp->step_x));
                mark_x1 = static_cast<u16>(mark_x1 + static_cast<u16>(sp->step_x));
                mark_x2 = static_cast<u16>(mark_x2 + static_cast<u16>(sp->step_x));
            }
        }

        if (first_step_ptr != nullptr) {
            *first_step_ptr = static_cast<u8>(mark_x2 - mark_x1);
        }
    }

    return tbl;
}

/* Load or pack one AnimTable from LBM resource or STRONG.DAT */
AnimTable *unit_load_anim_table(AssetStore &assets, i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode, u8 debug_flag)
{
    if (!pack_mode) {
        return packer_build_anim_table(assets, specs, count);
    }
    LbmImage *lbm = lbm_load(assets, lbm_id, 0, 0, debug_flag);
    gfx_replace_color(lbm->pixels, 0xFFU, 0U);
    AnimTable *tbl = unit_slice_anim_table(assets, lbm->pixels, specs, static_cast<u16>(count));
    assets.free(lbm->alloc);
    assets.free(lbm);
    unit_pack_anim_table(assets, tbl, specs, static_cast<i16>(count), debug_flag);
    return tbl;
}

/* Allocate 79-slot AnimTable pool sized natively for 32-bit DOS or 64-bit host */
void unit_alloc_anim_tables(AssetStore &assets)
{
    assets.alloc_anim_tables();
}

/* Pack or bind spell FX animations & all 42 unit animation/portrait tables */
void unit_load_anims(AssetStore &assets, char pack_mode, u8 debug_flag)
{
    assets.anim_table_count = 0U;
    assets.fx_anim_table = unit_load_anim_table(assets, 0x25, kFxAnims, 9U, pack_mode, debug_flag);

    for (i16 i = 0; i < 42; i++) {
        const UnitDef *def = &kUnitDefs[i];
        UnitRuntime *rt = &assets.unit_rt[static_cast<size_t>(i)];
        std::memset(rt, 0, sizeof(*rt));

        i16 lbm_id = def->anim_lbm_base[0];
        rt->anim_base[0] = unit_load_anim_table(assets, lbm_id, def->anims, def->anim_count, pack_mode, debug_flag);

        lbm_id = def->anim_lbm_base[1];
        if (lbm_id == 0) {
            rt->anim_base[1] = rt->anim_base[0];
        } else {
            rt->anim_base[1] = unit_load_anim_table(assets, lbm_id, def->anims, def->anim_count, pack_mode, debug_flag);
        }

        lbm_id = def->anim_lbm_base[2];
        if (lbm_id == 0) {
            rt->anim_base[2] = rt->anim_base[1];
        } else {
            rt->anim_base[2] = unit_load_anim_table(assets, lbm_id, def->anims, def->anim_count, pack_mode, debug_flag);
        }

        for (i16 j = 0; j < 3; j++) {
            lbm_id = def->anim_lbm_var[j];
            if (lbm_id == 0) {
                rt->anim_var[j] = rt->anim_base[j];
            } else {
                rt->anim_var[j] = unit_load_anim_table(assets, lbm_id, def->anims, def->anim_count, pack_mode, debug_flag);
            }
        }

        for (i16 j = 0; j < 6; j++) {
            lbm_id = def->port_lbm_ids[j];
            if (lbm_id != 0) {
                if (!pack_mode) {
                    rt->port_spr[j] = manifest_next_dat_entry(assets);
                    rt->port_pal[j] = manifest_next_dat_entry(assets);
                } else {
                    LbmImage *lbm = lbm_load(assets, lbm_id, 0, 0, debug_flag);
                    packer_remap_lbm_palette(lbm);
                    rt->port_spr[j] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 0x72, 0x67, 0, 0), debug_flag);
                    rt->port_pal[j] = packer_write_dat_blob(assets, lbm->palette, 0x300UL);
                    packer_free_lbm(assets, lbm);
                }
            }
        }

        if (rt->port_spr[1] == nullptr && rt->port_spr[0] != nullptr) {
            rt->port_spr[1] = rt->port_spr[0];
            rt->port_pal[1] = rt->port_pal[0];
        }

        for (i16 j = 2; j < 6; j = static_cast<i16>(j + 2)) {
            if (rt->port_spr[j + 1] == nullptr && rt->port_spr[j - 1] != nullptr) {
                rt->port_spr[j + 1] = rt->port_spr[j - 1];
                rt->port_pal[j + 1] = rt->port_pal[j - 1];
            }
            if (rt->port_spr[j] == nullptr && rt->port_spr[j - 2] != nullptr) {
                rt->port_spr[j] = rt->port_spr[j - 2];
                rt->port_pal[j] = rt->port_pal[j - 2];
            }
        }
    }
}

/* Pack all linked animation frame chains in an AnimTable into STRONG.DAT */
void unit_pack_anim_table(AssetStore &assets, AnimTable *tbl, const AnimSpec *specs, i16 count, u8 debug_flag)
{
    for (i16 i = 0; i < count; i++) {
        const u8 slot = specs[i].slot;
        if (tbl->frames[slot] != nullptr) {
            u8 first = 1U;
            PackFrameNode *cur = reinterpret_cast<PackFrameNode *>(tbl->frames[slot]);
            tbl->frames[slot] = nullptr;
            while (cur != nullptr) {
                PackFrameNode *next = cur->next;
                wr_u32_le(cur->buf + 1, 0UL);
                if (first != 0U) {
                    tbl->frames[slot] = packer_pack_typed(assets, cur->buf, debug_flag);
                } else {
                    (void)packer_pack_typed(assets, cur->buf, debug_flag);
                }
                assets.free(cur);
                first = 0U;
                cur = next;
            }
        }
    }
}

} // namespace stronghold
