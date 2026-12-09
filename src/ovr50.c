#include <string.h>
#include "globals.h"

void far ovr50_print_help(char *text)
{
    word n;

    g_text_x = 19;
    g_text_y = 12;
    while (g_text_y + 9 <= 199) {
        n = ovr02_draw_line(text, g_font, 215, 237);
        if (strlen(text) <= n) {
            break;
        }
        text += n;
        g_text_x = 19;
        g_text_y += 11;
    }
}

void far ovr50_show_page(byte page)
{
    char *text;
    void far *raw;
    int len;

    raw = ovr17_load_res(g_help_entries[page]);
    len = g_help_entries[page]->size;
    text = (char *)raw;
    if (len) {
        text[len - 1] = 0;
        ovr50_print_help(text);
    }
}

void far ovr50_help_menu(void)
{
    byte choice;
    byte done;
    byte page;
    char *items[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    page = 0;
    do {
        ovr21_enter_card_mode();
        ovr50_show_page(page);
        choice = ovr28_run_menu(items, 9, NULL, 0);
        if (choice == 9 || !choice) {
            done = 1;
        } else {
            done = 0;
            page = choice - 1;
        }
    } while (!done);
}
