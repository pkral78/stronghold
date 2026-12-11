#include <cassert>
#include <cstdio>
#include <cstring>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"
#include "host/plat_host.hpp"
#include "mouse_cursor.hpp"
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

static void init_cursor_test_env(HostVideo &video, HostInput &input, MouseCursor &cursor)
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
        cursor.sprites[s] = s_cursor_spr[s];
        cursor.w[s] = 17;
        cursor.h[s] = 17;
        cursor.hot_x[s] = (s == 0) ? 0 : 8;
        cursor.hot_y[s] = (s == 0) ? 0 : 8;
    }

    fill_pattern(s_expected_bg, 11);
    memcpy(video.screen_fb(), s_expected_bg, kScreenFbSize);
    memset(video.scratch_fb(), 0, kScreenFbSize);
    cursor.save_buf.fill(0U);

    cursor.active = 1;
    cursor.enabled = 1;
    cursor.drawn = 0;
    cursor.busy = 0;
    cursor.dirty = 0;
    cursor.shape = 0;
    cursor.x = 0;
    cursor.y = 0;
    cursor.view_x = 0;
    cursor.view_y = 0;
    cursor.clicked = 0;
    cursor.wait_aborted = 0;
    g_entity_count = 0;
    g_map_overlay_mode = 0;

    g_screen_rect.fb = video.screen_fb();
    g_view_rect.fb = video.screen_fb();
    g_mini_rect.fb = video.screen_fb();

    assert(input.mouse_init());
}

static void test_move_and_hide_restore(HostVideo &video, HostInput &input)
{
    MouseCursor cursor(video, input);
    init_cursor_test_env(video, input, cursor);

    /* Step 1: Move cursor to raw (230, 70) -> screen (115, 70) inside g_view_rect */
    cursor.isr_update(230, 70, 0);
    assert(cursor.drawn == 1);
    assert(cursor.busy == 0);
    assert(cursor.x == 115);
    assert(cursor.y == 70);
    /* Cursor pixels must be visible at (115, 70) */
    assert(video.screen_fb()[70 * SCREEN_W + 115] == 0xFB);

    /* Step 2: Move cursor to raw (241, 86) -> screen (120, 86) inside g_view_rect */
    cursor.isr_update(241, 86, 0);
    assert(cursor.drawn == 1);
    assert(cursor.x == 120);
    assert(cursor.y == 86);
    /* Previous anchor pixel (115, 70) is outside new 17x17 box [120..136, 86..102], must be restored */
    assert(video.screen_fb()[70 * SCREEN_W + 115] == s_expected_bg[70 * SCREEN_W + 115]);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* Step 3: Hide cursor over full screen -> entire framebuffer matches clean background */
    cursor.hide(&g_screen_rect);
    assert(cursor.drawn == 0);
    assert(cursor.busy == 1);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);

    /* Step 4: Show cursor on screen again -> drawn back at (120, 86) */
    cursor.show(&g_screen_rect);
    assert(cursor.drawn == 1);
    assert(cursor.busy == 0);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);
}

static void test_offscreen_copy_rect_sync(HostVideo &video, HostInput &input)
{
    i32 y;
    i32 x;
    MouseCursor cursor(video, input);

    init_cursor_test_env(video, input, cursor);

    /* Draw cursor inside g_view_rect at screen (120, 86) */
    cursor.isr_update(230, 70, 0);
    cursor.isr_update(241, 86, 0);
    assert(cursor.drawn == 1);
    assert(cursor.x == 120 && cursor.y == 86);

    /* Render a brand-new scene pattern into scratch_fb inside g_view_rect */
    fill_pattern(video.scratch_fb(), 99);
    g_view_rect.fb = video.scratch_fb();

    /* Standard Stronghold offscreen sync sequence:
     * hide(offscreen no-op) -> show(patch save_under + composite cursor into scratch)
     * -> copy_rect(scratch -> screen) -> flush
     */
    cursor.hide(&g_view_rect);
    assert(cursor.drawn == 1);
    cursor.show(&g_view_rect);
    gfx_blit_rect(g_view_rect.x1, g_view_rect.y1, g_view_rect.x2, g_view_rect.y2,
                  g_view_rect.fb, video.screen_fb());
    video.present_rect(g_view_rect.x1, g_view_rect.y1, g_view_rect.x2, g_view_rect.y2);
    cursor.flush();
    g_view_rect.fb = video.screen_fb();

    /* Update our expected clean background for g_view_rect */
    for (y = g_view_rect.y1; y <= g_view_rect.y2; y++) {
        for (x = g_view_rect.x1; x <= g_view_rect.x2; x++) {
            s_expected_bg[y * SCREEN_W + x] = (u8)(((x * 3 + y * 7 + 99) % 250) + 1);
        }
    }

    /* Cursor must still appear on top of new view pixels */
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* Move cursor out of g_view_rect; old (120, 86) area must restore NEW background, not old! */
    cursor.isr_update(20, 10, 0);
    assert(cursor.x == 10 && cursor.y == 10);
    cursor.hide(&g_screen_rect);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
}

static void test_poll_mouse_and_bottom_right_clip(HostVideo &video, HostInput &input)
{
    i16 mx = 0;
    i16 my = 0;
    u8 btn;
    MouseCursor cursor(video, input);

    init_cursor_test_env(video, input, cursor);

    /* Synchronous polling via input.set_mouse updates cursor directly */
    input.set_mouse(150, 90, 1);
    btn = cursor.poll(&mx, &my);
    assert(btn == 1);
    assert(mx == 150 && my == 90);
    assert(cursor.x == 150 && cursor.y == 90);
    assert(cursor.drawn == 1);
    assert(video.screen_fb()[90 * SCREEN_W + 150] == 0xFB);

    /* Bottom-right corner clipping (y >= 103 exercises y*320 > 32767, w < 17, h < 17) */
    input.set_mouse(315, 195, 2);
    btn = cursor.poll(&mx, &my);
    assert(btn == 0);
    assert(cursor.wait_aborted == 1);
    assert(mx == 315 && my == 195);
    assert(cursor.drawn == 1);

    /* Hide cursor -> clean background restored with zero OOB/corruption */
    cursor.hide(&g_screen_rect);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
    assert(s_fatal_count == 0);
}

int main(void)
{
    HostVideo video;
    HostInput input;

    init_view_rects(video.screen_fb());
    test_move_and_hide_restore(video, input);
    test_offscreen_copy_rect_sync(video, input);
    test_poll_mouse_and_bottom_right_clip(video, input);
    printf("PASS: test_cursor_sync\n");
    return 0;
}
