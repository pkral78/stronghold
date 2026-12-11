#pragma once

/*
 * Encapsulated HUD, camera, 3D/2D projection, viewport, message bar,
 * palette-cycling, animation, dialog focus, config, path, and debug state.
 */

#include <array>

#include "types.hpp"
#include "game_types.hpp"
#include "platform.hpp"
#include "asset_store.hpp"

namespace stronghold {

class HudState {
public:
    /* Immutable lookup tables previously in globals.cpp */
    static constexpr std::array<u16, 17> kScaleMasks = {
        0xA000U, 0x0001U, 0x0101U, 0x0821U, 0x1111U, 0x2249U, 0x4545U, 0x2A55U,
        0x5555U, 0xAAD5U, 0xB5B5U, 0xDB6DU, 0xDDDDU, 0xDEF7U, 0xEFEFU, 0xFEFFU,
        0xFFFFU
    };
    static constexpr std::array<u8, 10> kProjYTbl  = { 78, 73, 71, 69, 67, 65, 64, 63, 62, 61 };
    static constexpr std::array<u8, 10> kElevScale = { 16, 12,  6,  4,  2,  1,  1,  1,  1,  1 };
    static constexpr std::array<u8, 6>  kBldgYBias = { 13, 10,  5,  3,  2,  1 };
    static constexpr std::array<u8, 6>  kRowScales = { 16, 12,  6,  4,  2,  1 };
    static constexpr std::array<u8, 10> kMiniYTbl  = { 31, 28, 25, 22, 16, 12,  6,  4,  2,  1 };
    static constexpr std::array<i16, 5> kPartyBarY = { 134, 147, 160, 173, 186 };
    static constexpr u16 kCrlfWord = 0x0A0DU;

    static constexpr std::array<const char *, 5> kErrMsgs = {
        "Bad 'game.cfg' file. Please reconfigure.",
        "Cannot find sound card.",
        "Cannot find music card.",
        "Cannot create configuration file.  Stronghold aborted.",
        "Mouse error."
    };

    static constexpr std::array<u8, 25> kCpPages = {
         2,  3, 16, 20, 27,  5,  9, 10, 11, 12, 13, 14, 15,
        16, 17, 18, 19, 21, 22, 26,  2,  4,  6,  6,  8
    };
    static constexpr std::array<u8, 25> kCpLines = {
        1, 1, 2, 2, 1, 1, 2, 1, 2, 2, 1, 1, 2,
        1, 1, 2, 2, 1, 1, 1, 2, 3, 1, 2, 1
    };
    static constexpr std::array<const char *, 25> kCpWords = {
        "choose", "movement", "button", "gold", "plan",
        "hit", "squares", "swamps", "would", "repair",
        "controlling", "setting", "sage", "when", "home",
        "needed", "screen", "spellcasting", "opponents", "expense",
        "after", "dots", "longbow", "spells", "constructing"
    };

    explicit HudState(AssetStore *assets = nullptr) noexcept
        : assets_(assets)
    {
    }

    ~HudState() noexcept
    {
        free_scratch_buffers();
    }

    HudState(const HudState &) = delete;
    HudState &operator=(const HudState &) = delete;
    HudState(HudState &&) = delete;
    HudState &operator=(HudState &&) = delete;

    void init_view_rects(u8 *screen_fb) noexcept
    {
        vga_fb             = screen_fb;
        combat_msg_fb      = screen_fb;
        view_rect.fb       = screen_fb;
        screen_rect.fb     = screen_fb;
        mini_rect.fb       = screen_fb;
        msg_rect.fb        = screen_fb;
        side_panel_rect.fb = screen_fb;
    }

    void init_view_rects(IVideo &video) noexcept
    {
        init_view_rects(video.screen_fb());
    }

    AudioConfig audio_config() const noexcept
    {
        AudioConfig cfg{};
        cfg.enable_dig  = (cfg_dig_char != '3' && cfg_dig_char != 'B' && cfg_dig_char != 'b');
        cfg.enable_midi = (cfg_midi_char != '1' && cfg_midi_char != '3' && cfg_midi_char != '4');
        return cfg;
    }

    void free_scratch_buffers() noexcept
    {
        if (assets_ == nullptr) {
            return;
        }
        if (view_save_top != nullptr) {
            assets_->free(view_save_top);
            view_save_top = nullptr;
        }
        if (view_save_bot != nullptr) {
            assets_->free(view_save_bot);
            view_save_bot = nullptr;
        }
        if (fli_buf != nullptr) {
            assets_->free(fli_buf);
            fli_buf = nullptr;
        }
        if (remap_lut != nullptr) {
            assets_->free(remap_lut);
            remap_lut = nullptr;
        }
        if (sparkle_save_buf != nullptr) {
            assets_->free(sparkle_save_buf);
            sparkle_save_buf = nullptr;
        }
        if (capitalize_buf != nullptr) {
            assets_->free(capitalize_buf);
            capitalize_buf = nullptr;
        }
    }

    /* 1. Active framebuffers and clipping rectangles */
    u8     *vga_fb          = nullptr;
    u8     *combat_msg_fb   = nullptr;
    RectBuf view_rect       = {  12,   7, 222, 150, nullptr };
    RectBuf screen_rect     = {   0,   0, 319, 199, nullptr };
    RectBuf mini_rect       = { 239,   7, 308,  54, nullptr };
    RectBuf msg_rect        = {  29, 156, 207, 199, nullptr };
    RectBuf side_panel_rect = { 230,  57, 319, 199, nullptr };
    void   *view_save_top   = nullptr;
    void   *view_save_bot   = nullptr;
    void   *fli_buf         = nullptr;

