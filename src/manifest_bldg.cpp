/*
 * manifest_bldg.c: Building sprite asset manifest (part 2).
 */
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

void manifest_load_buildings(char pack_mode)
{
    LbmImage *lbm = NULL;
    i16 row;

    row = 171;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(489);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 126, 110, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 126, 201, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 126, 292, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 69, 110, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 69, 201, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 69, 292, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 11, 110, 61, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 11, 201, 61, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 11, 292, 61, 0, -6));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(490);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 126, 110, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 126, 201, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 126, 292, 176, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 69, 110, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 69, 201, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 69, 292, 119, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 11, 110, 61, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 11, 201, 61, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 11, 292, 61, 0, -6));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 174;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(491);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 130, 95, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 130, 298, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 70, 95, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 70, 191, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 70, 298, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 9, 95, 59, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 9, 298, 59, 0, -6));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(492);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 130, 95, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 130, 191, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 130, 298, 180, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 70, 95, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 70, 191, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 70, 298, 120, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 9, 95, 59, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 9, 191, 59, 0, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 9, 298, 59, 0, -6));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 177;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(493);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 126, 110, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 126, 201, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 126, 292, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 69, 110, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 69, 201, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 69, 292, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 1, 110, 61, -10, 4));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 1, 201, 61, -10, 4));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 1, 292, 61, -10, 4));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(494);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 126, 110, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 126, 201, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 126, 292, 176, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 69, 110, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 69, 201, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 69, 292, 119, -10, -6));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 27, 1, 110, 61, -10, 4));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 118, 1, 201, 61, -10, 4));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 209, 1, 292, 61, -10, 4));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 180;
    if (pack_mode) {
        packer_pack_bldg_pair(473, 474, row);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 183;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(475);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 75, 191, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 75, 298, 115, 0, -15));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(476);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 75, 191, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 75, 298, 115, 0, -15));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][0] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row][2] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][0] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][2] = manifest_next_dat_entry();
    }
    row = 184;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(498);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 50, 191, 115, -4, 9));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(499);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 50, 191, 115, -4, 9));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
    }
    engine_ctx().assets.bldg_sprites_a[row][0] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row][2] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_b[row][0] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row][2] = engine_ctx().assets.bldg_sprites_b[row][1];
    packer_copy_bldg_row(184, 185);
    packer_copy_bldg_row(184, 186);
    packer_copy_bldg_row(184, 187);
    packer_copy_bldg_row(184, 188);
    packer_copy_bldg_row(184, 189);
    packer_copy_bldg_row(184, 190);
    row = 191;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(471);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 151, 185, 180, -8, -26));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 72, 185, 115, -8, -12));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 6, 185, 59, -8, -2));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(472);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 151, 185, 180, -8, -26));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 72, 185, 115, -8, -12));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 110, 6, 185, 59, -8, -2));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry();
    }
    engine_ctx().assets.bldg_sprites_a[row][0] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row][2] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row + 1][0] = engine_ctx().assets.bldg_sprites_a[row + 1][1];
    engine_ctx().assets.bldg_sprites_a[row + 1][2] = engine_ctx().assets.bldg_sprites_a[row + 1][1];
    engine_ctx().assets.bldg_sprites_a[row + 2][0] = engine_ctx().assets.bldg_sprites_a[row + 2][1];
    engine_ctx().assets.bldg_sprites_a[row + 2][2] = engine_ctx().assets.bldg_sprites_a[row + 2][1];
    engine_ctx().assets.bldg_sprites_b[row][0] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row][2] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row + 1][0] = engine_ctx().assets.bldg_sprites_b[row + 1][1];
    engine_ctx().assets.bldg_sprites_b[row + 1][2] = engine_ctx().assets.bldg_sprites_b[row + 1][1];
    engine_ctx().assets.bldg_sprites_b[row + 2][0] = engine_ctx().assets.bldg_sprites_b[row + 2][1];
    engine_ctx().assets.bldg_sprites_b[row + 2][2] = engine_ctx().assets.bldg_sprites_b[row + 2][1];
    row = 194;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(477);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 124, 191, 183, 0, 3));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(478);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 124, 191, 183, 0, 3));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
    }
    engine_ctx().assets.bldg_sprites_a[row][0] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row][2] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_b[row][0] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row][2] = engine_ctx().assets.bldg_sprites_b[row][1];
    row = 195;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(487);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 126, 191, 166, 0, -15));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(488);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 126, 191, 166, 0, -15));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
    }
    engine_ctx().assets.bldg_sprites_a[row][0] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row][2] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_b[row][0] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row][2] = engine_ctx().assets.bldg_sprites_b[row][1];
    row = 196;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(536);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 145, 99, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 145, 195, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 145, 292, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 78, 99, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 78, 195, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 78, 292, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 1, 99, 62, 0, 3));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 1, 195, 62, 0, 3));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 1, 292, 62, 0, 3));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(537);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 145, 99, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 145, 195, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 145, 292, 187, 0, -16));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 78, 99, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 78, 195, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 78, 292, 134, 0, -2));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 13, 1, 99, 62, 0, 3));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 1, 195, 62, 0, 3));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 204, 1, 292, 62, 0, 3));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row += 3;
    row = 199;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(495);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 71, 59, 238, 129, -10, 1));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(496);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 71, 59, 238, 129, -10, 1));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
    }
    engine_ctx().assets.bldg_sprites_a[row][0] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_a[row][2] = engine_ctx().assets.bldg_sprites_a[row][1];
    engine_ctx().assets.bldg_sprites_b[row][0] = engine_ctx().assets.bldg_sprites_b[row][1];
    engine_ctx().assets.bldg_sprites_b[row][2] = engine_ctx().assets.bldg_sprites_b[row][1];
    row = 200;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(469);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 9, 118, 92, 183, 0, 9));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 118, 191, 183, 0, 9));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 207, 118, 291, 183, 0, 9));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(470);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 9, 118, 92, 183, 0, 9));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 118, 191, 183, 0, 9));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 207, 118, 291, 183, 0, 9));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry();
    }
    packer_mirror_bldg_3x3(row);
    row = 203;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(479);
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 140, 85, 180, 0, -15));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 19, 85, 59, 0, -15));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(480);
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 140, 85, 180, 0, -15));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, 0, -15));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 19, 85, 59, 0, -15));
        packer_free_lbm(lbm);
    } else {
        engine_ctx().assets.bldg_sprites_a[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = manifest_next_dat_entry();
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = manifest_next_dat_entry();
    }
    packer_mirror_bldg_3x3(row);
    row = 206;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(486);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 133, 93, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 133, 192, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 133, 304, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 68, 93, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 68, 192, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 68, 304, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 12, 93, 58, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 12, 192, 58, 0, -9));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 12, 304, 58, 0, -9));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(497);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 133, 93, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 133, 192, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 133, 304, 179, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 68, 93, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 68, 192, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 68, 304, 114, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 12, 93, 58, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 107, 12, 192, 58, 0, -9));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 12, 304, 58, 0, -9));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 209;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(481);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 140, 85, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 140, 191, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 140, 298, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 75, 191, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 75, 298, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 19, 85, 59, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 19, 191, 59, -3, -14));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 19, 298, 59, -3, -14));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(482);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 140, 85, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 140, 191, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 140, 298, 180, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 75, 85, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 75, 191, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 75, 298, 115, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 19, 85, 59, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 19, 191, 59, -3, -14));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 19, 298, 59, -3, -14));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 212;
    if (pack_mode) {
        lbm = packer_load_sprite_lbm(483);
        engine_ctx().assets.bldg_sprites_a[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 133, 85, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 133, 191, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 133, 298, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 73, 85, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 73, 191, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 73, 298, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 13, 85, 72, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 13, 191, 72, -10, 5));
        engine_ctx().assets.bldg_sprites_a[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 13, 298, 72, -10, 5));
        packer_free_lbm(lbm);
        lbm = packer_load_sprite_lbm(484);
        engine_ctx().assets.bldg_sprites_b[row][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 133, 85, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 133, 191, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 133, 298, 192, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 1][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 73, 85, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 1][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 73, 191, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 1][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 73, 298, 132, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 2][0] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 2, 13, 85, 72, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 2][1] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 108, 13, 191, 72, -10, 5));
        engine_ctx().assets.bldg_sprites_b[row + 2][2] = packer_pack_typed(sprite_capture_anchored(lbm->pixels, 215, 13, 298, 72, -10, 5));
        packer_free_lbm(lbm);
    } else {
        manifest_load_bldg_ab(row);
    }
    row = 215;
    if (pack_mode) {
        packer_pack_bldg_pair(506, 507, row);
    } else {
        manifest_load_bldg_ab(row);
    }
}

} // namespace stronghold
