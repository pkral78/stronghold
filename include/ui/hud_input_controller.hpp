#pragma once

/*
 * hud_input_controller.hpp: Main input polling, party/stance panel, sparkle &
 *                           build-queue tick, nav prompts, and click dispatch.
 */

#include <array>

#include "types.hpp"

namespace stronghold {

class UiController;

class HudInputController {
public:
    explicit HudInputController(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~HudInputController() = default;

    HudInputController(const HudInputController &) = delete;
    HudInputController &operator=(const HudInputController &) = delete;
    HudInputController(HudInputController &&) = delete;
    HudInputController &operator=(HudInputController &&) = delete;

    void dump_lru_lists();
    void update_nav_nodes();
    void draw_party_btn(i16 party, u8 *fb);
    void set_priority(i16 level, u8 *fb);
    i16  mini_tri_x(i16 party);
    i16  mini_tri_y(i16 party);
    void calc_sparkle_pos();
    void redraw_view();
    void tick_anim();
    void clear_sparkle();
    void step_build_queue();
    void step_anim_tick();
    void reset_idle_fx();
    u16  wait_debug_key();
    i16  poll_event();
    void update_party_slot(i16 party);
    void set_stance(i16 x, i16 y);
    void redraw_panel();
    void clear_card_bg();
    void handle_click();
    u8   check_input();

    static u16 x_to_pan(i16 x) noexcept;
    static i16 is_gold_pixel(u8 col) noexcept;

    /* UI-only input, party focus & nav-graph state moved out of HudState */
    u8                 anim_enabled       = 0U;
    u8                 in_tick_anim       = 0U;
    u32                last_anim_tick     = 0U;
    u8                 sun_anim_suppress  = 0U;
    u8                 input_cancelled    = 0U;
    u8                 active_party       = 0U;
    u8                 party_mode         = 0U;
    u8                 saved_party_mode   = 0U;
    u8                 saved_active_party = 0U;
    std::array<u8, 12> nav_up{};
    std::array<u8, 12> nav_down{};
    std::array<u8, 12> nav_left{};
    std::array<u8, 12> nav_right{};

private:
    UiController &ui_;
};

} // namespace stronghold
