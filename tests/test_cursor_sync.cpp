#include <cassert>
#include <cstdio>
#include <cstring>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"
#include "host/plat_host.hpp"
#include "gfx.hpp"
#include "strong.hpp"
#include "globals.hpp"

using namespace stronghold;

/* Minimal stubs for cross-module symbols referenced by mouse_cursor.cpp / render_3d.cpp */
static int s_fatal_count = 0;

namespace stronghold {
void fatal_error(int err)
{
    (void)err;
    s_fatal_count++;
}

void audio_poll(void) {}
u8   hud_can_toggle_view(void) { return 0; }
u16  font_draw_line(const char *text, void *font, i16 max_x, u8 color)
{
    (void)text; (void)font; (void)max_x; (void)color;
    return 0;
}
void sprite_blit(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    (void)sprite; (void)x; (void)y; (void)clip; (void)scale; (void)flip;
}
void sprite_blit_tinted(void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    (void)sprite; (void)x; (void)y; (void)clip; (void)scale; (void)flip;
    (void)color; (void)thresh; (void)seed;
}
void sprite_blit_column(void *sprite, i16 x, i16 y1, u8 s1, i16 y2, u8 s2, RectBuf *clip)
{
    (void)sprite; (void)x; (void)y1; (void)s1; (void)y2; (void)s2; (void)clip;
}
void sprite_blit_slanted(void *sprite, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, char flip)
{
    (void)sprite; (void)x1; (void)y1; (void)s1; (void)x2; (void)y2; (void)s2; (void)clip; (void)flip;
}
void sprite_blit_foliage_line(void *spr1, void *spr2, i16 x1, i16 y1, u8 s1, i16 x2, i16 y2, u8 s2, RectBuf *clip, u8 ratio)
{
    (void)spr1; (void)spr2; (void)x1; (void)y1; (void)s1; (void)x2; (void)y2; (void)s2; (void)clip; (void)ratio;
}
void geom_fill_triangle(i16 x1, i16 y1, i16 x2, i16 y2, i16 x3, i16 y3, u16 color, RectBuf *clip)
{
    (void)x1; (void)y1; (void)x2; (void)y2; (void)x3; (void)y3; (void)color; (void)clip;
}
void geom_draw_line(i16 x1, i16 y1, i16 x2, i16 y2, u8 color, RectBuf *clip)
{
    (void)x1; (void)y1; (void)x2; (void)y2; (void)color; (void)clip;
}
void ent_draw_all(void) {}
void minimap_draw_2d(void) {}
void render2d_draw_overview_map(void) {}
void sim_refresh_bottom_bar(void) {}
void unit_block_ent_col(u16 col2) { (void)col2; }
void unit_clear_entities(void) {}
void *res_alloc(u32 size) { (void)size; return g_scratch_fb; }
void res_free(void *ptr) { (void)ptr; }
char *res_sprintf(char *dst, const char *fmt, ...) { (void)fmt; dst[0] = '\0'; return dst; }
void build_refresh_sprites(void) {}
i16  offscreen_tile_to_map_x(i16 x) { return x; }
} // namespace stronghold

static u8 s_cursor_spr[4][17 * 17];
static u8 s_expected_bg[64000];

static void fill_pattern(u8 *fb, u8 seed)
{
    i32 y;
    i32 x;
    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            /* Strictly non-zero pattern (1..250) matching Stronghold opaque VGA pixels */
            fb[y * SCREEN_W + x] = (u8)(((x * 3 + y * 7 + seed) % 250) + 1);
        }
    }
}

static void init_cursor_test_env(void)
{
    int s;
    int r;
    int c;

    memset(s_cursor_spr, 0, sizeof(s_cursor_spr));
    for (s = 0; s < 4; s++) {
        /* Distinct non-zero cursor cross + border */
        for (r = 0; r < 17; r++) {
            for (c = 0; c < 17; c++) {
                if (r == c || r + c == 16 || (r >= 6 && r <= 10 && c >= 6 && c <= 10)) {
                    s_cursor_spr[s][r * 17 + c] = (u8)(0xFB + s);
                }
            }
        }
        g_cursor_sprites[s] = s_cursor_spr[s];
        g_cursor_w[s] = 17;
        g_cursor_h[s] = 17;
        g_cursor_hot_x[s] = (s == 0) ? 0 : 8;
        g_cursor_hot_y[s] = (s == 0) ? 0 : 8;
    }

    fill_pattern(s_expected_bg, 11);
    memcpy(g_screen_fb, s_expected_bg, kScreenFbSize);
    memset(g_scratch_fb, 0, kScreenFbSize);
    memset(g_cursor_save_buf, 0, sizeof(g_cursor_save_buf));

    g_mouse_active = 1;
    g_cursor_enabled = 1;
    g_cursor_drawn = 0;
    g_cursor_busy = 0;
    g_cursor_dirty = 0;
    g_cursor_shape = 0;
    g_mouse_x = 0;
    g_mouse_y = 0;
    g_mouse_view_x = 0;
    g_mouse_view_y = 0;
    g_mouse_clicked = 0;
    g_entity_count = 0;
    g_map_overlay_mode = 0;

    g_screen_rect.fb = g_screen_fb;
    g_view_rect.fb = g_screen_fb;
    g_mini_rect.fb = g_screen_fb;

    assert(plat_mouse_init());
}

