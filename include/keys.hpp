#pragma once

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * Strong enum class BIOS INT 16h keycodes ((scancode << 8) | ascii) and
 * synthetic dialog mouse-click events.
 */

#include "types.hpp"

namespace stronghold {

enum class Key : u16 {
    None         = 0x0000U,

    /* Control and navigation keys */
    Esc          = 0x011BU,
    Backspace    = 0x0E08U,
    Tab          = 0x0F09U,
    ShiftTab     = 0x0F00U,
    Enter        = 0x1C0DU,
    Space        = 0x3920U,
    Home         = 0x4700U,
    Up           = 0x4800U,
    PgUp         = 0x4900U,
    Left         = 0x4B00U,
    Right        = 0x4D00U,
    End          = 0x4F00U,
    Down         = 0x5000U,
    PgDn         = 0x5100U,

    /* Numpad navigation and digit keys (NumLock active) */
    NumEnd       = 0x4F31U, /* Numpad 1 / End */
    NumDown      = 0x5032U, /* Numpad 2 / Down */
    NumPgDn      = 0x5133U, /* Numpad 3 / PgDn */
    NumLeft      = 0x4B34U, /* Numpad 4 / Left */
    Num5         = 0x4C35U, /* Numpad 5 */
    NumRight     = 0x4D36U, /* Numpad 6 / Right */
    NumHome      = 0x4737U, /* Numpad 7 / Home */
    NumUp        = 0x4838U, /* Numpad 8 / Up */
    NumPgUp      = 0x4939U, /* Numpad 9 / PgUp */
    Num1         = NumEnd,
    Num2         = NumDown,
    Num3         = NumPgDn,
    Num4         = NumLeft,
    NumMinus     = 0x4A2DU,
    NumPlus      = 0x4E2BU,

    /* Function keys */
    F1           = 0x3B00U,
    F2           = 0x3C00U,
    F3           = 0x3D00U,
    F4           = 0x3E00U,
    F5           = 0x3F00U,
    F6           = 0x4000U,
    F7           = 0x4100U,
    F8           = 0x4200U,
    F9           = 0x4300U,
    F10          = 0x4400U,

    /* Top-row digits */
    Digit1       = 0x0231U,
    Digit2       = 0x0332U,
    Digit3       = 0x0433U,
    Digit4       = 0x0534U,
    Digit5       = 0x0635U,

    /* Punctuation and symbols */
    Minus        = 0x0C2DU, /* '-' */
    Plus         = 0x0D2BU, /* '+' */
    Equals       = 0x0D3DU, /* '=' */
    Comma        = 0x332CU, /* ',' */
    Less         = 0x333CU, /* '<' */
    Period       = 0x342EU, /* '.' */
    Greater      = 0x343EU, /* '>' */

    /* Original v1.0 oddball/typo BIOS keycodes preserved for exact parity */
    OrigShiftL   = 0x2646U, /* original typo scancode for 'L' (0x26 | 'F') */
    OrigAltMinus = 0x492DU, /* original priority-decrease alternate code */
    OrigAltPlus  = 0x0D3BU, /* original priority-increase alternate code */

    /* Letter hotkeys (uppercase and lowercase BIOS scancode|ascii pairs) */
    UpperA       = 0x1E41U,
    LowerA       = 0x1E61U,
    UpperB       = 0x3042U,
    LowerB       = 0x3062U,
    UpperC       = 0x2E43U,
    LowerC       = 0x2E63U,
    UpperG       = 0x2247U,
    LowerG       = 0x2267U,
    UpperH       = 0x2348U,
    LowerH       = 0x2368U,
    UpperL       = 0x264CU,
    LowerL       = 0x266CU,
    UpperO       = 0x184FU,
    LowerO       = 0x186FU,
    UpperP       = 0x1950U,
    LowerP       = 0x1970U,
    UpperR       = 0x1352U,
    LowerR       = 0x1372U,
    UpperT       = 0x1454U,
    LowerT       = 0x1474U,
    UpperU       = 0x1655U,
    LowerU       = 0x1675U,
    UpperV       = 0x2F56U,
    LowerV       = 0x2F76U,

    /* Ctrl and Alt audio/debug hotkeys */
    CtrlM        = 0x320DU,
    CtrlS        = 0x1F13U,
    AltQ         = 0x1000U,
    AltR         = 0x1300U,
    AltY         = 0x1500U,
    AltP         = 0x1900U,
    AltS         = 0x1F00U,
    AltD         = 0x2000U,
    AltF         = 0x2100U,
    AltG         = 0x2200U,
    AltH         = 0x2300U,
    AltJ         = 0x2400U,
    AltK         = 0x2500U,
    AltL         = 0x2600U,
    AltZ         = 0x2C00U,
    AltC         = 0x2E00U,
    AltB         = 0x3000U,
    AltM         = 0x3200U,

    /* Synthetic mouse-click event codes returned by dialog_poll_input() */
    MouseLeft    = 0xFFFFU,
    MouseRight   = 0xFFFEU
};

constexpr Key to_key(u16 raw) noexcept
{
    return static_cast<Key>(raw);
}

constexpr u16 key_raw(Key k) noexcept
{
    return static_cast<u16>(k);
}

constexpr u8 key_ascii(Key k) noexcept
{
    return static_cast<u8>(static_cast<u16>(k) & 0xFFU);
}

} // namespace stronghold
