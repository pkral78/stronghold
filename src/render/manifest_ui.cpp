/*
 * manifest_ui.c: STRONG.DAT master asset manifest (part 3) — UI strips, seasonal sky
 *                banners, scene backdrops, help texts & col-1 building helpers.
 */
#include <stdio.h>
#include "data_tables.hpp"
#include "gfx.hpp"
#include "font_renderer.hpp"
#include "asset_packer.hpp"
namespace stronghold {

/* 0x0000: Pack or bind the 34 in-game help/report text files */
void AssetPacker::load_help_texts(char pack_mode)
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
            assets_.help_entries[i] = pack_file(names[i], 0);
        } else {
            assets_.help_entries[i] = next_dat_entry();
        }
    }
}

/* 0x0086: Pack or bind remaining buildings, UI strips, skies, sounds, anims & scenes */
void AssetPacker::load_assets(char pack_mode)
{
    u8 *p = NULL;
    LbmImage *lbm = NULL;
    i16 i;
    i16 row;

    row = 0xda;
    if (pack_mode) {
        pack_bldg_col1(row, 0x1fd, 0x1fe);
    } else {
        load_bldg_col1(row);
    }
    mirror_bldg_3x3(row);
    mirror_bldg_3x3(row + 3);
    mirror_bldg_3x3(row + 6);
    row = 0xe3;
    if (pack_mode) {
        pack_bldg_col1(row, 0x1ff, 0x200);
    } else {
        load_bldg_col1(row);
    }
    mirror_bldg_3x3(row);
    mirror_bldg_3x3(row + 3);
    mirror_bldg_3x3(row + 6);
    row = 0xec;
    if (pack_mode) {
        lbm = load_sprite_lbm(0x20f);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets_.bldg_sprites_a[row + i][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            assets_.bldg_sprites_a[row + i][1] = next_dat_entry();
        }
        assets_.bldg_sprites_a[row + i][0] = assets_.bldg_sprites_a[row + i][1];
        assets_.bldg_sprites_a[row + i][2] = assets_.bldg_sprites_a[row + i][1];
    }
    if (pack_mode) {
        free_lbm(lbm);
    }
    if (pack_mode) {
        lbm = load_sprite_lbm(0x210);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets_.bldg_sprites_b[row + i][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            assets_.bldg_sprites_b[row + i][1] = next_dat_entry();
        }
    }
    if (pack_mode) {
        free_lbm(lbm);
    }
    mirror_bldg_3x3(row);
    row = 0xef;
    if (pack_mode) {
        lbm = load_sprite_lbm(0x211);
        assets_.bldg_sprites_a[row + 8][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets_.bldg_sprites_a[row + 7][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets_.bldg_sprites_a[row + 6][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets_.bldg_sprites_a[row + 5][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets_.bldg_sprites_a[row + 4][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets_.bldg_sprites_a[row + 3][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row + 8][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 7][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 6][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 5][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 4][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 3][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    mirror_bldg_3x3(row + 3);
    mirror_bldg_3x3(row + 6);
    for (i = 0; i < 3; i++) {
        assets_.bldg_sprites_a[0][i] = NULL;
    }
    if (pack_mode) {
        lbm = load_sprite_lbm(10);
        assets_.hud_overlay_sprite = pack_typed(blitter_.capture_anchored(lbm->pixels, 12, 7, 222, 150, -12, -7));
        assets_.hud_frame_sprite = pack_typed(blitter_.capture_rle(lbm->pixels, 239, 7, 308, 54));
        free_lbm(lbm);
    } else {
        assets_.hud_overlay_sprite = next_dat_entry();
        assets_.hud_frame_sprite = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_sprite_lbm(14);
        hud_.pal_hdr[0] = lbm->pixels[0x664aU];
        hud_.pal_hdr[1] = lbm->pixels[0x6f21U];
        hud_.pal_hdr[2] = lbm->pixels[0x7416U];
        hud_.pal_hdr[3] = lbm->pixels[0x5ecfU];
        hud_.pal_hdr[4] = lbm->pixels[0x6f1fU];
        hud_.pal_hdr[5] = lbm->pixels[0x664cU];
        hud_.pal_hdr[6] = lbm->pixels[0x933eU];
        hud_.pal_hdr[7] = lbm->pixels[0x936eU];
        assets_.pal_hdr_entry = write_dat_blob(hud_.pal_hdr.data(), 8);
        assets_.panel_bgs[1] = pack_typed(blitter_.capture_rle(lbm->pixels, 234, 64, 314, 120));
        assets_.tri_corner = pack_typed(blitter_.capture_rle(lbm->pixels, 208, 158, 228, 176));
        assets_.hud_buttons[8] = pack_typed(blitter_.capture_rle(lbm->pixels, 179, 180, 198, 196));
        assets_.hud_buttons[7] = pack_typed(blitter_.capture_rle(lbm->pixels, 207, 180, 226, 196));
        assets_.hud_buttons[6] = pack_typed(blitter_.capture_rle(lbm->pixels, 38, 181, 57, 196));
        assets_.hud_buttons[5] = pack_typed(blitter_.capture_rle(lbm->pixels, 9, 181, 24, 196));
        free_lbm(lbm);
    } else {
        assets_.pal_hdr_entry = next_dat_entry();
        assets_.panel_bgs[1] = next_dat_entry();
        assets_.tri_corner = next_dat_entry();
        assets_.hud_buttons[8] = next_dat_entry();
        assets_.hud_buttons[7] = next_dat_entry();
        assets_.hud_buttons[6] = next_dat_entry();
        assets_.hud_buttons[5] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_sprite_lbm(0x7f);
        assets_.mini_tri_bg = pack_typed(blitter_.capture_rle(lbm->pixels, 245, 116, 267, 128));
        assets_.panel_bgs[0] = pack_typed(blitter_.capture_rle(lbm->pixels, 292, 114, 314, 133));
        assets_.bottom_bar_sprite = pack_typed(blitter_.capture_rle(lbm->pixels, 221, 157, 228, 198));
        free_lbm(lbm);
    } else {
        assets_.mini_tri_bg = next_dat_entry();
        assets_.panel_bgs[0] = next_dat_entry();
        assets_.bottom_bar_sprite = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(15, 0, 0);
        assets_.pal_entry = write_dat_blob(lbm->palette, 0x300);
        assets_.panel_bgs[2] = pack_typed(blitter_.capture_rle(lbm->pixels, 230, 57, 314, 113));
        assets_.backdrop_sprite = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        assets_.msg_box_sprite = pack_typed(blitter_.capture_rle(lbm->pixels, 29, 156, 207, 199));
        assets_.hud_buttons[4] = pack_typed(blitter_.capture_rle(lbm->pixels, 9, 181, 28, 196));
        assets_.hud_buttons[0] = pack_typed(blitter_.capture_rle(lbm->pixels, 223, 8, 237, 50));
        assets_.msg_frame_icon = pack_typed(blitter_.capture_rle(lbm->pixels, 6, 156, 28, 171));
        assets_.powerbar_bg = pack_typed(blitter_.capture_rle(lbm->pixels, 208, 157, 229, 198));
        free_lbm(lbm);
    } else {
        assets_.pal_entry = next_dat_entry();
        assets_.panel_bgs[2] = next_dat_entry();
        assets_.backdrop_sprite = next_dat_entry();
        assets_.msg_box_sprite = next_dat_entry();
        assets_.hud_buttons[4] = next_dat_entry();
        assets_.hud_buttons[0] = next_dat_entry();
        assets_.msg_frame_icon = next_dat_entry();
        assets_.powerbar_bg = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(12, 0, 0);
        for (i = 0; i < 4; i++) {
            assets_.star_sparkle[i] = pack_typed(blitter_.capture_rle(lbm->pixels, 14 * i, 46, 14 * i + 13, 55));
            assets_.combat_stars[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 14 * i, 16, 14 * i + 13, 24, 6, 4));
        }
        free_lbm(lbm);
    } else {
        for (i = 0; i < 4; i++) {
            assets_.star_sparkle[i] = next_dat_entry();
            assets_.combat_stars[i] = next_dat_entry();
        }
    }
    if (pack_mode) {
        lbm = load_lbm(0x5d, 0, 0);
        for (i = 0; i < 6; i++) {
            assets_.csite_small[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 8, 32 * i + 10, 63, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            assets_.csite_small[i + 6] = pack_typed(blitter_.capture_anchored(lbm->pixels, 85, 32 * i + 10, 140, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            assets_.csite_small[i + 12] = pack_typed(blitter_.capture_anchored(lbm->pixels, 159, 32 * i + 10, 214, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 5; i++) {
            assets_.csite_small[i + 18] = pack_typed(blitter_.capture_anchored(lbm->pixels, 229, 32 * i + 10, 284, 32 * i + 36, 0, 0));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x5e, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 3] = pack_typed(blitter_.capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 6] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x5f, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 9] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 12] = pack_typed(blitter_.capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x60, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 15] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 18] = pack_typed(blitter_.capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_wide[i + 21] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x213, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 3] = pack_typed(blitter_.capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 6] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x214, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 9] = pack_typed(blitter_.capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 12] = pack_typed(blitter_.capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 15] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x215, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 18] = pack_typed(blitter_.capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 21] = pack_typed(blitter_.capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 24] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x216, 0, 0);
        for (i = 0; i < 3; i++) {
            assets_.csite_crane[i + 27] = pack_typed(blitter_.capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 2; i++) {
            assets_.csite_crane[i + 30] = pack_typed(blitter_.capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        free_lbm(lbm);
        lbm = load_lbm(0x217, 0, 0);
        for (i = 0; i < 7; i++) {
            assets_.worker_walk[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 27 * i + 8, 33, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_walk[i + 7] = pack_typed(blitter_.capture_anchored(lbm->pixels, 35, 27 * i + 8, 62, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_hammer[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 76, 27 * i + 8, 88, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_hammer[i + 7] = pack_typed(blitter_.capture_anchored(lbm->pixels, 102, 27 * i + 8, 114, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 3; i++) {
            assets_.worker_hammer[i + 14] = pack_typed(blitter_.capture_anchored(lbm->pixels, 128, 27 * i + 8, 140, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_saw[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 154, 27 * i + 8, 163, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_climb[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 184, 27 * i + 8, 185, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_carry[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 207, 27 * i + 8, 223, 27 * i + 19, 0, 0));
        }
        assets_.worker_carry[7] = pack_typed(blitter_.capture_anchored(lbm->pixels, 235, 8, 251, 19, 0, 0));
        for (i = 0; i < 5; i++) {
            assets_.worker_dig[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 267, 27 * i + 8, 286, 27 * i + 19, 0, 0));
        }
        free_lbm(lbm);
    } else {
        for (i = 0; i < 23; i++) {
            assets_.csite_small[i] = next_dat_entry();
        }
        for (i = 0; i < 24; i++) {
            assets_.csite_wide[i] = next_dat_entry();
        }
        for (i = 0; i < 32; i++) {
            assets_.csite_crane[i] = next_dat_entry();
        }
        for (i = 0; i < 14; i++) {
            assets_.worker_walk[i] = next_dat_entry();
        }
        for (i = 0; i < 17; i++) {
            assets_.worker_hammer[i] = next_dat_entry();
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_saw[i] = next_dat_entry();
        }
        for (i = 0; i < 7; i++) {
            assets_.worker_climb[i] = next_dat_entry();
        }
        for (i = 0; i < 8; i++) {
            assets_.worker_carry[i] = next_dat_entry();
        }
        for (i = 0; i < 5; i++) {
            assets_.worker_dig[i] = next_dat_entry();
        }
    }
    if (pack_mode) {
        lbm = load_lbm(0x23, 0, 0);
    }
    for (i = 0; i < 4; i++) {
        if (pack_mode) {
            assets_.spell_bolts[i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 22 * i, 0, 22 * i + 21, 14, 11, 7));
        } else {
            assets_.spell_bolts[i] = next_dat_entry();
        }
    }
    if (pack_mode) {
        free_lbm(lbm);
        lbm = load_lbm(8, 0, 0);
        assets_.font_entry_1 = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
    } else {
        assets_.font_entry_1 = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(6, 0, 0);
        assets_.font_entry_2 = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
    } else {
        assets_.font_entry_2 = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x8c, 0, 0);
        assets_.font_entry_3 = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 27));
        free_lbm(lbm);
    } else {
        assets_.font_entry_3 = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x19b, 0, 0);
        assets_.last_font_size = 0;
        p = FontRenderer::parse(assets_, lbm->pixels);
        assets_.intro_assets[0] = write_dat_blob(p, assets_.last_font_size);
        free_lbm(lbm);
    } else {
        assets_.intro_assets[0] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x4e, 0, 0);
        assets_.talkwin_bg = pack_typed(blitter_.capture_anchored(lbm->pixels, 8, 3, 226, 194, -8, -3));
        assets_.talkwin_parts[2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 221, 157, 229, 198, -221, -157));
        assets_.talkwin_parts[1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 208, 195, 223, 199, -208, -195));
        assets_.talkwin_parts[0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 8, 117, 226, 194, -8, -117));
        assets_.dialog_btns[6] = write_dat_blob(lbm->palette, 0x300);
        free_lbm(lbm);
    } else {
        assets_.talkwin_bg = next_dat_entry();
        assets_.talkwin_parts[2] = next_dat_entry();
        assets_.talkwin_parts[1] = next_dat_entry();
        assets_.talkwin_parts[0] = next_dat_entry();
        assets_.dialog_btns[6] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x21f, 0, 0);
        assets_.glyph_7f_sprite = pack_typed(blitter_.capture_rle(lbm->pixels, 8, 5, 16, 10));
        free_lbm(lbm);
    } else {
        assets_.glyph_7f_sprite = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x8b, 0, 0);
        assets_.dialog_btns[0] = pack_typed(blitter_.capture_rle(lbm->pixels, 16, 121, 57, 131));
        assets_.dialog_btns[1] = pack_typed(blitter_.capture_rle(lbm->pixels, 16, 134, 57, 144));
        assets_.dialog_btns[2] = pack_typed(blitter_.capture_rle(lbm->pixels, 234, 121, 300, 131));
        assets_.dialog_btns[3] = pack_typed(blitter_.capture_rle(lbm->pixels, 234, 134, 300, 144));
        assets_.dialog_btns[4] = pack_typed(blitter_.capture_rle(lbm->pixels, 153, 121, 230, 131));
        assets_.dialog_btns[5] = pack_typed(blitter_.capture_rle(lbm->pixels, 153, 134, 230, 144));
        free_lbm(lbm);
    } else {
        assets_.dialog_btns[0] = next_dat_entry();
        assets_.dialog_btns[1] = next_dat_entry();
        assets_.dialog_btns[2] = next_dat_entry();
        assets_.dialog_btns[3] = next_dat_entry();
        assets_.dialog_btns[4] = next_dat_entry();
        assets_.dialog_btns[5] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0xb3, 0, 0);
        assets_.hud_buttons[3] = pack_typed(blitter_.capture_rle(lbm->pixels, 94, 47, 108, 89));
        assets_.hud_buttons[2] = pack_typed(blitter_.capture_rle(lbm->pixels, 114, 47, 128, 89));
        assets_.hud_buttons[1] = pack_typed(blitter_.capture_rle(lbm->pixels, 223, 8, 237, 50));
        free_lbm(lbm);
    } else {
        assets_.hud_buttons[3] = next_dat_entry();
        assets_.hud_buttons[2] = next_dat_entry();
        assets_.hud_buttons[1] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x9e, 0, 0);
        assets_.scene_sprites[1] = write_dat_blob(lbm->palette, 0x300);
        assets_.scene_sprites[7] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 80));
        free_lbm(lbm);
        lbm = load_lbm(0x9f, 0, 0);
        assets_.scene_sprites[11] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x9f, 220, 0);
        assets_.scene_sprites[15] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0xa0, 0, 0);
        assets_.scene_sprites[19] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
        lbm = load_lbm(0xa0, 280, 0);
        assets_.scene_sprites[23] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
        lbm = load_lbm(0xa1, 0, 0);
        assets_.scene_sprites[0] = write_dat_blob(lbm->palette, 0x300);
        assets_.scene_sprites[6] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 144, 319, 199));
        assets_.scene_sprites[5] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 47, 10));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[1] = next_dat_entry();
        assets_.scene_sprites[7] = next_dat_entry();
        assets_.scene_sprites[11] = next_dat_entry();
        assets_.scene_sprites[15] = next_dat_entry();
        assets_.scene_sprites[19] = next_dat_entry();
        assets_.scene_sprites[23] = next_dat_entry();
        assets_.scene_sprites[0] = next_dat_entry();
        assets_.scene_sprites[6] = next_dat_entry();
        assets_.scene_sprites[5] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x19c, 0, 0);
        assets_.scene_sprites[2] = write_dat_blob(lbm->palette, 0x300);
        assets_.scene_sprites[8] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 80));
        free_lbm(lbm);
        lbm = load_lbm(0x19e, 0, 0);
        assets_.scene_sprites[12] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x19e, 220, 0);
        assets_.scene_sprites[16] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x19d, 0, 0);
        assets_.scene_sprites[20] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x19d, 280, 0);
        assets_.scene_sprites[24] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[2] = next_dat_entry();
        assets_.scene_sprites[8] = next_dat_entry();
        assets_.scene_sprites[12] = next_dat_entry();
        assets_.scene_sprites[16] = next_dat_entry();
        assets_.scene_sprites[20] = next_dat_entry();
        assets_.scene_sprites[24] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x1a6, 0, 0);
        assets_.scene_sprites[3] = write_dat_blob(lbm->palette, 0x300);
        assets_.scene_sprites[9] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 113));
        free_lbm(lbm);
        lbm = load_lbm(0x1a5, 0, 0);
        assets_.scene_sprites[13] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1a5, 220, 0);
        assets_.scene_sprites[17] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1a4, 0, 0);
        assets_.scene_sprites[21] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1a4, 280, 0);
        assets_.scene_sprites[25] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[3] = next_dat_entry();
        assets_.scene_sprites[9] = next_dat_entry();
        assets_.scene_sprites[13] = next_dat_entry();
        assets_.scene_sprites[17] = next_dat_entry();
        assets_.scene_sprites[21] = next_dat_entry();
        assets_.scene_sprites[25] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x1b5, 0, 0);
        assets_.scene_sprites[4] = write_dat_blob(lbm->palette, 0x300);
        assets_.scene_sprites[10] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 113));
        free_lbm(lbm);
        lbm = load_lbm(0x1b6, 0, 0);
        assets_.scene_sprites[14] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1b6, 220, 0);
        assets_.scene_sprites[18] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 219, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1b7, 0, 0);
        assets_.scene_sprites[22] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
        lbm = load_lbm(0x1b7, 280, 0);
        assets_.scene_sprites[26] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 279, 143));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[4] = next_dat_entry();
        assets_.scene_sprites[10] = next_dat_entry();
        assets_.scene_sprites[14] = next_dat_entry();
        assets_.scene_sprites[18] = next_dat_entry();
        assets_.scene_sprites[22] = next_dat_entry();
        assets_.scene_sprites[26] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x131, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[0] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x131, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[1] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x148, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[2] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[1] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x148, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[3] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x14b, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[4] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[2] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x14b, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[5] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x133, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[6] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[3] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x133, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[7] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x149, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[8] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[4] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x149, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[9] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x14c, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[10] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[5] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x14c, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[11] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x132, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[12] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[6] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x132, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[13] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x14a, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[14] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[7] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x14a, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[15] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
        lbm = load_lbm(0x14d, 0, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[16] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        assets_.season_pals[8] = write_dat_blob(lbm->palette + 0x1e0, 0x90);
        free_lbm(lbm);
        lbm = load_lbm(0x14d, 320, 0);
        remap_lbm_palette(lbm);
        assets_.sky_banners[17] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 59));
        free_lbm(lbm);
    } else {
        assets_.sky_banners[0] = next_dat_entry();
        assets_.season_pals[0] = next_dat_entry();
        assets_.sky_banners[1] = next_dat_entry();
        assets_.sky_banners[2] = next_dat_entry();
        assets_.season_pals[1] = next_dat_entry();
        assets_.sky_banners[3] = next_dat_entry();
        assets_.sky_banners[4] = next_dat_entry();
        assets_.season_pals[2] = next_dat_entry();
        assets_.sky_banners[5] = next_dat_entry();
        assets_.sky_banners[6] = next_dat_entry();
        assets_.season_pals[3] = next_dat_entry();
        assets_.sky_banners[7] = next_dat_entry();
        assets_.sky_banners[8] = next_dat_entry();
        assets_.season_pals[4] = next_dat_entry();
        assets_.sky_banners[9] = next_dat_entry();
        assets_.sky_banners[10] = next_dat_entry();
        assets_.season_pals[5] = next_dat_entry();
        assets_.sky_banners[11] = next_dat_entry();
        assets_.sky_banners[12] = next_dat_entry();
        assets_.season_pals[6] = next_dat_entry();
        assets_.sky_banners[13] = next_dat_entry();
        assets_.sky_banners[14] = next_dat_entry();
        assets_.season_pals[7] = next_dat_entry();
        assets_.sky_banners[15] = next_dat_entry();
        assets_.sky_banners[16] = next_dat_entry();
        assets_.season_pals[8] = next_dat_entry();
        assets_.sky_banners[17] = next_dat_entry();
    }
    load_sounds(pack_mode);
    load_sound_drivers(pack_mode);
    load_unit_anims(pack_mode);
    load_help_texts(pack_mode);
    if (pack_mode) {
        assets_.intro_assets[2] = pack_file(kFileNames[0x19f], 0);
    } else {
        assets_.intro_assets[2] = next_dat_entry();
    }
    if (pack_mode) {
        assets_.intro_assets[1] = pack_file("bolt12.fli", 0);
    } else {
        assets_.intro_assets[1] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x1a1, 0, 0);
        assets_.title_screens[0] = write_dat_blob(lbm->palette, 0x300);
        assets_.ssi_logo = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
    } else {
        assets_.title_screens[0] = next_dat_entry();
        assets_.ssi_logo = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x21e, 0, 0);
        assets_.scene_sprites[27] = write_dat_blob(lbm->palette, 0x300);
        assets_.title_screens[1] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 144));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[27] = next_dat_entry();
        assets_.title_screens[1] = next_dat_entry();
    }
    if (pack_mode) {
        lbm = load_lbm(0x21b, 0, 0);
        assets_.scene_sprites[28] = write_dat_blob(lbm->palette, 0x300);
        assets_.title_screens[2] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
        lbm = load_lbm(0x21c, 0, 0);
        assets_.scene_sprites[29] = write_dat_blob(lbm->palette, 0x300);
        assets_.title_screens[3] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
        lbm = load_lbm(0x21d, 0, 0);
        assets_.scene_sprites[30] = write_dat_blob(lbm->palette, 0x300);
        assets_.title_screens[4] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 0, 319, 199));
        free_lbm(lbm);
    } else {
        assets_.scene_sprites[28] = next_dat_entry();
        assets_.title_screens[2] = next_dat_entry();
        assets_.scene_sprites[29] = next_dat_entry();
        assets_.title_screens[3] = next_dat_entry();
        assets_.scene_sprites[30] = next_dat_entry();
        assets_.title_screens[4] = next_dat_entry();
    }
    if (pack_mode) {
        assets_.demo_save_entry = pack_file("save.999", 0);
    } else {
        assets_.demo_save_entry = next_dat_entry();
    }
}