static void test_move_and_hide_restore(void)
{
    init_cursor_test_env();

    /* Step 1: Move cursor to raw (230, 70) -> screen (115, 70) inside g_view_rect */
    mouse_isr_update(230, 70, 0);
    assert(g_cursor_drawn == 1);
    assert(g_cursor_busy == 0);
    assert(g_mouse_x == 115);
    assert(g_mouse_y == 70);
    /* Cursor pixels must be visible at (115, 70) */
    assert(g_screen_fb[70 * SCREEN_W + 115] == 0xFB);

    /* Step 2: Move cursor to raw (241, 86) -> screen (120, 86) inside g_view_rect */
    mouse_isr_update(241, 86, 0);
    assert(g_cursor_drawn == 1);
    assert(g_mouse_x == 120);
    assert(g_mouse_y == 86);
    /* Previous anchor pixel (115, 70) is outside new 17x17 box [120..136, 86..102], must be restored */
    assert(g_screen_fb[70 * SCREEN_W + 115] == s_expected_bg[70 * SCREEN_W + 115]);
    assert(g_screen_fb[86 * SCREEN_W + 120] == 0xFB);

    /* Step 3: Hide cursor over full screen -> entire framebuffer matches clean background */
    cursor_hide(&g_screen_rect);
    assert(g_cursor_drawn == 0);
    assert(g_cursor_busy == 1);
    assert(memcmp(g_screen_fb, s_expected_bg, kScreenFbSize) == 0);

    /* Step 4: Show cursor on screen again -> drawn back at (120, 86) */
    cursor_show(&g_screen_rect);
    assert(g_cursor_drawn == 1);
    assert(g_cursor_busy == 0);
    assert(g_screen_fb[86 * SCREEN_W + 120] == 0xFB);
}

static void test_offscreen_copy_rect_sync(void)
{
    i32 y;
    i32 x;

    init_cursor_test_env();

    /* Draw cursor inside g_view_rect at screen (120, 86) */
    mouse_isr_update(230, 70, 0);
    mouse_isr_update(241, 86, 0);
    assert(g_cursor_drawn == 1);
    assert(g_mouse_x == 120 && g_mouse_y == 86);

    /* Render a brand-new scene pattern into g_scratch_fb inside g_view_rect */
    fill_pattern(g_scratch_fb, 99);
    g_view_rect.fb = g_scratch_fb;

    /* Standard Stronghold offscreen sync sequence:
     * hide(offscreen no-op) -> show(patch save_under + composite cursor into scratch)
     * -> copy_rect(scratch -> screen) -> flush_cursor
     */
    cursor_hide(&g_view_rect);
    assert(g_cursor_drawn == 1);
    cursor_show(&g_view_rect);
    render3d_copy_rect(&g_view_rect);
    cursor_flush();
    g_view_rect.fb = g_screen_fb;

    /* Update our expected clean background for g_view_rect */
    for (y = g_view_rect.y1; y <= g_view_rect.y2; y++) {
        for (x = g_view_rect.x1; x <= g_view_rect.x2; x++) {
            s_expected_bg[y * SCREEN_W + x] = (u8)(((x * 3 + y * 7 + 99) % 250) + 1);
        }
    }

    /* Cursor must still appear on top of new view pixels */
    assert(g_screen_fb[86 * SCREEN_W + 120] == 0xFB);

    /* Move cursor out of g_view_rect; old (120, 86) area must restore NEW background, not old! */
    mouse_isr_update(20, 10, 0);
    assert(g_mouse_x == 10 && g_mouse_y == 10);
    cursor_hide(&g_screen_rect);
    assert(memcmp(g_screen_fb, s_expected_bg, kScreenFbSize) == 0);
}

static void test_poll_mouse_and_bottom_right_clip(HostInput &input)
{
    i16 mx = 0;
    i16 my = 0;
    u8 btn;

    init_cursor_test_env();

    /* Synchronous polling via input.set_mouse updates cursor directly */
    input.set_mouse(150, 90, 1);
    btn = cursor_poll(&mx, &my);
    assert(btn == 1);
    assert(mx == 150 && my == 90);
    assert(g_mouse_x == 150 && g_mouse_y == 90);
    assert(g_cursor_drawn == 1);
    assert(g_screen_fb[90 * SCREEN_W + 150] == 0xFB);

    /* Bottom-right corner clipping (y >= 103 exercises y*320 > 32767, w < 17, h < 17) */
    input.set_mouse(315, 195, 2);
    btn = cursor_poll(&mx, &my);
    assert(btn == 0);
    assert(g_wait_aborted == 1);
    assert(mx == 315 && my == 195);
    assert(g_cursor_drawn == 1);

    /* Hide cursor -> clean background restored with zero OOB/corruption */
    cursor_hide(&g_screen_rect);
    assert(memcmp(g_screen_fb, s_expected_bg, kScreenFbSize) == 0);
    assert(s_fatal_count == 0);
}

int main(void)
{
    HostVideo video;
    HostInput input;
    HostFileSystem fs;
    NullAudio audio;
    Platform plat{ video, input, fs, audio };
    ScopedPlatformBridge bridge(plat);

    init_view_rects(video.screen_fb());
    test_move_and_hide_restore();
    test_offscreen_copy_rect_sync();
    test_poll_mouse_and_bottom_right_clip(input);
    printf("PASS: test_cursor_sync\n");
    return 0;
}
