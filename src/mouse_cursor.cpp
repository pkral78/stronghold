/*
 * mouse_cursor.cpp: MouseCursor class — software cursor compositing, hit testing,
 *                   save-under sync & input polling, plus Wave 3-4 wrappers.
 */
#include <cstdio>
#include <cstring>

#include "mouse_cursor.hpp"
#include "audio.hpp"
#include "engine_context.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

MouseCursor::MouseCursor(IVideo &video, IInput &input, AudioEngine *audio,
                         const BattleScene *battle)
    : video_(video)
    , input_(input)
    , audio_(audio)
    , battle_(battle)
{
}

void MouseCursor::set_sprite_copy(size_t idx, const u8 *src289)
{
    if (idx < kSpriteCount && src289 != nullptr) {
        std::memcpy(owned_sprites_[idx].data(), src289, kSaveBytes);
        sprites[idx] = owned_sprites_[idx].data();
    }
}

void MouseCursor::hide(RectBuf *rect)
{
    if (active == 0) {
        return;
    }
    u8 *screen_fb = video_.screen_fb();
    if (rect->fb != screen_fb) {
        return;
    }

    busy = 1U;
    if (rect->x1 <= x + w[shape] - hot_x[shape] &&
        rect->y1 <= y + h[shape] - hot_y[shape] &&
        x - hot_x[shape] <= rect->x2 &&
        y - hot_y[shape] <= rect->y2) {
        dirty = 0;
        if (drawn != 0U) {
            i16 cx = static_cast<i16>(x - hot_x[shape]);
            i16 cy = static_cast<i16>(y - hot_y[shape]);
            if (cx < 0) cx = 0;
            if (cy < 0) cy = 0;
            draw_cursor(screen_fb, save_buf.data(), cx, cy);
            drawn = 0U;
        }
    }
}

void MouseCursor::update_save_under(u16 cx, u16 cy, RectBuf *rect)
{
    i16 x1 = (rect->x1 < static_cast<i16>(cx)) ? static_cast<i16>(cx) : rect->x1;
    i16 y1 = (rect->y1 < static_cast<i16>(cy)) ? static_cast<i16>(cy) : rect->y1;
    i16 x2 = (rect->x2 > static_cast<i16>(cx + 16U)) ? static_cast<i16>(cx + 16U) : rect->x2;
    i16 y2 = (rect->y2 > static_cast<i16>(cy + 16U)) ? static_cast<i16>(cy + 16U) : rect->y2;

    if (x1 <= x2 && y1 <= y2) {
        u32 src_off = static_cast<u32>(static_cast<i32>(y1) * SCREEN_W + static_cast<i32>(x1));
        u32 dst_off = static_cast<u32>(
            static_cast<i32>(y1 - static_cast<i16>(cy)) * CURSOR_SIZE +
            static_cast<i32>(x1 - static_cast<i16>(cx)));
        u16 copy_w = static_cast<u16>((x2 - x1) + 1);
        u16 copy_h = static_cast<u16>((y2 - y1) + 1);
        if (copy_w > CURSOR_SIZE) copy_w = CURSOR_SIZE;
        if (copy_h > CURSOR_SIZE) copy_h = CURSOR_SIZE;

        for (u16 row = 0U; row < copy_h; row++) {
            std::memcpy(save_buf.data() + dst_off, rect->fb + src_off, copy_w);
            src_off += SCREEN_W;
            dst_off += CURSOR_SIZE;
        }
    }
}

void MouseCursor::flush()
{
    if (busy != 0U) {
        input_.mouse_set_pos(x, y);
        busy = 0U;
    }
}

void MouseCursor::show(RectBuf *rect)
{
    if (active == 0) {
        return;
    }

    if (rect->fb == video_.screen_fb()) {
        flush();
        if (drawn == 0U) {
            isr_update(static_cast<i16>(x << 1), y, 0U);
        }
        video_.present();
    } else {
        busy = 1U;
        i16 cx = static_cast<i16>(x - hot_x[shape]);
        i16 cy = static_cast<i16>(y - hot_y[shape]);
        if (cx < 0) cx = 0;
        if (cy < 0) cy = 0;
        if (rect->x1 <= cx + 16 && rect->y1 <= cy + 16 &&
            cx <= rect->x2 && cy <= rect->y2 &&
            drawn != 0U) {
            update_save_under(static_cast<u16>(cx), static_cast<u16>(cy), rect);
            draw_cursor(rect->fb, sprites[shape], cx, cy);
        }
    }
}

