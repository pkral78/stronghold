/*
 * manifest_core.c: STRONG.DAT sequential directory cursor & master asset manifest (part 1).
 */
#include <stdio.h>
#include <string.h>
#include "data_tables.hpp"
#include "gfx.hpp"
#include "asset_packer.hpp"
#include "endian.hpp"

namespace stronghold {

#define MAX_DAT_ENTRIES DAT_MAX_ENTRIES

/* Return next DatEntry slot from preloaded STRONG.DAT directory */
DatEntry *AssetPacker::next_dat_entry()
{
    return assets_.next_dat_entry();
}

/* Bind 3x3 building sprite entries into AssetStore::bldg_sprites_a[base_row..+2] */
void AssetPacker::load_bldg_a(i16 base_row)
{
    assets_.bldg_sprites_a[base_row][0]     = next_dat_entry();
    assets_.bldg_sprites_a[base_row][1]     = next_dat_entry();
    assets_.bldg_sprites_a[base_row][2]     = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 1][0] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 1][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 1][2] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 2][0] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 2][1] = next_dat_entry();
    assets_.bldg_sprites_a[base_row + 2][2] = next_dat_entry();
}

/* Bind 3x3 building sprite entries into both _a and _b tables */
void AssetPacker::load_bldg_ab(i16 base_row)
{
    load_bldg_a(base_row);
    assets_.bldg_sprites_b[base_row][0]     = next_dat_entry();
    assets_.bldg_sprites_b[base_row][1]     = next_dat_entry();
    assets_.bldg_sprites_b[base_row][2]     = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 1][0] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 1][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 1][2] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 2][0] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 2][1] = next_dat_entry();
    assets_.bldg_sprites_b[base_row + 2][2] = next_dat_entry();
}

