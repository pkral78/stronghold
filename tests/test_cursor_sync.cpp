#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <type_traits>
#include <vector>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_input.hpp"
#include "host/plat_host.hpp"
#include "mouse_cursor.hpp"
#include "battle_scene.hpp"
#include "hud_state.hpp"
#include "gfx.hpp"

using namespace stronghold;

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

static void init_cursor_test_env(HostVideo &video, HostInput &input, HudState &hud, MouseCursor &cursor)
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
    hud.map_overlay_mode = 0;
    hud.init_view_rects(video);

    assert(input.mouse_init());
}

static void test_move_and_hide_restore(HostVideo &video, HostInput &input)
{
    HudState hud;
    MouseCursor cursor(video, input, nullptr, nullptr, &hud);
    init_cursor_test_env(video, input, hud, cursor);

    /* Step 1: Move cursor to raw (230, 70) -> screen (115, 70) inside hud.view_rect */
    cursor.isr_update(230, 70, 0);
    assert(cursor.drawn == 1);
    assert(cursor.busy == 0);
    assert(cursor.x == 115);
    assert(cursor.y == 70);
    /* Cursor pixels must be visible at (115, 70) */
    assert(video.screen_fb()[70 * SCREEN_W + 115] == 0xFB);

    /* Step 2: Move cursor to raw (241, 86) -> screen (120, 86) inside hud.view_rect */
    cursor.isr_update(241, 86, 0);
    assert(cursor.drawn == 1);
    assert(cursor.x == 120);
    assert(cursor.y == 86);
    /* Previous anchor pixel (115, 70) is outside new 17x17 box [120..136, 86..102], must be restored */
    assert(video.screen_fb()[70 * SCREEN_W + 115] == s_expected_bg[70 * SCREEN_W + 115]);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* Step 3: Hide cursor over full screen -> entire framebuffer matches clean background */
    cursor.hide(&hud.screen_rect);
    assert(cursor.drawn == 0);
    assert(cursor.busy == 1);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);

    /* Step 4: Show cursor on screen again -> drawn back at (120, 86) */
    cursor.show(&hud.screen_rect);
    assert(cursor.drawn == 1);
    assert(cursor.busy == 0);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);
}

static void test_offscreen_copy_rect_sync(HostVideo &video, HostInput &input)
{
    i32 y;
    i32 x;
    HudState hud;
    MouseCursor cursor(video, input, nullptr, nullptr, &hud);

    init_cursor_test_env(video, input, hud, cursor);

    /* Draw cursor inside hud.view_rect at screen (120, 86) */
    cursor.isr_update(230, 70, 0);
    cursor.isr_update(241, 86, 0);
    assert(cursor.drawn == 1);
    assert(cursor.x == 120 && cursor.y == 86);

    /* Render a brand-new scene pattern into scratch_fb inside hud.view_rect */
    fill_pattern(video.scratch_fb(), 99);
    hud.view_rect.fb = video.scratch_fb();

    /* Standard Stronghold offscreen sync sequence:
     * hide(offscreen no-op) -> show(patch save_under + composite cursor into scratch)
     * -> copy_rect(scratch -> screen) -> flush
     */
    cursor.hide(&hud.view_rect);
    assert(cursor.drawn == 1);
    cursor.show(&hud.view_rect);
    gfx_blit_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2,
                  hud.view_rect.fb, video.screen_fb());
    video.present_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2);
    cursor.flush();
    hud.view_rect.fb = video.screen_fb();

    /* Update our expected clean background for hud.view_rect */
    for (y = hud.view_rect.y1; y <= hud.view_rect.y2; y++) {
        for (x = hud.view_rect.x1; x <= hud.view_rect.x2; x++) {
            s_expected_bg[y * SCREEN_W + x] = (u8)(((x * 3 + y * 7 + 99) % 250) + 1);
        }
    }

    /* Cursor must still appear on top of new view pixels */
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* Move cursor out of hud.view_rect; old (120, 86) area must restore NEW background, not old! */
    cursor.isr_update(20, 10, 0);
    assert(cursor.x == 10 && cursor.y == 10);
    cursor.hide(&hud.screen_rect);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
}

static void test_poll_mouse_and_bottom_right_clip(HostVideo &video, HostInput &input)
{
    i16 mx = 0;
    i16 my = 0;
    u8 btn;
    HudState hud;
    MouseCursor cursor(video, input, nullptr, nullptr, &hud);

    init_cursor_test_env(video, input, hud, cursor);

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
    cursor.hide(&hud.screen_rect);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
}

