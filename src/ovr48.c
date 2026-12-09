/*
 * OVR_48: STRONG.DAT master asset manifest (part 3) — UI strips, seasonal sky
 *         banners, scene backdrops, help texts & col-1 building helpers.
 * Original STRONG.EXE overlay 48 (seg[77], 17,997 bytes, 4 functions).
 */
#include <stdio.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Pack or bind the 34 in-game help/report text files */
void far ovr48_load_help_texts(char pack_mode)
{
    byte i;
    char *names[34] = {
        "help0.txt", "help1.txt", "help2.txt", "help3.txt", "help4.txt", "help5.txt",
        "help6.txt", "help7.txt", "text1.txt", "text2.txt", "text3.txt", "text4.txt",
        "text5.txt", "text6.txt", "house1.txt", "house2.txt", "house3.txt", "house4.txt",
        "house5.txt", "hung1.txt", "hung2.txt", "hung3.txt", "hung4.txt", "hung5.txt",
        "incom1.txt", "incom2.txt", "incom3.txt", "incom4.txt", "incom5.txt", "cflow1.txt",
        "cflow2.txt", "cflow3.txt", "cflow4.txt", "cflow5.txt"
    };

    for (i = 0; i < 34; i++) {
        if (pack_mode) {
            g_help_entries[i] = ovr20_pack_file(names[i], 0);
        } else {
            g_help_entries[i] = ovr44_next_dat_entry();
        }
    }
}

