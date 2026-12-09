#include <string.h>

typedef unsigned char byte;

typedef struct {
    byte flag;
    unsigned long offset;
    int size;
} DatEntry;

extern unsigned far g_text_x;
extern unsigned far g_text_y;
extern void far * far g_font;
extern DatEntry far * far g_help_entries[];

extern unsigned far ovr02_draw_line(char *text, void far *font, int w, int color);
extern void far * far ovr17_load_res(DatEntry far *entry);
extern void far ovr21_clear_help(void);
extern byte far ovr28_run_menu(void *items, int count, int a, int b, int c);

void ovr50_print_help(char *text)
{
    unsigned n;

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

void ovr50_show_page(byte page)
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

void ovr50_help_menu(void)
{
    byte choice;
    byte done;
    byte page;
    char *items[9] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    page = 0;
    do {
        ovr21_clear_help();
        ovr50_show_page(page);
        choice = ovr28_run_menu(items, 9, 0, 0, 0);
        if (choice == 9 || !choice) {
            done = 1;
        } else {
            done = 0;
            page = choice - 1;
        }
    } while (!done);
}
