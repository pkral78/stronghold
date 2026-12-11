#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "types.hpp"
#include "plat_video.hpp"
#include "plat_fs.hpp"
#include "host/plat_host.hpp"
#include "gfx.hpp"
#include "strong.hpp"
#include "globals.hpp"

using namespace stronghold;

STATIC_ASSERT(sizeof(SoundHdr) == 13, "SoundHdr must be 13 bytes");
STATIC_ASSERT(sizeof(Unit) == 55, "Unit must be 55 bytes");
STATIC_ASSERT(sizeof(Region) == 174, "Region must be 174 bytes");
STATIC_ASSERT(sizeof(TileDef) == 9, "TileDef must be 9 bytes");
STATIC_ASSERT(sizeof(BuildQueueEntry) == 18, "BuildQueueEntry must be 18 bytes");
STATIC_ASSERT(sizeof(TileOrderRec) == 19, "TileOrderRec must be 19 bytes");

STATIC_ASSERT(offsetof(Unit, xp) == 0x10 &&
              offsetof(Unit, region_idx) == 0x1A &&
              offsetof(Unit, path_steps) == 0x1B &&
              offsetof(Unit, path_idx) == 0x2F &&
              offsetof(Unit, order_flags) == 0x33 &&
              offsetof(Unit, path_fail_day) == 0x34 &&
              offsetof(Unit, equip_packed) == 0x36,
              "Unit layout mismatch");
STATIC_ASSERT(offsetof(Region, abilities) == 0x29 &&
              offsetof(Region, xp) == 0x35 &&
              offsetof(Region, side) == 0x3F &&
              offsetof(Region, gold) == 0x56 &&
              offsetof(Region, food_stored) == 0x60 &&
              offsetof(Region, granary_cap) == 0x7E &&
              offsetof(Region, vault_cap) == 0x8A &&
              offsetof(Region, build_tier_cap) == 0x9A &&
              offsetof(Region, thief_count) == 0xAD,
              "Region layout mismatch");
STATIC_ASSERT(offsetof(TileDef, x) == 4 &&
              offsetof(TileDef, y) == 6 &&
              offsetof(TileDef, mine_timer) == 8,
              "TileDef layout mismatch");
STATIC_ASSERT(offsetof(BuildQueueEntry, width_tiles) == 0x07 &&
              offsetof(BuildQueueEntry, work_rem) == 0x0B &&
              offsetof(BuildQueueEntry, work_total) == 0x0C &&
              offsetof(BuildQueueEntry, flags) == 0x0D &&
              offsetof(BuildQueueEntry, last_work_day) == 0x0F &&
              offsetof(BuildQueueEntry, frame) == 0x11,
              "BuildQueueEntry layout mismatch");

static int s_fatal_count = 0;
static int s_last_fatal_err = 0;

namespace stronghold {
void fatal_error(int err)
{
    s_fatal_count++;
    s_last_fatal_err = err;
}
} // namespace stronghold

static void test_struct_layouts_and_globals(void)
{
    DisplayEntity *ent;

    assert(g_vga_fb == g_screen_fb);
    assert(g_combat_msg_fb == g_screen_fb);
    assert(g_view_rect.fb == g_screen_fb);
    assert(g_screen_rect.fb == g_screen_fb);
    assert(g_mini_rect.fb == g_screen_fb);
    assert(g_msg_rect.fb == g_screen_fb);
    assert(g_side_panel_rect.fb == g_screen_fb);

    assert(sizeof(g_unit_rt) / sizeof(g_unit_rt[0]) == 42U);
    assert(sizeof(g_entities) / sizeof(g_entities[0]) == 24U);
    assert(sizeof(g_bldg_defs) / sizeof(g_bldg_defs[0]) == 248U);
    assert(sizeof(g_unit_defs) / sizeof(g_unit_defs[0]) == 42U);
    assert(sizeof(g_spells) / sizeof(g_spells[0]) == 15U);

    ent = &g_entities[0];
    memset(ent, 0, sizeof(*ent));
    ent->x = 123;
    ent->y = 45;
    ent->dx = -1;
    ent->dy = 1;
    ent->frame_num = 3;
    ent->frame_idx = 2;
    ent->anim_tbl = NULL;
    ent->unit = NULL;
    ent->unit_def = &g_unit_defs[0];
    ent->screen_x = 100;
    ent->screen_y = 80;
    ent->status_flags = 0x0040U;
    ent->fx_id = 12;
    assert(ent->x == 123 && ent->y == 45);
    assert(ent->dx == -1 && ent->dy == 1);
    assert(ent->unit_def == &g_unit_defs[0]);
    assert(ent->screen_x == 100 && ent->screen_y == 80);
    memset(ent, 0, sizeof(*ent));
}