/* 0x0086: Pack or bind remaining buildings, UI strips, skies, sounds, anims & scenes */
void far ovr48_load_assets(char pack_mode)
{
    byte far *p;
    LbmImage far *lbm;
    int i;
    int row;

    row = 0xda;
    if (pack_mode) {
        ovr48_pack_bldg_col1(row, 0x1fd, 0x1fe);
    } else {
        ovr48_load_bldg_col1(row);
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_mirror_bldg_3x3(row + 3);
    ovr20_mirror_bldg_3x3(row + 6);
    row = 0xe3;
    if (pack_mode) {
        ovr48_pack_bldg_col1(row, 0x1ff, 0x200);
    } else {
        ovr48_load_bldg_col1(row);
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_mirror_bldg_3x3(row + 3);
    ovr20_mirror_bldg_3x3(row + 6);
    row = 0xec;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x20f);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            g_bldg_sprites_a[row + i][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            g_bldg_sprites_a[row + i][1] = ovr44_next_dat_entry();
        }
        g_bldg_sprites_a[row + i][0] = g_bldg_sprites_a[row + i][1];
        g_bldg_sprites_a[row + i][2] = g_bldg_sprites_a[row + i][1];
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
    }
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x210);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            g_bldg_sprites_b[row + i][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100 * i + 20, 33, 100 * i + 99, 116, 10, 28));
        } else {
            g_bldg_sprites_b[row + i][1] = ovr44_next_dat_entry();
        }
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
    }
    ovr20_mirror_bldg_3x3(row);
    row = 0xef;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x211);
        g_bldg_sprites_a[row + 8][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        g_bldg_sprites_a[row + 7][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        g_bldg_sprites_a[row + 6][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        g_bldg_sprites_a[row + 5][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        g_bldg_sprites_a[row + 4][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        g_bldg_sprites_a[row + 3][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row + 8][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 7][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 6][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 5][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 4][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 3][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_mirror_bldg_3x3(row + 3);
    ovr20_mirror_bldg_3x3(row + 6);
    for (i = 0; i < 3; i++) {
        g_bldg_sprites_a[0][i] = NULL;
    }
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(10);
        g_hud_overlay_sprite = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 12, 7, 222, 150, -12, -7));
        g_hud_frame_sprite = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 239, 7, 308, 54));
        ovr20_free_lbm(lbm);
    } else {
        g_hud_overlay_sprite = ovr44_next_dat_entry();
        g_hud_frame_sprite = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(14);
        g_pal_hdr[0] = lbm->pixels[0x664aU];
        g_pal_hdr[1] = lbm->pixels[0x6f21U];
        g_pal_hdr[2] = lbm->pixels[0x7416U];
        g_pal_hdr[3] = lbm->pixels[0x5ecfU];
        g_pal_hdr[4] = lbm->pixels[0x6f1fU];
        g_pal_hdr[5] = lbm->pixels[0x664cU];
        g_pal_hdr[6] = lbm->pixels[0x933eU];
        g_pal_hdr[7] = lbm->pixels[0x936eU];
        g_pal_hdr_entry = ovr20_write_dat_blob(g_pal_hdr, 8);
        g_res_89f5[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 234, 64, 314, 120));
        g_res_8a11 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 208, 158, 228, 176));
        g_res_89a9[8] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 179, 180, 198, 196));
        g_res_89a9[7] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 207, 180, 226, 196));
        g_res_89a9[6] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 38, 181, 57, 196));
        g_res_89a9[5] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 9, 181, 24, 196));
        ovr20_free_lbm(lbm);
    } else {
        g_pal_hdr_entry = ovr44_next_dat_entry();
        g_res_89f5[1] = ovr44_next_dat_entry();
        g_res_8a11 = ovr44_next_dat_entry();
        g_res_89a9[8] = ovr44_next_dat_entry();
        g_res_89a9[7] = ovr44_next_dat_entry();
        g_res_89a9[6] = ovr44_next_dat_entry();
        g_res_89a9[5] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x7f);
        g_res_8938 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 245, 116, 267, 128));
        g_res_89f5[0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 292, 114, 314, 133));
        g_bottom_bar_sprite = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 221, 157, 228, 198));
        ovr20_free_lbm(lbm);
    } else {
        g_res_8938 = ovr44_next_dat_entry();
        g_res_89f5[0] = ovr44_next_dat_entry();
        g_bottom_bar_sprite = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(15, 0, 0);
        g_pal_entry = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_89f5[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 230, 57, 314, 113));
        g_backdrop_sprite = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        g_msg_box_sprite = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 29, 156, 207, 199));
        g_res_89a9[4] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 9, 181, 28, 196));
        g_res_89a9[0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 223, 8, 237, 50));
        g_res_90a8 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 6, 156, 28, 171));
        g_res_9017 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 208, 157, 229, 198));
        ovr20_free_lbm(lbm);
    } else {
        g_pal_entry = ovr44_next_dat_entry();
        g_res_89f5[2] = ovr44_next_dat_entry();
        g_backdrop_sprite = ovr44_next_dat_entry();
        g_msg_box_sprite = ovr44_next_dat_entry();
        g_res_89a9[4] = ovr44_next_dat_entry();
        g_res_89a9[0] = ovr44_next_dat_entry();
        g_res_90a8 = ovr44_next_dat_entry();
        g_res_9017 = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(12, 0, 0);
        for (i = 0; i < 4; i++) {
            g_ui_strip_8b75[i] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 14 * i, 46, 14 * i + 13, 55));
            g_ui_strip_8b65[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 14 * i, 16, 14 * i + 13, 24, 6, 4));
        }
        ovr20_free_lbm(lbm);
    } else {
        for (i = 0; i < 4; i++) {
            g_ui_strip_8b75[i] = ovr44_next_dat_entry();
            g_ui_strip_8b65[i] = ovr44_next_dat_entry();
        }
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x5d, 0, 0);
        for (i = 0; i < 6; i++) {
            g_ui_strip_8b09[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 8, 32 * i + 10, 63, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            g_ui_strip_8b09[i + 6] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 85, 32 * i + 10, 140, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 6; i++) {
            g_ui_strip_8b09[i + 12] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 159, 32 * i + 10, 214, 32 * i + 36, 0, 0));
        }
        for (i = 0; i < 5; i++) {
            g_ui_strip_8b09[i + 18] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 229, 32 * i + 10, 284, 32 * i + 36, 0, 0));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x5e, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 3] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 6] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x5f, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 9] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 12] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x60, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 15] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 61 * i + 17, 104, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 18] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 109, 61 * i + 17, 213, 61 * i + 73, 0, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8aa9[i + 21] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 61 * i + 17, 319, 61 * i + 73, 0, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x213, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 3] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 6] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x214, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 9] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 12] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 15] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x215, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 18] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 21] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 24] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 209, 61 * i + 17, 311, 61 * i + 73, -4, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x216, 0, 0);
        for (i = 0; i < 3; i++) {
            g_ui_strip_8a29[i + 27] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 1, 61 * i + 17, 103, 61 * i + 73, -4, -60));
        }
        for (i = 0; i < 2; i++) {
            g_ui_strip_8a29[i + 30] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 104, 61 * i + 17, 206, 61 * i + 73, -4, -60));
        }
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x217, 0, 0);
        for (i = 0; i < 7; i++) {
            g_ui_strip_919e[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 27 * i + 8, 33, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_919e[i + 7] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 35, 27 * i + 8, 62, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_915a[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 76, 27 * i + 8, 88, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_915a[i + 7] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 102, 27 * i + 8, 114, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 3; i++) {
            g_ui_strip_915a[i + 14] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 128, 27 * i + 8, 140, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_913e[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 154, 27 * i + 8, 163, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_9122[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 184, 27 * i + 8, 185, 27 * i + 19, 0, 0));
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_9102[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 207, 27 * i + 8, 223, 27 * i + 19, 0, 0));
        }
        g_ui_strip_9102[7] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 235, 8, 251, 19, 0, 0));
        for (i = 0; i < 5; i++) {
            g_ui_strip_90ee[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 267, 27 * i + 8, 286, 27 * i + 19, 0, 0));
        }
        ovr20_free_lbm(lbm);
    } else {
        for (i = 0; i < 23; i++) {
            g_ui_strip_8b09[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 24; i++) {
            g_ui_strip_8aa9[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 32; i++) {
            g_ui_strip_8a29[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 14; i++) {
            g_ui_strip_919e[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 17; i++) {
            g_ui_strip_915a[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_913e[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 7; i++) {
            g_ui_strip_9122[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 8; i++) {
            g_ui_strip_9102[i] = ovr44_next_dat_entry();
        }
        for (i = 0; i < 5; i++) {
            g_ui_strip_90ee[i] = ovr44_next_dat_entry();
        }
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x23, 0, 0);
    }
    for (i = 0; i < 4; i++) {
        if (pack_mode) {
            g_ui_strip_91ec[i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 22 * i, 0, 22 * i + 21, 14, 11, 7));
        } else {
            g_ui_strip_91ec[i] = ovr44_next_dat_entry();
        }
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(8, 0, 0);
        g_font_entry_1 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
    } else {
        g_font_entry_1 = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(6, 0, 0);
        g_font_entry_2 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
    } else {
        g_font_entry_2 = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x8c, 0, 0);
        g_font_entry_3 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 27));
        ovr20_free_lbm(lbm);
    } else {
        g_font_entry_3 = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x19b, 0, 0);
        g_last_font_size = 0;
        p = ovr02_font_parse(lbm->pixels);
        g_res_937c[0] = ovr20_write_dat_blob(p, g_last_font_size);
        ovr20_free_lbm(lbm);
    } else {
        g_res_937c[0] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x4e, 0, 0);
        g_res_8b85 = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 8, 3, 226, 194, -8, -3));
        g_res_929c[2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 221, 157, 229, 198, -221, -157));
        g_res_929c[1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 208, 195, 223, 199, -208, -195));
        g_res_929c[0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 8, 117, 226, 194, -8, -117));
        g_res_926c[6] = ovr20_write_dat_blob(lbm->palette, 0x300);
        ovr20_free_lbm(lbm);
    } else {
        g_res_8b85 = ovr44_next_dat_entry();
        g_res_929c[2] = ovr44_next_dat_entry();
        g_res_929c[1] = ovr44_next_dat_entry();
        g_res_929c[0] = ovr44_next_dat_entry();
        g_res_926c[6] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x21f, 0, 0);
        g_glyph_7f_sprite = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 8, 5, 16, 10));
        ovr20_free_lbm(lbm);
    } else {
        g_glyph_7f_sprite = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x8b, 0, 0);
        g_res_926c[0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 16, 121, 57, 131));
        g_res_926c[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 16, 134, 57, 144));
        g_res_926c[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 234, 121, 300, 131));
        g_res_926c[3] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 234, 134, 300, 144));
        g_res_926c[4] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 153, 121, 230, 131));
        g_res_926c[5] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 153, 134, 230, 144));
        ovr20_free_lbm(lbm);
    } else {
        g_res_926c[0] = ovr44_next_dat_entry();
        g_res_926c[1] = ovr44_next_dat_entry();
        g_res_926c[2] = ovr44_next_dat_entry();
        g_res_926c[3] = ovr44_next_dat_entry();
        g_res_926c[4] = ovr44_next_dat_entry();
        g_res_926c[5] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0xb3, 0, 0);
        g_res_89a9[3] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 94, 47, 108, 89));
        g_res_89a9[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 114, 47, 128, 89));
        g_res_89a9[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 223, 8, 237, 50));
        ovr20_free_lbm(lbm);
    } else {
        g_res_89a9[3] = ovr44_next_dat_entry();
        g_res_89a9[2] = ovr44_next_dat_entry();
        g_res_89a9[1] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x9e, 0, 0);
        g_scene_sprites[1] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_scene_sprites[7] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 80));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x9f, 0, 0);
        g_scene_sprites[11] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x9f, 220, 0);
        g_scene_sprites[15] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0xa0, 0, 0);
        g_scene_sprites[19] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0xa0, 280, 0);
        g_scene_sprites[23] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0xa1, 0, 0);
        g_scene_sprites[0] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_scene_sprites[6] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 144, 319, 199));
        g_scene_sprites[5] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 47, 10));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[1] = ovr44_next_dat_entry();
        g_scene_sprites[7] = ovr44_next_dat_entry();
        g_scene_sprites[11] = ovr44_next_dat_entry();
        g_scene_sprites[15] = ovr44_next_dat_entry();
        g_scene_sprites[19] = ovr44_next_dat_entry();
        g_scene_sprites[23] = ovr44_next_dat_entry();
        g_scene_sprites[0] = ovr44_next_dat_entry();
        g_scene_sprites[6] = ovr44_next_dat_entry();
        g_scene_sprites[5] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x19c, 0, 0);
        g_scene_sprites[2] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_scene_sprites[8] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 80));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x19e, 0, 0);
        g_scene_sprites[12] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x19e, 220, 0);
        g_scene_sprites[16] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x19d, 0, 0);
        g_scene_sprites[20] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x19d, 280, 0);
        g_scene_sprites[24] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[2] = ovr44_next_dat_entry();
        g_scene_sprites[8] = ovr44_next_dat_entry();
        g_scene_sprites[12] = ovr44_next_dat_entry();
        g_scene_sprites[16] = ovr44_next_dat_entry();
        g_scene_sprites[20] = ovr44_next_dat_entry();
        g_scene_sprites[24] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x1a6, 0, 0);
        g_scene_sprites[3] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_scene_sprites[9] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 113));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1a5, 0, 0);
        g_scene_sprites[13] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1a5, 220, 0);
        g_scene_sprites[17] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1a4, 0, 0);
        g_scene_sprites[21] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1a4, 280, 0);
        g_scene_sprites[25] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[3] = ovr44_next_dat_entry();
        g_scene_sprites[9] = ovr44_next_dat_entry();
        g_scene_sprites[13] = ovr44_next_dat_entry();
        g_scene_sprites[17] = ovr44_next_dat_entry();
        g_scene_sprites[21] = ovr44_next_dat_entry();
        g_scene_sprites[25] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x1b5, 0, 0);
        g_scene_sprites[4] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_scene_sprites[10] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 113));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1b6, 0, 0);
        g_scene_sprites[14] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1b6, 220, 0);
        g_scene_sprites[18] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 219, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1b7, 0, 0);
        g_scene_sprites[22] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x1b7, 280, 0);
        g_scene_sprites[26] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 279, 143));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[4] = ovr44_next_dat_entry();
        g_scene_sprites[10] = ovr44_next_dat_entry();
        g_scene_sprites[14] = ovr44_next_dat_entry();
        g_scene_sprites[18] = ovr44_next_dat_entry();
        g_scene_sprites[22] = ovr44_next_dat_entry();
        g_scene_sprites[26] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x131, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[0] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x131, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x148, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[1] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x148, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[3] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14b, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[4] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[2] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14b, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[5] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x133, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[6] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[3] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x133, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[7] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x149, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[8] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[4] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x149, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[9] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14c, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[10] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[5] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14c, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[11] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x132, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[12] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[6] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x132, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[13] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14a, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[14] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[7] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14a, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[15] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14d, 0, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[16] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        g_season_pals[8] = ovr20_write_dat_blob(lbm->palette + 0x1e0, 0x90);
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x14d, 320, 0);
        ovr20_remap_lbm_palette(lbm);
        g_sky_banners[17] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 59));
        ovr20_free_lbm(lbm);
    } else {
        g_sky_banners[0] = ovr44_next_dat_entry();
        g_season_pals[0] = ovr44_next_dat_entry();
        g_sky_banners[1] = ovr44_next_dat_entry();
        g_sky_banners[2] = ovr44_next_dat_entry();
        g_season_pals[1] = ovr44_next_dat_entry();
        g_sky_banners[3] = ovr44_next_dat_entry();
        g_sky_banners[4] = ovr44_next_dat_entry();
        g_season_pals[2] = ovr44_next_dat_entry();
        g_sky_banners[5] = ovr44_next_dat_entry();
        g_sky_banners[6] = ovr44_next_dat_entry();
        g_season_pals[3] = ovr44_next_dat_entry();
        g_sky_banners[7] = ovr44_next_dat_entry();
        g_sky_banners[8] = ovr44_next_dat_entry();
        g_season_pals[4] = ovr44_next_dat_entry();
        g_sky_banners[9] = ovr44_next_dat_entry();
        g_sky_banners[10] = ovr44_next_dat_entry();
        g_season_pals[5] = ovr44_next_dat_entry();
        g_sky_banners[11] = ovr44_next_dat_entry();
        g_sky_banners[12] = ovr44_next_dat_entry();
        g_season_pals[6] = ovr44_next_dat_entry();
        g_sky_banners[13] = ovr44_next_dat_entry();
        g_sky_banners[14] = ovr44_next_dat_entry();
        g_season_pals[7] = ovr44_next_dat_entry();
        g_sky_banners[15] = ovr44_next_dat_entry();
        g_sky_banners[16] = ovr44_next_dat_entry();
        g_season_pals[8] = ovr44_next_dat_entry();
        g_sky_banners[17] = ovr44_next_dat_entry();
    }
    ovr20_load_sounds(pack_mode);
    ovr20_load_sound_drivers(pack_mode);
    ovr15_load_unit_anims(pack_mode);
    ovr48_load_help_texts(pack_mode);
    if (pack_mode) {
        g_res_937c[2] = ovr20_pack_file(g_file_names[0x19f], 0);
    } else {
        g_res_937c[2] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        g_res_937c[1] = ovr20_pack_file("bolt12.fli", 0);
    } else {
        g_res_937c[1] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x1a1, 0, 0);
        g_res_9358[0] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_9374 = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
    } else {
        g_res_9358[0] = ovr44_next_dat_entry();
        g_res_9374 = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x21e, 0, 0);
        g_scene_sprites[27] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_9358[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 144));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[27] = ovr44_next_dat_entry();
        g_res_9358[1] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x21b, 0, 0);
        g_scene_sprites[28] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_9358[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x21c, 0, 0);
        g_scene_sprites[29] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_9358[3] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
        lbm = ovr03_load_lbm(0x21d, 0, 0);
        g_scene_sprites[30] = ovr20_write_dat_blob(lbm->palette, 0x300);
        g_res_9358[4] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 0, 319, 199));
        ovr20_free_lbm(lbm);
    } else {
        g_scene_sprites[28] = ovr44_next_dat_entry();
        g_res_9358[2] = ovr44_next_dat_entry();
        g_scene_sprites[29] = ovr44_next_dat_entry();
        g_res_9358[3] = ovr44_next_dat_entry();
        g_scene_sprites[30] = ovr44_next_dat_entry();
        g_res_9358[4] = ovr44_next_dat_entry();
    }
    if (pack_mode) {
        g_demo_save_entry = ovr20_pack_file("save.999", 0);
    } else {
        g_demo_save_entry = ovr44_next_dat_entry();
    }
}

