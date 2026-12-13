/*
 * msg_wait.cpp: MessageWaiter — interactive message banners, cursor-safe modal
 *               prompts, and tick/sound wait loops.
 */
#include "message_waiter.hpp"
#include "audio.hpp"
#include "game_engine.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "scope_guard.hpp"
#include "ui_controller.hpp"

namespace stronghold {

u8 MessageWaiter::wait_ticks(u32 ticks)
{
    u8 inp = 0U;

    ui_.cursor().wait_aborted = 0U;
    const u8 was_busy = static_cast<u8>(ui_.cursor().busy != 0U);
    if (was_busy != 0U) {
        ui_.cursor().show(&ui_.hud().screen_rect);
    }
    const u8 saved_anim = ui_.hud_input().anim_enabled;
    ui_.hud_input().anim_enabled = 0U;
    while (ui_.hud_input().check_input() != 0U) {
        ui_.plat().input.idle();
    }
    do {
        const u32 now = ui_.plat().input.ticks();
        if (now != ui_.hud_input().last_anim_tick) {
            ui_.hud_input().last_anim_tick = now;
            ui_.hud_input().tick_anim();
        }
        inp = ui_.hud_input().check_input();
        ui_.plat().video.present();
        if (inp != 0U) {
            break;
        }
        ui_.plat().input.idle();
    } while (ui_.engine().orders().elapsed_ticks(msg_start_tick) < ticks);

    if (was_busy != 0U) {
        ui_.cursor().hide(&ui_.hud().screen_rect);
    }
    ui_.hud_input().anim_enabled = saved_anim;
    return inp;
}

u8 MessageWaiter::wait_sound(u8 fallback_ticks)
{
    u8 inp = 0U;

    ui_.cursor().wait_aborted = 0U;
    if (!ui_.audio().midi_playing()) {
        msg_start_tick = ui_.plat().input.ticks();
        wait_ticks(static_cast<u32>(fallback_ticks));
        return 0U;
    }
    u8 was_busy = 0U;
    if (ui_.cursor().busy != 0U) {
        ui_.cursor().show(&ui_.hud().screen_rect);
        was_busy = 1U;
    }
    while (ui_.hud_input().check_input() != 0U) {
        ui_.plat().input.idle();
    }
    do {
        if (!ui_.audio().midi_playing()) {
            break;
        }
        const u32 now = ui_.plat().input.ticks();
        if (now != ui_.hud_input().last_anim_tick) {
            ui_.hud_input().last_anim_tick = now;
            ui_.hud_input().tick_anim();
        }
        inp = ui_.hud_input().check_input();
        ui_.plat().video.present();
        if (inp == 0U) {
            ui_.plat().input.idle();
        }
    } while (inp == 0U);
    if (was_busy != 0U) {
        ui_.cursor().hide(&ui_.hud().screen_rect);
    }
    return inp;
}

void MessageWaiter::show(const char *msg, u8 *fb)
{
    if (ui_.engine().config().suppress_msgs == 0U) {
        msg_start_tick = ui_.plat().input.ticks();
    }
    ui_.renderer().hud_renderer().draw_msg_box(msg, fb);
}

void MessageWaiter::show_delayed(const char *msg, u8 *fb)
{
    wait_ticks(static_cast<u32>(static_cast<u16>(ui_.engine().config().msg_delay) << 1));
    show(msg, fb);
}

void MessageWaiter::show_vga(const char *msg)
{
    show_delayed(msg, ui_.screen_fb());
}

void MessageWaiter::reset_timer()
{
    msg_start_tick = 0U;
}

void MessageWaiter::show_modal(const char *msg, u8 *fb)
{
    wait_ticks(static_cast<u32>(static_cast<u16>(ui_.engine().config().msg_delay) << 1));
    msg_start_tick = ui_.plat().input.ticks();
    msg_rect.fb = fb;
    auto restore_rect = make_scope_exit([this]() noexcept {
        msg_rect.fb = ui_.screen_fb();
    });

    if (fb == ui_.screen_fb()) {
        ScopedCursorHide cursor_guard(ui_.cursor(), msg_rect);
        show(msg, fb);
    } else {
        const u8 need_hide = static_cast<u8>(ui_.cursor().busy == 0U);
        if (need_hide != 0U) {
            ui_.cursor().hide(&msg_rect);
        }
        show(msg, fb);
        if (need_hide != 0U) {
            ui_.cursor().show(&msg_rect);
        }
        ui_.renderer().terrain().copy_rect(&msg_rect);
        ui_.cursor().flush();
    }
}

} // namespace stronghold