/* Master STRONG.DAT resource initializer (load or grab/pack mode) */
void AssetPacker::init_dat(char pack_mode)
{
    LbmImage *lbm = NULL;
    i16 row, j, i, x, y;
    i16 k;

    blitter_.anim_init();
    alloc_anim_tables();
    assets_.reset_file_sizes();

    memset(assets_.bldg_sprites_a, 0, sizeof(assets_.bldg_sprites_a));
    memset(assets_.bldg_sprites_b, 0, sizeof(assets_.bldg_sprites_b));
    memset(assets_.bldg_anim_flags, 0, sizeof(assets_.bldg_anim_flags));

    assets_.set_dat_write_pos(0UL);
    if (pack_mode) {
        assets_.alloc_pack_directory(MAX_DAT_ENTRIES);
        assets_.set_dat_out_fd(assets_.fs().open_write("strong.dat"));
        (void)assets_.fs().write(assets_.dat_out_fd(), "\0\0\0\0", 4U);
        assets_.advance_dat_write_pos(4UL);
    } else {
        (void)assets_.load_dat_directory();
    }

    /* 4 mouse cursor sprites */
    if (pack_mode) {
        lbm = load_lbm(0x81, 0, 0);
        assets_.cursor_entries[0] = pack_typed(blitter_.capture_rle(lbm->pixels,   0,  0,  10, 15));
        assets_.cursor_entries[1] = pack_typed(blitter_.capture_rle(lbm->pixels,  77, 11,  93, 27));
        assets_.cursor_entries[2] = pack_typed(blitter_.capture_rle(lbm->pixels,  96, 55, 109, 62));
        assets_.cursor_entries[3] = pack_typed(blitter_.capture_rle(lbm->pixels, 159, 22, 171, 32));
        free_lbm(lbm);
    } else {
        assets_.cursor_entries[0] = next_dat_entry();
        assets_.cursor_entries[1] = next_dat_entry();
        assets_.cursor_entries[2] = next_dat_entry();
        assets_.cursor_entries[3] = next_dat_entry();
    }

    /* 8 portrait sprites (2x4 grid from LBM 1) */
    if (pack_mode) {
        lbm = load_sprite_lbm(1);
    }
    i = 0;
    for (y = 1; y <= 0x2d; y += 0x2c) {
        for (x = 1; x <= 0x9d; x += 0x34) {
            if (pack_mode) {
                assets_.portrait_sprites[i++] = pack_typed(blitter_.capture_rle(lbm->pixels, x, y, x + 0x32, y + 0x2a));
            } else {
                assets_.portrait_sprites[i++] = next_dat_entry();
            }
        }
    }
    if (pack_mode) {
        free_lbm(lbm);
    }

    /* 12 + 6 UI icon strips from LBM 0x1fc */
    if (pack_mode) {
        lbm = load_lbm(0x1fc, 0, 0);
    }
    for (i = 0; i < 12; i++) {
        if (pack_mode) {
            assets_.hourglass_frames[i] = pack_typed(blitter_.capture_rle(lbm->pixels, i * 23 + 6, 21, i * 23 + 27, 62));
        } else {
            assets_.hourglass_frames[i] = next_dat_entry();
        }
    }
    for (i = 0; i < 6; i++) {
        if (pack_mode) {
            assets_.sun_anim_frames[i] = pack_typed(blitter_.capture_rle(lbm->pixels, i * 23 + 9, 72, i * 23 + 22, 75));
        } else {
            assets_.sun_anim_frames[i] = next_dat_entry();
        }
    }
    if (pack_mode) {
        free_lbm(lbm);
    }

    if (pack_mode) {
        lbm = load_sprite_lbm(80);
        assets_.bldg_sprites_a[1][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 40, 173, 50, 179));
        assets_.bldg_sprites_a[2][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 140, 108, 150, 114));
        assets_.bldg_sprites_a[3][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 240, 43, 252, 49));
        assets_.bldg_sprites_b[1][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 40, 108, 50, 114));
        assets_.bldg_sprites_b[2][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 140, 173, 150, 179));
        assets_.bldg_sprites_b[3][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 240, 108, 252, 114));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[1][1] = next_dat_entry();
        assets_.bldg_sprites_a[2][1] = next_dat_entry();
        assets_.bldg_sprites_a[3][1] = next_dat_entry();
        assets_.bldg_sprites_b[1][1] = next_dat_entry();
        assets_.bldg_sprites_b[2][1] = next_dat_entry();
        assets_.bldg_sprites_b[3][1] = next_dat_entry();
    }
    row = 4;
    if (pack_mode) {
        lbm = load_sprite_lbm(387);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 130, 97, 194, 11, -5));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 11, -5));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 130, 292, 194, 11, -5));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 65, 97, 129, 11, -5));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 11, -5));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 65, 292, 129, 11, -5));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 0, 97, 64, 11, -5));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 0, 191, 64, 11, -5));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 0, 292, 64, 11, -5));
        free_lbm(lbm);
        lbm = load_sprite_lbm(485);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 130, 97, 194, 11, -5));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 11, -5));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 130, 292, 194, 11, -5));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 65, 97, 129, 11, -5));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 11, -5));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 65, 292, 129, 11, -5));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 0, 97, 64, 11, -5));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 0, 191, 64, 11, -5));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 0, 292, 64, 11, -5));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 7;
    if (pack_mode) {
        lbm = load_sprite_lbm(392);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, 7));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, 7));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, 7));
        free_lbm(lbm);
        lbm = load_sprite_lbm(393);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 99, 64, 26, 7));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, 7));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 0, 299, 64, 26, 7));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 10;
    if (pack_mode) {
        lbm = load_sprite_lbm(56);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 151, 91, 180, 0, -25));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, 0, -25));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 151, 299, 180, 0, -25));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 72, 91, 115, 0, -11));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, 0, -11));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 72, 299, 115, 0, -11));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 6, 91, 59, 0, -1));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, 0, -1));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 6, 299, 59, 0, -1));
        free_lbm(lbm);
        lbm = load_sprite_lbm(444);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 151, 91, 180, 0, -25));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, 0, -25));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 151, 299, 180, 0, -25));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 72, 91, 115, 0, -11));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, 0, -11));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 72, 299, 115, 0, -11));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 6, 91, 59, 0, -1));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, 0, -1));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 6, 299, 59, 0, -1));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 13;
    if (pack_mode) {
        lbm = load_sprite_lbm(447);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 130, 89, 180, 0, -3));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -3));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 130, 298, 180, 0, -3));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 65, 89, 115, 0, -3));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 65, 191, 115, 0, -3));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 65, 298, 115, 0, -3));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 9, 89, 59, 0, -3));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -3));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 9, 298, 59, 0, -3));
        free_lbm(lbm);
        lbm = load_sprite_lbm(448);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 130, 89, 180, 0, -3));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -3));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 130, 298, 180, 0, -3));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 65, 89, 115, 0, -3));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 65, 191, 115, 0, -3));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 65, 298, 115, 0, -3));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 9, 89, 59, 0, -3));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -3));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 212, 9, 298, 59, 0, -3));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 16;
    if (pack_mode) {
        pack_bldg_pair(115, 116, row);
    } else {
        load_bldg_ab(row);
    }
    row = 19;
    if (pack_mode) {
        pack_bldg_pair(423, 446, row);
        row += 3;
        pack_bldg_pair(312, 313, row);
        row += 3;
    } else {
        load_bldg_ab(row);
        row += 3;
        load_bldg_ab(row);
        row += 3;
    }
    row = 25;
    if (pack_mode) {
        lbm = load_sprite_lbm(459);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 68, 92, 182, -4, 56));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 68, 191, 182, -3, 56));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 208, 68, 291, 182, -1, 56));
        free_lbm(lbm);
        lbm = load_sprite_lbm(460);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 68, 92, 182, -4, 56));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 68, 191, 182, -3, 56));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 208, 68, 291, 182, -1, 56));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    row = 28;

    /* 0x2304: 3-tile row pair (LBMs 0xac / 0xaf) */
    if (pack_mode) {
        lbm = load_sprite_lbm(0xac);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets_.bldg_sprites_a[row + i][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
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
        lbm = load_sprite_lbm(0xaf);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets_.bldg_sprites_b[row + i][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
        } else {
            assets_.bldg_sprites_b[row + i][1] = next_dat_entry();
        }
        assets_.bldg_sprites_b[row + i][0] = assets_.bldg_sprites_b[row + i][1];
        assets_.bldg_sprites_b[row + i][2] = assets_.bldg_sprites_b[row + i][1];
    }
    if (pack_mode) {
        free_lbm(lbm);
    }

    row = 31;
    if (pack_mode) {
        lbm = load_sprite_lbm(174);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -4));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -4));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -4));
        free_lbm(lbm);
        lbm = load_sprite_lbm(176);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, -4));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, -4));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 0, 199, 64, 26, -4));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    row = 34;
    if (pack_mode) {
        pack_bldg_pair(449, 450, row);
    } else {
        load_bldg_ab(row);
    }
    row = 37;
    if (pack_mode) {
        pack_bldg_pair(390, 391, row);
    } else {
        load_bldg_ab(row);
    }
    row = 40;
    if (pack_mode) {
        pack_bldg_pair(389, 442, row);
    } else {
        load_bldg_ab(row);
    }
    row = 43;
    if (pack_mode) {
        lbm = load_sprite_lbm(394);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 151, 91, 180, -10, -26));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, -10, -26));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 151, 299, 180, -10, -26));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 72, 91, 115, -10, -12));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, -10, -12));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 72, 299, 115, -10, -12));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 6, 91, 59, -10, -4));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, -10, -4));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 6, 299, 59, -10, -4));
        free_lbm(lbm);
        lbm = load_sprite_lbm(443);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 151, 91, 180, -10, -26));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, -10, -26));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 151, 299, 180, -10, -26));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 72, 91, 115, -10, -12));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, -10, -12));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 72, 299, 115, -10, -12));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 6, 6, 91, 59, -10, -4));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, -10, -4));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 216, 6, 299, 59, -10, -4));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 46;
    if (pack_mode) {
        lbm = load_sprite_lbm(173);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 130, 99, 194, 26, 0));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 130, 199, 194, 26, 0));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 130, 299, 194, 26, 0));
        assets_.bldg_sprites_a[row + 3][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 65, 99, 129, 26, 0));
        assets_.bldg_sprites_a[row + 4][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 100, 65, 199, 129, 26, 0));
        assets_.bldg_sprites_a[row + 5][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 200, 65, 299, 129, 26, 0));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 3][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 4][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 5][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    mirror_bldg_3x3(row + 3);
    row = 52;
    if (pack_mode) {
        pack_bldg_pair(314, 315, row);
        pack_bldg_pair(316, 317, row + 3);
    } else {
        load_bldg_ab(row);
        load_bldg_ab(row + 3);
    }
    row = 58;
    if (pack_mode) {
        lbm = load_sprite_lbm(320);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 141, 134, 199, -4, 0));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 84, 134, 142, -4, 0));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 25, 134, 83, -4, 0));
        free_lbm(lbm);
        lbm = load_sprite_lbm(321);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 141, 134, 199, -4, 0));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 84, 134, 142, -4, 0));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 58, 25, 134, 83, -4, 0));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    row = 61;

    /* 0x3440: 6 wall/feature sheets (LBMs 0x1f4..0x1f9, rows 61..84) */
    for (k = 0; k < 6; k++) {
        if (pack_mode) {
            lbm = load_sprite_lbm(0x1f4 + k);
        }
        for (j = 0; j < 4; j++) {
            if (pack_mode) {
                assets_.bldg_sprites_a[61 + j * 6 + k][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, j * 48 + 3,  0, j * 48 + 50,  54, 0, 1));
                assets_.bldg_sprites_a[61 + j * 6 + k][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
                assets_.bldg_sprites_a[61 + j * 6 + k][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
            } else {
                assets_.bldg_sprites_a[61 + j * 6 + k][0] = next_dat_entry();
                assets_.bldg_sprites_a[61 + j * 6 + k][1] = next_dat_entry();
                assets_.bldg_sprites_a[61 + j * 6 + k][2] = next_dat_entry();
            }
        }
        if (pack_mode) {
            free_lbm(lbm);
        }
    }

    for (i = 0; i < 18; i++) {
        copy_bldg_row(0x43 + i, 0x55 + i);
    }

    /* 0x3e80: 3x3 grid from LBM 0x0b into rows 103..111 */
    if (pack_mode) {
        lbm = load_sprite_lbm(0x0b);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            if (pack_mode) {
                assets_.bldg_sprites_a[103 + j * 3 + i][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, i * 100, j * 65, i * 100 + 99, j * 65 + 64, 30, -4));
            } else {
                assets_.bldg_sprites_a[103 + j * 3 + i][0] = next_dat_entry();
            }
            assets_.bldg_sprites_a[103 + j * 3 + i][1] = assets_.bldg_sprites_a[103 + j * 3 + i][0];
            assets_.bldg_sprites_a[103 + j * 3 + i][2] = assets_.bldg_sprites_a[103 + j * 3 + i][0];
        }
    }
    if (pack_mode) {
        free_lbm(lbm);
        lbm = load_sprite_lbm(0x34);
    }

    if (pack_mode) {
        assets_.bldg_sprites_a[112][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 167, 12, 206, 32, -4, -37));
    } else {
        assets_.bldg_sprites_a[112][1] = next_dat_entry();
    }
    mirror_bldg_row(112);
    if (pack_mode) {
        assets_.bldg_sprites_a[113][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 167, 45, 206, 65, -4, -37));
    } else {
        assets_.bldg_sprites_a[113][1] = next_dat_entry();
    }
    mirror_bldg_row(113);
    if (pack_mode) {
        assets_.bldg_sprites_a[114][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 167, 78, 206, 98, -4, -37));
    } else {
        assets_.bldg_sprites_a[114][1] = next_dat_entry();
    }
    mirror_bldg_row(114);

    /* 0x411a: Animated building frames AssetStore::bldg_anim_frames[1..2] (7 frames each) */
    if (pack_mode) {
        for (i = 0; i < 6; i++) {
            assets_.bldg_anim_frames[1][i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, i * 33 + 20,  16, i * 33 + 32, -22, -44));
            assets_.bldg_anim_frames[2][i] = pack_typed(blitter_.capture_anchored(lbm->pixels, 95, i * 33 + 20,  98, i * 33 + 32, -22, -44));
        }
        assets_.bldg_anim_frames[1][6] = pack_typed(blitter_.capture_anchored(lbm->pixels,  43, 20,  46, 32, -22, -44));
        assets_.bldg_anim_frames[2][6] = pack_typed(blitter_.capture_anchored(lbm->pixels, 125, 20, 128, 32, -22, -44));
        free_lbm(lbm);
    } else {
        for (i = 0; i < 6; i++) {
            assets_.bldg_anim_frames[1][i] = next_dat_entry();
            assets_.bldg_anim_frames[2][i] = next_dat_entry();
        }
        assets_.bldg_anim_frames[1][6] = next_dat_entry();
        assets_.bldg_anim_frames[2][6] = next_dat_entry();
    }
    assets_.bldg_anim_flags[113][0] = 2;
    assets_.bldg_anim_flags[113][1] = 2;
    assets_.bldg_anim_flags[113][2] = 2;
    assets_.bldg_anim_flags[114][0] = 3;
    assets_.bldg_anim_flags[114][1] = 3;
    assets_.bldg_anim_flags[114][2] = 3;

    row = 115;
    if (pack_mode) {
        lbm = load_sprite_lbm(308);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 86, 85, 180, -2, 38));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 86, 191, 180, -2, 38));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 208, 86, 298, 180, 0, 38));
        free_lbm(lbm);
        lbm = load_sprite_lbm(309);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 86, 85, 180, -2, 38));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 86, 191, 180, -2, 38));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 208, 86, 298, 180, 0, 38));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    row = 118;
    if (pack_mode) {
        lbm = load_sprite_lbm(467);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 4, 74, 91, 180, -3, 50));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 74, 195, 180, -3, 50));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 74, 299, 180, 3, 50));
        free_lbm(lbm);
        lbm = load_sprite_lbm(468);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 4, 74, 91, 180, -3, 50));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 74, 195, 180, -3, 50));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 74, 299, 180, 3, 50));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    copy_bldg_3x3(118, 121);
    copy_bldg_3x3(115, 124);
    copy_bldg_3x3(118, 127);
    row = 130;
    if (pack_mode) {
        lbm = load_sprite_lbm(513);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(514);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
        assets_.bldg_sprites_b[row][0] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][2] = next_dat_entry();
    }
    row = 131;
    if (pack_mode) {
        lbm = load_sprite_lbm(517);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(518);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
        assets_.bldg_sprites_b[row][0] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][2] = next_dat_entry();
    }
    row = 132;
    if (pack_mode) {
        lbm = load_sprite_lbm(525);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(526);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 133;
    if (pack_mode) {
        lbm = load_sprite_lbm(515);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(516);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 70, 298, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
        assets_.bldg_sprites_b[row][0] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][2] = next_dat_entry();
    }
    row = 134;
    if (pack_mode) {
        lbm = load_sprite_lbm(519);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(520);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 135;
    if (pack_mode) {
        lbm = load_sprite_lbm(521);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
        lbm = load_sprite_lbm(522);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 180, 0, 52));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 136;

    /* 0x5735: Animated building AssetStore::bldg_anim_frames[0] (5 frames) + base sprites */
    if (pack_mode) {
        lbm = load_sprite_lbm(0x20b);
        for (i = 0; i < 5; i++) {
            assets_.bldg_anim_frames[0][i] = pack_typed(blitter_.capture_anchored(lbm->pixels, i * 34 + 80, 39, i * 34 + 104, 58, -68, 22));
        }
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 82, 87, 222, 181, 22, 32));
        free_lbm(lbm);
        lbm = load_sprite_lbm(0x20c);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 82, 87, 222, 181, 22, 32));
        free_lbm(lbm);
    } else {
        for (i = 0; i < 5; i++) {
            assets_.bldg_anim_frames[0][i] = next_dat_entry();
        }
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    mirror_bldg_row(row);
    assets_.bldg_anim_flags[row][0] = 1;
    assets_.bldg_anim_flags[row][1] = 1;
    assets_.bldg_anim_flags[row][2] = 1;
    row++;

    if (pack_mode) {
        lbm = load_sprite_lbm(156);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 101, 319, 199, 60, 26));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 319, 100, 60, 28));
        free_lbm(lbm);
        lbm = load_sprite_lbm(441);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 101, 319, 199, 60, 26));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 0, 319, 100, 60, 28));
        free_lbm(lbm);
        lbm = load_sprite_lbm(157);
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 70, 319, 193, 60, 51));
        free_lbm(lbm);
        lbm = load_sprite_lbm(440);
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 70, 319, 193, 60, 51));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);
    copy_bldg_3x3(115, 140);
    row = 143;
    if (pack_mode) {
        lbm = load_sprite_lbm(318);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 8, 50, 110, 154, -4, 45));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 111, 50, 212, 154, -4, 45));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 213, 50, 313, 154, -4, 45));
        free_lbm(lbm);
        lbm = load_sprite_lbm(319);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 8, 50, 110, 154, -4, 45));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 111, 50, 212, 154, -4, 45));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 213, 50, 313, 154, -4, 45));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);

    /* 0x5f26: 5-tile sheet from LBM 0x11 into rows 0x92..0x96 */
    row = 0x92;
    if (pack_mode) {
        lbm = load_lbm(0x11, 0, 0);
        gfx_replace_color(lbm->pixels, 0xff, 0);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 2; i++) {
            if (i == 0 && j == 0) {
                continue;
            }
            if (pack_mode) {
                assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, i * 135, j * 65, i * 135 + 134, j * 65 + 64, 30, -10));
            } else {
                assets_.bldg_sprites_a[row][0] = next_dat_entry();
            }
            assets_.bldg_sprites_a[row][1] = assets_.bldg_sprites_a[row][0];
            assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][0];
            row++;
        }
    }

    row = 151;
    if (pack_mode) {
        free_lbm(lbm);
        lbm = load_sprite_lbm(31);
    }
    if (pack_mode) {
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 18, 200, 33));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 74, 179, 130));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 31, 49, 79, 55));
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
    }
    row += 3;
    if (pack_mode) {
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 49, 200, 65));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 31, 74, 79, 130));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 49, 179, 55));
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
    }
    row += 3;
    if (pack_mode) {
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 1, 200, 17));
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][1] = assets_.bldg_sprites_a[row][1];
    if (pack_mode) {
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 231, 49, 279, 55));
    } else {
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
    }
    row += 3;
    row = 160;
    if (pack_mode) {
        free_lbm(lbm);
        lbm = load_sprite_lbm(51);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 49, 219, 65));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 74, 179, 130));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 59, 179, 65));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
    }
    row += 1;
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row - 1][0];
    assets_.bldg_sprites_a[row][1] = assets_.bldg_sprites_a[row - 1][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row - 1][2];
    row = 162;
    if (pack_mode) {
        lbm = load_sprite_lbm(288);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 51, 200, 65));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 31, 74, 79, 130));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 51, 48, 57));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 14, 200, 28));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 131, 74, 179, 130));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 14, 48, 20));
        assets_.bldg_sprites_a[row + 4][0] = pack_typed(blitter_.capture_rle(lbm->pixels, 0, 168, 200, 195));
        assets_.bldg_sprites_a[row + 4][1] = pack_typed(blitter_.capture_rle(lbm->pixels, 231, 74, 279, 130));
        assets_.bldg_sprites_a[row + 4][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 0, 168, 48, 187, 0, 13));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][0] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][2] = next_dat_entry();
        assets_.bldg_sprites_a[row + 4][0] = next_dat_entry();
        assets_.bldg_sprites_a[row + 4][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 4][2] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row + 3][0] = assets_.bldg_sprites_a[row + 2][0];
    assets_.bldg_sprites_a[row + 3][1] = assets_.bldg_sprites_a[row + 2][1];
    assets_.bldg_sprites_a[row + 3][2] = assets_.bldg_sprites_a[row + 2][2];
    assets_.bldg_sprites_a[row + 5][0] = assets_.bldg_sprites_a[row + 3][0];
    assets_.bldg_sprites_a[row + 5][1] = assets_.bldg_sprites_a[row + 3][1];
    assets_.bldg_sprites_a[row + 5][2] = assets_.bldg_sprites_a[row + 3][2];
    row += 6;
    if (pack_mode) {
        lbm = load_sprite_lbm(462);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 28, 96, 119, 0, 32));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 119, 28, 202, 119, 0, 32));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 226, 28, 309, 119, 0, 32));
        free_lbm(lbm);
        lbm = load_sprite_lbm(463);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 28, 96, 119, 0, 32));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 119, 28, 202, 119, 0, 32));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 226, 28, 309, 119, 0, 32));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    mirror_bldg_3x3(row);

    load_buildings(pack_mode);
    load_assets(pack_mode);

    if (pack_mode) {
        u16 di;
        u8 rec[DAT_DISK_RECORD_SIZE];
        u8 pos_buf[4];
        const DatEntry *entries = assets_.dat_entries_data();
        const int out_fd = assets_.dat_out_fd();

        for (di = 0; di < assets_.dat_count(); di++) {
            memset(rec, 0, sizeof(rec));
            rec[0] = entries[di].flag;
            wr_u32_le(rec + 1, entries[di].offset);
            wr_u32_le(rec + 5, entries[di].size);
            (void)assets_.fs().write(out_fd, rec, DAT_DISK_RECORD_SIZE);
        }
        (void)assets_.fs().seek(out_fd, 0, SEEK_SET);
        wr_u32_le(pos_buf, assets_.dat_write_pos());
        (void)assets_.fs().write(out_fd, pos_buf, 4U);
        assets_.fs().close(out_fd);
        assets_.set_dat_out_fd(-1);
    }

    if (pack_mode && assets_.dat_count() != MAX_DAT_ENTRIES) {
        printf("getcache %u  SIZESTASH %u  \r", (unsigned)assets_.dat_count(), (unsigned)MAX_DAT_ENTRIES);
    }
}

} // namespace stronghold
