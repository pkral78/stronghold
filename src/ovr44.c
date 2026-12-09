/*
 * OVR_44: STRONG.DAT sequential directory cursor, master asset manifest (part 1)
 *         & initial LRU doubly-linked list builder.
 * Original STRONG.EXE overlay 44 (seg[73], 30,021 bytes, 5 functions).
 */
#include <io.h>
#include <mem.h>
#include <stdio.h>
#include "strong.h"
#include "globals.h"

#define MAX_DAT_ENTRIES 0x0d93U /* 3,475 directory slots */

/* 0x0000: Return next DatEntry slot from preloaded STRONG.DAT directory */
DatEntry far * far ovr44_next_dat_entry(void)
{
    DatEntry far *entry;

    if (g_dat_count < MAX_DAT_ENTRIES) {
        entry = g_dat_cursor;
    } else {
        fatal_error(0x24);
    }

    g_dat_count++;
    g_dat_cursor = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_cursor + sizeof(DatEntry));
    entry->data = NULL;
    entry->prev = NULL;
    entry->next = NULL;
    return entry;
}

/* 0x009b: Bind 3x3 building sprite entries into g_bldg_sprites_a[base_row..+2] */
void far ovr44_load_bldg_a(int base_row)
{
    g_bldg_sprites_a[base_row][0]     = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row][1]     = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row][2]     = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 1][0] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 1][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 1][2] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 2][0] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 2][1] = ovr44_next_dat_entry();
    g_bldg_sprites_a[base_row + 2][2] = ovr44_next_dat_entry();
}

/* 0x01c5: Bind 3x3 building sprite entries into both _a and _b tables */
void far ovr44_load_bldg_ab(int base_row)
{
    ovr44_load_bldg_a(base_row);
    g_bldg_sprites_b[base_row][0]     = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row][1]     = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row][2]     = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 1][0] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 1][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 1][2] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 2][0] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 2][1] = ovr44_next_dat_entry();
    g_bldg_sprites_b[base_row + 2][2] = ovr44_next_dat_entry();
}

