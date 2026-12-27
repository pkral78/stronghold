/*
 * plat_input_sdl2.cpp: Native SDL2 IInput backend — maps SDL keyboard/mouse
 *                      events to Stronghold's BIOS INT 16h Key codes, maps
 *                      HiDPI window mouse coords into 320x200 game space, and
 *                      provides authentic 18.2065 Hz ticks + low-CPU idle().
 */
#include "plat_sdl2.hpp"

#include <algorithm>

#include "game_types.hpp"
#include "keys.hpp"

namespace stronghold {

namespace {

i16 clamp_i16(i32 v, i16 lo, i16 hi) noexcept
{
    if (v < static_cast<i32>(lo)) return lo;
    if (v > static_cast<i32>(hi)) return hi;
    return static_cast<i16>(v);
}

u8 sdl_scancode_to_dos_scan(SDL_Scancode sc) noexcept
{
    switch (sc) {
    case SDL_SCANCODE_ESCAPE:    return 0x01U;
    case SDL_SCANCODE_1:         return 0x02U;
    case SDL_SCANCODE_2:         return 0x03U;
    case SDL_SCANCODE_3:         return 0x04U;
    case SDL_SCANCODE_4:         return 0x05U;
    case SDL_SCANCODE_5:         return 0x06U;
    case SDL_SCANCODE_6:         return 0x07U;
    case SDL_SCANCODE_7:         return 0x08U;
    case SDL_SCANCODE_8:         return 0x09U;
    case SDL_SCANCODE_9:         return 0x0AU;
    case SDL_SCANCODE_0:         return 0x0BU;
    case SDL_SCANCODE_MINUS:     return 0x0CU;
    case SDL_SCANCODE_EQUALS:    return 0x0DU;
    case SDL_SCANCODE_BACKSPACE: return 0x0EU;
    case SDL_SCANCODE_TAB:       return 0x0FU;
    case SDL_SCANCODE_Q:         return 0x10U;
    case SDL_SCANCODE_W:         return 0x11U;
    case SDL_SCANCODE_E:         return 0x12U;
    case SDL_SCANCODE_R:         return 0x13U;
    case SDL_SCANCODE_T:         return 0x14U;
    case SDL_SCANCODE_Y:         return 0x15U;
    case SDL_SCANCODE_U:         return 0x16U;
    case SDL_SCANCODE_I:         return 0x17U;
    case SDL_SCANCODE_O:         return 0x18U;
    case SDL_SCANCODE_P:         return 0x19U;
    case SDL_SCANCODE_RETURN:    return 0x1CU;
    case SDL_SCANCODE_A:         return 0x1EU;
    case SDL_SCANCODE_S:         return 0x1FU;
    case SDL_SCANCODE_D:         return 0x20U;
    case SDL_SCANCODE_F:         return 0x21U;
    case SDL_SCANCODE_G:         return 0x22U;
    case SDL_SCANCODE_H:         return 0x23U;
    case SDL_SCANCODE_J:         return 0x24U;
    case SDL_SCANCODE_K:         return 0x25U;
    case SDL_SCANCODE_L:         return 0x26U;
    case SDL_SCANCODE_Z:         return 0x2CU;
    case SDL_SCANCODE_X:         return 0x2DU;
    case SDL_SCANCODE_C:         return 0x2EU;
    case SDL_SCANCODE_V:         return 0x2FU;
    case SDL_SCANCODE_B:         return 0x30U;
    case SDL_SCANCODE_N:         return 0x31U;
    case SDL_SCANCODE_M:         return 0x32U;
    case SDL_SCANCODE_COMMA:     return 0x33U;
    case SDL_SCANCODE_PERIOD:    return 0x34U;
    case SDL_SCANCODE_SLASH:     return 0x35U;
    case SDL_SCANCODE_SPACE:     return 0x39U;
    case SDL_SCANCODE_F1:        return 0x3BU;
    case SDL_SCANCODE_F2:        return 0x3CU;
    case SDL_SCANCODE_F3:        return 0x3DU;
    case SDL_SCANCODE_F4:        return 0x3EU;
    case SDL_SCANCODE_F5:        return 0x3FU;
    case SDL_SCANCODE_F6:        return 0x40U;
    case SDL_SCANCODE_F7:        return 0x41U;
    case SDL_SCANCODE_F8:        return 0x42U;
    case SDL_SCANCODE_F9:        return 0x43U;
    case SDL_SCANCODE_F10:       return 0x44U;
    default:                     return 0U;
    }
}

} // namespace

SdlInput::SdlInput(SdlWindowState &state, SdlVideo *video) noexcept
    : state_(state)
    , video_(video)
{
}

u16 SdlInput::translate_sdl_key(SDL_Keycode sym, SDL_Scancode scancode, u16 mod) noexcept
{
    const bool shift = (mod & KMOD_SHIFT) != 0U;
    const bool ctrl  = (mod & KMOD_CTRL)  != 0U;
    const bool alt   = (mod & KMOD_ALT)   != 0U;
    const bool caps  = (mod & KMOD_CAPS)  != 0U;

    /* Function keys F1..F10 */
    switch (sym) {
    case SDLK_F1:  return key_raw(Key::F1);
    case SDLK_F2:  return key_raw(Key::F2);
    case SDLK_F3:  return key_raw(Key::F3);
    case SDLK_F4:  return key_raw(Key::F4);
    case SDLK_F5:  return key_raw(Key::F5);
    case SDLK_F6:  return key_raw(Key::F6);
    case SDLK_F7:  return key_raw(Key::F7);
    case SDLK_F8:  return key_raw(Key::F8);
    case SDLK_F9:  return key_raw(Key::F9);
    case SDLK_F10: return key_raw(Key::F10);
    default: break;
    }

    /* Navigation & control keys */
    switch (sym) {
    case SDLK_ESCAPE:    return key_raw(Key::Esc);
    case SDLK_BACKSPACE: return key_raw(Key::Backspace);
    case SDLK_TAB:       return shift ? key_raw(Key::ShiftTab) : key_raw(Key::Tab);
    case SDLK_RETURN:
    case SDLK_KP_ENTER:  return key_raw(Key::Enter);
    case SDLK_SPACE:     return key_raw(Key::Space);
    case SDLK_HOME:      return key_raw(Key::Home);
    case SDLK_UP:        return key_raw(Key::Up);
    case SDLK_PAGEUP:    return key_raw(Key::PgUp);
    case SDLK_LEFT:      return key_raw(Key::Left);
    case SDLK_RIGHT:     return key_raw(Key::Right);
    case SDLK_END:       return key_raw(Key::End);
    case SDLK_DOWN:      return key_raw(Key::Down);
    case SDLK_PAGEDOWN:  return key_raw(Key::PgDn);
    case SDLK_KP_1:      return key_raw(Key::NumEnd);
    case SDLK_KP_2:      return key_raw(Key::NumDown);
    case SDLK_KP_3:      return key_raw(Key::NumPgDn);
    case SDLK_KP_4:      return key_raw(Key::NumLeft);
    case SDLK_KP_5:      return key_raw(Key::Num5);
    case SDLK_KP_6:      return key_raw(Key::NumRight);
    case SDLK_KP_7:      return key_raw(Key::NumHome);
    case SDLK_KP_8:      return key_raw(Key::NumUp);
    case SDLK_KP_9:      return key_raw(Key::NumPgUp);
    case SDLK_KP_MINUS:  return key_raw(Key::NumMinus);
    case SDLK_KP_PLUS:   return key_raw(Key::NumPlus);
    default: break;
    }

    const u8 scan = sdl_scancode_to_dos_scan(scancode);

    /* Alt + letter hotkeys -> (scan << 8) | 0x00 */
    if (alt && !ctrl && scan != 0U) {
        return static_cast<u16>(static_cast<u16>(scan) << 8);
    }

    /* Ctrl + letter (Ctrl+M = 0x320D, Ctrl+S = 0x1F13, etc.) */
    if (ctrl && !alt && sym >= SDLK_a && sym <= SDLK_z && scan != 0U) {
        const u8 ctrl_ascii = static_cast<u8>((sym - SDLK_a) + 1);
        return static_cast<u16>((static_cast<u16>(scan) << 8) | ctrl_ascii);
    }

    /* Printable ASCII letters */
    if (sym >= SDLK_a && sym <= SDLK_z) {
        const bool upper = (shift != caps);
        const u8 ascii = static_cast<u8>(upper ? ('A' + (sym - SDLK_a)) : ('a' + (sym - SDLK_a)));
        return static_cast<u16>((static_cast<u16>(scan) << 8) | ascii);
    }

    /* Digits & shifted top-row symbols */
    if (sym >= SDLK_0 && sym <= SDLK_9) {
        if (!shift) {
            return static_cast<u16>((static_cast<u16>(scan) << 8) | static_cast<u8>(sym));
        }
        static constexpr char kShiftDigits[10] = { ')', '!', '@', '#', '$', '%', '^', '&', '*', '(' };
        const u8 ascii = static_cast<u8>(kShiftDigits[sym - SDLK_0]);
        return static_cast<u16>((static_cast<u16>(scan) << 8) | ascii);
    }

    /* Punctuation & text-entry characters */
    switch (sym) {
    case SDLK_MINUS:  return shift ? static_cast<u16>((0x0CU << 8) | '_') : key_raw(Key::Minus);
    case SDLK_EQUALS: return shift ? key_raw(Key::Plus) : key_raw(Key::Equals);
    case SDLK_COMMA:  return shift ? key_raw(Key::Less) : key_raw(Key::Comma);
    case SDLK_PERIOD: return shift ? key_raw(Key::Greater) : key_raw(Key::Period);
    case SDLK_SLASH:  return static_cast<u16>((0x35U << 8) | (shift ? '?' : '/'));
    case SDLK_SEMICOLON: return static_cast<u16>((0x27U << 8) | (shift ? ':' : ';'));
    case SDLK_QUOTE:  return static_cast<u16>((0x28U << 8) | (shift ? '"' : '\''));
    case SDLK_BACKSLASH: return static_cast<u16>((0x2BU << 8) | (shift ? '|' : '\\'));
    default: break;
    }

    if (sym >= 0x20 && sym <= 0x7E) {
        return static_cast<u16>((static_cast<u16>(scan) << 8) | static_cast<u8>(sym));
    }
    return 0U;
}

void SdlInput::push_key(u16 dos_key) noexcept
{
    if (dos_key == 0U) {
        return;
    }
    const size_t next_tail = (key_tail_ + 1U) % kKeyQueueCap;
    if (next_tail != key_head_) {
        key_queue_[key_tail_] = dos_key;
        key_tail_ = next_tail;
    }
}

void SdlInput::update_mouse_from_window(int wx, int wy) noexcept
{
    int px = wx;
    int py = wy;
    if (state_.window != nullptr && state_.renderer != nullptr) {
        int win_w = 0, win_h = 0;
        int out_w = 0, out_h = 0;
        SDL_GetWindowSize(state_.window, &win_w, &win_h);
        if (SDL_GetRendererOutputSize(state_.renderer, &out_w, &out_h) == 0 &&
            win_w > 0 && win_h > 0 && out_w > 0 && out_h > 0) {
            px = static_cast<int>((static_cast<i64>(wx) * static_cast<i64>(out_w)) / static_cast<i64>(win_w));
            py = static_cast<int>((static_cast<i64>(wy) * static_cast<i64>(out_h)) / static_cast<i64>(win_h));
        }
    }

    const SDL_Rect &r = state_.dst_rect;
    if (r.w <= 0 || r.h <= 0) {
        return;
    }

    const bool inside = (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h);
    if (state_.in_gfx_mode && !state_.headless) {
        if (inside && !cursor_hidden_) {
            SDL_ShowCursor(SDL_DISABLE);
            cursor_hidden_ = true;
        } else if (!inside && cursor_hidden_) {
            SDL_ShowCursor(SDL_ENABLE);
            cursor_hidden_ = false;
        }
    }

    const i32 gx = static_cast<i32>((static_cast<i64>(px - r.x) * 320LL) / static_cast<i64>(r.w));
    const i32 gy = static_cast<i32>((static_cast<i64>(py - r.y) * 200LL) / static_cast<i64>(r.h));
    mouse_x_ = clamp_i16(gx, 0, 319);
    mouse_y_ = clamp_i16(gy, 0, 199);
}

void SdlInput::pump_events()
{
    if (state_.smoke_max_ticks > 0U && ticks() >= state_.smoke_max_ticks) {
        state_.quit_requested = true;
        throw GameExit{ 0 };
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev) != 0) {
        switch (ev.type) {
        case SDL_QUIT:
            state_.quit_requested = true;
            throw GameExit{ 0 };

        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_CLOSE) {
                state_.quit_requested = true;
                throw GameExit{ 0 };
            }
            if (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                ev.window.event == SDL_WINDOWEVENT_EXPOSED) {
                if (video_ != nullptr && state_.in_gfx_mode) {
                    video_->render_present();
                }
            }
            if (ev.window.event == SDL_WINDOWEVENT_LEAVE && cursor_hidden_) {
                SDL_ShowCursor(SDL_ENABLE);
                cursor_hidden_ = false;
            }
            break;

        case SDL_KEYDOWN: {
            const Uint16 mod = ev.key.keysym.mod;
            const bool alt_or_gui = ((mod & KMOD_ALT) != 0U) || ((mod & KMOD_GUI) != 0U);
            if (alt_or_gui && (ev.key.keysym.sym == SDLK_RETURN || ev.key.keysym.sym == SDLK_KP_ENTER)) {
                if (video_ != nullptr) {
                    video_->toggle_fullscreen();
                }
                break;
            }
            if ((mod & KMOD_GUI) != 0U && ev.key.keysym.sym == SDLK_q) {
                state_.quit_requested = true;
                throw GameExit{ 0 };
            }
            const u16 dos_key = translate_sdl_key(ev.key.keysym.sym, ev.key.keysym.scancode, mod);
            push_key(dos_key);
            break;
        }

        case SDL_MOUSEMOTION:
            update_mouse_from_window(ev.motion.x, ev.motion.y);
            break;

        case SDL_MOUSEBUTTONDOWN:
            update_mouse_from_window(ev.button.x, ev.button.y);
            if (ev.button.button == SDL_BUTTON_LEFT)   mouse_buttons_ |= 0x0001U;
            if (ev.button.button == SDL_BUTTON_RIGHT)  mouse_buttons_ |= 0x0002U;
            if (ev.button.button == SDL_BUTTON_MIDDLE) mouse_buttons_ |= 0x0004U;
            break;

        case SDL_MOUSEBUTTONUP:
            update_mouse_from_window(ev.button.x, ev.button.y);
            if (ev.button.button == SDL_BUTTON_LEFT)   mouse_buttons_ &= static_cast<u16>(~0x0001U);
            if (ev.button.button == SDL_BUTTON_RIGHT)  mouse_buttons_ &= static_cast<u16>(~0x0002U);
            if (ev.button.button == SDL_BUTTON_MIDDLE) mouse_buttons_ &= static_cast<u16>(~0x0004U);
            break;

        default:
            break;
        }
    }
}

