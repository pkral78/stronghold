#pragma once

/*
 * advisor_help.hpp: Neighborhood citizen/advisor speech & in-game help viewer.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class AdvisorHelp {
public:
    explicit AdvisorHelp(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~AdvisorHelp() = default;

    AdvisorHelp(const AdvisorHelp &) = delete;
    AdvisorHelp &operator=(const AdvisorHelp &) = delete;
    AdvisorHelp(AdvisorHelp &&) = delete;
    AdvisorHelp &operator=(AdvisorHelp &&) = delete;

    char       *load_text(u8 idx);
    const char *lord_title();
    u16         find_tile_bldg(i16 x, i16 y);
    void        speak_neighborhood(u8 reg_idx);
    void        print_text(const char *text);
    void        show_page(u8 page);
    void        run_menu();

private:
    UiController &ui_;
};

} // namespace stronghold