/* 0x02f7: Master STRONG.DAT resource initializer (load or grab/pack mode) */
void far ovr44_init_dat(char pack_mode)
{
    LbmImage far *lbm;
    int row, j, i, x, y;
    int k;

    ovr29_init();
    g_dat_entries = (DatEntry far *)ovr17_alloc((dword)MAX_DAT_ENTRIES * (dword)sizeof(DatEntry));
    g_dat_cursor  = g_dat_entries;
    g_dat_count   = 0;

    ovr15_alloc_anim_tables();
    ovr17_reset_file_sizes();

    setmem(g_bldg_sprites_a, 0x0ba0, 0);
    setmem(g_bldg_sprites_b, 0x0ba0, 0);
    setmem(g_bldg_anim_flags, 0x02e8, 0);

    g_dat_write_pos = 0UL;
    if (pack_mode) {
        g_dat_out_fd = ovr17_dos_creat("strong.dat");
    } else {
        g_dat_out_fd = ovr17_dos_open("strong.dat");
        _read(g_dat_out_fd, &g_dat_write_pos, 4);
        lseek(g_dat_out_fd, (long)g_dat_write_pos, SEEK_SET);
        ovr20_read_large(g_dat_out_fd, g_dat_entries, (dword)MAX_DAT_ENTRIES * (dword)sizeof(DatEntry));
        _close(g_dat_out_fd);
    }

    if (pack_mode) {
        _write(g_dat_out_fd, "\0\0\0\0", 4);
        g_dat_write_pos += 4UL;
    }

    /* 4 mouse cursor sprites */
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x81, 0, 0);
        g_cursor_entries[0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels,   0,  0,  10, 15));
        g_cursor_entries[1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels,  77, 11,  93, 27));
        g_cursor_entries[2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels,  96, 55, 109, 62));
        g_cursor_entries[3] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 159, 22, 171, 32));
        ovr20_free_lbm(lbm);
    } else {
        g_cursor_entries[0] = ovr44_next_dat_entry();
        g_cursor_entries[1] = ovr44_next_dat_entry();
        g_cursor_entries[2] = ovr44_next_dat_entry();
        g_cursor_entries[3] = ovr44_next_dat_entry();
    }

    /* 8 portrait sprites (2x4 grid from LBM 1) */
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(1);
    }
    i = 0;
    for (y = 1; y <= 0x2d; y += 0x2c) {
        for (x = 1; x <= 0x9d; x += 0x34) {
            if (pack_mode) {
                g_portrait_sprites[i++] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, x, y, x + 0x32, y + 0x2a));
            } else {
                g_portrait_sprites[i++] = ovr44_next_dat_entry();
            }
        }
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
    }

    /* 12 + 6 UI icon strips from LBM 0x1fc */
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x1fc, 0, 0);
    }
    for (i = 0; i < 12; i++) {
        if (pack_mode) {
            g_ui_sprites_9033[i] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, i * 23 + 6, 21, i * 23 + 27, 62));
        } else {
            g_ui_sprites_9033[i] = ovr44_next_dat_entry();
        }
    }
    for (i = 0; i < 6; i++) {
        if (pack_mode) {
            g_ui_sprites_901b[i] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, i * 23 + 9, 72, i * 23 + 22, 75));
        } else {
            g_ui_sprites_901b[i] = ovr44_next_dat_entry();
        }
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
    }

    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(80);
        g_bldg_sprites_a[1][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 40, 173, 50, 179));
        g_bldg_sprites_a[2][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 140, 108, 150, 114));
        g_bldg_sprites_a[3][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 240, 43, 252, 49));
        g_bldg_sprites_b[1][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 40, 108, 50, 114));
        g_bldg_sprites_b[2][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 140, 173, 150, 179));
        g_bldg_sprites_b[3][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 240, 108, 252, 114));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[3][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[3][1] = ovr44_next_dat_entry();
    }
    row = 4;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(387);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 130, 97, 194, 11, -5));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 11, -5));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 130, 292, 194, 11, -5));
        g_bldg_sprites_a[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 65, 97, 129, 11, -5));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 11, -5));
        g_bldg_sprites_a[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 65, 292, 129, 11, -5));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 0, 97, 64, 11, -5));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 0, 191, 64, 11, -5));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 0, 292, 64, 11, -5));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(485);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 130, 97, 194, 11, -5));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 11, -5));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 130, 292, 194, 11, -5));
        g_bldg_sprites_b[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 65, 97, 129, 11, -5));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 11, -5));
        g_bldg_sprites_b[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 65, 292, 129, 11, -5));
        g_bldg_sprites_b[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 0, 97, 64, 11, -5));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 0, 191, 64, 11, -5));
        g_bldg_sprites_b[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 0, 292, 64, 11, -5));
        ovr20_free_lbm(lbm);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 7;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(392);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        g_bldg_sprites_a[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        g_bldg_sprites_a[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, 7));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, 7));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, 7));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(393);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        g_bldg_sprites_b[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        g_bldg_sprites_b[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        g_bldg_sprites_b[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, 7));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, 7));
        g_bldg_sprites_b[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, 7));
        ovr20_free_lbm(lbm);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 10;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(56);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 151, 91, 180, 0, -25));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 151, 185, 180, 0, -25));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 151, 299, 180, 0, -25));
        g_bldg_sprites_a[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 72, 91, 115, 0, -11));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 72, 185, 115, 0, -11));
        g_bldg_sprites_a[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 72, 299, 115, 0, -11));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 6, 91, 59, 0, -1));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 6, 185, 59, 0, -1));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 6, 299, 59, 0, -1));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(444);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 151, 91, 180, 0, -25));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 151, 185, 180, 0, -25));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 151, 299, 180, 0, -25));
        g_bldg_sprites_b[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 72, 91, 115, 0, -11));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 72, 185, 115, 0, -11));
        g_bldg_sprites_b[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 72, 299, 115, 0, -11));
        g_bldg_sprites_b[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 6, 91, 59, 0, -1));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 6, 185, 59, 0, -1));
        g_bldg_sprites_b[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 6, 299, 59, 0, -1));
        ovr20_free_lbm(lbm);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 13;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(447);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 130, 89, 180, 0, -3));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -3));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 130, 298, 180, 0, -3));
        g_bldg_sprites_a[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 65, 89, 115, 0, -3));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 65, 191, 115, 0, -3));
        g_bldg_sprites_a[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 65, 298, 115, 0, -3));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 9, 89, 59, 0, -3));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -3));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 9, 298, 59, 0, -3));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(448);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 130, 89, 180, 0, -3));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -3));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 130, 298, 180, 0, -3));
        g_bldg_sprites_b[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 65, 89, 115, 0, -3));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 65, 191, 115, 0, -3));
        g_bldg_sprites_b[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 65, 298, 115, 0, -3));
        g_bldg_sprites_b[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 9, 89, 59, 0, -3));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -3));
        g_bldg_sprites_b[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 212, 9, 298, 59, 0, -3));
        ovr20_free_lbm(lbm);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 16;
    if (pack_mode) {
        ovr20_pack_bldg_pair(115, 116, row);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 19;
    if (pack_mode) {
        ovr20_pack_bldg_pair(423, 446, row);
        row += 3;
        ovr20_pack_bldg_pair(312, 313, row);
        row += 3;
    } else {
        ovr44_load_bldg_ab(row);
        row += 3;
        ovr44_load_bldg_ab(row);
        row += 3;
    }
    row = 25;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(459);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 68, 92, 182, -4, 56));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 68, 191, 182, -3, 56));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 208, 68, 291, 182, -1, 56));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(460);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 9, 68, 92, 182, -4, 56));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 68, 191, 182, -3, 56));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 208, 68, 291, 182, -1, 56));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    row = 28;

    /* 0x2304: 3-tile row pair (LBMs 0xac / 0xaf) */
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0xac);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            g_bldg_sprites_a[row + i][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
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
        lbm = ovr20_load_sprite_lbm(0xaf);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            g_bldg_sprites_b[row + i][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
        } else {
            g_bldg_sprites_b[row + i][1] = ovr44_next_dat_entry();
        }
        g_bldg_sprites_b[row + i][0] = g_bldg_sprites_b[row + i][1];
        g_bldg_sprites_b[row + i][2] = g_bldg_sprites_b[row + i][1];
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
    }

    row = 31;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(174);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -4));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -4));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -4));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(176);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -4));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -4));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -4));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    row = 34;
    if (pack_mode) {
        ovr20_pack_bldg_pair(449, 450, row);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 37;
    if (pack_mode) {
        ovr20_pack_bldg_pair(390, 391, row);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 40;
    if (pack_mode) {
        ovr20_pack_bldg_pair(389, 442, row);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 43;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(394);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 151, 91, 180, -10, -26));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 151, 185, 180, -10, -26));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 151, 299, 180, -10, -26));
        g_bldg_sprites_a[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 72, 91, 115, -10, -12));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 72, 185, 115, -10, -12));
        g_bldg_sprites_a[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 72, 299, 115, -10, -12));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 6, 91, 59, -10, -4));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 6, 185, 59, -10, -4));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 6, 299, 59, -10, -4));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(443);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 151, 91, 180, -10, -26));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 151, 185, 180, -10, -26));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 151, 299, 180, -10, -26));
        g_bldg_sprites_b[row + 1][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 72, 91, 115, -10, -12));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 72, 185, 115, -10, -12));
        g_bldg_sprites_b[row + 1][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 72, 299, 115, -10, -12));
        g_bldg_sprites_b[row + 2][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 6, 6, 91, 59, -10, -4));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 6, 185, 59, -10, -4));
        g_bldg_sprites_b[row + 2][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 216, 6, 299, 59, -10, -4));
        ovr20_free_lbm(lbm);
    } else {
        ovr44_load_bldg_ab(row);
    }
    row = 46;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(173);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, 0));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, 0));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, 0));
        g_bldg_sprites_a[row + 3][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, 0));
        g_bldg_sprites_a[row + 4][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, 0));
        g_bldg_sprites_a[row + 5][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, 0));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 3][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 4][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 5][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_mirror_bldg_3x3(row + 3);
    row = 52;
    if (pack_mode) {
        ovr20_pack_bldg_pair(314, 315, row);
        ovr20_pack_bldg_pair(316, 317, row + 3);
    } else {
        ovr44_load_bldg_ab(row);
        ovr44_load_bldg_ab(row + 3);
    }
    row = 58;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(320);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 141, 134, 199, -4, 0));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 84, 134, 142, -4, 0));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 25, 134, 83, -4, 0));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(321);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 141, 134, 199, -4, 0));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 84, 134, 142, -4, 0));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 58, 25, 134, 83, -4, 0));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    row = 61;

    /* 0x3440: 6 wall/feature sheets (LBMs 0x1f4..0x1f9, rows 61..84) */
    for (k = 0; k < 6; k++) {
        if (pack_mode) {
            lbm = ovr20_load_sprite_lbm(0x1f4 + k);
        }
        for (j = 0; j < 4; j++) {
            if (pack_mode) {
                g_bldg_sprites_a[61 + j * 6 + k][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, j * 48 + 3,  0, j * 48 + 50,  54, 0, 1));
                g_bldg_sprites_a[61 + j * 6 + k][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
                g_bldg_sprites_a[61 + j * 6 + k][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
            } else {
                g_bldg_sprites_a[61 + j * 6 + k][0] = ovr44_next_dat_entry();
                g_bldg_sprites_a[61 + j * 6 + k][1] = ovr44_next_dat_entry();
                g_bldg_sprites_a[61 + j * 6 + k][2] = ovr44_next_dat_entry();
            }
        }
        if (pack_mode) {
            ovr20_free_lbm(lbm);
        }
    }

    for (i = 0; i < 18; i++) {
        ovr20_copy_bldg_row(0x43 + i, 0x55 + i);
    }

    /* 0x3e80: 3x3 grid from LBM 0x0b into rows 103..111 */
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x0b);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            if (pack_mode) {
                g_bldg_sprites_a[103 + j * 3 + i][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, i * 100, j * 65, i * 100 + 99, j * 65 + 64, 30, -4));
            } else {
                g_bldg_sprites_a[103 + j * 3 + i][0] = ovr44_next_dat_entry();
            }
            g_bldg_sprites_a[103 + j * 3 + i][1] = g_bldg_sprites_a[103 + j * 3 + i][0];
            g_bldg_sprites_a[103 + j * 3 + i][2] = g_bldg_sprites_a[103 + j * 3 + i][0];
        }
    }
    if (pack_mode) {
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(0x34);
    }

    if (pack_mode) {
        g_bldg_sprites_a[112][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 167, 12, 206, 32, -4, -37));
    } else {
        g_bldg_sprites_a[112][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_row(112);
    if (pack_mode) {
        g_bldg_sprites_a[113][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 167, 45, 206, 65, -4, -37));
    } else {
        g_bldg_sprites_a[113][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_row(113);
    if (pack_mode) {
        g_bldg_sprites_a[114][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 167, 78, 206, 98, -4, -37));
    } else {
        g_bldg_sprites_a[114][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_row(114);

    /* 0x411a: Animated building frames g_anim_ptrs[1..2] (7 frames each) */
    if (pack_mode) {
        for (i = 0; i < 6; i++) {
            g_anim_ptrs[1][i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 13, i * 33 + 20,  16, i * 33 + 32, -22, -44));
            g_anim_ptrs[2][i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 95, i * 33 + 20,  98, i * 33 + 32, -22, -44));
        }
        g_anim_ptrs[1][6] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels,  43, 20,  46, 32, -22, -44));
        g_anim_ptrs[2][6] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 125, 20, 128, 32, -22, -44));
        ovr20_free_lbm(lbm);
    } else {
        for (i = 0; i < 6; i++) {
            g_anim_ptrs[1][i] = ovr44_next_dat_entry();
            g_anim_ptrs[2][i] = ovr44_next_dat_entry();
        }
        g_anim_ptrs[1][6] = ovr44_next_dat_entry();
        g_anim_ptrs[2][6] = ovr44_next_dat_entry();
    }
    g_bldg_anim_flags[113][0] = 2;
    g_bldg_anim_flags[113][1] = 2;
    g_bldg_anim_flags[113][2] = 2;
    g_bldg_anim_flags[114][0] = 3;
    g_bldg_anim_flags[114][1] = 3;
    g_bldg_anim_flags[114][2] = 3;

    row = 115;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(308);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 86, 85, 180, -2, 38));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 86, 191, 180, -2, 38));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 208, 86, 298, 180, 0, 38));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(309);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 86, 85, 180, -2, 38));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 86, 191, 180, -2, 38));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 208, 86, 298, 180, 0, 38));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    row = 118;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(467);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 4, 74, 91, 180, -3, 50));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 74, 195, 180, -3, 50));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 74, 299, 180, 3, 50));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(468);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 4, 74, 91, 180, -3, 50));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 110, 74, 195, 180, -3, 50));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 204, 74, 299, 180, 3, 50));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_copy_bldg_3x3(118, 121);
    ovr20_copy_bldg_3x3(115, 124);
    ovr20_copy_bldg_3x3(118, 127);
    row = 130;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(513);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(514);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][2] = ovr44_next_dat_entry();
    }
    row = 131;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(517);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(518);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][2] = ovr44_next_dat_entry();
    }
    row = 132;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(525);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(526);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
    }
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_b[row][0] = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2] = g_bldg_sprites_b[row][1];
    row = 133;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(515);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(516);
        g_bldg_sprites_b[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        g_bldg_sprites_b[row][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][2] = ovr44_next_dat_entry();
    }
    row = 134;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(519);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(520);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
    }
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_b[row][0] = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2] = g_bldg_sprites_b[row][1];
    row = 135;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(521);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(522);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
    }
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][1];
    g_bldg_sprites_b[row][0] = g_bldg_sprites_b[row][1];
    g_bldg_sprites_b[row][2] = g_bldg_sprites_b[row][1];
    row = 136;

    /* 0x5735: Animated building g_anim_ptrs[0] (5 frames) + base sprites */
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(0x20b);
        for (i = 0; i < 5; i++) {
            g_anim_ptrs[0][i] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, i * 34 + 80, 39, i * 34 + 104, 58, -68, 22));
        }
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 82, 87, 222, 181, 22, 32));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(0x20c);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 82, 87, 222, 181, 22, 32));
        ovr20_free_lbm(lbm);
    } else {
        for (i = 0; i < 5; i++) {
            g_anim_ptrs[0][i] = ovr44_next_dat_entry();
        }
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_row(row);
    g_bldg_anim_flags[row][0] = 1;
    g_bldg_anim_flags[row][1] = 1;
    g_bldg_anim_flags[row][2] = 1;
    row++;

    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(156);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 101, 319, 199, 60, 26));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 319, 100, 60, 28));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(441);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 101, 319, 199, 60, 26));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 0, 319, 100, 60, 28));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(157);
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 70, 319, 193, 60, 51));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(440);
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 70, 319, 193, 60, 51));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);
    ovr20_copy_bldg_3x3(115, 140);
    row = 143;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(318);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 8, 50, 110, 154, -4, 45));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 111, 50, 212, 154, -4, 45));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 213, 50, 313, 154, -4, 45));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(319);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 8, 50, 110, 154, -4, 45));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 111, 50, 212, 154, -4, 45));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 213, 50, 313, 154, -4, 45));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);

    /* 0x5f26: 5-tile sheet from LBM 0x11 into rows 0x92..0x96 */
    row = 0x92;
    if (pack_mode) {
        lbm = ovr03_load_lbm(0x11, 0, 0);
        ovr00_replace_color(lbm->pixels, 0xff, 0);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 2; i++) {
            if (i == 0 && j == 0) {
                continue;
            }
            if (pack_mode) {
                g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, i * 135, j * 65, i * 135 + 134, j * 65 + 64, 30, -10));
            } else {
                g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
            }
            g_bldg_sprites_a[row][1] = g_bldg_sprites_a[row][0];
            g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row][0];
            row++;
        }
    }

    row = 151;
    if (pack_mode) {
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(31);
    }
    if (pack_mode) {
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 18, 200, 33));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 74, 179, 130));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 31, 49, 79, 55));
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
    }
    row += 3;
    if (pack_mode) {
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 49, 200, 65));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 31, 74, 79, 130));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 49, 179, 55));
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
    }
    row += 3;
    if (pack_mode) {
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 1, 200, 17));
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
    }
    g_bldg_sprites_a[row][1] = g_bldg_sprites_a[row][1];
    if (pack_mode) {
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 231, 49, 279, 55));
    } else {
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
    }
    row += 3;
    row = 160;
    if (pack_mode) {
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(51);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 49, 219, 65));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 74, 179, 130));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 59, 179, 65));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
    }
    row += 1;
    g_bldg_sprites_a[row][0] = g_bldg_sprites_a[row - 1][0];
    g_bldg_sprites_a[row][1] = g_bldg_sprites_a[row - 1][1];
    g_bldg_sprites_a[row][2] = g_bldg_sprites_a[row - 1][2];
    row = 162;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(288);
        g_bldg_sprites_a[row][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 51, 200, 65));
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 31, 74, 79, 130));
        g_bldg_sprites_a[row][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 51, 48, 57));
        g_bldg_sprites_a[row + 2][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 14, 200, 28));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 131, 74, 179, 130));
        g_bldg_sprites_a[row + 2][2] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 14, 48, 20));
        g_bldg_sprites_a[row + 4][0] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 0, 168, 200, 195));
        g_bldg_sprites_a[row + 4][1] = ovr20_pack_typed(ovr06_capture_rle(lbm->pixels, 231, 74, 279, 130));
        g_bldg_sprites_a[row + 4][2] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 0, 168, 48, 187, 0, 13));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row][2] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][2] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 4][0] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 4][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 4][2] = ovr44_next_dat_entry();
    }
    g_bldg_sprites_a[row + 3][0] = g_bldg_sprites_a[row + 2][0];
    g_bldg_sprites_a[row + 3][1] = g_bldg_sprites_a[row + 2][1];
    g_bldg_sprites_a[row + 3][2] = g_bldg_sprites_a[row + 2][2];
    g_bldg_sprites_a[row + 5][0] = g_bldg_sprites_a[row + 3][0];
    g_bldg_sprites_a[row + 5][1] = g_bldg_sprites_a[row + 3][1];
    g_bldg_sprites_a[row + 5][2] = g_bldg_sprites_a[row + 3][2];
    row += 6;
    if (pack_mode) {
        lbm = ovr20_load_sprite_lbm(462);
        g_bldg_sprites_a[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 13, 28, 96, 119, 0, 32));
        g_bldg_sprites_a[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 119, 28, 202, 119, 0, 32));
        g_bldg_sprites_a[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 226, 28, 309, 119, 0, 32));
        ovr20_free_lbm(lbm);
        lbm = ovr20_load_sprite_lbm(463);
        g_bldg_sprites_b[row][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 13, 28, 96, 119, 0, 32));
        g_bldg_sprites_b[row + 1][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 119, 28, 202, 119, 0, 32));
        g_bldg_sprites_b[row + 2][1] = ovr20_pack_typed(ovr06_capture_anchored(lbm->pixels, 226, 28, 309, 119, 0, 32));
        ovr20_free_lbm(lbm);
    } else {
        g_bldg_sprites_a[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_a[row + 2][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 1][1] = ovr44_next_dat_entry();
        g_bldg_sprites_b[row + 2][1] = ovr44_next_dat_entry();
    }
    ovr20_mirror_bldg_3x3(row);

    ovr46_load_buildings(pack_mode);
    ovr48_load_assets(pack_mode);

    if (pack_mode) {
        ovr20_write_large(g_dat_out_fd, g_dat_entries, (dword)g_dat_count * (dword)sizeof(DatEntry));
        lseek(g_dat_out_fd, 0L, SEEK_SET);
        _write(g_dat_out_fd, &g_dat_write_pos, 4);
        _close(g_dat_out_fd);
    }

    if (pack_mode && g_dat_count != MAX_DAT_ENTRIES) {
        printf("getcache %d  SIZESTASH %d  \r", g_dat_count, MAX_DAT_ENTRIES);
        ovr00_wait_key();
    }

    ovr44_init_lru_list();
}

/* 0x733c: Link all g_dat_entries into initial doubly-linked LRU cache list */
void far ovr44_init_lru_list(void)
{
    word i;
    DatEntry far *e;

    g_lru_tail = g_dat_entries;
    g_dat_entries->next = NULL;
    g_dat_entries->prev = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + sizeof(DatEntry));

    for (i = 1; i < g_dat_count - 1; i++) {
        e = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + (dword)i * (dword)sizeof(DatEntry));
        e->prev = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + (dword)(i + 1) * (dword)sizeof(DatEntry));
        e->next = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + (dword)(i - 1) * (dword)sizeof(DatEntry));
    }

    g_lru_head = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + (dword)(g_dat_count - 1) * (dword)sizeof(DatEntry));
    g_lru_head->prev = NULL;
    g_lru_head->next = (DatEntry far *)ovr00_norm_ptr((byte far *)g_dat_entries + (dword)(g_dat_count - 2) * (dword)sizeof(DatEntry));
}
