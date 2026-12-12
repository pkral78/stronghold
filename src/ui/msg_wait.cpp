/*
 * msg_wait.cpp: Interactive message banners, cursor-safe modal prompts,
 *               and tick/sound wait loops (split out of font_msg.cpp).
 */
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"

namespace stronghold {

u8 wait_ticks(GameApp &app, u32 ticks)
{
    u8 inp = 0U;

    app.cursor.wait_aborted = 0U;
    const u8 was_busy = static_cast<u8>(app.cursor.busy != 0U);
    if (was_busy != 0U) {
        app.cursor.show(&app.hud.screen_rect);
    }
    const u8 saved_anim = app.hud.anim_enabled;
    app.hud.anim_enabled = 0U;
    while (input_check(app) != 0U) {
        app.plat.input.idle();
    }
    do {
        const u32 now = app.plat.input.ticks();
        if (now != app.hud.last_anim_tick) {
            app.hud.last_anim_tick = now;
            hud_tick_anim(app);
        }
        inp = input_check(app);
        app.plat.video.present();
        if (inp != 0U) {
            break;
        }
        app.plat.input.idle();
    } while (app.engine.orders().elapsed_ticks(app.hud.msg_start_tick) < ticks);

    if (was_busy != 0U) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    app.hud.anim_enabled = saved_anim;
    return inp;
}

u8 wait_sound(GameApp &app, u8 fallback_ticks)
{
    u8 inp = 0U;

    app.cursor.wait_aborted = 0U;
    if (!app.audio.midi_playing()) {
        app.hud.msg_start_tick = app.plat.input.ticks();
        wait_ticks(app, static_cast<u32>(fallback_ticks));
        return 0U;
    }
    u8 was_busy = 0U;
    if (app.cursor.busy != 0U) {
        app.cursor.show(&app.hud.screen_rect);
        was_busy = 1U;
    }
    while (input_check(app) != 0U) {
        app.plat.input.idle();
    }
    do {
        if (!app.audio.midi_playing()) {
            break;
        }
        const u32 now = app.plat.input.ticks();
        if (now != app.hud.last_anim_tick) {
            app.hud.last_anim_tick = now;
            hud_tick_anim(app);
        }
        inp = input_check(app);
        app.plat.video.present();
        if (inp == 0U) {
            app.plat.input.idle();
        }
    } while (inp == 0U);
    if (was_busy != 0U) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    return inp;
}

void msg_show(GameApp &app, const char *msg, u8 *fb)
{
    if (app.engine.config_mut().suppress_msgs == 0U) {
        app.hud.msg_start_tick = app.plat.input.ticks();
    }
    app.renderer.hud_renderer().draw_msg_box(msg, fb);
}

void msg_show_delayed(GameApp &app, const char *msg, u8 *fb)
{
    wait_ticks(app, static_cast<u32>(static_cast<u16>(app.engine.config_mut().msg_delay) << 1));
    msg_show(app, msg, fb);
}

void msg_show_vga(GameApp &app, const char *msg)
{
    msg_show_delayed(app, msg, app.screen_fb());
}

void msg_reset_timer(GameApp &app)
{
    app.hud.msg_start_tick = 0U;
}

void msg_show_modal(GameApp &app, const char *msg, u8 *fb)
{
    wait_ticks(app, static_cast<u32>(static_cast<u16>(app.engine.config_mut().msg_delay) << 1));
    app.hud.msg_start_tick = app.plat.input.ticks();
    app.hud.msg_rect.fb = fb;
    const u8 need_hide = static_cast<u8>(app.cursor.busy == 0U);
    if (need_hide != 0U) {
        app.cursor.hide(&app.hud.msg_rect);
    }
    msg_show(app, msg, fb);
    if (need_hide != 0U) {
        app.cursor.show(&app.hud.msg_rect);
    }
    if (fb != app.screen_fb()) {
        app.renderer.terrain().copy_rect(&app.hud.msg_rect);
        app.cursor.flush();
    }
    app.hud.msg_rect.fb = app.screen_fb();
}

} // namespace stronghold
