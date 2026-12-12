#pragma once

/*
 * title_demo.hpp: Intro movie, self-playing demo showcase, character/monster
 *                 cards, and credits sequence.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class TitleDemo {
public:
    explicit TitleDemo(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~TitleDemo() = default;

    TitleDemo(const TitleDemo &) = delete;
    TitleDemo &operator=(const TitleDemo &) = delete;
    TitleDemo(TitleDemo &&) = delete;
    TitleDemo &operator=(TitleDemo &&) = delete;

    u8   wait_abort(u32 ticks);
    u8   wait_ticks(u8 ticks);
    void end_demo(char mode, u8 *pal);
    void reset_units();
    void show_unit_card(u8 unit_id, u8 reg_idx, u8 is_female, u8 *pal, u8 level);
    void populate_city(u8 reg_idx);
    void grow_city();
    void remap_palette(u8 *pal);
    void draw_subtitle(const char *text, u8 line);
    void draw_subtitle_alt(const char *text, u8 line);
    u8   run_screen();
    void position_entities();

private:
    UiController &ui_;
};

} // namespace stronghold