void MouseCursor::init()
{
    std::printf("\r");
    if (active != 0) {
        if (!input_.mouse_init()) {
            fatal_error(0x84);
        }
        x = 0;
        y = 0;
    }
}

u8 MouseCursor::poll(i16 *out_x, i16 *out_y)
{
    if (audio_ != nullptr) {
        audio_->poll(g_suppress_msgs != 0);
    }
    if (active == 0) {
        video_.present();
        return 0U;
    }

    u8 btn = static_cast<u8>(read_buttons());
    if (clicked == 0U) {
        *out_x = x;
        *out_y = y;
    } else {
        *out_x = click_x;
        *out_y = click_y;
        btn |= 1U;
        clicked = 0U;
    }
    video_.present();
    return btn;
}

void MouseCursor::clear_buttons()
{
    i16 mx = 0;
    i16 my = 0;

    wait_aborted = 0U;
    mbtn_flag    = 0U;
    (void)input_.mouse_poll(mx, my);
}

u16 MouseCursor::read_buttons()
{
    i16 mx = 0;
    i16 my = 0;
    u16 status = input_.mouse_poll(mx, my);

    if (active != 0) {
        isr_update(static_cast<i16>(mx << 1), my, 0U);
    }
    if ((status & 2U) != 0U) {
        wait_aborted = 1U;
    }
    if ((status & 4U) != 0U) {
        mbtn_flag = 1U;
    }
    return static_cast<u16>(status & 1U);
}

void MouseCursor::reset_drawn()
{
    drawn = 0U;
}

u8 MouseCursor::in_terrain_bounds(i16 px, i16 py) const
{
    if (px >= 12 && px <= 200 &&
        g_terrain_y[px - 12] > static_cast<u16>(py + 7) &&
        g_terrain_y[px - 12] <= static_cast<u16>(py + 57)) {
        return 1U;
    }
    return 0U;
}

i16 MouseCursor::hit_entity(i16 px, i16 py) const
{
    if (battle_ == nullptr) {
        return -1;
    }
    for (i16 i = 0; i < static_cast<i16>(battle_->entity_count); i++) {
        const AnimSpec *spr = battle_->entities[i].anim_spec();
        if (spr == nullptr) {
            continue;
        }
        i16 x_min = static_cast<i16>(battle_->entities[i].screen_x - spr->half_width - 12);
        i16 x_max = static_cast<i16>(battle_->entities[i].screen_x + spr->half_width - 12);
        i16 y_max = static_cast<i16>(battle_->entities[i].screen_y - 7);
        i16 y_min = static_cast<i16>(battle_->entities[i].screen_y - spr->anchor_y - 7);
        if (px >= x_min && px <= x_max && py >= y_min && py <= y_max) {
            return i;
        }
    }
    return -1;
}

u8 MouseCursor::select_cursor() const
{
    if (enabled == 0U) {
        return 0U;
    }
    if (view_x >= 12U && view_x <= 222U &&
        view_y >= 7U && view_y <= 150U) {
        if (g_map_overlay_mode != 0U) {
            return 3U;
        }
        i16 hit = hit_entity(static_cast<i16>(view_x - 12U), static_cast<i16>(view_y - 7U));
        if (hit != -1) {
            return 2U;
        }
        if (in_terrain_bounds(static_cast<i16>(view_x - 12U), static_cast<i16>(view_y - 7U)) != 0U) {
            return 1U;
        }
        return 3U;
    }
    if (view_x >= 239U && view_x <= 308U &&
        view_y >= 7U && view_y <= 54U) {
        return 3U;
    }
    return 0U;
}

void MouseCursor::save_under(u8 *fb, i16 px, i16 py)
{
    if (fb == nullptr || px < 0 || py < 0 || px >= SCREEN_W || py >= SCREEN_H) {
        return;
    }
    u8 *vga = fb + static_cast<i32>(py) * SCREEN_W + static_cast<i32>(px);
    u32 src_off = 0U;
    u32 dst_off = 0U;
    u16 cw = static_cast<u16>(SCREEN_W - px);
    u16 ch = static_cast<u16>(SCREEN_H - py);
    if (cw > CURSOR_SIZE) cw = CURSOR_SIZE;
    if (ch > CURSOR_SIZE) ch = CURSOR_SIZE;
    for (u16 row = 0U; row < ch; row++) {
        std::memcpy(save_buf.data() + dst_off, vga + src_off, cw);
        src_off += SCREEN_W;
        dst_off += CURSOR_SIZE;
    }
}

