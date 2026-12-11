/*
 * globals.cpp: Remaining HUD, UI, camera, projection, input, menu, config & debug
 *              globals (scheduled for Task 5 HudState + GameApp).
 */
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

/* =========================================================================
 * 1. Video, Framebuffers & 3D/2D Projection
 * ========================================================================= */

/* Active framebuffers and clipping rectangles */
u8      *g_vga_fb          = nullptr;
u8      *g_combat_msg_fb   = nullptr;
RectBuf  g_view_rect       = {  12,   7, 222, 150, nullptr };
RectBuf  g_screen_rect     = {   0,   0, 319, 199, nullptr };
RectBuf  g_mini_rect       = { 239,   7, 308,  54, nullptr };
RectBuf  g_msg_rect        = {  29, 156, 207, 199, nullptr };
RectBuf  g_side_panel_rect = { 230,  57, 319, 199, nullptr };

void init_view_rects(u8 *screen_fb)
{
    g_vga_fb             = screen_fb;
    g_combat_msg_fb      = screen_fb;
    g_view_rect.fb       = screen_fb;
    g_screen_rect.fb     = screen_fb;
    g_mini_rect.fb       = screen_fb;
    g_msg_rect.fb        = screen_fb;
    g_side_panel_rect.fb = screen_fb;
}
void    *g_view_save_top   = nullptr;
void    *g_view_save_bot   = nullptr;
void    *g_fli_buf         = nullptr;

/* Palette, scaling masks & dithering */
u16 g_scale_masks[17] = {
    0xA000U, 0x0001U, 0x0101U, 0x0821U, 0x1111U, 0x2249U, 0x4545U, 0x2A55U,
    0x5555U, 0xAAD5U, 0xB5B5U, 0xDB6DU, 0xDDDDU, 0xDEF7U, 0xEFEFU, 0xFEFFU,
    0xFFFFU
};
u8      *g_remap_lut        = nullptr;
u8       g_pal_hdr[8];
u32      g_pal_cycle_tick;
u8       g_pal_cycle_toggle;
u8       g_noise_lut[256];

/* 3D isometric & minimap projection tables */
u8       g_proj_y_tbl[10]   = { 78, 73, 71, 69, 67, 65, 64, 63, 62, 61 };
u8       g_elev_scale[10]   = { 16, 12,  6,  4,  2,  1,  1,  1,  1,  1 };
u8       g_bldg_y_bias[6]   = { 13, 10,  5,  3,  2,  1 };
i16      g_cam_base_elev    = 0;
u8       g_row_scales[6]    = { 16, 12,  6,  4,  2,  1 };
u8       g_mini_y_tbl[10]   = { 31, 28, 25, 22, 16, 12,  6,  4,  2,  1 };
i16      g_proj_max_col[9];
i16      g_proj_min_col[9];
u16      g_proj_row_end[9];
u16      g_proj_row_start[9];
i16      g_proj_y_top[9];
i16      g_proj_y_bot[9];
u16      g_proj_sq_count;
u16      g_proj_sq_side[432];
i16      g_proj_sq_col[432];
i16      g_proj_sq_x1[432];
i16      g_proj_sq_x2[432];
i16      g_proj_sq_y1[432];
i16      g_proj_sq_y2[432];
u16      g_mini_row_end[3];
u16      g_mini_row_start[3];
i16      g_mini_y_top[3];
i16      g_mini_y_bot[3];
u16      g_mini_sq_side[36];
i16      g_mini_sq_col[36];
i16      g_mini_sq_x1[36];
i16      g_mini_sq_x2[36];
i16      g_mini_sq_y1[36];
i16      g_mini_sq_y2[36];
u16      g_mini_sq_count;
u16      g_terrain_land[211];
i16      g_terrain_slope[211];
u16      g_terrain_y[211];

