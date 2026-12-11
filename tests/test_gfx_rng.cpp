#include <cassert>
#include <cstdio>
#include <cstring>

#include "types.hpp"
#include "plat_video.hpp"
#include "host/plat_host.hpp"
#include "rng.hpp"
#include "gfx.hpp"

using namespace stronghold;

static void test_rng_exact(void)
{
    static const u8 expected32[32] = {
        0x88, 0x51, 0xFF, 0xF6, 0x2A, 0x04, 0x56, 0x4D,
        0x6E, 0x9D, 0xF8, 0x9D, 0x5A, 0x66, 0xFD, 0x94,
        0x8C, 0x4D, 0xB2, 0x45, 0x66, 0x40, 0x40, 0x38,
        0xE4, 0x8C, 0x0D, 0x86, 0xA4, 0x16, 0xB0, 0x45
    };
    u8 out[256];
    u8 golden[256];
    FILE *fp;
    size_t i;
    Rng rng;

    rng.seed(0x12345678UL);
    for (i = 0; i < sizeof(out); i++) {
        out[i] = rng.next_byte();
    }
    assert(memcmp(out, expected32, sizeof(expected32)) == 0);

    fp = fopen("/tmp/strong_golden/rng_12345678.bin", "rb");
    if (fp != NULL) {
        size_t n = fread(golden, 1, sizeof(golden), fp);
        fclose(fp);
        assert(n == sizeof(golden));
        assert(memcmp(out, golden, sizeof(golden)) == 0);
    }

    /* Re-seeding with the same seed must reproduce identical output */
    rng.seed(0x12345678UL);
    for (i = 0; i < 32; i++) {
        assert(rng.next_byte() == expected32[i]);
    }

    /* range() and reset() checks on independent Rng instance */
    Rng rng2;
    rng2.seed(0x12345678UL);
    for (i = 0; i < 32; i++) {
        assert(rng2.range(100U) < 100U);
    }
    rng2.reset();
    rng2.seed(0x12345678UL);
    assert(rng2.next_byte() == expected32[0]);
}

static void check_rle_row(const u8 *src, i16 w)
{
    u8 rle[512];
    u8 dec[320];
    u8 bg[320];
    u8 expected_t[320];
    u8 expected_flip[320];
    u8 expected_flip_t[320];
    i16 enc_len;
    i16 dec_len;
    i16 i;

    assert(w > 0 && w <= 320);
    memset(rle, 0xAA, sizeof(rle));
    enc_len = rle_encode_row(src, rle, w);
    assert(enc_len > 0);

    /* Raw decode */
    memset(dec, 0x55, sizeof(dec));
    dec_len = rle_decode_row(rle, dec, w);
    assert(dec_len == enc_len);
    assert(memcmp(dec, src, (size_t)w) == 0);

    /* Transparent decode */
    for (i = 0; i < w; i++) {
        bg[i] = (u8)(0xA0U + (u8)(i & 0x0FU));
        expected_t[i] = (src[i] == 0) ? bg[i] : src[i];
        expected_flip[i] = src[w - 1 - i];
        expected_flip_t[i] = (expected_flip[i] == 0) ? bg[i] : expected_flip[i];
    }
    memcpy(dec, bg, (size_t)w);
    dec_len = rle_decode_row_transparent(rle, dec, w);
    assert(dec_len == enc_len);
    assert(memcmp(dec, expected_t, (size_t)w) == 0);

    /* Flipped raw decode */
    memset(dec, 0x55, sizeof(dec));
    dec_len = rle_decode_row_flipped(rle, dec, w);
    assert(dec_len == enc_len);
    assert(memcmp(dec, expected_flip, (size_t)w) == 0);

    /* Flipped transparent decode */
    memcpy(dec, bg, (size_t)w);
    dec_len = rle_decode_row_flipped_transparent(rle, dec, w);
    assert(dec_len == enc_len);
    assert(memcmp(dec, expected_flip_t, (size_t)w) == 0);
}