    /* Palette cycling & dithering */
    u8                  *remap_lut        = nullptr;
    std::array<u8, 8>    pal_hdr{};
    u32                  pal_cycle_tick   = 0U;
    u8                   pal_cycle_toggle = 0U;
    std::array<u8, 256>  noise_lut{};

    /* 3D isometric & minimap projection state */
    i16                  cam_base_elev = 0;
    std::array<i16, 9>   proj_max_col{};
    std::array<i16, 9>   proj_min_col{};
    std::array<u16, 9>   proj_row_end{};
    std::array<u16, 9>   proj_row_start{};
    std::array<i16, 9>   proj_y_top{};
    std::array<i16, 9>   proj_y_bot{};
    u16                  proj_sq_count = 0U;
    std::array<u16, 432> proj_sq_side{};
    std::array<i16, 432> proj_sq_col{};
    std::array<i16, 432> proj_sq_x1{};
    std::array<i16, 432> proj_sq_x2{};
    std::array<i16, 432> proj_sq_y1{};
    std::array<i16, 432> proj_sq_y2{};
    std::array<u16, 3>   mini_row_end{};
    std::array<u16, 3>   mini_row_start{};
    std::array<i16, 3>   mini_y_top{};
    std::array<i16, 3>   mini_y_bot{};
    std::array<u16, 36>  mini_sq_side{};
    std::array<i16, 36>  mini_sq_col{};
    std::array<i16, 36>  mini_sq_x1{};
    std::array<i16, 36>  mini_sq_x2{};
    std::array<i16, 36>  mini_sq_y1{};
    std::array<i16, 36>  mini_sq_y2{};
    u16                  mini_sq_count = 0U;
    std::array<u16, 211> terrain_land{};
    std::array<i16, 211> terrain_slope{};
    std::array<u16, 211> terrain_y{};

    /* Camera, view mode & ambient HUD animations */
    u8    compass_dir       = 0U;
    u8    view_2d_pref      = 0U;
    u8    map_overlay_mode  = 0U;
    i16   mini_2d_x         = 0;
    i16   mini_2d_y         = 0;
    i16   view_2d_x         = 0;
    i16   view_2d_y         = 0;
    i16   saved_map_x       = 0;
    i16   saved_map_y       = 0;
    u8    overview_unlocked = 0U;
    u8    anim_enabled      = 0U;
    u8    anim_dirty        = 0U;
    u8    in_tick_anim      = 0U;
    u32   last_anim_tick    = 0U;
    u8    sun_anim_suppress = 0U;
    u8    sun_anim_frame    = 0U;
    u32   sun_anim_tick     = 0U;
    u8    sparkle_frame     = 0U;
    u8    sparkle_tick      = 0U;
    u8    sparkle_suppress  = 0U;
    void *sparkle_save_buf  = nullptr;

    /* Viewport scaffolding animation slots */
    u8                 scaffold_anim_active = 0U;
    std::array<i16, 4> view_build_slots{};
    std::array<u8, 4>  view_build_cont{};
    std::array<u8, 4>  slot_frame{};

    /* 2. Dialog / HUD keyboard focus, party UI & modal input */
    u8                 input_cancelled    = 0U;
    u8                 active_party       = 0U;
    u8                 party_mode         = 0U;
    u8                 saved_party_mode   = 0U;
    u8                 saved_active_party = 0U;
    std::array<u8, 12> nav_up{};
    std::array<u8, 12> nav_down{};
    std::array<u8, 12> nav_left{};
    std::array<u8, 12> nav_right{};

    /* 3. GAME.CFG audio selectors */
    char cfg_irq_char  = 0;
    char cfg_midi_char = 0;
    char cfg_dig_char  = 0;

    /* 4. Text rendering, message ticker, dialogs & filters */
    u16   text_x               = 0U;
    u16   text_y               = 0U;
    u8    font_mode            = 0U;
    u8    msg_active           = 0U;
    u8    msg_delay            = 3U;
    u8    victory_msg_delay    = 15U;
    u32   msg_start_tick       = 0U;
    u8    suppress_msgs        = 0U;
    u8    suppress_nav_msg     = 0U;
    u8    hud_dirty            = 0U;
    u8    bottom_bar_mode      = 0U;
    u8    in_menu              = 0U;
    u8    dialog_cancelled     = 0U;
    u8    card_mode            = 0U;
    u8    force_exit_card      = 0U;
    u8    unit_card_hotkeys    = 0U;
    u8    menu_gold_reg        = 0xFFU;
    u8    menu_allow_map_click = 0U;
    u8    menu_open_snd        = 0U;
    i8    bldg_filter_type     = -1;
    i8    bldg_filter_reg      = -1;
    i8    unit_filter_mode     = -1;
    i8    unit_filter_reg      = -1;
    void *capitalize_buf       = nullptr;

    /* Copy-protection check state */
    u8 cp_passed = 0U;

    /* Paths, CLI arguments & debug flags */
    const char *argv0 = "";
    const char *argv1 = "";
    char orig_cwd[80]{};
    char sav_dir[68]{};
    char sav_path[68]{};
    char tmp_path_buf[116]{};
    u8   debug_flag        = 0U;
    u8   debug_level_up    = 0U;
    u8   debug_kill_enemy  = 0U;
    u8   debug_kill_player = 0U;
    i16  sub_err           = 0;

private:
    AssetStore *assets_ = nullptr;
};

} // namespace stronghold