bool SdlInput::kbhit()
{
    pump_events();
    return key_head_ != key_tail_;
}

u16 SdlInput::getkey()
{
    while (key_head_ == key_tail_) {
        pump_events();
        if (!state_.in_gfx_mode) {
            return key_raw(Key::Enter);
        }
        if (state_.idle_sleep_ms > 0U) {
            SDL_Delay(state_.idle_sleep_ms);
        }
    }
    const u16 k = key_queue_[key_head_];
    key_head_ = (key_head_ + 1U) % kKeyQueueCap;
    return k;
}

bool SdlInput::mouse_init()
{
    mouse_present_ = true;
    return true;
}

void SdlInput::mouse_shutdown()
{
    if (cursor_hidden_) {
        SDL_ShowCursor(SDL_ENABLE);
        cursor_hidden_ = false;
    }
    mouse_present_ = false;
}

u16 SdlInput::mouse_poll(i16 &out_x, i16 &out_y)
{
    pump_events();
    if (!mouse_present_) {
        out_x = 0;
        out_y = 0;
        return 0U;
    }
    out_x = mouse_x_;
    out_y = mouse_y_;
    return mouse_buttons_;
}

void SdlInput::mouse_set_pos(i16 x, i16 y)
{
    mouse_x_ = clamp_i16(x, 0, 319);
    mouse_y_ = clamp_i16(y, 0, 199);
}

u32 SdlInput::ticks()
{
    const u64 now_ms = SDL_GetTicks64();
    const u64 elapsed = (now_ms >= state_.start_ticks_ms) ? (now_ms - state_.start_ticks_ms) : 0ULL;
    /* DOS BIOS 18.2065 Hz timer tick (0x046C) */
    return static_cast<u32>((elapsed * 182065ULL) / 10000000ULL);
}

void SdlInput::idle()
{
    pump_events();
    if (video_ != nullptr && state_.in_gfx_mode && video_->has_pending_palette()) {
        video_->present();
    }
    if (state_.idle_sleep_ms > 0U) {
        SDL_Delay(state_.idle_sleep_ms);
    }
}

void SdlInput::mouse_reapply_bounds()
{
}

} // namespace stronghold
