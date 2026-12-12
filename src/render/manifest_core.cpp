/*
 * manifest_core.c: STRONG.DAT sequential directory cursor & master asset manifest (part 1).
 */
#include <stdio.h>
#include <string.h>
#include "data_tables.hpp"
#include "gfx.hpp"
#include "endian.hpp"

namespace stronghold {

#define MAX_DAT_ENTRIES DAT_MAX_ENTRIES

/* Return next DatEntry slot from preloaded STRONG.DAT directory */
DatEntry *manifest_next_dat_entry(AssetStore &assets)
{
    return assets.next_dat_entry();
}

/* Bind 3x3 building sprite entries into AssetStore::bldg_sprites_a[base_row..+2] */
void manifest_load_bldg_a(AssetStore &assets, i16 base_row)
{
    assets.bldg_sprites_a[base_row][0]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row][1]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row][2]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 1][0] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 1][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 1][2] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 2][0] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 2][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_a[base_row + 2][2] = manifest_next_dat_entry(assets);
}

/* Bind 3x3 building sprite entries into both _a and _b tables */
void manifest_load_bldg_ab(AssetStore &assets, i16 base_row)
{
    manifest_load_bldg_a(assets, base_row);
    assets.bldg_sprites_b[base_row][0]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row][1]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row][2]     = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 1][0] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 1][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 1][2] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 2][0] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 2][1] = manifest_next_dat_entry(assets);
    assets.bldg_sprites_b[base_row + 2][2] = manifest_next_dat_entry(assets);
}