static void test_rle_roundtrip(HostVideo &video)
{
    u8 row_solid[64];
    u8 row_lit[64];
    u8 row_mixed[96];
    u8 row_211[211];
    u8 row_320[320];
    u8 nop_rle[6] = { 0x80, 0x01, 0x11, 0x22, 0xFE, 0x00 };
    u8 out_nop[5];
    u8 scaled_dst[16];
    u8 scaled_row[10] = { 1, 0, 2, 3, 4, 0, 5, 6, 7, 8 };
    u8 dither_row[6] = { 0, 10, 20, 30, 0, 40 };
    u8 noise[256];
    u8 fb[64000];
    u16 flags[148 * 60];
    u8 pal_in[6] = { 11, 22, 33, 44, 55, 66 };
    u8 pal_out[768];
    i16 i;

    /* 1: Solid runs (zeros and non-zeros) */
    memset(row_solid, 0x3C, sizeof(row_solid));
    row_solid[0] = 0;
    row_solid[1] = 0;
    row_solid[2] = 0;
    check_rle_row(row_solid, 64);

    /* 2: Literal runs (no 3+ consecutive equal bytes) */
    for (i = 0; i < 64; i++) {
        row_lit[i] = (u8)((i % 5 == 0) ? 0 : (i + 1));
    }
    check_rle_row(row_lit, 64);

    /* 3: Mixed solid + literal + 2-byte pair before 3-byte run */
    for (i = 0; i < 96; i++) {
        row_mixed[i] = (u8)(i + 1);
    }
    row_mixed[10] = 0;
    row_mixed[11] = 0;
    row_mixed[12] = 7;
    row_mixed[13] = 7;
    row_mixed[14] = 7;
    row_mixed[15] = 7;
    row_mixed[40] = 0;
    row_mixed[41] = 0;
    row_mixed[42] = 0;
    row_mixed[43] = 0;
    check_rle_row(row_mixed, 96);

    /* 4: 211 px wide (exceeds 128-byte single PackBits packet) */
    for (i = 0; i < 211; i++) {
        row_211[i] = (i < 140) ? (u8)(1 + (i % 7)) : (u8)((i < 180) ? 0 : 0x42);
    }
    check_rle_row(row_211, 211);

    /* 5: 320 px wide (full scanline with >128 literal run + >128 solid run) */
    for (i = 0; i < 320; i++) {
        if (i < 150) {
            row_320[i] = (u8)(1 + (i % 13));
        } else if (i < 300) {
            row_320[i] = 0x55;
        } else {
            row_320[i] = (u8)(i - 299);
        }
    }
    check_rle_row(row_320, 320);

    /* Verify 0x80 PackBits NOP byte handling */
    memset(out_nop, 0xCC, sizeof(out_nop));
    assert(rle_decode_row(nop_rle, out_nop, 5) == 6);
    assert(out_nop[0] == 0x11 && out_nop[1] == 0x22 &&
           out_nop[2] == 0x00 && out_nop[3] == 0x00 && out_nop[4] == 0x00);

    /* Run-length helper 02fe */
    {
        const u8 run_src[6] = { 9, 9, 9, 9, 5, 9 };
        assert(rle_count_run(run_src, 6, 10) == 4);
        assert(rle_count_run(run_src, 2, 6) == 2);
    }

    /* Scaled transparent blit 02b5: mask 0x5555 picks even source indices 0,2,4,6,8 */
    memset(scaled_dst, 0xAA, sizeof(scaled_dst));
    gfx_blit_scaled_row(scaled_dst, scaled_row, 1, 10, 4, 0x5555U);
    /* Kept pixels are indices 0(1), 2(2), 4(4), 6(5), 8(7); skip=1 drops index 0 */
    assert(scaled_dst[0] == 2 && scaled_dst[1] == 4 &&
           scaled_dst[2] == 5 && scaled_dst[3] == 7 && scaled_dst[4] == 0xAA);

    /* Dither/dissolve 044e: non-zero tint color and zero dissolve color */
    for (i = 0; i < 256; i++) {
        noise[i] = (u8)((i & 1) ? 200 : 50);
    }
    {
        u8 d1[6];
        u8 d2[6];
        memcpy(d1, dither_row, sizeof(d1));
        gfx_dither_row(d1, 6, 0x77, 100, noise, 0);
        /* Seed increments before lookup: indices 1(200>=100->0), 2(50<100->0x77), 3(200->0), 4(50->0x77) */
        assert(d1[0] == 0 && d1[1] == 0 && d1[2] == 0x77 && d1[3] == 0 && d1[4] == 0 && d1[5] == 0x77);

        memcpy(d2, dither_row, sizeof(d2));
        gfx_dither_row(d2, 6, 0, 100, noise, 0);
        /* Color=0 looks up before increment: idx 0(50->keep 10), 1(200->0), 2(50->keep 30), 3(200->0) */
        assert(d2[0] == 0 && d2[1] == 10 && d2[2] == 0 && d2[3] == 30 && d2[4] == 0 && d2[5] == 0);
    }

    /* Replace color & 2x3 diagonal markers & map flags */
    memset(fb, 0x14, sizeof(fb));
    fb[63999] = 0xFF;
    gfx_replace_color(fb, 0x14, 0x00);
    assert(fb[0] == 0x00 && fb[32000] == 0x00 && fb[63999] == 0xFF);

    memset(fb, 0, sizeof(fb));
    gfx_draw_map_slash(10, 190, 0x11, 0x22, fb);
    assert(fb[190 * 320 + 10] == 0x11 && fb[190 * 320 + 11] == 0x11);
    assert(fb[191 * 320 + 10] == 0x11 && fb[191 * 320 + 11] == 0x22);
    assert(fb[192 * 320 + 10] == 0x22 && fb[192 * 320 + 11] == 0x22);

    gfx_draw_map_backslash(20, 190, 0x33, 0x44, fb);
    assert(fb[190 * 320 + 20] == 0x33 && fb[190 * 320 + 21] == 0x33);
    assert(fb[191 * 320 + 20] == 0x44 && fb[191 * 320 + 21] == 0x33);
    assert(fb[192 * 320 + 20] == 0x44 && fb[192 * 320 + 21] == 0x44);

    memset(flags, 0, sizeof(flags));
    gfx_map_flags_or_rect(flags, 10, 20, 12, 22, 0x0008U);
    assert(flags[20 * 148 + 10] == 0x0008U);
    assert(flags[22 * 148 + 12] == 0x0008U);
    assert(flags[19 * 148 + 10] == 0x0000U);
    gfx_map_flags_and_rect(flags, 10, 20, 11, 21, 0xFFF7U);
    assert(flags[20 * 148 + 10] == 0x0000U);
    assert(flags[22 * 148 + 12] == 0x0008U);

    /* Palette range forwarding */
    memset(pal_out, 0, sizeof(pal_out));
    plat_video_set_palette(pal_out);
    gfx_set_palette_range(pal_in, 0x20, 2);
    video.get_palette(pal_out);
    assert(pal_out[0x20 * 3 + 0] == 11 && pal_out[0x20 * 3 + 2] == 33);
    assert(pal_out[0x21 * 3 + 0] == 44 && pal_out[0x21 * 3 + 2] == 66);
}