static void test_hit_entity_and_cursor_select(HostVideo &video, HostInput &input)
{
    BattleScene battle;
    HudState hud;
    AnimSpec spec{};
    spec.slot       = 0U;
    spec.num_frames = 1U;
    spec.half_width = 10;
    spec.anchor_y   = 20;
    UnitDef udef{};
    udef.anim_count = 1U;
    udef.anims      = &spec;

    battle.entity_count = 1U;
    battle.entities[0].unit_def  = &udef;
    battle.entities[0].frame_idx = 0U;
    battle.entities[0].screen_x  = 112; /* view-relative x = 100, range [90..110] */
    battle.entities[0].screen_y  = 87;  /* view-relative y = 80, range [60..80] */

    MouseCursor cursor(video, input, nullptr, &battle, &hud);
    cursor.enabled = 1U;

    assert(cursor.hit_entity(100, 70) == 0);
    assert(cursor.hit_entity(89, 70) == -1);
    assert(cursor.hit_entity(100, 59) == -1);

    cursor.view_x = 112U;
    cursor.view_y = 77U;
    assert(cursor.select_cursor() == 2U); /* entity inspect cursor */

    hud.map_overlay_mode = 1U;
    assert(cursor.select_cursor() == 3U); /* 2D map cursor */
}

static void test_scoped_cursor_hide(HostVideo &video, HostInput &input)
{
    static_assert(!std::is_copy_constructible_v<ScopedCursorHide>,
                  "ScopedCursorHide must be non-copyable");
    static_assert(!std::is_copy_assignable_v<ScopedCursorHide>,
                  "ScopedCursorHide must be non-copyable");
    static_assert(!std::is_move_constructible_v<ScopedCursorHide>,
                  "ScopedCursorHide must be non-movable");
    static_assert(!std::is_move_assignable_v<ScopedCursorHide>,
                  "ScopedCursorHide must be non-movable");

    HudState hud;
    MouseCursor cursor(video, input, nullptr, nullptr, &hud);
    init_cursor_test_env(video, input, hud, cursor);

    /* Position and draw cursor on screen at (120, 86) */
    cursor.isr_update(241, 86, 0);
    assert(cursor.drawn == 1U);
    assert(cursor.busy == 0U);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* 1. Normal scope: hides on entry, restores & presents on normal exit */
    const u32 before_normal = video.present_count();
    {
        ScopedCursorHide guard(cursor, hud.screen_rect);
        assert(cursor.busy == 1U);
        assert(cursor.drawn == 0U);
        assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
    }
    assert(cursor.busy == 0U);
    assert(cursor.drawn == 1U);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);
    assert(video.present_count() > before_normal);

    /* 2. Nested scope when already busy: no double-hide and no premature show */
    {
        ScopedCursorHide outer(cursor, hud.screen_rect);
        assert(cursor.busy == 1U);
        assert(cursor.drawn == 0U);
        const u32 before_inner = video.present_count();
        {
            ScopedCursorHide inner(cursor, hud.screen_rect);
            assert(cursor.busy == 1U);
            assert(cursor.drawn == 0U);
        }
        assert(cursor.busy == 1U);
        assert(cursor.drawn == 0U);
        assert(video.present_count() == before_inner);
        assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
    }
    assert(cursor.busy == 0U);
    assert(cursor.drawn == 1U);
    assert(video.screen_fb()[86 * SCREEN_W + 120] == 0xFB);

    /* 3. Exception unwind (throw GameExit{1}): restores busy == 0 WITHOUT drawing or calling present() */
    bool caught = false;
    u32 before_unwind = 0U;
    try {
        ScopedCursorHide guard(cursor, hud.screen_rect);
        assert(cursor.busy == 1U);
        assert(cursor.drawn == 0U);
        assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
        video.set_mode(0x03);
        before_unwind = video.present_count();
        throw GameExit{ 1 };
    } catch (const GameExit &e) {
        caught = (e.err_code == 1);
    }
    assert(caught);
    assert(cursor.busy == 0U);
    assert(cursor.drawn == 0U);
    assert(video.present_count() == before_unwind);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
}

