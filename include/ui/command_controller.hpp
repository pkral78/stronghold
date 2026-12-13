#pragma once

/*
 * command_controller.hpp: Interactive 2D drag-box region unit command controller.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class CommandController {
public:
    explicit CommandController(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~CommandController() = default;

    CommandController(const CommandController &) = delete;
    CommandController &operator=(const CommandController &) = delete;
    CommandController(CommandController &&) = delete;
    CommandController &operator=(CommandController &&) = delete;

    u8   handle_region_key(i16 *x, i16 *y, u8 *action);
    void command_region(u8 party);

private:
    UiController &ui_;
};

} // namespace stronghold