static void test_prim_bounds_and_bottom(void)
{
    u8 src[64000];
    u8 dst[64000];
    RectBuf clip = { 10, 150, 309, 199, dst };
    i16 x, y;

    memset(src, 0, sizeof(src));
    memset(dst, 0, sizeof(dst));

    /* Bottom-of-screen fill_rect (y = 150..199, y * 320 > 32767) */
    gfx_fill_rect(300, 199, 10, 150, 0x42, src);
    for (y = 150; y <= 199; y++) {
        assert(src[(i32)y * 320 + 9] == 0);
        assert(src[(i32)y * 320 + 10] == 0x42);
        assert(src[(i32)y * 320 + 300] == 0x42);
        assert(src[(i32)y * 320 + 301] == 0);
    }

    /* Bottom-of-screen vga_blit_rect */
    gfx_blit_rect(10, 150, 300, 199, src, dst);
    assert(dst[199 * 320 + 10] == 0x42);
    assert(dst[199 * 320 + 300] == 0x42);
    assert(dst[149 * 320 + 10] == 0);

    /* Unclipped hline at bottom row 199 */
    memset(dst, 0, sizeof(dst));
    gfx_hline(50, 40, 199, 0x77, dst);
    for (x = 40; x <= 50; x++) {
        assert(dst[199 * 320 + x] == 0x77);
    }
    assert(dst[199 * 320 + 39] == 0 && dst[199 * 320 + 51] == 0);

    /* Clipped hline: negative coords, out-of-range y, bottom row 199 */
    memset(dst, 0, sizeof(dst));
    gfx_hline_clip(-50, 20, 199, 0x99, &clip);
    assert(dst[199 * 320 + 9] == 0);
    for (x = 10; x <= 20; x++) {
        assert(dst[199 * 320 + x] == 0x99);
    }
    gfx_hline_clip(290, 350, 199, 0x88, &clip);
    for (x = 290; x <= 309; x++) {
        assert(dst[199 * 320 + x] == 0x88);
    }
    assert(dst[199 * 320 + 310] == 0);
    gfx_hline_clip(10, 50, -1, 0xAA, &clip);
    gfx_hline_clip(10, 50, -100, 0xAA, &clip);
    gfx_hline_clip(10, 50, 200, 0xAA, &clip);
    gfx_hline_clip(-20, -1, 160, 0xAA, &clip);
    gfx_hline_clip(310, 319, 160, 0xAA, &clip);

    /* draw_line_raw: vertical, horizontal, shallow, steep, reversed at y = 150..199 */
    memset(dst, 0, sizeof(dst));
    gfx_draw_line_raw(5, 199, 5, 150, 0x11, dst);     /* vertical */
    gfx_draw_line_raw(20, 199, 10, 199, 0x22, dst);   /* horizontal reversed */
    gfx_draw_line_raw(100, 199, 50, 175, 0x33, dst);  /* shallow reversed */
    gfx_draw_line_raw(200, 155, 210, 199, 0x44, dst); /* steep */
    gfx_draw_line_raw(-10, -10, 330, 210, 0x55, dst); /* OOB clipped safely */
    assert(dst[150 * 320 + 5] == 0x11 && dst[199 * 320 + 5] == 0x11);
    assert(dst[199 * 320 + 10] == 0x22 && dst[199 * 320 + 20] == 0x22);
    assert(dst[175 * 320 + 50] == 0x33 && dst[199 * 320 + 100] == 0x33);
    assert(dst[155 * 320 + 200] == 0x44 && dst[199 * 320 + 210] == 0x44);

    /* fill_tri_fast at bottom of screen y = 150..199 */
    memset(dst, 0, sizeof(dst));
    gfx_fill_tri_fast(160, 150, 120, 199, 200, 199, 0x61, dst);
    assert(dst[150 * 320 + 160] == 0x61);
    assert(dst[199 * 320 + 120] == 0x61);
    assert(dst[199 * 320 + 160] == 0x61);
    assert(dst[199 * 320 + 200] == 0x61);
    assert(dst[199 * 320 + 119] == 0);
    assert(dst[199 * 320 + 201] == 0);

    /* Slope shaders 0107 / 014b */
    assert(gfx_slope_shade_b(0, 0, 0) == 0xF2);
    assert(gfx_slope_shade_b(64, 64, 64) == 0xF7);
    assert(gfx_slope_shade_b(100, 100, 100) == 0xFC);
    assert(gfx_slope_shade_b(128, 128, 128) == 0xF7); /* exact ASM add dl,bh wrap */
    assert(gfx_slope_shade_a(10, 10, 10) == 0xF2);
    assert(gfx_slope_shade_a(10, 2, 10) == 0xF4);

    /* Flat-top / flat-bottom / degenerate triangles at bottom of screen */
    memset(dst, 0, sizeof(dst));
    gfx_fill_tri_fast(10, 180, 30, 180, 20, 195, 0x2A, dst);
    assert(dst[180 * 320 + 10] == 0x2A && dst[180 * 320 + 30] == 0x2A && dst[195 * 320 + 20] == 0x2A);
    gfx_fill_tri_fast(20, 160, 10, 175, 30, 175, 0x2B, dst);
    assert(dst[160 * 320 + 20] == 0x2B && dst[175 * 320 + 10] == 0x2B && dst[175 * 320 + 30] == 0x2B);
    gfx_fill_tri_fast(50, 199, 60, 199, 70, 199, 0x2C, dst);
    assert(dst[199 * 320 + 50] == 0x2C && dst[199 * 320 + 60] == 0x2C);
}