static void init_rgba_cursor_palette(HostVideo &video, u8 r_fb, u8 g_fb, u8 b_fb)
{
    std::array<u8, 768> pal{};
    auto set_c = [&](u8 idx, u8 r6, u8 g6, u8 b6) {
        pal[static_cast<size_t>(idx) * 3U + 0U] = r6;
        pal[static_cast<size_t>(idx) * 3U + 1U] = g6;
        pal[static_cast<size_t>(idx) * 3U + 2U] = b6;
    };
    for (int i = 1; i < 256; i++) {
        set_c(static_cast<u8>(i), 4U, 8U, 12U);
    }
    set_c(0xFBU, r_fb, g_fb, b_fb);
    set_c(0xFCU, 63U, 63U, 0U);
    set_c(0xFDU, 0U, 63U, 63U);
    set_c(0xFEU, 63U, 0U, 63U);
    video.set_palette(pal.data());
}

static void test_rgba_overlay_cursor_sync(HostVideo &video, HostInput &input)
{
    video.set_mode(0x13U);
    video.set_truecolor_enabled(true);
    assert(video.supports_truecolor());
    init_rgba_cursor_palette(video, 63U, 0U, 0U);

    HudState hud;
    MouseCursor cursor(video, input, nullptr, nullptr, &hud);
    init_cursor_test_env(video, input, hud, cursor);
    for (size_t s = 0U; s < MouseCursor::kSpriteCount; s++) {
        cursor.set_sprite_copy(s, s_cursor_spr[s]);
    }

    /* Activate truecolor viewport over [12, 7]..[222, 150] with distinct green color */
    constexpr u32 kTcGreen = 0x0018A030U;
    for (i16 y = hud.view_rect.y1; y <= hud.view_rect.y2; y++) {
        for (i16 x = hud.view_rect.x1; x <= hud.view_rect.x2; x++) {
            const size_t off = static_cast<size_t>(y) * SCREEN_W + static_cast<size_t>(x);
            s_expected_bg[off] = kTrueColorSentinel;
            video.screen_fb()[off] = kTrueColorSentinel;
            video.truecolor_back_fb()[off] = kTcGreen;
        }
    }
    video.commit_truecolor_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2);
    video.set_truecolor_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2, true);

    /* 1. Draw cursor inside truecolor viewport at (115, 70): screen_fb stays pristine! */
    cursor.isr_update(230, 70, 0);
    assert(cursor.drawn == 1U);
    assert(cursor.busy == 0U);
    assert(cursor.x == 115 && cursor.y == 70);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);

    video.present();
    /* Cross at (0,0) = (115,70) has sprite 0xFB (bright red); (1,0) is transparent (kTcGreen);
     * (1,1) has sprite 0xFB too, and (2,1) gets 1px drop shadow from (1,0)? Wait: (1,0) is 0, (1,1)
     * casts shadow on (2,2); (0,0) casts on (1,1) [occupied], (0,0) row0/col0 also (8,8)->(9,9), etc.
     * In s_cursor_spr[0], (1,1) is opaque and (2,1)=0 is NOT (x+1,y+1); (6,6) is opaque -> (7,7) is opaque,
     * (6,10) is opaque -> (7,11) is 0 -> gets alpha-110 shadow! */
    assert(video.rgb32_fb()[70 * SCREEN_W + 115] == 0x00FF0000U);
    assert(video.rgb32_fb()[70 * SCREEN_W + 116] == kTcGreen);
    const u32 shadow_px = video.rgb32_fb()[(70 + 11) * SCREEN_W + (115 + 7)];
    assert(shadow_px != kTcGreen && shadow_px < kTcGreen);

    /* 2. Move cursor to (120, 86): old position restored cleanly without touching screen_fb */
    cursor.isr_update(241, 86, 0);
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
    video.present();
    assert(video.rgb32_fb()[70 * SCREEN_W + 115] == kTcGreen);
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x00FF0000U);

    /* 3. hide() & show() over view_rect and offscreen scratch_fb */
    cursor.hide(&hud.view_rect);
    assert(cursor.drawn == 0U);
    assert(cursor.busy == 1U);
    video.present();
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == kTcGreen);

    cursor.show(&hud.view_rect);
    assert(cursor.drawn == 1U);
    assert(cursor.busy == 0U);
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x00FF0000U);

    /* Offscreen show(&scratch) must NOT scribble cursor pixels into scratch_fb or screen_fb */
    fill_pattern(video.scratch_fb(), 77);
    std::vector<u8> clean_scratch(video.scratch_fb(), video.scratch_fb() + kScreenFbSize);
    hud.view_rect.fb = video.scratch_fb();
    cursor.hide(&hud.view_rect);
    assert(cursor.drawn == 1U);
    cursor.show(&hud.view_rect);
    assert(cursor.busy == 1U);
    assert(memcmp(video.scratch_fb(), clean_scratch.data(), kScreenFbSize) == 0);
    gfx_blit_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2,
                  hud.view_rect.fb, video.screen_fb());
    video.present_rect(hud.view_rect.x1, hud.view_rect.y1, hud.view_rect.x2, hud.view_rect.y2);
    cursor.flush();
    hud.view_rect.fb = video.screen_fb();
    /* Update s_expected_bg with scratch rect pixels and confirm screen_fb stays clean */
    for (i16 y = hud.view_rect.y1; y <= hud.view_rect.y2; y++) {
        memcpy(s_expected_bg + y * SCREEN_W + hud.view_rect.x1,
               clean_scratch.data() + y * SCREEN_W + hud.view_rect.x1,
               static_cast<size_t>(hud.view_rect.x2 - hud.view_rect.x1 + 1));
    }
    assert(memcmp(video.screen_fb(), s_expected_bg, kScreenFbSize) == 0);
    /* Re-verify cursor is rendered on top of the updated view */
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x00FF0000U);

    /* 4. Palette update lazily refreshes non-TGA RGBA cursor sprites */
    init_rgba_cursor_palette(video, 0U, 0U, 63U); /* 0xFB becomes pure blue */
    cursor.isr_update(241, 86, 0);
    video.present();
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x000000FFU);

    /* 5. ScopedCursorHide & reset_drawn() work seamlessly in truecolor overlay mode */
    {
        ScopedCursorHide guard(cursor, hud.screen_rect);
        assert(cursor.drawn == 0U && cursor.busy == 1U);
        video.present();
        assert(video.rgb32_fb()[86 * SCREEN_W + 120] != 0x000000FFU);
    }
    assert(cursor.drawn == 1U && cursor.busy == 0U);
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x000000FFU);

    /* 5b. Temporary fade-to-black palette during season change must NOT bake black into fallback cursor */
    {
        std::array<u8, 768> zero_pal{};
        video.set_palette(zero_pal.data());
        video.set_fade_scale(0U);
        cursor.show(&hud.screen_rect);
        video.set_fade_scale(255U);
        video.present();
        assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x000000FFU);
        init_rgba_cursor_palette(video, 0U, 0U, 63U);
    }

    cursor.reset_drawn();
    assert(cursor.drawn == 0U);
    video.present();
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] != 0x000000FFU);

    /* 6. Optional CURSOR0.TGA override takes precedence over paletted cursor and ignores palette changes */
    const std::string tga_dir = "/tmp/stronghold_cursor_tga_test";
    std::filesystem::create_directories(tga_dir);
    HostFileSystem fs;
    fs.set_root(tga_dir.c_str());

    std::vector<u8> tga(18U + 4U, 0U);
    tga[2]  = 2U;    /* uncompressed BGRA */
    tga[12] = 1U;    /* width = 1 */
    tga[14] = 1U;    /* height = 1 */
    tga[16] = 32U;   /* bpp = 32 */
    tga[17] = 0x28U; /* top-down + alpha */
    tga[18] = 0x34U; /* B */
    tga[19] = 0xABU; /* G */
    tga[20] = 0x12U; /* R */
    tga[21] = 0xFFU; /* A */
    const int fd = fs.open_write("CURSOR0.TGA");
    assert(fd >= 0);
    assert(fs.write(fd, tga.data(), static_cast<u32>(tga.size())) == static_cast<i32>(tga.size()));
    fs.close(fd);

    cursor.load_rgba_overrides(fs);
    cursor.show(&hud.screen_rect);
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x0012AB34U);
    init_rgba_cursor_palette(video, 63U, 63U, 63U);
    cursor.isr_update(241, 86, 0);
    video.present();
    assert(video.rgb32_fb()[86 * SCREEN_W + 120] == 0x0012AB34U);

    std::filesystem::remove_all(tga_dir);
}

int main(void)
{
    HostVideo video;
    HostInput input;

    video.set_truecolor_enabled(false);
    test_move_and_hide_restore(video, input);
    test_offscreen_copy_rect_sync(video, input);
    test_poll_mouse_and_bottom_right_clip(video, input);
    test_hit_entity_and_cursor_select(video, input);
    test_scoped_cursor_hide(video, input);

    test_rgba_overlay_cursor_sync(video, input);
    printf("PASS: test_cursor_sync\n");
    return 0;
}
