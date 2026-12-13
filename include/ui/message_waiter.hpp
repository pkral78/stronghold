#pragma once

/*
 * message_waiter.hpp: Interactive message banners, cursor-safe modal prompts,
 *                     and tick/sound wait loops.
 */

#include "types.hpp"
#include "asset_types.hpp"

namespace stronghold {

class UiController;

class MessageWaiter {
public:
    explicit MessageWaiter(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~MessageWaiter() = default;

    MessageWaiter(const MessageWaiter &) = delete;
    MessageWaiter &operator=(const MessageWaiter &) = delete;
    MessageWaiter(MessageWaiter &&) = delete;
    MessageWaiter &operator=(MessageWaiter &&) = delete;

    void init_rect(u8 *screen_fb) noexcept { msg_rect.fb = screen_fb; }

    u8   wait_ticks(u32 ticks);
    u8   wait_sound(u8 fallback_ticks);
    void show(const char *msg, u8 *fb);
    void show_delayed(const char *msg, u8 *fb);
    void show_vga(const char *msg);
    void reset_timer();
    void show_modal(const char *msg, u8 *fb);

    RectBuf msg_rect       = { 29, 156, 207, 199, nullptr };
    u32     msg_start_tick = 0U;

private:
    UiController &ui_;
};

} // namespace stronghold
