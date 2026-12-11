#ifndef STRONG_KEYS_H
#define STRONG_KEYS_H

/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * BIOS INT 16h keycodes ((scancode << 8) | ascii) and synthetic dialog events.
 */

/* Control and navigation keys */
#define KEY_ESC              0x011BU
#define KEY_BACKSPACE        0x0E08U
#define KEY_TAB              0x0F09U
#define KEY_SHIFT_TAB        0x0F00U
#define KEY_ENTER            0x1C0DU
#define KEY_SPACE            0x3920U
#define KEY_HOME             0x4700U
#define KEY_UP               0x4800U
#define KEY_PGUP             0x4900U
#define KEY_LEFT             0x4B00U
#define KEY_RIGHT            0x4D00U
#define KEY_END              0x4F00U
#define KEY_DOWN             0x5000U
#define KEY_PGDN             0x5100U

/* Numpad navigation and digit keys (NumLock active) */
#define KEY_NUM_END          0x4F31U /* Numpad 1 / End */
#define KEY_NUM_DOWN         0x5032U /* Numpad 2 / Down */
#define KEY_NUM_PGDN         0x5133U /* Numpad 3 / PgDn */
#define KEY_NUM_LEFT         0x4B34U /* Numpad 4 / Left */
#define KEY_NUM_5            0x4C35U /* Numpad 5 */
#define KEY_NUM_RIGHT        0x4D36U /* Numpad 6 / Right */
#define KEY_NUM_HOME         0x4737U /* Numpad 7 / Home */
#define KEY_NUM_UP           0x4838U /* Numpad 8 / Up */
#define KEY_NUM_PGUP         0x4939U /* Numpad 9 / PgUp */
#define KEY_NUM_1            KEY_NUM_END
#define KEY_NUM_2            KEY_NUM_DOWN
#define KEY_NUM_3            KEY_NUM_PGDN
#define KEY_NUM_4            KEY_NUM_LEFT
#define KEY_NUM_MINUS        0x4A2DU
#define KEY_NUM_PLUS         0x4E2BU

/* Function keys */
#define KEY_F1               0x3B00U
#define KEY_F2               0x3C00U
#define KEY_F3               0x3D00U
#define KEY_F4               0x3E00U
#define KEY_F5               0x3F00U
#define KEY_F6               0x4000U
#define KEY_F7               0x4100U
#define KEY_F8               0x4200U
#define KEY_F9               0x4300U
#define KEY_F10              0x4400U

/* Top-row digits */
#define KEY_1                0x0231U
#define KEY_2                0x0332U
#define KEY_3                0x0433U
#define KEY_4                0x0534U
#define KEY_5                0x0635U

/* Punctuation and symbols */
#define KEY_MINUS            0x0C2DU /* '-' */
#define KEY_PLUS             0x0D2BU /* '+' */
#define KEY_EQUALS           0x0D3DU /* '=' */
#define KEY_COMMA            0x332CU /* ',' */
#define KEY_LESS             0x333CU /* '<' */
#define KEY_PERIOD           0x342EU /* '.' */
#define KEY_GREATER          0x343EU /* '>' */

/* Original v1.0 oddball/typo BIOS keycodes preserved for exact parity */
#define KEY_ORIG_SHIFT_L     0x2646U /* original typo scancode for 'L' (0x26 | 'F') */
#define KEY_ORIG_ALT_MINUS   0x492DU /* original priority-decrease alternate code */
#define KEY_ORIG_ALT_PLUS    0x0D3BU /* original priority-increase alternate code */

/* Letter hotkeys (uppercase and lowercase BIOS scancode|ascii pairs) */
#define KEY_UPPER_A          0x1E41U
#define KEY_LOWER_A          0x1E61U
#define KEY_UPPER_B          0x3042U
#define KEY_LOWER_B          0x3062U
#define KEY_UPPER_C          0x2E43U
#define KEY_LOWER_C          0x2E63U
#define KEY_UPPER_G          0x2247U
#define KEY_LOWER_G          0x2267U
#define KEY_UPPER_H          0x2348U
#define KEY_LOWER_H          0x2368U
#define KEY_UPPER_L          0x264CU
#define KEY_LOWER_L          0x266CU
#define KEY_UPPER_O          0x184FU
#define KEY_LOWER_O          0x186FU
#define KEY_UPPER_P          0x1950U
#define KEY_LOWER_P          0x1970U
#define KEY_UPPER_R          0x1352U
#define KEY_LOWER_R          0x1372U
#define KEY_UPPER_T          0x1454U
#define KEY_LOWER_T          0x1474U
#define KEY_UPPER_U          0x1655U
#define KEY_LOWER_U          0x1675U
#define KEY_UPPER_V          0x2F56U
#define KEY_LOWER_V          0x2F76U

/* Ctrl and Alt audio/debug hotkeys */
#define KEY_CTRL_M           0x320DU
#define KEY_CTRL_S           0x1F13U
#define KEY_ALT_Q            0x1000U
#define KEY_ALT_R            0x1300U
#define KEY_ALT_Y            0x1500U
#define KEY_ALT_P            0x1900U
#define KEY_ALT_S            0x1F00U
#define KEY_ALT_D            0x2000U
#define KEY_ALT_F            0x2100U
#define KEY_ALT_G            0x2200U
#define KEY_ALT_H            0x2300U
#define KEY_ALT_J            0x2400U
#define KEY_ALT_K            0x2500U
#define KEY_ALT_L            0x2600U
#define KEY_ALT_Z            0x2C00U
#define KEY_ALT_C            0x2E00U
#define KEY_ALT_B            0x3000U
#define KEY_ALT_M            0x3200U

/* Synthetic mouse-click event codes returned by dialog_poll_input() */
#define KEY_MOUSE_LEFT       0xFFFFU
#define KEY_MOUSE_RIGHT      0xFFFEU

#endif /* STRONG_KEYS_H */
