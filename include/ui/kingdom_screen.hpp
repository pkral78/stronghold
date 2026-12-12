#pragma once

/*
 * kingdom_screen.hpp: Kingdom overview, character creation wizard, lord sheet,
 *                     property summary, and census browser.
 */

#include <memory>

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

class UiController;

class KingdomScreen {
public:
    explicit KingdomScreen(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~KingdomScreen() = default;

    KingdomScreen(const KingdomScreen &) = delete;
    KingdomScreen &operator=(const KingdomScreen &) = delete;
    KingdomScreen(KingdomScreen &&) = delete;
    KingdomScreen &operator=(KingdomScreen &&) = delete;

    void enter_card_mode();
    void clear_input_area();
    void draw_rjust(const char *str, i16 right_x);
    void draw_rjust_col(const char *str, i16 right_x, u8 color);
    void draw_lord_sheet(Region *reg);
    i16  adjust_stats_ui(Region *reg);
    i16  pick_alignment_ui(Region *reg);
    i16  pick_gender_ui(Region *reg);
    void roll_hp(Region *reg);
    std::unique_ptr<Region> create_lord();
    void click_lord_row(u8 reg_idx);
    void overview();
    u8   find_next_leader(u8 cur_reg);
    void show_leader(u8 reg_idx);
    void count_units_band(char reg_idx, u8 min_lvl, u8 max_lvl, i16 *out_units, i16 *out_pop);
    i16  count_bldg_group(char reg_idx, u8 grp, i16 *l1, i16 *l2, i16 *l3,
                          i16 *btot, i16 *bl1, i16 *bl2, i16 *bl3);
    void show_property(u8 reg_idx);
    void highlight_property(char reg_idx, i16 grp);
    void show_census(u8 reg_idx);
    void highlight_census(char reg_idx, i16 band, const char *label);

    static const char *ordinal_suffix(u8 n) noexcept;
    static u8          capped_level(const Region *reg) noexcept;
    static u8          has_rank(const Region *reg) noexcept;
    static char        rank_letter(const Region *reg) noexcept;
    static const char *get_title(const Region *reg) noexcept;
    static i16         can_raise_stat(u8 stat_idx, const Region *reg) noexcept;
    static u8          class_to_unit_type(u8 cls) noexcept;
    static char       *fmt_commas(char *buf, u32 val);

private:
    UiController &ui_;
};

} // namespace stronghold
