/*
 * manifest_ui.c: STRONG.DAT master asset manifest (part 3) — UI strips, seasonal sky
 *                banners, scene backdrops, help texts & col-1 building helpers.
 */
#include <stdio.h>
#include "data_tables.hpp"
#include "gfx.hpp"
namespace stronghold {

/* 0x0000: Pack or bind the 34 in-game help/report text files */
void manifest_load_help_texts(AssetStore &assets, char pack_mode)
{
    u8 i;
    const char *names[34] = {
        "help0.txt", "help1.txt", "help2.txt", "help3.txt", "help4.txt", "help5.txt",
        "help6.txt", "help7.txt", "text1.txt", "text2.txt", "text3.txt", "text4.txt",
        "text5.txt", "text6.txt", "house1.txt", "house2.txt", "house3.txt", "house4.txt",
        "house5.txt", "hung1.txt", "hung2.txt", "hung3.txt", "hung4.txt", "hung5.txt",
        "incom1.txt", "incom2.txt", "incom3.txt", "incom4.txt", "incom5.txt", "cflow1.txt",
        "cflow2.txt", "cflow3.txt", "cflow4.txt", "cflow5.txt"
    };

    for (i = 0; i < 34; i++) {
        if (pack_mode) {
            assets.help_entries[i] = packer_pack_file(assets, names[i], 0);
        } else {
            assets.help_entries[i] = manifest_next_dat_entry(assets);
        }
    }
}

/* 0x0086: Pack or bind remaining buildings, UI strips, skies, sounds, anims & scenes */
void manifest_load_assets(AssetStore &assets, HudState &hud, char pack_mode, u8 debug_flag)
{
    u8 *p = NULL;
    LbmImage *lbm = NULL;
    i16 i;
    i16 row;

    row = 0xda;
    if (pack_mode) {
        manifest_pack_bldg_col1(assets, row, 0x1fd, 0x1fe, debug_flag);
    } else {
        manifest_load_bldg_col1(assets, row);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_mirror_bldg_3x3(assets, row + 3);
    packer_mirror_bldg_3x3(assets, row + 6);
    row = 0xe3;
    if (pack_mode) {
        manifest_pack_bldg_col1(assets, row, 0x1ff, 0x200, debug_flag);
    } else {
        manifest_load_bldg_col1(assets, row);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_mirror_bldg_3x3(assets, row + 3);
    packer_mirror_bldg_3x3(assets, row + 6);
    row = 0xec;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x20f);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets.bldg_sprites_a[row + i][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            assets.bldg_sprites_a[row + i][1] = manifest_next_dat_entry(assets);
        }
        assets.bldg_sprites_a[row + i][0] = assets.bldg_sprites_a[row + i][1];
        assets.bldg_sprites_a[row + i][2] = assets.bldg_sprites_a[row + i][1];
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
    }
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x210);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets.bldg_sprites_b[row + i][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            assets.bldg_sprites_b[row + i][1] = manifest_next_dat_entry(assets);
        }
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
    }
    packer_mirror_bldg_3x3(assets, row);
    row = 0xef;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x211);
        assets.bldg_sprites_a[row + 8][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets.bldg_sprites_a[row + 7][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets.bldg_sprites_a[row + 6][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets.bldg_sprites_a[row + 5][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets.bldg_sprites_a[row + 4][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets.bldg_sprites_a[row + 3][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 99, 64, 26, -1));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, -1));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 0, 299, 64, 26, -1));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row + 8][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 7][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 6][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 5][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 4][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 3][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_mirror_bldg_3x3(assets, row + 3);
    packer_mirror_bldg_3x3(assets, row + 6);
    for (i = 0; i < 3; i++) {
        assets.bldg_sprites_a[0][i] = NULL;
    }
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 10);
        assets.hud_overlay_sprite = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 12, 7, 222, 150, -12, -7));
        assets.hud_frame_sprite = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 239, 7, 308, 54));
        packer_free_lbm(assets, lbm);
    } else {
        assets.hud_overlay_sprite = manifest_next_dat_entry(assets);
        assets.hud_frame_sprite = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 14);
        hud.pal_hdr[0] = lbm->pixels[0x664aU];
        hud.pal_hdr[1] = lbm->pixels[0x6f21U];
        hud.pal_hdr[2] = lbm->pixels[0x7416U];
        hud.pal_hdr[3] = lbm->pixels[0x5ecfU];
        hud.pal_hdr[4] = lbm->pixels[0x6f1fU];
        hud.pal_hdr[5] = lbm->pixels[0x664cU];
        hud.pal_hdr[6] = lbm->pixels[0x933eU];
        hud.pal_hdr[7] = lbm->pixels[0x936eU];
        assets.pal_hdr_entry = packer_write_dat_blob(assets, hud.pal_hdr.data(), 8);
        assets.panel_bgs[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 234, 64, 314, 120));
        assets.tri_corner = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 208, 158, 228, 176));
        assets.hud_buttons[8] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 179, 180, 198, 196));
        assets.hud_buttons[7] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 207, 180, 226, 196));
        assets.hud_buttons[6] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 38, 181, 57, 196));
        assets.hud_buttons[5] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 9, 181, 24, 196));
        packer_free_lbm(assets, lbm);
    } else {
        assets.pal_hdr_entry = manifest_next_dat_entry(assets);
        assets.panel_bgs[1] = manifest_next_dat_entry(assets);
        assets.tri_corner = manifest_next_dat_entry(assets);
        assets.hud_buttons[8] = manifest_next_dat_entry(assets);
        assets.hud_buttons[7] = manifest_next_dat_entry(assets);
        assets.hud_buttons[6] = manifest_next_dat_entry(assets);
        assets.hud_buttons[5] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x7f);
        assets.mini_tri_bg = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 245, 116, 267, 128));
        assets.panel_bgs[0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 292, 114, 314, 133));
        assets.bottom_bar_sprite = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 221, 157, 228, 198));
        packer_free_lbm(assets, lbm);
    } else {
        assets.mini_tri_bg = manifest_next_dat_entry(assets);
        assets.panel_bgs[0] = manifest_next_dat_entry(assets);
        assets.bottom_bar_sprite = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 15, 0, 0);
        assets.pal_entry = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.panel_bgs[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 230, 57, 314, 113));
        assets.backdrop_sprite = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        assets.msg_box_sprite = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 29, 156, 207, 199));
        assets.hud_buttons[4] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 9, 181, 28, 196));
        assets.hud_buttons[0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 223, 8, 237, 50));
        assets.msg_frame_icon = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 6, 156, 28, 171));
        assets.powerbar_bg = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 208, 157, 229, 198));
        packer_free_lbm(assets, lbm);
    } else {
        assets.pal_entry = manifest_next_dat_entry(assets);
        assets.panel_bgs[2] = manifest_next_dat_entry(assets);
        assets.backdrop_sprite = manifest_next_dat_entry(assets);
        assets.msg_box_sprite = manifest_next_dat_entry(assets);
        assets.hud_buttons[4] = manifest_next_dat_entry(assets);
        assets.hud_buttons[0] = manifest_next_dat_entry(assets);
        assets.msg_frame_icon = manifest_next_dat_entry(assets);
        assets.powerbar_bg = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 12, 0, 0);
        for (i = 0; i < 4; i++) {
            assets.star_sparkle[i] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 14 * i, 46, 14 * i + 13, 55));
            assets.combat_stars[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 14 * i, 16, 14 * i + 13, 24, 6, 4));
        }
        packer_free_lbm(assets, lbm);
    } else {
        for (i = 0; i < 4; i++) {
            assets.star_sparkle[i] = manifest_next_dat_entry(assets);
            assets.combat_stars[i] = manifest_next_dat_entry(assets);
        }
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x5d, 0, 0);
        for (i = 0; i < 6; i++) {
            assets.csite_small[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 8, 32 * i + 10, 63, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            assets.csite_small[i + 6] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 85, 32 * i + 10, 140, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            assets.csite_small[i + 12] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 159, 32 * i + 10, 214, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 5; i++) {
            assets.csite_small[i + 18] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 229, 32 * i + 10, 284, 32 * i + 36, 0, 0));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x5e, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 3] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 6] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x5f, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 9] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 12] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x60, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 15] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 18] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_wide[i + 21] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x213, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 3] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 6] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x214, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 9] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 12] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 15] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x215, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 18] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 21] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 24] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x216, 0, 0);
        for (i = 0; i < 3; i++) {
            assets.csite_crane[i + 27] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 2; i++) {
            assets.csite_crane[i + 30] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x217, 0, 0);
        for (i = 0; i < 7; i++) {
            assets.worker_walk[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 27 * i + 8, 33, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_walk[i + 7] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 35, 27 * i + 8, 62, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_hammer[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 76, 27 * i + 8, 88, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_hammer[i + 7] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 102, 27 * i + 8, 114, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 3; i++) {
            assets.worker_hammer[i + 14] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 128, 27 * i + 8, 140, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_saw[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 154, 27 * i + 8, 163, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_climb[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 184, 27 * i + 8, 185, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets.worker_carry[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 207, 27 * i + 8, 223, 27 * i + 19, 0, 0));
        }
        assets.worker_carry[7] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 235, 8, 251, 19, 0, 0));
        for (i = 0; i < 5; i++) {
            assets.worker_dig[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 267, 27 * i + 8, 286, 27 * i + 19, 0, 0));
        }
        packer_free_lbm(assets, lbm);
    } else {
        for (i = 0; i < 23; i++) {
            assets.csite_small[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 24; i++) {
            assets.csite_wide[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 32; i++) {
            assets.csite_crane[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 14; i++) {
            assets.worker_walk[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 17; i++) {
            assets.worker_hammer[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 7; i++) {
            assets.worker_saw[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 7; i++) {
            assets.worker_climb[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 8; i++) {
            assets.worker_carry[i] = manifest_next_dat_entry(assets);
        }
        for (i = 0; i < 5; i++) {
            assets.worker_dig[i] = manifest_next_dat_entry(assets);
        }
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x23, 0, 0);
    }
    for (i = 0; i < 4; i++) {
        if (pack_mode) {
            assets.spell_bolts[i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 22 * i, 0, 22 * i + 21, 14, 11, 7));
        } else {
            assets.spell_bolts[i] = manifest_next_dat_entry(assets);
        }
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 8, 0, 0);
        assets.font_entry_1 = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
    } else {
        assets.font_entry_1 = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 6, 0, 0);
        assets.font_entry_2 = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
    } else {
        assets.font_entry_2 = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x8c, 0, 0);
        assets.font_entry_3 = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 27));
        packer_free_lbm(assets, lbm);
    } else {
        assets.font_entry_3 = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x19b, 0, 0);
        assets.last_font_size = 0;
        p = font_parse(assets, lbm->pixels);
        assets.intro_assets[0] = packer_write_dat_blob(assets, p, assets.last_font_size);
        packer_free_lbm(assets, lbm);
    } else {
        assets.intro_assets[0] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x4e, 0, 0);
        assets.talkwin_bg = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 8, 3, 226, 194, -8, -3));
        assets.talkwin_parts[2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 221, 157, 229, 198, -221, -157));
        assets.talkwin_parts[1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 208, 195, 223, 199, -208, -195));
        assets.talkwin_parts[0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 8, 117, 226, 194, -8, -117));
        assets.dialog_btns[6] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        packer_free_lbm(assets, lbm);
    } else {
        assets.talkwin_bg = manifest_next_dat_entry(assets);
        assets.talkwin_parts[2] = manifest_next_dat_entry(assets);
        assets.talkwin_parts[1] = manifest_next_dat_entry(assets);
        assets.talkwin_parts[0] = manifest_next_dat_entry(assets);
        assets.dialog_btns[6] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x21f, 0, 0);
        assets.glyph_7f_sprite = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 8, 5, 16, 10));
        packer_free_lbm(assets, lbm);
    } else {
        assets.glyph_7f_sprite = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x8b, 0, 0);
        assets.dialog_btns[0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 16, 121, 57, 131));
        assets.dialog_btns[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 16, 134, 57, 144));
        assets.dialog_btns[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 234, 121, 300, 131));
        assets.dialog_btns[3] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 234, 134, 300, 144));
        assets.dialog_btns[4] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 153, 121, 230, 131));
        assets.dialog_btns[5] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 153, 134, 230, 144));
        packer_free_lbm(assets, lbm);
    } else {
        assets.dialog_btns[0] = manifest_next_dat_entry(assets);
        assets.dialog_btns[1] = manifest_next_dat_entry(assets);
        assets.dialog_btns[2] = manifest_next_dat_entry(assets);
        assets.dialog_btns[3] = manifest_next_dat_entry(assets);
        assets.dialog_btns[4] = manifest_next_dat_entry(assets);
        assets.dialog_btns[5] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0xb3, 0, 0);
        assets.hud_buttons[3] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 94, 47, 108, 89));
        assets.hud_buttons[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 114, 47, 128, 89));
        assets.hud_buttons[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 223, 8, 237, 50));
        packer_free_lbm(assets, lbm);
    } else {
        assets.hud_buttons[3] = manifest_next_dat_entry(assets);
        assets.hud_buttons[2] = manifest_next_dat_entry(assets);
        assets.hud_buttons[1] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x9e, 0, 0);
        assets.scene_sprites[1] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.scene_sprites[7] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 80));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x9f, 0, 0);
        assets.scene_sprites[11] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x9f, 220, 0);
        assets.scene_sprites[15] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0xa0, 0, 0);
        assets.scene_sprites[19] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0xa0, 280, 0);
        assets.scene_sprites[23] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0xa1, 0, 0);
        assets.scene_sprites[0] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.scene_sprites[6] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 144, 319, 199));
        assets.scene_sprites[5] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 47, 10));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[1] = manifest_next_dat_entry(assets);
        assets.scene_sprites[7] = manifest_next_dat_entry(assets);
        assets.scene_sprites[11] = manifest_next_dat_entry(assets);
        assets.scene_sprites[15] = manifest_next_dat_entry(assets);
        assets.scene_sprites[19] = manifest_next_dat_entry(assets);
        assets.scene_sprites[23] = manifest_next_dat_entry(assets);
        assets.scene_sprites[0] = manifest_next_dat_entry(assets);
        assets.scene_sprites[6] = manifest_next_dat_entry(assets);
        assets.scene_sprites[5] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x19c, 0, 0);
        assets.scene_sprites[2] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.scene_sprites[8] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 80));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x19e, 0, 0);
        assets.scene_sprites[12] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x19e, 220, 0);
        assets.scene_sprites[16] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x19d, 0, 0);
        assets.scene_sprites[20] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x19d, 280, 0);
        assets.scene_sprites[24] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[2] = manifest_next_dat_entry(assets);
        assets.scene_sprites[8] = manifest_next_dat_entry(assets);
        assets.scene_sprites[12] = manifest_next_dat_entry(assets);
        assets.scene_sprites[16] = manifest_next_dat_entry(assets);
        assets.scene_sprites[20] = manifest_next_dat_entry(assets);
        assets.scene_sprites[24] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x1a6, 0, 0);
        assets.scene_sprites[3] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.scene_sprites[9] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 113));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1a5, 0, 0);
        assets.scene_sprites[13] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1a5, 220, 0);
        assets.scene_sprites[17] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1a4, 0, 0);
        assets.scene_sprites[21] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1a4, 280, 0);
        assets.scene_sprites[25] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[3] = manifest_next_dat_entry(assets);
        assets.scene_sprites[9] = manifest_next_dat_entry(assets);
        assets.scene_sprites[13] = manifest_next_dat_entry(assets);
        assets.scene_sprites[17] = manifest_next_dat_entry(assets);
        assets.scene_sprites[21] = manifest_next_dat_entry(assets);
        assets.scene_sprites[25] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x1b5, 0, 0);
        assets.scene_sprites[4] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.scene_sprites[10] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 113));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1b6, 0, 0);
        assets.scene_sprites[14] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1b6, 220, 0);
        assets.scene_sprites[18] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 219, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1b7, 0, 0);
        assets.scene_sprites[22] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x1b7, 280, 0);
        assets.scene_sprites[26] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 279, 143));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[4] = manifest_next_dat_entry(assets);
        assets.scene_sprites[10] = manifest_next_dat_entry(assets);
        assets.scene_sprites[14] = manifest_next_dat_entry(assets);
        assets.scene_sprites[18] = manifest_next_dat_entry(assets);
        assets.scene_sprites[22] = manifest_next_dat_entry(assets);
        assets.scene_sprites[26] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x131, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[0] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x131, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x148, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[1] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x148, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[3] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14b, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[4] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[2] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14b, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[5] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x133, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[6] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[3] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x133, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[7] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x149, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[8] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[4] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x149, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[9] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14c, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[10] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[5] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14c, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[11] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x132, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[12] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[6] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x132, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[13] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14a, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[14] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[7] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14a, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[15] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14d, 0, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[16] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        assets.season_pals[8] = packer_write_dat_blob(assets, lbm->palette + 0x1e0, 0x90);
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x14d, 320, 0);
        packer_remap_lbm_palette(lbm);
        assets.sky_banners[17] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 59));
        packer_free_lbm(assets, lbm);
    } else {
        assets.sky_banners[0] = manifest_next_dat_entry(assets);
        assets.season_pals[0] = manifest_next_dat_entry(assets);
        assets.sky_banners[1] = manifest_next_dat_entry(assets);
        assets.sky_banners[2] = manifest_next_dat_entry(assets);
        assets.season_pals[1] = manifest_next_dat_entry(assets);
        assets.sky_banners[3] = manifest_next_dat_entry(assets);
        assets.sky_banners[4] = manifest_next_dat_entry(assets);
        assets.season_pals[2] = manifest_next_dat_entry(assets);
        assets.sky_banners[5] = manifest_next_dat_entry(assets);
        assets.sky_banners[6] = manifest_next_dat_entry(assets);
        assets.season_pals[3] = manifest_next_dat_entry(assets);
        assets.sky_banners[7] = manifest_next_dat_entry(assets);
        assets.sky_banners[8] = manifest_next_dat_entry(assets);
        assets.season_pals[4] = manifest_next_dat_entry(assets);
        assets.sky_banners[9] = manifest_next_dat_entry(assets);
        assets.sky_banners[10] = manifest_next_dat_entry(assets);
        assets.season_pals[5] = manifest_next_dat_entry(assets);
        assets.sky_banners[11] = manifest_next_dat_entry(assets);
        assets.sky_banners[12] = manifest_next_dat_entry(assets);
        assets.season_pals[6] = manifest_next_dat_entry(assets);
        assets.sky_banners[13] = manifest_next_dat_entry(assets);
        assets.sky_banners[14] = manifest_next_dat_entry(assets);
        assets.season_pals[7] = manifest_next_dat_entry(assets);
        assets.sky_banners[15] = manifest_next_dat_entry(assets);
        assets.sky_banners[16] = manifest_next_dat_entry(assets);
        assets.season_pals[8] = manifest_next_dat_entry(assets);
        assets.sky_banners[17] = manifest_next_dat_entry(assets);
    }
    assets_load_sounds(assets, pack_mode, debug_flag);
    assets_load_sound_drivers(assets, pack_mode);
    unit_load_anims(assets, pack_mode, debug_flag);
    manifest_load_help_texts(assets, pack_mode);
    if (pack_mode) {
        assets.intro_assets[2] = packer_pack_file(assets, kFileNames[0x19f], 0);
    } else {
        assets.intro_assets[2] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        assets.intro_assets[1] = packer_pack_file(assets, "bolt12.fli", 0);
    } else {
        assets.intro_assets[1] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x1a1, 0, 0);
        assets.title_screens[0] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.ssi_logo = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
    } else {
        assets.title_screens[0] = manifest_next_dat_entry(assets);
        assets.ssi_logo = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x21e, 0, 0);
        assets.scene_sprites[27] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.title_screens[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 144));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[27] = manifest_next_dat_entry(assets);
        assets.title_screens[1] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        lbm = lbm_load(assets, 0x21b, 0, 0);
        assets.scene_sprites[28] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.title_screens[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x21c, 0, 0);
        assets.scene_sprites[29] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.title_screens[3] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
        lbm = lbm_load(assets, 0x21d, 0, 0);
        assets.scene_sprites[30] = packer_write_dat_blob(assets, lbm->palette, 0x300);
        assets.title_screens[4] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 0, 319, 199));
        packer_free_lbm(assets, lbm);
    } else {
        assets.scene_sprites[28] = manifest_next_dat_entry(assets);
        assets.title_screens[2] = manifest_next_dat_entry(assets);
        assets.scene_sprites[29] = manifest_next_dat_entry(assets);
        assets.title_screens[3] = manifest_next_dat_entry(assets);
        assets.scene_sprites[30] = manifest_next_dat_entry(assets);
        assets.title_screens[4] = manifest_next_dat_entry(assets);
    }
    if (pack_mode) {
        assets.demo_save_entry = packer_pack_file(assets, "save.999", 0);
    } else {
        assets.demo_save_entry = manifest_next_dat_entry(assets);
    }
}

