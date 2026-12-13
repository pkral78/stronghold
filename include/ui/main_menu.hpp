#pragma once

/*
 * main_menu.hpp: Side-panel menus, paginated menus, pause/view toggle buttons,
 *                and region gold/fund HUD display.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class MainMenu {
public:
    explicit MainMenu(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~MainMenu() = default;

    MainMenu(const MainMenu &) = delete;
    MainMenu &operator=(const MainMenu &) = delete;
    MainMenu(MainMenu &&) = delete;
    MainMenu &operator=(MainMenu &&) = delete;

    void step_time(i16 steps);
    void clear_bar();
    void update_pause_btn();
    void toggle_view_btn();
    void draw_view_btn();
    void redraw_world();
    void toggle_pause();
    void draw_gold_box(u8 reg_idx);
    void flash_button(i16 x, i16 y, const char *label);
    void draw_sparkle();
    u8   hit_test(const char *const *items, i16 count);
    u8   run(const char *const *items, i16 count, const char *prompt, u8 flags);
    u8   run_paged(const char *const *items, i16 count, const char *prompt, u8 *page_ptr);
    u8   run_paged_0(const char *const *items, i16 count, const char *prompt);

    /* UI-only menu state moved out of HudState */
    u8 menu_gold_reg        = 0xFFU;
    u8 menu_allow_map_click = 0U;
    u8 menu_open_snd        = 0U;

private:
    void draw_buttons(const char *const *items, i16 count);
    void flash_item(const char *const *items, i16 idx);

    UiController &ui_;
};

} // namespace stronghold