/* Master STRONG.DAT resource initializer (load or grab/pack mode) */
void manifest_init_dat(AssetStore &assets, HudState &hud, char pack_mode, u8 debug_flag)
{
    LbmImage *lbm = NULL;
    i16 row, j, i, x, y;
    i16 k;

    sprite_anim_init(assets);
    unit_alloc_anim_tables(assets);
    assets.reset_file_sizes();

    memset(assets.bldg_sprites_a, 0, sizeof(assets.bldg_sprites_a));
    memset(assets.bldg_sprites_b, 0, sizeof(assets.bldg_sprites_b));
    memset(assets.bldg_anim_flags, 0, sizeof(assets.bldg_anim_flags));

    assets.set_dat_write_pos(0UL);
    if (pack_mode) {
        assets.alloc_pack_directory(MAX_DAT_ENTRIES);
        assets.set_dat_out_fd(assets.fs().open_write("strong.dat"));
        (void)assets.fs().write(assets.dat_out_fd(), "\0\0\0\0", 4U);
        assets.advance_dat_write_pos(4UL);
    } else {
        (void)assets.load_dat_directory();
    }

    /* 4 mouse cursor sprites */
    if (pack_mode) {
        lbm = lbm_load(assets, 0x81, 0, 0);
        assets.cursor_entries[0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels,   0,  0,  10, 15));
        assets.cursor_entries[1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels,  77, 11,  93, 27));
        assets.cursor_entries[2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels,  96, 55, 109, 62));
        assets.cursor_entries[3] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 159, 22, 171, 32));
        packer_free_lbm(assets, lbm);
    } else {
        assets.cursor_entries[0] = manifest_next_dat_entry(assets);
        assets.cursor_entries[1] = manifest_next_dat_entry(assets);
        assets.cursor_entries[2] = manifest_next_dat_entry(assets);
        assets.cursor_entries[3] = manifest_next_dat_entry(assets);
    }

    /* 8 portrait sprites (2x4 grid from LBM 1) */
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 1);
    }
    i = 0;
    for (y = 1; y <= 0x2d; y += 0x2c) {
        for (x = 1; x <= 0x9d; x += 0x34) {
            if (pack_mode) {
                assets.portrait_sprites[i++] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, x, y, x + 0x32, y + 0x2a));
            } else {
                assets.portrait_sprites[i++] = manifest_next_dat_entry(assets);
            }
        }
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
    }

    /* 12 + 6 UI icon strips from LBM 0x1fc */
    if (pack_mode) {
        lbm = lbm_load(assets, 0x1fc, 0, 0);
    }
    for (i = 0; i < 12; i++) {
        if (pack_mode) {
            assets.hourglass_frames[i] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, i * 23 + 6, 21, i * 23 + 27, 62));
        } else {
            assets.hourglass_frames[i] = manifest_next_dat_entry(assets);
        }
    }
    for (i = 0; i < 6; i++) {
        if (pack_mode) {
            assets.sun_anim_frames[i] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, i * 23 + 9, 72, i * 23 + 22, 75));
        } else {
            assets.sun_anim_frames[i] = manifest_next_dat_entry(assets);
        }
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
    }

    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 80);
        assets.bldg_sprites_a[1][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 40, 173, 50, 179));
        assets.bldg_sprites_a[2][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 140, 108, 150, 114));
        assets.bldg_sprites_a[3][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 240, 43, 252, 49));
        assets.bldg_sprites_b[1][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 40, 108, 50, 114));
        assets.bldg_sprites_b[2][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 140, 173, 150, 179));
        assets.bldg_sprites_b[3][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 240, 108, 252, 114));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[3][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[3][1] = manifest_next_dat_entry(assets);
    }
    row = 4;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 387);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 130, 97, 194, 11, -5));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 11, -5));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 130, 292, 194, 11, -5));
        assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 65, 97, 129, 11, -5));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 11, -5));
        assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 65, 292, 129, 11, -5));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 0, 97, 64, 11, -5));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 0, 191, 64, 11, -5));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 0, 292, 64, 11, -5));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 485);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 130, 97, 194, 11, -5));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 11, -5));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 130, 292, 194, 11, -5));
        assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 65, 97, 129, 11, -5));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 11, -5));
        assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 65, 292, 129, 11, -5));
        assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 0, 97, 64, 11, -5));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 0, 191, 64, 11, -5));
        assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 0, 292, 64, 11, -5));
        packer_free_lbm(assets, lbm);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 7;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 392);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 99, 64, 26, 7));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, 7));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 0, 299, 64, 26, 7));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 393);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, -1));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -1));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, -1));
        assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, -1));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -1));
        assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, -1));
        assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 99, 64, 26, 7));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, 7));
        assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 0, 299, 64, 26, 7));
        packer_free_lbm(assets, lbm);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 10;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 56);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 151, 91, 180, 0, -25));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 151, 185, 180, 0, -25));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 151, 299, 180, 0, -25));
        assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 72, 91, 115, 0, -11));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 72, 185, 115, 0, -11));
        assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 72, 299, 115, 0, -11));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 6, 91, 59, 0, -1));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 6, 185, 59, 0, -1));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 6, 299, 59, 0, -1));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 444);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 151, 91, 180, 0, -25));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 151, 185, 180, 0, -25));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 151, 299, 180, 0, -25));
        assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 72, 91, 115, 0, -11));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 72, 185, 115, 0, -11));
        assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 72, 299, 115, 0, -11));
        assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 6, 91, 59, 0, -1));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 6, 185, 59, 0, -1));
        assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 6, 299, 59, 0, -1));
        packer_free_lbm(assets, lbm);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 13;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 447);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 130, 89, 180, 0, -3));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 130, 191, 180, 0, -3));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 130, 298, 180, 0, -3));
        assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 65, 89, 115, 0, -3));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 65, 191, 115, 0, -3));
        assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 65, 298, 115, 0, -3));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 9, 89, 59, 0, -3));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 9, 191, 59, 0, -3));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 9, 298, 59, 0, -3));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 448);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 130, 89, 180, 0, -3));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 130, 191, 180, 0, -3));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 130, 298, 180, 0, -3));
        assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 65, 89, 115, 0, -3));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 65, 191, 115, 0, -3));
        assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 65, 298, 115, 0, -3));
        assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 9, 89, 59, 0, -3));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 9, 191, 59, 0, -3));
        assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 212, 9, 298, 59, 0, -3));
        packer_free_lbm(assets, lbm);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 16;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 115, 116, row);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 19;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 423, 446, row);
        row += 3;
        packer_pack_bldg_pair(assets, 312, 313, row);
        row += 3;
    } else {
        manifest_load_bldg_ab(assets, row);
        row += 3;
        manifest_load_bldg_ab(assets, row);
        row += 3;
    }
    row = 25;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 459);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 68, 92, 182, -4, 56));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 68, 191, 182, -3, 56));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 208, 68, 291, 182, -1, 56));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 460);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 9, 68, 92, 182, -4, 56));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 68, 191, 182, -3, 56));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 208, 68, 291, 182, -1, 56));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    row = 28;

    /* 0x2304: 3-tile row pair (LBMs 0xac / 0xaf) */
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0xac);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets.bldg_sprites_a[row + i][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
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
        lbm = packer_load_sprite_lbm(assets, 0xaf);
    }
    for (i = 0; i < 3; i++) {
        if (pack_mode) {
            assets.bldg_sprites_b[row + i][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, i * 100 + 20, 33, i * 100 + 99, 116, 8, 28));
        } else {
            assets.bldg_sprites_b[row + i][1] = manifest_next_dat_entry(assets);
        }
        assets.bldg_sprites_b[row + i][0] = assets.bldg_sprites_b[row + i][1];
        assets.bldg_sprites_b[row + i][2] = assets.bldg_sprites_b[row + i][1];
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
    }

    row = 31;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 174);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -4));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -4));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, -4));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 176);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, -4));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, -4));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 0, 199, 64, 26, -4));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    row = 34;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 449, 450, row);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 37;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 390, 391, row);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 40;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 389, 442, row);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 43;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 394);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 151, 91, 180, -10, -26));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 151, 185, 180, -10, -26));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 151, 299, 180, -10, -26));
        assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 72, 91, 115, -10, -12));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 72, 185, 115, -10, -12));
        assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 72, 299, 115, -10, -12));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 6, 91, 59, -10, -4));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 6, 185, 59, -10, -4));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 6, 299, 59, -10, -4));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 443);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 151, 91, 180, -10, -26));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 151, 185, 180, -10, -26));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 151, 299, 180, -10, -26));
        assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 72, 91, 115, -10, -12));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 72, 185, 115, -10, -12));
        assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 72, 299, 115, -10, -12));
        assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 6, 6, 91, 59, -10, -4));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 6, 185, 59, -10, -4));
        assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 216, 6, 299, 59, -10, -4));
        packer_free_lbm(assets, lbm);
    } else {
        manifest_load_bldg_ab(assets, row);
    }
    row = 46;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 173);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 130, 99, 194, 26, 0));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 130, 199, 194, 26, 0));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 130, 299, 194, 26, 0));
        assets.bldg_sprites_a[row + 3][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 65, 99, 129, 26, 0));
        assets.bldg_sprites_a[row + 4][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 100, 65, 199, 129, 26, 0));
        assets.bldg_sprites_a[row + 5][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 200, 65, 299, 129, 26, 0));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 3][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 4][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 5][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_mirror_bldg_3x3(assets, row + 3);
    row = 52;
    if (pack_mode) {
        packer_pack_bldg_pair(assets, 314, 315, row);
        packer_pack_bldg_pair(assets, 316, 317, row + 3);
    } else {
        manifest_load_bldg_ab(assets, row);
        manifest_load_bldg_ab(assets, row + 3);
    }
    row = 58;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 320);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 141, 134, 199, -4, 0));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 84, 134, 142, -4, 0));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 25, 134, 83, -4, 0));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 321);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 141, 134, 199, -4, 0));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 84, 134, 142, -4, 0));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 58, 25, 134, 83, -4, 0));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    row = 61;

    /* 0x3440: 6 wall/feature sheets (LBMs 0x1f4..0x1f9, rows 61..84) */
    for (k = 0; k < 6; k++) {
        if (pack_mode) {
            lbm = packer_load_sprite_lbm(assets, 0x1f4 + k);
        }
        for (j = 0; j < 4; j++) {
            if (pack_mode) {
                assets.bldg_sprites_a[61 + j * 6 + k][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, j * 48 + 3,  0, j * 48 + 50,  54, 0, 1));
                assets.bldg_sprites_a[61 + j * 6 + k][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
                assets.bldg_sprites_a[61 + j * 6 + k][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, j * 48 + 3, 62, j * 48 + 50, 116, 0, 1));
            } else {
                assets.bldg_sprites_a[61 + j * 6 + k][0] = manifest_next_dat_entry(assets);
                assets.bldg_sprites_a[61 + j * 6 + k][1] = manifest_next_dat_entry(assets);
                assets.bldg_sprites_a[61 + j * 6 + k][2] = manifest_next_dat_entry(assets);
            }
        }
        if (pack_mode) {
            packer_free_lbm(assets, lbm);
        }
    }

    for (i = 0; i < 18; i++) {
        packer_copy_bldg_row(assets, 0x43 + i, 0x55 + i);
    }

    /* 0x3e80: 3x3 grid from LBM 0x0b into rows 103..111 */
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x0b);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            if (pack_mode) {
                assets.bldg_sprites_a[103 + j * 3 + i][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, i * 100, j * 65, i * 100 + 99, j * 65 + 64, 30, -4));
            } else {
                assets.bldg_sprites_a[103 + j * 3 + i][0] = manifest_next_dat_entry(assets);
            }
            assets.bldg_sprites_a[103 + j * 3 + i][1] = assets.bldg_sprites_a[103 + j * 3 + i][0];
            assets.bldg_sprites_a[103 + j * 3 + i][2] = assets.bldg_sprites_a[103 + j * 3 + i][0];
        }
    }
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 0x34);
    }

    if (pack_mode) {
        assets.bldg_sprites_a[112][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 167, 12, 206, 32, -4, -37));
    } else {
        assets.bldg_sprites_a[112][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_row(assets, 112);
    if (pack_mode) {
        assets.bldg_sprites_a[113][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 167, 45, 206, 65, -4, -37));
    } else {
        assets.bldg_sprites_a[113][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_row(assets, 113);
    if (pack_mode) {
        assets.bldg_sprites_a[114][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 167, 78, 206, 98, -4, -37));
    } else {
        assets.bldg_sprites_a[114][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_row(assets, 114);

    /* 0x411a: Animated building frames AssetStore::bldg_anim_frames[1..2] (7 frames each) */
    if (pack_mode) {
        for (i = 0; i < 6; i++) {
            assets.bldg_anim_frames[1][i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 13, i * 33 + 20,  16, i * 33 + 32, -22, -44));
            assets.bldg_anim_frames[2][i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 95, i * 33 + 20,  98, i * 33 + 32, -22, -44));
        }
        assets.bldg_anim_frames[1][6] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels,  43, 20,  46, 32, -22, -44));
        assets.bldg_anim_frames[2][6] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 125, 20, 128, 32, -22, -44));
        packer_free_lbm(assets, lbm);
    } else {
        for (i = 0; i < 6; i++) {
            assets.bldg_anim_frames[1][i] = manifest_next_dat_entry(assets);
            assets.bldg_anim_frames[2][i] = manifest_next_dat_entry(assets);
        }
        assets.bldg_anim_frames[1][6] = manifest_next_dat_entry(assets);
        assets.bldg_anim_frames[2][6] = manifest_next_dat_entry(assets);
    }
    assets.bldg_anim_flags[113][0] = 2;
    assets.bldg_anim_flags[113][1] = 2;
    assets.bldg_anim_flags[113][2] = 2;
    assets.bldg_anim_flags[114][0] = 3;
    assets.bldg_anim_flags[114][1] = 3;
    assets.bldg_anim_flags[114][2] = 3;

    row = 115;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 308);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 86, 85, 180, -2, 38));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 86, 191, 180, -2, 38));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 208, 86, 298, 180, 0, 38));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 309);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 86, 85, 180, -2, 38));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 86, 191, 180, -2, 38));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 208, 86, 298, 180, 0, 38));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    row = 118;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 467);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 4, 74, 91, 180, -3, 50));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 74, 195, 180, -3, 50));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 74, 299, 180, 3, 50));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 468);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 4, 74, 91, 180, -3, 50));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 110, 74, 195, 180, -3, 50));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 204, 74, 299, 180, 3, 50));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_copy_bldg_3x3(assets, 118, 121);
    packer_copy_bldg_3x3(assets, 115, 124);
    packer_copy_bldg_3x3(assets, 118, 127);
    row = 130;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 513);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 514);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][2] = manifest_next_dat_entry(assets);
    }
    row = 131;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 517);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 518);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][2] = manifest_next_dat_entry(assets);
    }
    row = 132;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 525);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 526);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
    }
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_b[row][0] = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2] = assets.bldg_sprites_b[row][1];
    row = 133;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 515);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 516);
        assets.bldg_sprites_b[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 2, 70, 86, 180, 0, 52));
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        assets.bldg_sprites_b[row][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 215, 70, 298, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][2] = manifest_next_dat_entry(assets);
    }
    row = 134;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 519);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 520);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
    }
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_b[row][0] = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2] = assets.bldg_sprites_b[row][1];
    row = 135;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 521);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 522);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 108, 70, 191, 180, 0, 52));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
    }
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][1];
    assets.bldg_sprites_b[row][0] = assets.bldg_sprites_b[row][1];
    assets.bldg_sprites_b[row][2] = assets.bldg_sprites_b[row][1];
    row = 136;

    /* 0x5735: Animated building AssetStore::bldg_anim_frames[0] (5 frames) + base sprites */
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 0x20b);
        for (i = 0; i < 5; i++) {
            assets.bldg_anim_frames[0][i] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, i * 34 + 80, 39, i * 34 + 104, 58, -68, 22));
        }
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 82, 87, 222, 181, 22, 32));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 0x20c);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 82, 87, 222, 181, 22, 32));
        packer_free_lbm(assets, lbm);
    } else {
        for (i = 0; i < 5; i++) {
            assets.bldg_anim_frames[0][i] = manifest_next_dat_entry(assets);
        }
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_row(assets, row);
    assets.bldg_anim_flags[row][0] = 1;
    assets.bldg_anim_flags[row][1] = 1;
    assets.bldg_anim_flags[row][2] = 1;
    row++;

    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 156);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 101, 319, 199, 60, 26));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 319, 100, 60, 28));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 441);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 101, 319, 199, 60, 26));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 0, 319, 100, 60, 28));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 157);
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 70, 319, 193, 60, 51));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 440);
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 70, 319, 193, 60, 51));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);
    packer_copy_bldg_3x3(assets, 115, 140);
    row = 143;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 318);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 8, 50, 110, 154, -4, 45));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 111, 50, 212, 154, -4, 45));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 213, 50, 313, 154, -4, 45));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 319);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 8, 50, 110, 154, -4, 45));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 111, 50, 212, 154, -4, 45));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 213, 50, 313, 154, -4, 45));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);

    /* 0x5f26: 5-tile sheet from LBM 0x11 into rows 0x92..0x96 */
    row = 0x92;
    if (pack_mode) {
        lbm = lbm_load(assets, 0x11, 0, 0);
        gfx_replace_color(lbm->pixels, 0xff, 0);
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 2; i++) {
            if (i == 0 && j == 0) {
                continue;
            }
            if (pack_mode) {
                assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, i * 135, j * 65, i * 135 + 134, j * 65 + 64, 30, -10));
            } else {
                assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
            }
            assets.bldg_sprites_a[row][1] = assets.bldg_sprites_a[row][0];
            assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row][0];
            row++;
        }
    }

    row = 151;
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 31);
    }
    if (pack_mode) {
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 18, 200, 33));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 74, 179, 130));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 31, 49, 79, 55));
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
    }
    row += 3;
    if (pack_mode) {
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 49, 200, 65));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 31, 74, 79, 130));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 49, 179, 55));
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
    }
    row += 3;
    if (pack_mode) {
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 1, 200, 17));
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
    }
    assets.bldg_sprites_a[row][1] = assets.bldg_sprites_a[row][1];
    if (pack_mode) {
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 231, 49, 279, 55));
    } else {
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
    }
    row += 3;
    row = 160;
    if (pack_mode) {
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 51);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 49, 219, 65));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 74, 179, 130));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 59, 179, 65));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
    }
    row += 1;
    assets.bldg_sprites_a[row][0] = assets.bldg_sprites_a[row - 1][0];
    assets.bldg_sprites_a[row][1] = assets.bldg_sprites_a[row - 1][1];
    assets.bldg_sprites_a[row][2] = assets.bldg_sprites_a[row - 1][2];
    row = 162;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 288);
        assets.bldg_sprites_a[row][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 51, 200, 65));
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 31, 74, 79, 130));
        assets.bldg_sprites_a[row][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 51, 48, 57));
        assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 14, 200, 28));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 131, 74, 179, 130));
        assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 14, 48, 20));
        assets.bldg_sprites_a[row + 4][0] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 0, 168, 200, 195));
        assets.bldg_sprites_a[row + 4][1] = packer_pack_typed(assets, sprite_capture_rle(assets, lbm->pixels, 231, 74, 279, 130));
        assets.bldg_sprites_a[row + 4][2] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 0, 168, 48, 187, 0, 13));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row][2] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][2] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 4][0] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 4][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 4][2] = manifest_next_dat_entry(assets);
    }
    assets.bldg_sprites_a[row + 3][0] = assets.bldg_sprites_a[row + 2][0];
    assets.bldg_sprites_a[row + 3][1] = assets.bldg_sprites_a[row + 2][1];
    assets.bldg_sprites_a[row + 3][2] = assets.bldg_sprites_a[row + 2][2];
    assets.bldg_sprites_a[row + 5][0] = assets.bldg_sprites_a[row + 3][0];
    assets.bldg_sprites_a[row + 5][1] = assets.bldg_sprites_a[row + 3][1];
    assets.bldg_sprites_a[row + 5][2] = assets.bldg_sprites_a[row + 3][2];
    row += 6;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(assets, 462);
        assets.bldg_sprites_a[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 13, 28, 96, 119, 0, 32));
        assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 119, 28, 202, 119, 0, 32));
        assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 226, 28, 309, 119, 0, 32));
        packer_free_lbm(assets, lbm);
        lbm = packer_load_sprite_lbm(assets, 463);
        assets.bldg_sprites_b[row][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 13, 28, 96, 119, 0, 32));
        assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 119, 28, 202, 119, 0, 32));
        assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(assets, sprite_capture_anchored(assets, lbm->pixels, 226, 28, 309, 119, 0, 32));
        packer_free_lbm(assets, lbm);
    } else {
        assets.bldg_sprites_a[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry(assets);
        assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry(assets);
    }
    packer_mirror_bldg_3x3(assets, row);

    manifest_load_buildings(assets, pack_mode, debug_flag);
    manifest_load_assets(assets, hud, pack_mode, debug_flag);

    if (pack_mode) {
        u16 di;
        u8 rec[DAT_DISK_RECORD_SIZE];
        u8 pos_buf[4];
        const DatEntry *entries = assets.dat_entries_data();
        const int out_fd = assets.dat_out_fd();

        for (di = 0; di < assets.dat_count(); di++) {
            memset(rec, 0, sizeof(rec));
            rec[0] = entries[di].flag;
            wr_u32_le(rec + 1, entries[di].offset);
            wr_u32_le(rec + 5, entries[di].size);
            (void)assets.fs().write(out_fd, rec, DAT_DISK_RECORD_SIZE);
        }
        (void)assets.fs().seek(out_fd, 0, SEEK_SET);
        wr_u32_le(pos_buf, assets.dat_write_pos());
        (void)assets.fs().write(out_fd, pos_buf, 4U);
        assets.fs().close(out_fd);
        assets.set_dat_out_fd(-1);
    }

    if (pack_mode && assets.dat_count() != MAX_DAT_ENTRIES) {
        printf("getcache %u  SIZESTASH %u  \r", (unsigned)assets.dat_count(), (unsigned)MAX_DAT_ENTRIES);
    }
}

} // namespace stronghold