static void test_planar_bswap_fli(void)
{
    u8 planar[4 * 2] = {
        0xAA, 0xF0, /* plane 0: 10101010 11110000 */
        0xCC, 0x0F, /* plane 1: 11001100 00001111 */
        0xF0, 0xAA, /* plane 2: 11110000 10101010 */
        0x00, 0xFF  /* plane 3: 00000000 11111111 */
    };
    u8 chunky[16];
    u8 bdst[8] = { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17 };
    const u8 bsrc[8] = { 0, 0xAA, 0, 0xBB, 0xCC, 0, 0, 0xDD };
    u8 fb_a[64000];
    u8 fb_b[64000];
    u8 fli_pal[768];
    /* FLI_BRUN: 2 rows. Row 0: 2 packets: RLE(4, 0x11), Lit(2, 0x22, 0x33). Row 1: 0 packets */
    const u8 brun_data[8] = { 2, 4, 0x11, (u8)-2, 0x22, 0x33, 0 };
    /* FLI_LC: skip_lines=180, change_lines=1, packets=2:
       pkt0: skip=5, lit=2, 0xA1, 0xA2; pkt1: skip=3, rle=-4 (0xFC), 0xB3 */
    const u8 lc_data[13] = {
        180, 0,
        1, 0,
        2,
        5, 2, 0xA1, 0xA2,
        3, (u8)-4, 0xB3
    };
    /* FLI_COLOR: 1 packet, skip=2, count=2, RGB=(1,2,3), (4,5,6) */
    const u8 color_data[10] = { 1, 0, 2, 2, 1, 2, 3, 4, 5, 6 };

    assert(gfx_bswap16(0x1234U) == 0x3412U);
    assert(gfx_bswap32(0x12345678UL) == 0x78563412UL);

    /* Planar-to-chunky 4 planes x 10 pixels */
    memset(chunky, 0xEE, sizeof(chunky));
    gfx_planar_to_chunky(planar, chunky, 10, 4, 2);
    /* Bit 7 (x=0): p0=1,p1=1,p2=1,p3=0 -> 0x07 */
    /* Bit 6 (x=1): p0=0,p1=1,p2=1,p3=0 -> 0x06 */
    /* Bit 0 (x=7): p0=0,p1=0,p2=0,p3=0 -> 0x00 */
    /* Byte 1 bit 7 (x=8): p0=1,p1=0,p2=1,p3=1 -> 0x0D */
    /* Byte 1 bit 6 (x=9): p0=1,p1=0,p2=0,p3=1 -> 0x09 */
    assert(chunky[0] == 0x07 && chunky[1] == 0x06 && chunky[7] == 0x00 &&
           chunky[8] == 0x0D && chunky[9] == 0x09 && chunky[10] == 0xEE);

    /* Planar-to-chunky 8 planes x 8 pixels */
    {
        u8 p8[8] = { 0x80, 0x00, 0x80, 0x00, 0x00, 0x80, 0x00, 0x80 };
        u8 c8[8];
        memset(c8, 0, sizeof(c8));
        gfx_planar_to_chunky(p8, c8, 8, 8, 1);
        /* Pixel 0 (bit 7): planes 0,2,5,7 set -> 0xA5 */
        assert(c8[0] == 0xA5 && c8[1] == 0x00);
    }

    /* gfx_blit_transparent_row */
    gfx_blit_transparent_row(bdst, bsrc, 8);
    assert(bdst[0] == 0x10 && bdst[1] == 0xAA && bdst[2] == 0x12 && bdst[3] == 0xBB &&
           bdst[4] == 0xCC && bdst[5] == 0x15 && bdst[6] == 0x16 && bdst[7] == 0xDD);

    /* FLI_BLACK, FLI_COPY, FLI_BRUN, FLI_LC, FLI_COLOR */
    memset(fb_a, 0x5A, sizeof(fb_a));
    fli_clear_words(fb_a, 32000U);
    assert(fb_a[0] == 0 && fb_a[63999] == 0);

    memset(fb_a, 0x3E, sizeof(fb_a));
    fli_copy_words(fb_a, fb_b, 32000U);
    assert(fb_b[0] == 0x3E && fb_b[63999] == 0x3E);

    memset(fb_a, 0, sizeof(fb_a));
    fli_decode_brun(brun_data, fb_a, 2);
    assert(fb_a[0] == 0x11 && fb_a[3] == 0x11 && fb_a[4] == 0x22 && fb_a[5] == 0x33 && fb_a[6] == 0);

    /* FLI_BRUN with rows = 120 (> 103, exercising 32-bit y * 320 > 32767 offsets) */
    {
        u8 brun_120[128];
        u8 *p = brun_120;
        i16 r;

        for (r = 0; r < 103; r++) {
            *p++ = 0U;
        }
        /* Row 103 (offset 103 * 320 = 32960 > 32767): 1 packet: RLE(2, 0x5E) */
        *p++ = 1U;
        *p++ = 2U;
        *p++ = 0x5EU;
        for (r = 104; r < 119; r++) {
            *p++ = 0U;
        }
        /* Row 119 (offset 119 * 320 = 38080 > 32767): 2 packets: RLE(4, 0x7A), Lit(2, 0x8B, 0x9C) */
        *p++ = 2U;
        *p++ = 4U;
        *p++ = 0x7AU;
        *p++ = (u8)-2;
        *p++ = 0x8BU;
        *p++ = 0x9CU;

        memset(fb_a, 0, sizeof(fb_a));
        fli_decode_brun(brun_120, fb_a, 120);
        assert(fb_a[102 * 320 + 0] == 0U);
        assert(fb_a[103 * 320 + 0] == 0x5EU && fb_a[103 * 320 + 1] == 0x5EU && fb_a[103 * 320 + 2] == 0U);
        assert(fb_a[118 * 320 + 0] == 0U);
        assert(fb_a[119 * 320 + 0] == 0x7AU && fb_a[119 * 320 + 3] == 0x7AU);
        assert(fb_a[119 * 320 + 4] == 0x8BU && fb_a[119 * 320 + 5] == 0x9CU && fb_a[119 * 320 + 6] == 0U);
    }

    memset(fb_a, 0, sizeof(fb_a));
    fli_decode_lc(lc_data, fb_a);
    assert(fb_a[180 * 320 + 5] == 0xA1 && fb_a[180 * 320 + 6] == 0xA2);
    assert(fb_a[180 * 320 + 10] == 0xB3 && fb_a[180 * 320 + 13] == 0xB3);
    assert(fb_a[180 * 320 + 14] == 0);

    memset(fli_pal, 0, sizeof(fli_pal));
    fli_decode_color(color_data, fli_pal);
    assert(fli_pal[2 * 3 + 0] == 1 && fli_pal[2 * 3 + 1] == 2 && fli_pal[2 * 3 + 2] == 3);
    assert(fli_pal[3 * 3 + 0] == 4 && fli_pal[3 * 3 + 1] == 5 && fli_pal[3 * 3 + 2] == 6);

    /* FLI_COLOR with count == 0 means 256 colors */
    {
        u8 full_color[4 + 256 * 3];
        u16 k;
        full_color[0] = 1;
        full_color[1] = 0;
        full_color[2] = 0; /* skip = 0 */
        full_color[3] = 0; /* count = 0 -> 256 */
        for (k = 0; k < 256; k++) {
            full_color[4 + k * 3 + 0] = (u8)k;
            full_color[4 + k * 3 + 1] = (u8)(255 - k);
            full_color[4 + k * 3 + 2] = 0x2A;
        }
        memset(fli_pal, 0, sizeof(fli_pal));
        fli_decode_color(full_color, fli_pal);
        assert(fli_pal[0] == 0 && fli_pal[1] == 255 && fli_pal[2] == 0x2A);
        assert(fli_pal[255 * 3 + 0] == 255 && fli_pal[255 * 3 + 1] == 0 && fli_pal[255 * 3 + 2] == 0x2A);
    }
}

int main(void)
{
    HostVideo video;
    HostInput input;
    HostFileSystem fs;
    NullAudio audio;
    Platform plat{ video, input, fs, audio };
    ScopedPlatformBridge bridge(plat);

    test_rng_exact();
    test_rle_roundtrip(video);
    test_prim_bounds_and_bottom();
    test_planar_bswap_fli();
    printf("PASS\n");
    return 0;
}
