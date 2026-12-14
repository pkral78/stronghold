/*
 * mouse_cursor.cpp: MouseCursor class — software cursor compositing, hit testing,
 *                   save-under sync & input polling.
 */
#include <cstdio>
#include <cstring>
#include <utility>

#include "mouse_cursor.hpp"
#include "audio.hpp"
#include "battle_scene.hpp"
#include "engine_config.hpp"
#include "hud_state.hpp"
#include "gfx.hpp"

namespace stronghold {

MouseCursor::MouseCursor(IVideo &video, IInput &input, AudioEngine *audio,
                         const BattleScene *battle, const HudState *hud,
                         IFatalHandler *fatal, const EngineConfig *config)
    : video_(video)
    , input_(input)
    , audio_(audio)
    , battle_(battle)
    , hud_(hud)
    , fatal_(fatal)
    , config_(config)
{
}

MouseCursor::~MouseCursor()
{
    if (mouse_initialized_) {
        input_.mouse_shutdown();
        mouse_initialized_ = false;
    }
}

void MouseCursor::trigger_fatal(int err) const
{
    if (fatal_ != nullptr) {
        fatal_->fatal_error(err);
    }
    throw GameExit{ err };
}

void MouseCursor::set_sprite_copy(size_t idx, const u8 *src289)
{
    if (idx < kSpriteCount && src289 != nullptr) {
        std::memcpy(owned_sprites_[idx].data(), src289, kSaveBytes);
        sprites[idx] = owned_sprites_[idx].data();
        rgba_src_ptrs_[idx] = nullptr;
        rgba_pal_gen_ = 0U;
        if (!rgba_from_tga_[idx]) {
            rgba_sprites_[idx] = RgbaSprite{};
            rgba_sprite_rev_++;
        }
        if (drawn != 0U && video_.supports_truecolor()) {
            push_rgba_cursor(true);
        }
    }
}

void MouseCursor::load_rgba_overrides(IFileSystem &fs)
{
    char filename[32];
    for (size_t i = 0U; i < kSpriteCount; i++) {
        std::snprintf(filename, sizeof(filename), "CURSOR%zu.TGA", i);
        RgbaSprite loaded;
        if (RgbaSprite::load_tga(fs, filename, loaded)) {
            if (loaded.anchor_x == 0 && loaded.anchor_y == 0 &&
                loaded.width == CURSOR_SIZE && loaded.height == CURSOR_SIZE) {
                loaded.anchor_x = hot_x[i];
                loaded.anchor_y = hot_y[i];
            }
            rgba_sprites_[i] = std::move(loaded);
            rgba_from_tga_[i] = true;
        } else {
            rgba_from_tga_[i] = false;
            rgba_sprites_[i] = RgbaSprite{};
        }
        rgba_src_ptrs_[i] = nullptr;
    }
    rgba_pal_gen_ = 0U;
    rgba_sprite_rev_++;
    if (drawn != 0U && video_.supports_truecolor()) {
        push_rgba_cursor(true);
    }
}

void MouseCursor::sync_rgba_sprites()
{
    const u32 *pal_lut = video_.palette_lut32();
    if (pal_lut == nullptr) {
        return;
    }
    const u32 pal_gen = video_.palette_generation();
    const bool pal_changed = (pal_gen != rgba_pal_gen_);

    /* If the VGA DAC is temporarily faded to all-black (e.g. season transition fade-out),
     * keep already-built full-color fallback cursors — the video backend applies fade_scale_. */
    bool pal_all_black = true;
    for (size_t i = 1U; i < 256U; i++) {
        if ((pal_lut[i] & 0x00FFFFFFU) != 0U) {
            pal_all_black = false;
            break;
        }
    }

    bool updated = false;
    bool skipped_black = false;

    for (size_t i = 0U; i < kSpriteCount; i++) {
        if (rgba_from_tga_[i] || sprites[i] == nullptr) {
            continue;
        }
        if (pal_all_black && rgba_src_ptrs_[i] == sprites[i] && !rgba_sprites_[i].empty()) {
            skipped_black = true;
            continue;
        }
        if (pal_changed || rgba_src_ptrs_[i] != sprites[i] || rgba_sprites_[i].empty()) {
            rgba_sprites_[i] = RgbaSprite::from_paletted_rect(
                sprites[i], CURSOR_SIZE, CURSOR_SIZE, pal_lut, true, hot_x[i], hot_y[i]);
            rgba_src_ptrs_[i] = sprites[i];
            updated = true;
        }
    }
    if (pal_changed && !skipped_black) {
        rgba_pal_gen_ = pal_gen;
    }
    if (updated) {
        rgba_sprite_rev_++;
    }
}

void MouseCursor::push_rgba_cursor(bool visible)
{
    if (!video_.supports_truecolor()) {
        return;
    }
    const bool show_cur = (visible && active != 0 && shape < kSpriteCount);
    if (show_cur) {
        sync_rgba_sprites();
    }
    if (!show_cur || rgba_sprites_[shape].empty()) {
        if (rgba_pushed_visible_) {
            RgbaCursorView view{};
            view.visible = false;
            video_.set_rgba_cursor(view);
            rgba_pushed_visible_ = false;
        }
        return;
    }
    const RgbaSprite &spr = rgba_sprites_[shape];

    if (!rgba_pushed_visible_ || rgba_pushed_x_ != x || rgba_pushed_y_ != y ||
        rgba_pushed_shape_ != shape || rgba_pushed_rev_ != rgba_sprite_rev_) {
        RgbaCursorView view;
        view.pixels  = spr.pixels.data();
        view.width   = static_cast<i16>(spr.width);
        view.height  = static_cast<i16>(spr.height);
        view.hot_x   = spr.anchor_x;
        view.hot_y   = spr.anchor_y;
        view.x       = x;
        view.y       = y;
        view.visible = true;
        video_.set_rgba_cursor(view);
        rgba_pushed_visible_ = true;
        rgba_pushed_x_       = x;
        rgba_pushed_y_       = y;
        rgba_pushed_shape_   = shape;
        rgba_pushed_rev_     = rgba_sprite_rev_;
    }
}

void MouseCursor::cursor_bounds(u16 s, i16 px, i16 py, i16 &out_x1, i16 &out_y1,
                                i16 &out_x2, i16 &out_y2) const noexcept
{
    if (s >= kSpriteCount) {
        out_x1 = px;
        out_y1 = py;
        out_x2 = px;
        out_y2 = py;
        return;
    }
    if (video_.supports_truecolor() && !rgba_sprites_[s].empty()) {
        const RgbaSprite &spr = rgba_sprites_[s];
        out_x1 = static_cast<i16>(px - spr.anchor_x);
        out_y1 = static_cast<i16>(py - spr.anchor_y);
        out_x2 = static_cast<i16>(out_x1 + static_cast<i16>(spr.width) - 1);
        out_y2 = static_cast<i16>(out_y1 + static_cast<i16>(spr.height) - 1);
        return;
    }
    out_x1 = static_cast<i16>(px - hot_x[s]);
    out_y1 = static_cast<i16>(py - hot_y[s]);
    out_x2 = static_cast<i16>(px + w[s] - hot_x[s]);
    out_y2 = static_cast<i16>(py + h[s] - hot_y[s]);
}

void MouseCursor::hide(RectBuf *rect)
{
    if (active == 0 || rect == nullptr) {
        return;
    }
    u8 *screen_fb = video_.screen_fb();
    if (rect->fb != screen_fb) {
        return;
    }

    busy = 1U;
    i16 cx1 = 0, cy1 = 0, cx2 = 0, cy2 = 0;
    cursor_bounds(shape, x, y, cx1, cy1, cx2, cy2);
    if (rect->x1 <= cx2 && rect->y1 <= cy2 && cx1 <= rect->x2 && cy1 <= rect->y2) {
        dirty = 0;
        if (drawn != 0U) {
            if (video_.supports_truecolor()) {
                drawn = 0U;
                push_rgba_cursor(false);
            } else {
                i16 cx = static_cast<i16>(x - hot_x[shape]);
                i16 cy = static_cast<i16>(y - hot_y[shape]);
                if (cx < 0) cx = 0;
                if (cy < 0) cy = 0;
                draw_cursor(screen_fb, save_buf.data(), cx, cy);
                drawn = 0U;
            }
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
    if (active == 0 || rect == nullptr) {
        return;
    }

    if (rect->fb == video_.screen_fb()) {
        flush();
        if (drawn == 0U) {
            isr_update(static_cast<i16>(x << 1), y, 0U);
        } else if (video_.supports_truecolor()) {
            push_rgba_cursor(true);
        }
        video_.present();
    } else {
        busy = 1U;
        if (video_.supports_truecolor()) {
            if (drawn != 0U) {
                push_rgba_cursor(true);
            }
            return;
        }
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
            trigger_fatal(0x84);
        }
        mouse_initialized_ = true;
        x = 0;
        y = 0;
    }
}

u8 MouseCursor::poll(i16 *out_x, i16 *out_y)
{
    if (audio_ != nullptr) {
        audio_->poll(config_ != nullptr && config_->suppress_msgs != 0U);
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
    if (video_.supports_truecolor()) {
        push_rgba_cursor(false);
    }
}

u8 MouseCursor::in_terrain_bounds(i16 px, i16 py) const
{
    if (hud_ == nullptr) {
        return 0U;
    }
    if (px >= 12 && px <= 200 &&
        hud_->terrain_y[static_cast<size_t>(px - 12)] > static_cast<u16>(py + 7) &&
        hud_->terrain_y[static_cast<size_t>(px - 12)] <= static_cast<u16>(py + 57)) {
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
        const AnimSpec *spr = battle_->entities[static_cast<size_t>(i)].anim_spec();
        if (spr == nullptr) {
            continue;
        }
        i16 x_min = static_cast<i16>(battle_->entities[static_cast<size_t>(i)].screen_x - spr->half_width - 12);
        i16 x_max = static_cast<i16>(battle_->entities[static_cast<size_t>(i)].screen_x + spr->half_width - 12);
        i16 y_max = static_cast<i16>(battle_->entities[static_cast<size_t>(i)].screen_y - 7);
        i16 y_min = static_cast<i16>(battle_->entities[static_cast<size_t>(i)].screen_y - spr->anchor_y - 7);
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
        if (hud_ != nullptr && hud_->map_overlay_mode != 0U) {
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
        if (video_.supports_truecolor()) {
            const bool was_drawn = (drawn != 0U);
            const bool pal_dirty = (video_.palette_generation() != rgba_pal_gen_);
            const bool src_dirty = (new_shape < kSpriteCount && !rgba_from_tga_[new_shape] &&
                                    (rgba_src_ptrs_[new_shape] != sprites[new_shape] ||
                                     rgba_sprites_[new_shape].empty()));
            if (was_drawn && x == old_x && y == old_y && new_shape == shape && !pal_dirty && !src_dirty) {
                busy = 0U;
                return;
            }
            dirty = 1;
            shape = new_shape;
            if (!was_drawn) {
                rgba_pushed_visible_ = false;
            }
            push_rgba_cursor(true);
            drawn = 1U;
            busy  = 0U;
            return;
        }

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

} // namespace stronghold