void MouseCursor::draw_cursor(u8 *fb, const u8 *sprite, i16 px, i16 py)
{
    if (fb == nullptr || sprite == nullptr || px < 0 || py < 0 || px >= SCREEN_W || py >= SCREEN_H) {
        return;
    }
    u8 *vga = fb + static_cast<i32>(py) * SCREEN_W + static_cast<i32>(px);
    u32 dst_off = 0U;
    u32 src_off = 0U;
    u16 cw = static_cast<u16>(SCREEN_W - px);
    u16 ch = static_cast<u16>(SCREEN_H - py);
    if (cw > CURSOR_SIZE) cw = CURSOR_SIZE;
    if (ch > CURSOR_SIZE) ch = CURSOR_SIZE;
    for (u16 row = 0U; row < ch; row++) {
        gfx_blit_transparent_row(vga + dst_off, sprite + src_off, cw);
        dst_off += SCREEN_W;
        src_off += CURSOR_SIZE;
    }
}

void MouseCursor::isr_update(i16 raw_x, i16 raw_y, u8 buttons)
{
    if ((buttons & 2U) != 0U) {
        click_x = x;
        click_y = y;
        clicked = 1U;
    } else if (busy == 0U) {
        busy = 1U;
        i16 old_x = x;
        i16 old_y = y;
        x = static_cast<i16>(raw_x >> 1);
        y = raw_y;
        if (x < 0) x = 0;
        if (x > 319) x = 319;
        if (y < 0) y = 0;
        if (y > 199) y = 199;

        u8 new_shape = select_cursor();
        if (drawn != 0U && x == old_x && y == old_y && new_shape == shape) {
            busy = 0U;
        } else {
            u8 *screen_fb = video_.screen_fb();
            dirty = 1;
            if (drawn != 0U) {
                i16 dx = static_cast<i16>(old_x - hot_x[shape]);
                i16 dy = static_cast<i16>(old_y - hot_y[shape]);
                if (dx < 0) dx = 0;
                if (dy < 0) dy = 0;
                draw_cursor(screen_fb, save_buf.data(), dx, dy);
            }
            shape = new_shape;
            i16 dx = static_cast<i16>(x - hot_x[shape]);
            i16 dy = static_cast<i16>(y - hot_y[shape]);
            if (dx < 0) dx = 0;
            if (dy < 0) dy = 0;
            save_under(screen_fb, dx, dy);
            draw_cursor(screen_fb, sprites[shape], dx, dy);
            drawn = 1U;
            busy  = 0U;
        }
    }
}

/* =========================================================================
 * Transitional Wave 3-4 free-function forwarding wrappers (removed in Task 5)
 * ========================================================================= */

void cursor_hide(RectBuf *rect)
{
    engine_ctx().cursor.hide(rect);
}

void cursor_update_save_under(u16 cx, u16 cy, RectBuf *rect)
{
    engine_ctx().cursor.update_save_under(cx, cy, rect);
}

void cursor_flush(void)
{
    engine_ctx().cursor.flush();
}

void cursor_show(RectBuf *rect)
{
    engine_ctx().cursor.show(rect);
}

void cursor_init(void)
{
    engine_ctx().cursor.init();
}

u8 cursor_poll(i16 *out_x, i16 *out_y)
{
    return engine_ctx().cursor.poll(out_x, out_y);
}

void mouse_clear_buttons(void)
{
    engine_ctx().cursor.clear_buttons();
}

u16 mouse_read_buttons(void)
{
    return engine_ctx().cursor.read_buttons();
}

void cursor_reset_drawn(void)
{
    engine_ctx().cursor.reset_drawn();
}

u8 mouse_in_terrain_bounds(i16 px, i16 py)
{
    return engine_ctx().cursor.in_terrain_bounds(px, py);
}

i16 mouse_hit_entity(i16 px, i16 py)
{
    return engine_ctx().cursor.hit_entity(px, py);
}

u8 mouse_select_cursor(void)
{
    return engine_ctx().cursor.select_cursor();
}

void mouse_save_under(u8 *fb, i16 px, i16 py)
{
    engine_ctx().cursor.save_under(fb, px, py);
}

void mouse_draw_cursor(u8 *fb, u8 *sprite, i16 px, i16 py)
{
    engine_ctx().cursor.draw_cursor(fb, sprite, px, py);
}

void mouse_isr_update(i16 raw_x, i16 raw_y, u8 buttons)
{
    engine_ctx().cursor.isr_update(raw_x, raw_y, buttons);
}

} // namespace stronghold
