/*
 * OVR_50: In-game help / manual viewer
 */
#include <string.h>
#include "globals.h"

void ovr50_print_help(char *text)
{
    u16 n;

    g_vga_fb = g_screen_fb;
    g_text_x = 19;
    g_text_y = 12;
    while (g_text_y + 9U <= 199U) {
        n = ovr02_draw_line(text, g_font, 215, 237);
        if (strlen(text) <= (size_t)n) {
            break;
        }
        text += n;
        g_text_x = 19;
        g_text_y = (u16)(g_text_y + 11U);
    }
    plat_video_present();
}

void ovr50_show_page(u8 page)
{
    char *text;
    void *raw;
    u32 len;

    raw = ovr17_load_res(g_help_entries[page]);
    len = g_help_entries[page]->size;
    text = (char *)raw;
    if (len != 0U) {
        text[len - 1U] = '\0';
        ovr50_print_help(text);
    }
}

void ovr50_help_menu(void)
{
    u8 choice;
    u8 done;
    u8 page;
    char *items[9] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

    page = 0;
    do {
        ovr21_enter_card_mode();
        ovr50_show_page(page);
        choice = ovr28_run_menu(items, 9, NULL, 0);
        if (choice == 9 || choice == 0) {
            done = 1;
        } else {
            done = 0;
            page = (u8)(choice - 1);
        }
    } while (!done);
}