/* 0x3e84: Slice and pack 9 anchored center-column tiles (rows +8..+0) from 2 LBMs */
void far ovr48_pack_bldg_col1(int base_row, int lbm1, int lbm2)
{
    LbmImage far *lbm;

    lbm = ovr20_load_sprite_lbm(lbm1);
    g_bldg_sprites_a[base_row + 8][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
    g_bldg_sprites_a[base_row + 7][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
    g_bldg_sprites_a[base_row + 6][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
    g_bldg_sprites_a[base_row + 5][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
    g_bldg_sprites_a[base_row + 4][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
    g_bldg_sprites_a[base_row + 3][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
    g_bldg_sprites_a[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
    g_bldg_sprites_a[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
    g_bldg_sprites_a[base_row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
    ovr20_free_lbm(lbm);

    lbm = ovr20_load_sprite_lbm(lbm2);
    g_bldg_sprites_b[base_row + 8][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
    g_bldg_sprites_b[base_row + 7][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
    g_bldg_sprites_b[base_row + 6][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
    g_bldg_sprites_b[base_row + 5][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
    g_bldg_sprites_b[base_row + 4][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
    g_bldg_sprites_b[base_row + 3][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
    g_bldg_sprites_b[base_row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, -1));
    g_bldg_sprites_b[base_row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -1));
    g_bldg_sprites_b[base_row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, -1));
    ovr20_free_lbm(lbm);
}

/* 0x43f1: Bind 18 sequential DatEntry slots into center-column building rows +8..+0 */
void far ovr48_load_bldg_col1(int base_row)
{
    g_bldg_sprites_a[base_row + 8][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 7][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 6][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 5][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 4][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 3][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 2][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 1][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 8][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 7][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 6][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 5][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 4][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 3][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 2][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 1][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row][1] = ovr44_next_dat_entry();
}