static void test_dat_load_and_resources(HostFileSystem &fs)
{
    u32 count;
    u32 i;
    u32 pcm_count = 0;
    u32 xmi_count = 0;
    const u8 *cur0;
    i16 w;
    i16 h;
    u8 *copy;
    int fh;
    u8 hdr4[4];
    u32 dir_off_read;
    u32 shortfall;

    fs.set_root("original");
    res_init_files();
    assert(s_fatal_count == 0);
    assert(g_dat_image != NULL);
    assert(g_dat_image_size == 5259205UL);
    assert(g_file_sizes[0] == g_dat_image_size);

    count = res_load_dat_directory();
    assert(s_fatal_count == 0);
    assert(count == 3451U);
    assert(g_dat_entry_count == 3451U);
    assert(g_dat_entries != NULL);
    assert(g_dat_write_pos == 5186734UL);
    assert(g_dat_cursor == g_dat_entries);
    assert(g_dat_count == 0U);

    /* Cursor sprite #0 checks: type == 1, w == 11, h == 16 */
    cur0 = (const u8 *)res_load(&g_dat_entries[0]);
    assert(cur0 != NULL);
    assert(cur0 == g_dat_image + g_dat_entries[0].offset);
    assert(cur0[0] == 1U);
    w = (i16)((u16)cur0[5] | ((u16)cur0[6] << 8));
    h = (i16)((u16)cur0[7] | ((u16)cur0[8] << 8));
    assert(w == 11);
    assert(h == 16);

    /* Freeing an interior g_dat_image pointer returned by res_load must be a safe no-op */
    res_free((void *)cur0);
    assert(cur0[0] == 1U);

    /* Reallocating an interior g_dat_image pointer must preserve existing bytes and be heap-freeable */
    copy = (u8 *)res_realloc((void *)cur0, g_dat_entries[0].size + 32U);
    assert(copy != NULL);
    assert(copy != cur0);
    assert(memcmp(copy, cur0, g_dat_entries[0].size) == 0);
    res_free(copy);

    /* Copy loader allocates independent heap block */
    copy = (u8 *)res_load_copy(&g_dat_entries[0]);
    assert(copy != NULL);
    assert(copy != cur0);
    assert(memcmp(copy, cur0, g_dat_entries[0].size) == 0);
    res_free(copy);

    /* Sound entry count check across STRONG.DAT: 95 PCM + 43 XMI = 138 */
    for (i = 0; i < count; i++) {
        if (g_dat_entries[i].size >= (u32)sizeof(SoundHdr)) {
            const SoundHdr *hdr = (const SoundHdr *)res_load(&g_dat_entries[i]);
            assert(hdr != NULL);
            if (hdr->type == 3U &&
                (u32)hdr->sndlen + (u32)sizeof(SoundHdr) == g_dat_entries[i].size) {
                if (hdr->frequency != 0U) {
                    pcm_count++;
                } else {
                    xmi_count++;
                }
            }
        }
    }
    assert(pcm_count == 95U);
    assert(xmi_count == 43U);

    /* Sequential DatEntry animation frame lookup */
    assert(res_get_frame(&g_dat_entries[0], 0U) == (void *)cur0);
    assert(res_get_frame(&g_dat_entries[971], 1U) == res_load(&g_dat_entries[972]));

    /* File table access for file_id 0 backed by g_dat_image */
    assert(res_get_file_size(0) == g_dat_image_size);
    fh = res_open_file(0);
    assert(fh == 0);
    assert(res_tell_file(fh) == 0U);
    shortfall = res_read_file(fh, hdr4, 4U);
    assert(shortfall == 0U);
    dir_off_read = (u32)hdr4[0] | ((u32)hdr4[1] << 8) |
                   ((u32)hdr4[2] << 16) | ((u32)hdr4[3] << 24);
    assert(dir_off_read == g_dat_write_pos);
    assert(res_tell_file(fh) == 4U);
    res_seek_file(fh, g_dat_image_size - 2U);
    assert(res_tell_file(fh) == g_dat_image_size - 2U);
    assert(res_read_file(fh, hdr4, 4U) == 2U);
    assert(res_tell_file(fh) == g_dat_image_size);
    res_close_file(fh);
}