/* 0x3e84: Slice and pack 9 anchored center-column tiles (rows +8..+0) from 2 LBMs */
void manifest_pack_bldg_col1(AssetStore &assets, i16 base_row, i16 lbm1, i16 lbm2, u8 debug_flag)
{
    (void)debug_flag;
    LbmImage *lbm;

    lbm = packer_load_sprite_lbm(assets, lbm1);
    assets.bldg_sprites_a[base_row + 8][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, -1));
    assets.bldg_sprites_a[base_row + 7][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -1));
    assets.bldg_sprites_a[base_row + 6][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, -1));
    assets.bldg_sprites_a[base_row + 5][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, -1));
    assets.bldg_sprites_a[base_row + 4][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -1));
    assets.bldg_sprites_a[base_row + 3][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, -1));
    assets.bldg_sprites_a[base_row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 99, 64, 26, -1));
    assets.bldg_sprites_a[base_row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, -1));
    assets.bldg_sprites_a[base_row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 0, 299, 64, 26, -1));
    packer_free_lbm(assets, lbm);

    lbm = packer_load_sprite_lbm(assets, lbm2);
    assets.bldg_sprites_b[base_row + 8][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, -1));
    assets.bldg_sprites_b[base_row + 7][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -1));
    assets.bldg_sprites_b[base_row + 6][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, -1));
    assets.bldg_sprites_b[base_row + 5][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, -1));
    assets.bldg_sprites_b[base_row + 4][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -1));
    assets.bldg_sprites_b[base_row + 3][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, -1));
    assets.bldg_sprites_b[base_row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 99, 64, 26, -1));
    assets.bldg_sprites_b[base_row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, -1));
    assets.bldg_sprites_b[base_row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 0, 299, 64, 26, -1));
    packer_free_lbm(assets, lbm);
}

/* 0x43f1: Bind 18 sequential DatEntry slots into center-column building rows +8..+0 */
void manifest_load_bldg_col1(AssetStore &assets, i16 base_row)
{
    assets.bldg_sprites_a[base_row + 8][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 7][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 6][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 5][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 4][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 3][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 2][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 1][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 8][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 7][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 6][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 5][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 4][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 3][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 2][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 1][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row][1] = manifest_next_dat_entry(assets);
}

} // namespace stronghold