/* Camera, view mode & ambient HUD animations */
u8       g_compass_dir       = 0;
u8       g_view_2d_pref;
u8       g_map_overlay_mode;
i16      g_mini_2d_x;
i16      g_mini_2d_y;
i16      g_view_2d_x;
i16      g_view_2d_y;
i16      g_saved_map_x;
i16      g_saved_map_y;
u8       g_overview_unlocked;
u8       g_anim_enabled      = 0;
u8       g_anim_dirty;
u8       g_in_tick_anim      = 0;
u32      g_last_anim_tick;
u8       g_sun_anim_suppress = 0;
u8       g_sun_anim_frame;
u32      g_sun_anim_tick;
u8       g_sparkle_frame     = 0;
u8       g_sparkle_tick;
u8       g_sparkle_suppress;
void    *g_sparkle_save_buf  = nullptr;

/* Viewport scaffolding animation slots */
u8       g_scaffold_anim_active;
i16      g_view_build_slots[4];
u8       g_view_build_cont[4];
u8       g_slot_frame[4];

/* =========================================================================
 * 2. Dialog / HUD Keyboard Focus, Party UI & Modal Input
 * ========================================================================= */

u8       g_input_cancelled;
u8       g_active_party;
u8       g_party_mode;
u8       g_saved_party_mode;
u8       g_saved_active_party;

/* Dialog / HUD keyboard focus links */
u8       g_nav_up[12];
u8       g_nav_down[12];
u8       g_nav_left[12];
u8       g_nav_right[12];

/* =========================================================================
 * 3. GAME.CFG Audio Selectors
 * ========================================================================= */

char     g_cfg_irq_char;
char     g_cfg_midi_char;
char     g_cfg_dig_char;

/* =========================================================================
 * 4. UI, Dialogs, Paths & Debug
 * ========================================================================= */

/* Text rendering, message ticker & HUD/menu state */
u16      g_text_x               = 0;
u16      g_text_y               = 0;
u8       g_font_mode            = 0;
u8       g_msg_active           = 0;
u8       g_msg_delay            = 3;
u8       g_victory_msg_delay    = 15;
u32      g_msg_start_tick;
u8       g_suppress_msgs        = 0;
u8       g_suppress_nav_msg     = 0;
u8       g_hud_dirty;
u8       g_bottom_bar_mode;
i16      g_party_bar_y[5]       = { 134, 147, 160, 173, 186 };
u8       g_in_menu              = 0;
u8       g_dialog_cancelled;
u8       g_card_mode            = 0;
u8       g_force_exit_card      = 0;
u8       g_unit_card_hotkeys    = 0;
u8       g_menu_gold_reg        = 0xFF;
u8       g_menu_allow_map_click = 0;
u8       g_menu_open_snd        = 0;
i8       g_bldg_filter_type     = -1;
i8       g_bldg_filter_reg      = -1;
i8       g_unit_filter_mode     = -1;
i8       g_unit_filter_reg      = -1;
void    *g_capitalize_buf       = nullptr;
u16      g_crlf_word            = 0x0A0DU;
const char *g_err_msgs[5] = {
    "Bad 'game.cfg' file. Please reconfigure.",
    "Cannot find sound card.",
    "Cannot find music card.",
    "Cannot create configuration file.  Stronghold aborted.",
    "Mouse error."
};

/* Manual copy-protection lookup tables */
u8 g_cp_passed = 0;
u8 g_cp_pages[25] = {
     2,  3, 16, 20, 27,  5,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 21, 22, 26,  2,  4,  6,  6,  8
};
u8 g_cp_lines[25] = {
    1, 1, 2, 2, 1, 1, 2, 1, 2, 2, 1, 1, 2,
    1, 1, 2, 2, 1, 1, 1, 2, 3, 1, 2, 1
};
const char *g_cp_words[25] = {
    "choose", "movement", "button", "gold", "plan",
    "hit", "squares", "swamps", "would", "repair",
    "controlling", "setting", "sage", "when", "home",
    "needed", "screen", "spellcasting", "opponents", "expense",
    "after", "dots", "longbow", "spells", "constructing"
};

/* Paths, CLI arguments & debug flags */
const char *g_argv0;
const char *g_argv1;
char     g_orig_cwd[80];
char     g_sav_dir[68];
char     g_sav_path[68];
char     g_tmp_path_buf[116];
u8       g_debug_flag        = 0;
u8       g_debug_level_up    = 0;
u8       g_debug_kill_enemy  = 0;
u8       g_debug_kill_player = 0;
i16      g_sub_err;

} // namespace stronghold