static void test_alloc_realloc_free_and_fmt(void)
{
    void *scratch;
    u8 *p;
    void *c;
    char *s0;
    char *s1;
    char dst[64];
    int i;

    /* 0xFA0FUL returns g_scratch_fb and res_free(g_scratch_fb) / NULL are safe no-ops */
    scratch = res_alloc(0xFA0FUL);
    assert(scratch == g_scratch_fb);
    assert(res_realloc(scratch, 0xFA0FUL) == g_scratch_fb);
    for (i = 0; i < 64; i++) {
        g_scratch_fb[i] = (u8)(i ^ 0x5A);
    }
    p = (u8 *)res_realloc(scratch, 128U);
    assert(p != NULL && p != g_scratch_fb);
    for (i = 0; i < 64; i++) {
        assert(p[i] == (u8)(i ^ 0x5A));
    }
    res_free(p);
    memset(g_scratch_fb, 0, 64U);
    res_free(scratch);
    res_free(NULL);

    /* Standard alloc / realloc grow / realloc shrink / free under ASan/UBSan */
    p = (u8 *)res_alloc(64U);
    assert(p != NULL);
    memset(p, 0xA5, 64U);
    p = (u8 *)res_realloc(p, 512U);
    assert(p != NULL);
    for (i = 0; i < 64; i++) {
        assert(p[i] == 0xA5);
    }
    p[511] = 0x5A;
    p = (u8 *)res_realloc(p, 32U);
    assert(p != NULL);
    for (i = 0; i < 32; i++) {
        assert(p[i] == 0xA5);
    }
    res_free(p);

    c = res_realloc(NULL, 48U);
    assert(c != NULL);
    res_free(c);

    c = res_alloc_cache(128U);
    assert(c != NULL);
    memset(c, 0x77, 128U);
    res_free(c);

    /* Temp string ring formatting and cleanup */
    for (i = 0; i < 10; i++) {
        s0 = res_fmt_temp("val=%d", i);
        assert(s0 != NULL);
    }
    assert(strcmp(s0, "val=9") == 0);
    s1 = res_sprintf(dst, "%s:%d", "ok", 42);
    assert(s1 == dst && strcmp(dst, "ok:42") == 0);
    res_flush_msg();

    /* PRNG range */
    rng_seed(0x12345678UL);
    for (i = 0; i < 16; i++) {
        assert(res_rand_range(100) < 100U);
    }

    res_shutdown();
    assert(g_dat_entries == NULL);
    assert(g_dat_image == NULL);
    assert(g_dat_image_size == 0U);
    assert(g_dat_entry_count == 0U);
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
    test_struct_layouts_and_globals();
    test_dat_load_and_resources(fs);
    test_alloc_realloc_free_and_fmt();
    printf("PASS\n");
    return 0;
}
