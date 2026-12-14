#pragma once

/*
 * Software mouse cursor compositing, save-under synchronization, hit testing & polling.
 */

#include <array>
#include <cstddef>
#include <exception>

#include "types.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "platform.hpp"
#include "rgba_sprite.hpp"

namespace stronghold {

class AudioEngine;
class BattleScene;
struct EngineConfig;
class HudState;

class MouseCursor {
public:
    static constexpr size_t kSpriteCount = 4U;
    static constexpr size_t kSaveBytes   = CURSOR_SIZE * CURSOR_SIZE;

    MouseCursor(IVideo &video, IInput &input, AudioEngine *audio = nullptr,
                const BattleScene *battle = nullptr, const HudState *hud = nullptr,
                IFatalHandler *fatal = nullptr, const EngineConfig *config = nullptr);
    ~MouseCursor();

    MouseCursor(const MouseCursor &) = delete;
    MouseCursor &operator=(const MouseCursor &) = delete;
    MouseCursor(MouseCursor &&) = delete;
    MouseCursor &operator=(MouseCursor &&) = delete;

    void init();
    void hide(RectBuf *rect);
    void show(RectBuf *rect);
    void flush();
    u8   poll(i16 *out_x, i16 *out_y);
    void clear_buttons();
    u16  read_buttons();
    void isr_update(i16 raw_x, i16 raw_y, u8 buttons);
    void reset_drawn();
    void update_save_under(u16 cx, u16 cy, RectBuf *rect);
    void save_under(u8 *fb, i16 x, i16 y);
    void draw_cursor(u8 *fb, const u8 *sprite, i16 x, i16 y);

    u8   in_terrain_bounds(i16 px, i16 py) const;
    i16  hit_entity(i16 px, i16 py) const;
    u8   select_cursor() const;

    /* Copy a 17x17 decoded cursor bitmap into owned storage and bind sprites[idx] */
    void set_sprite_copy(size_t idx, const u8 *src289);

    /* Load optional CURSOR0.TGA..CURSOR3.TGA true-color cursor overrides */
    void load_rgba_overrides(IFileSystem &fs);

    /* Public cursor state */
    i16 active       = 1;
    i16 x            = 0;
    i16 y            = 0;
    u16 view_x       = 0xFFFFU;
    u16 view_y       = 0xFFFFU;
    i16 drag         = 0;
    u8  pixel        = 0U;
    u8  clicked      = 0U;
    u8  mbtn_flag    = 0U;
    i16 click_x      = 0;
    i16 click_y      = 0;
    u8  wait_aborted = 0U;

    i16 dirty   = 0;
    u8  drawn   = 0U;
    u8  busy    = 1U;
    u8  enabled = 0U;
    u16 shape   = 0U;

    std::array<i16, kSpriteCount> w     = { 10, 16, 13, 12 };
    std::array<i16, kSpriteCount> h     = { 15, 16,  7, 10 };
    std::array<i16, kSpriteCount> hot_x = {  0,  1,  5,  6 };
    std::array<i16, kSpriteCount> hot_y = {  0, 15,  3,  5 };
    std::array<u8 *, kSpriteCount> sprites{};
    std::array<u8, kSaveBytes>     save_buf{};

private:
    [[noreturn]] void trigger_fatal(int err) const;
    void sync_rgba_sprites();
    void push_rgba_cursor(bool visible);
    void cursor_bounds(u16 s, i16 px, i16 py, i16 &out_x1, i16 &out_y1,
                       i16 &out_x2, i16 &out_y2) const noexcept;

    IVideo            &video_;
    IInput            &input_;
    AudioEngine       *audio_             = nullptr;
    const BattleScene *battle_            = nullptr;
    const HudState     *hud_               = nullptr;
    IFatalHandler      *fatal_             = nullptr;
    const EngineConfig *config_            = nullptr;
    bool                mouse_initialized_ = false;

    std::array<std::array<u8, kSaveBytes>, kSpriteCount> owned_sprites_{};
    std::array<RgbaSprite, kSpriteCount>                 rgba_sprites_{};
    std::array<bool, kSpriteCount>                       rgba_from_tga_{};
    std::array<const u8 *, kSpriteCount>                 rgba_src_ptrs_{};
    u32                                                  rgba_pal_gen_        = 0U;
    u32                                                  rgba_sprite_rev_     = 0U;
    bool                                                 rgba_pushed_visible_ = false;
    i16                                                  rgba_pushed_x_       = 0;
    i16                                                  rgba_pushed_y_       = 0;
    u16                                                  rgba_pushed_shape_   = 0U;
    u32                                                  rgba_pushed_rev_     = 0U;
};

/*
 * RAII on-screen cursor hide guard.
 * Hides on construction if cursor.busy == 0, shows on normal destruction, and
 * during exception unwinding (e.g. GameExit after fatal_error switches to
 * Mode 03h) restores cursor.busy without drawing Mode 13h pixels or calling
 * video.present().
 */
class ScopedCursorHide {
public:
    ScopedCursorHide(MouseCursor &cursor, RectBuf &clip) noexcept
        : cursor_(cursor)
        , clip_(clip)
        , uncaught_on_enter_(std::uncaught_exceptions())
    {
        if (cursor_.busy == 0U) {
            hid_ = true;
            cursor_.hide(&clip_);
        }
    }

    ~ScopedCursorHide() noexcept
    {
        if (hid_) {
            if (std::uncaught_exceptions() > uncaught_on_enter_) {
                cursor_.busy = 0U;
            } else {
                cursor_.show(&clip_);
            }
        }
    }

    ScopedCursorHide(const ScopedCursorHide &) = delete;
    ScopedCursorHide &operator=(const ScopedCursorHide &) = delete;
    ScopedCursorHide(ScopedCursorHide &&) = delete;
    ScopedCursorHide &operator=(ScopedCursorHide &&) = delete;

private:
    MouseCursor &cursor_;
    RectBuf     &clip_;
    int          uncaught_on_enter_ = 0;
    bool         hid_               = false;
};

} // namespace stronghold