/* 0x3e84: Slice and pack 9 anchored center-column tiles (rows +8..+0) from 2 LBMs */
void AssetPacker::pack_bldg_col1(i16 base_row, i16 lbm1, i16 lbm2)
{
    LbmImage *lbm;

    lbm = load_sprite_lbm(lbm1);
    assets_.bldg_sprites_a[base_row + 8][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
    assets_.bldg_sprites_a[base_row + 7][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
    assets_.bldg_sprites_a[base_row + 6][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
    assets_.bldg_sprites_a[base_row + 5][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
    assets_.bldg_sprites_a[base_row + 4][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
    assets_.bldg_sprites_a[base_row + 3][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
    assets_.bldg_sprites_a[base_row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
    assets_.bldg_sprites_a[base_row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
    assets_.bldg_sprites_a[base_row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
    free_lbm(lbm);

    lbm = load_sprite_lbm(lbm2);
    assets_.bldg_sprites_b[base_row + 8][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
    assets_.bldg_sprites_b[base_row + 7][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
    assets_.bldg_sprites_b[base_row + 6][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
    assets_.bldg_sprites_b[base_row + 5][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
    assets_.bldg_sprites_b[base_row + 4][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
    assets_.bldg_sprites_b[base_row + 3][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
    assets_.bldg_sprites_b[base_row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
    assets_.bldg_sprites_b[base_row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
    assets_.bldg_sprites_b[base_row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
    free_lbm(lbm);
}

/* 0x43f1: Bind 18 sequential DatEntry slots into center-column building rows +8..+0 */
void AssetPacker::load_bldg_col1(i16 base_row)
{
    assets_.bldg_sprites_a[base_row + 8][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 7][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 6][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 5][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 4][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 3][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 2][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 1][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 8][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 7][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 6][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 5][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 4][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 3][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 2][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 1][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row][1] = next_dat_entry();
}

} // namespace stronghold
