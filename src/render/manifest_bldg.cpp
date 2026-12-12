/*
 * manifest_bldg.c: Building sprite asset manifest (part 2).
 */
#include "data_tables.hpp"
#include "gfx.hpp"
#include "asset_packer.hpp"
namespace stronghold {

void AssetPacker::load_buildings(char pack_mode)
{
    LbmImage *lbm = NULL;
    i16 row;

    row = 171;
    if (pack_mode) {
        lbm = load_sprite_lbm(489);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 126, 110, 176, 0, -6));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 126, 201, 176, 0, -6));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 126, 292, 176, 0, -6));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 69, 110, 119, 0, -6));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 69, 201, 119, 0, -6));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 69, 292, 119, 0, -6));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 11, 110, 61, 0, -6));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 11, 201, 61, 0, -6));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 11, 292, 61, 0, -6));
        free_lbm(lbm);
        lbm = load_sprite_lbm(490);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 126, 110, 176, 0, -6));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 126, 201, 176, 0, -6));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 126, 292, 176, 0, -6));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 69, 110, 119, 0, -6));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 69, 201, 119, 0, -6));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 69, 292, 119, 0, -6));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 11, 110, 61, 0, -6));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 11, 201, 61, 0, -6));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 11, 292, 61, 0, -6));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 174;
    if (pack_mode) {
        lbm = load_sprite_lbm(491);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 130, 95, 180, 0, -6));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -6));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 130, 298, 180, 0, -6));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 95, 120, 0, -6));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 120, 0, -6));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 70, 298, 120, 0, -6));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 9, 95, 59, 0, -6));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -6));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 9, 298, 59, 0, -6));
        free_lbm(lbm);
        lbm = load_sprite_lbm(492);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 130, 95, 180, 0, -6));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -6));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 130, 298, 180, 0, -6));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 70, 95, 120, 0, -6));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 70, 191, 120, 0, -6));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 70, 298, 120, 0, -6));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 9, 95, 59, 0, -6));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -6));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 9, 298, 59, 0, -6));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 177;
    if (pack_mode) {
        lbm = load_sprite_lbm(493);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 126, 110, 176, -10, -6));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 126, 201, 176, -10, -6));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 126, 292, 176, -10, -6));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 69, 110, 119, -10, -6));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 69, 201, 119, -10, -6));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 69, 292, 119, -10, -6));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 1, 110, 61, -10, 4));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 1, 201, 61, -10, 4));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 1, 292, 61, -10, 4));
        free_lbm(lbm);
        lbm = load_sprite_lbm(494);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 126, 110, 176, -10, -6));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 126, 201, 176, -10, -6));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 126, 292, 176, -10, -6));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 69, 110, 119, -10, -6));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 69, 201, 119, -10, -6));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 69, 292, 119, -10, -6));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 27, 1, 110, 61, -10, 4));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 118, 1, 201, 61, -10, 4));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 209, 1, 292, 61, -10, 4));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 180;
    if (pack_mode) {
        pack_bldg_pair(473, 474, row);
    } else {
        load_bldg_ab(row);
    }
    row = 183;
    if (pack_mode) {
        lbm = load_sprite_lbm(475);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 75, 191, 115, 0, -15));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 75, 298, 115, 0, -15));
        free_lbm(lbm);
        lbm = load_sprite_lbm(476);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 75, 191, 115, 0, -15));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 75, 298, 115, 0, -15));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][0] = next_dat_entry();
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row][2] = next_dat_entry();
        assets_.bldg_sprites_b[row][0] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][2] = next_dat_entry();
    }
    row = 184;
    if (pack_mode) {
        lbm = load_sprite_lbm(498);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 50, 191, 115, -4, 9));
        free_lbm(lbm);
        lbm = load_sprite_lbm(499);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 50, 191, 115, -4, 9));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    copy_bldg_row(184, 185);
    copy_bldg_row(184, 186);
    copy_bldg_row(184, 187);
    copy_bldg_row(184, 188);
    copy_bldg_row(184, 189);
    copy_bldg_row(184, 190);
    row = 191;
    if (pack_mode) {
        lbm = load_sprite_lbm(471);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, -8, -26));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, -8, -12));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, -8, -2));
        free_lbm(lbm);
        lbm = load_sprite_lbm(472);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 151, 185, 180, -8, -26));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 72, 185, 115, -8, -12));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 110, 6, 185, 59, -8, -2));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_a[row + 2][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 1][1] = next_dat_entry();
        assets_.bldg_sprites_b[row + 2][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row + 1][0] = assets_.bldg_sprites_a[row + 1][1];
    assets_.bldg_sprites_a[row + 1][2] = assets_.bldg_sprites_a[row + 1][1];
    assets_.bldg_sprites_a[row + 2][0] = assets_.bldg_sprites_a[row + 2][1];
    assets_.bldg_sprites_a[row + 2][2] = assets_.bldg_sprites_a[row + 2][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row + 1][0] = assets_.bldg_sprites_b[row + 1][1];
    assets_.bldg_sprites_b[row + 1][2] = assets_.bldg_sprites_b[row + 1][1];
    assets_.bldg_sprites_b[row + 2][0] = assets_.bldg_sprites_b[row + 2][1];
    assets_.bldg_sprites_b[row + 2][2] = assets_.bldg_sprites_b[row + 2][1];
    row = 194;
    if (pack_mode) {
        lbm = load_sprite_lbm(477);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 124, 191, 183, 0, 3));
        free_lbm(lbm);
        lbm = load_sprite_lbm(478);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 124, 191, 183, 0, 3));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 195;
    if (pack_mode) {
        lbm = load_sprite_lbm(487);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 126, 191, 166, 0, -15));
        free_lbm(lbm);
        lbm = load_sprite_lbm(488);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 126, 191, 166, 0, -15));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 196;
    if (pack_mode) {
        lbm = load_sprite_lbm(536);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 145, 99, 187, 0, -16));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 145, 195, 187, 0, -16));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 145, 292, 187, 0, -16));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 78, 99, 134, 0, -2));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 78, 195, 134, 0, -2));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 78, 292, 134, 0, -2));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 1, 99, 62, 0, 3));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 1, 195, 62, 0, 3));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 1, 292, 62, 0, 3));
        free_lbm(lbm);
        lbm = load_sprite_lbm(537);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 145, 99, 187, 0, -16));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 145, 195, 187, 0, -16));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 145, 292, 187, 0, -16));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 78, 99, 134, 0, -2));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 78, 195, 134, 0, -2));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 78, 292, 134, 0, -2));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 13, 1, 99, 62, 0, 3));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 1, 195, 62, 0, 3));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 204, 1, 292, 62, 0, 3));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row += 3;
    row = 199;
    if (pack_mode) {
        lbm = load_sprite_lbm(495);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 71, 59, 238, 129, -10, 1));
        free_lbm(lbm);
        lbm = load_sprite_lbm(496);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 71, 59, 238, 129, -10, 1));
        free_lbm(lbm);
    } else {
        assets_.bldg_sprites_a[row][1] = next_dat_entry();
        assets_.bldg_sprites_b[row][1] = next_dat_entry();
    }
    assets_.bldg_sprites_a[row][0] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_a[row][2] = assets_.bldg_sprites_a[row][1];
    assets_.bldg_sprites_b[row][0] = assets_.bldg_sprites_b[row][1];
    assets_.bldg_sprites_b[row][2] = assets_.bldg_sprites_b[row][1];
    row = 200;
    if (pack_mode) {
        lbm = load_sprite_lbm(469);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 118, 92, 183, 0, 9));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 118, 191, 183, 0, 9));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 207, 118, 291, 183, 0, 9));
        free_lbm(lbm);
        lbm = load_sprite_lbm(470);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 9, 118, 92, 183, 0, 9));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 118, 191, 183, 0, 9));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 207, 118, 291, 183, 0, 9));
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
    row = 203;
    if (pack_mode) {
        lbm = load_sprite_lbm(479);
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 140, 85, 180, 0, -15));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 19, 85, 59, 0, -15));
        free_lbm(lbm);
        lbm = load_sprite_lbm(480);
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 140, 85, 180, 0, -15));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 19, 85, 59, 0, -15));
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
    row = 206;
    if (pack_mode) {
        lbm = load_sprite_lbm(486);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 133, 93, 179, 0, -9));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 133, 192, 179, 0, -9));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 133, 304, 179, 0, -9));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 68, 93, 114, 0, -9));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 68, 192, 114, 0, -9));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 68, 304, 114, 0, -9));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 12, 93, 58, 0, -9));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 12, 192, 58, 0, -9));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 12, 304, 58, 0, -9));
        free_lbm(lbm);
        lbm = load_sprite_lbm(497);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 133, 93, 179, 0, -9));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 133, 192, 179, 0, -9));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 133, 304, 179, 0, -9));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 68, 93, 114, 0, -9));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 68, 192, 114, 0, -9));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 68, 304, 114, 0, -9));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 12, 93, 58, 0, -9));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 107, 12, 192, 58, 0, -9));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 12, 304, 58, 0, -9));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 209;
    if (pack_mode) {
        lbm = load_sprite_lbm(481);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 140, 85, 180, -3, -14));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 140, 191, 180, -3, -14));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 140, 298, 180, -3, -14));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, -3, -14));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 75, 191, 115, -3, -14));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 75, 298, 115, -3, -14));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 19, 85, 59, -3, -14));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 19, 191, 59, -3, -14));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 19, 298, 59, -3, -14));
        free_lbm(lbm);
        lbm = load_sprite_lbm(482);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 140, 85, 180, -3, -14));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 140, 191, 180, -3, -14));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 140, 298, 180, -3, -14));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 75, 85, 115, -3, -14));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 75, 191, 115, -3, -14));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 75, 298, 115, -3, -14));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 19, 85, 59, -3, -14));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 19, 191, 59, -3, -14));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 19, 298, 59, -3, -14));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 212;
    if (pack_mode) {
        lbm = load_sprite_lbm(483);
        assets_.bldg_sprites_a[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 133, 85, 192, -10, 5));
        assets_.bldg_sprites_a[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 133, 191, 192, -10, 5));
        assets_.bldg_sprites_a[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 133, 298, 192, -10, 5));
        assets_.bldg_sprites_a[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 73, 85, 132, -10, 5));
        assets_.bldg_sprites_a[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 73, 191, 132, -10, 5));
        assets_.bldg_sprites_a[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 73, 298, 132, -10, 5));
        assets_.bldg_sprites_a[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 13, 85, 72, -10, 5));
        assets_.bldg_sprites_a[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 13, 191, 72, -10, 5));
        assets_.bldg_sprites_a[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 13, 298, 72, -10, 5));
        free_lbm(lbm);
        lbm = load_sprite_lbm(484);
        assets_.bldg_sprites_b[row][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 133, 85, 192, -10, 5));
        assets_.bldg_sprites_b[row][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 133, 191, 192, -10, 5));
        assets_.bldg_sprites_b[row][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 133, 298, 192, -10, 5));
        assets_.bldg_sprites_b[row + 1][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 73, 85, 132, -10, 5));
        assets_.bldg_sprites_b[row + 1][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 73, 191, 132, -10, 5));
        assets_.bldg_sprites_b[row + 1][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 73, 298, 132, -10, 5));
        assets_.bldg_sprites_b[row + 2][0] = pack_typed(blitter_.capture_anchored(lbm->pixels, 2, 13, 85, 72, -10, 5));
        assets_.bldg_sprites_b[row + 2][1] = pack_typed(blitter_.capture_anchored(lbm->pixels, 108, 13, 191, 72, -10, 5));
        assets_.bldg_sprites_b[row + 2][2] = pack_typed(blitter_.capture_anchored(lbm->pixels, 215, 13, 298, 72, -10, 5));
        free_lbm(lbm);
    } else {
        load_bldg_ab(row);
    }
    row = 215;
    if (pack_mode) {
        pack_bldg_pair(506, 507, row);
    } else {
        load_bldg_ab(row);
    }
}

} // namespace stronghold
