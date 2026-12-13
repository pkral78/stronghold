#pragma once

/*
 * unit_card_panel.hpp: Unit info / character sheet card & interactive inspection UI.
 */

#include "types.hpp"
#include "asset_types.hpp"

namespace stronghold {

class UiController;

class UnitCardPanel {
public:
    explicit UnitCardPanel(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~UnitCardPanel() = default;

    UnitCardPanel(const UnitCardPanel &) = delete;
    UnitCardPanel &operator=(const UnitCardPanel &) = delete;
    UnitCardPanel(UnitCardPanel &&) = delete;
    UnitCardPanel &operator=(UnitCardPanel &&) = delete;

    void init_rect(u8 *screen_fb) noexcept { side_panel_rect.fb = screen_fb; }

    static char  rank_letter(void *ent);
    static u8    capped_level(void *ent);
    void         draw_bg();
    static u8    has_rank_letter(void *ent);
    void         draw_portrait(const void *unit_def, u8 slot, u8 *pal_out);
    static char *pick_csv_item(u8 idx, char *dst, const char *csv);
    static char *format_weapon(char *dst, u8 unit_id, i8 bonus, u8 weapon_idx, void *ent);
    static char *format_armor(char *dst, u8 unit_id, i8 base_ac, i8 ac_bonus);
    i8           calc_ac(void *unit);
    static char *fmt_xp(char *dst, i32 val);
    void         draw(void *card, u8 *pal);
    char        *format_ready_status(u8 ent_idx, char *dst);
    void         clear_region_ready(i8 reg_idx);
    void         toggle_ready(u8 ent_idx);
    u8           is_home(i16 unit_idx);
    void         set_home(u8 ent_idx);
    void         clear_home(u8 ent_idx);
    u8           next_entity(u8 ent_idx);
    u8           prev_entity(u8 ent_idx);
    void         split_entity(u8 ent_idx);
    void         open(i16 ent_idx);
    void         inspect_entity(u8 ent_idx);
    u8           click_entity(i16 x, i16 y);
    void         close();
    void         msg(const char *msg);

    u8      card_mode         = 0U;
    u8      force_exit_card   = 0U;
    u8      unit_card_hotkeys = 0U;
    RectBuf side_panel_rect   = { 230, 57, 319, 199, nullptr };
    u8      debug_level_up    = 0U;

private:
    UiController &ui_;
};

} // namespace stronghold
