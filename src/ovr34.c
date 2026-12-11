/*
 * OVR_34: Fog-of-war visibility grid recomputation, 2D region command mode,
 *         per-tile stance override table, and batch unit commands.
 */
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static void write_i16_le(u8 *p, i16 v)
{
    u16 u = (u16)v;
    p[0] = (u8)(u & 0xFFU);
    p[1] = (u8)(u >> 8);
}

/* Computes sight radius of building `tile_def_idx` with elevation
 * scaling and region bonus. */
i16 ovr34_bldg_sight_radius(i16 tile_def_idx)
{
    u8 *td;
    i16 radius;
    u8 slope;
    u8 owner;

    td = g_tile_defs + (u32)(u16)tile_def_idx * 9U;
    radius = read_i16_le(&g_bldg_defs[td[0]].props[18]);
    slope = ovr10_tile_slope_class(read_i16_le(td + 4), read_i16_le(td + 6));
    if (slope == 3) {
        radius = (i16)((radius * 3) >> 1);
    } else if (slope == 4) {
        radius = (i16)(radius << 1);
    }
    owner = td[2];
    if (owner != 0xFFU && (((u8 *)g_temp_allocs[owner])[0x5D] & 8U) != 0) {
        radius = (i16)(radius + 5);
    }
    return radius;
}

/* Recomputes bit 3 (0x0008, currently visible) of `g_map_flags` from
 * all friendly units and lookout buildings when `g_units_dirty`. */
void ovr34_clear_command_mode(void)
{
    u16 i;
    i16 x1;
    i16 y1;
    i16 x2;
    i16 y2;
    i16 ux;
    i16 uy;
    i16 rad;
    u8 utype;
    u8 owner;
    u8 *u;
    u8 *td;

    if (!g_units_dirty) {
        return;
    }
    g_units_dirty = 0;

    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3B, 0xFFF7U);

    for (i = 0; i < g_unit_count; i++) {
        u = (u8 *)g_units + (u32)i * 0x37U;
        utype = u[0x0D];
        if (g_unit_defs[utype].stats[0] == 0) {
            if (utype == 3) {
                rad = 15;
            } else if (utype == 11) {
                rad = 8;
            } else {
                rad = 5;
            }
            ux = read_i16_le(u + 0);
            uy = read_i16_le(u + 2);
            x1 = (i16)(ovr24_tile_to_map_x((i16)(ux - rad * 2)) - 2);
            x2 = (i16)(ovr24_tile_to_map_x((i16)(ux + rad * 2)) + 1);
            if (x1 < 0) x1 = 0;
            if (x2 > 0x93) x2 = 0x93;
            y1 = (i16)(uy - rad);
            y2 = (i16)(uy + rad);
            if (y1 < 0) y1 = 0;
            if (y2 > 0x3B) y2 = 0x3B;
            ovr00_fn_0a24(g_map_flags, x1, y1, x2, y2, 8);
        }
    }

    for (i = 0xF8U; i < g_tile_def_count; i++) {
        td = g_tile_defs + (u32)i * 9U;
        if (read_i16_le(&g_bldg_defs[td[0]].props[18]) != 0) {
            owner = td[2];
            if (owner != 0xFFU && ((u8 *)g_temp_allocs[owner])[0x3F] == 0) {
                rad = ovr34_bldg_sight_radius((i16)i);
                ux = read_i16_le(td + 4);
                uy = read_i16_le(td + 6);
                x1 = (i16)(ovr24_tile_to_map_x((i16)(ux - rad * 2)) - 2);
                x2 = (i16)(ovr24_tile_to_map_x((i16)(ux + rad * 2)) + 1);
                if (x1 < 0) x1 = 0;
                if (x2 > 0x93) x2 = 0x93;
                y1 = (i16)(uy - rad);
                y2 = (i16)(uy + rad);
                if (y1 < 0) y1 = 0;
                if (y2 > 0x3B) y2 = 0x3B;
                ovr00_fn_0a24(g_map_flags, x1, y1, x2, y2, 8);
            }
        }
    }
}

/* Processes keyboard cursor movement and action hotkeys in 2D region
 * command mode. Returns 1 to abort, 0 to continue. */
u8 ovr34_handle_region_key(i16 *x, i16 *y, u8 *action)
{
    u16 key;

    ovr13_tick_fx();
    if (!plat_kbhit()) {
        return 0;
    }

    do {
        key = ovr01_wait_debug_key();
    } while (plat_kbhit());

    switch (key) {
    case 0x1C0D: /* Enter */
        *action = 1;
        return 0;

    case 0x1655: /* 'U' */
    case 0x1675: /* 'u' */
        *action = 2;
        return 0;

    case 0x1352: /* 'R' */
    case 0x1372: /* 'r' */
        *action = 3;
        return 0;

    case 0x2348: /* 'H' */
    case 0x2368: /* 'h' */
        *action = 4;
        return 0;

    case 0x4800: /* Up */
    case 0x4838:
        if (*y >= 11) {
            *y = (i16)(*y - 3);
        } else {
            *y = (i16)(((u16)(*y - 7) % 3U) + 7U);
        }
        return 0;

    case 0x4B00: /* Left */
    case 0x4B34:
        if (*x >= 21) {
            *x = (i16)(*x - 8);
        } else {
            *x = (i16)(((*x - 12) & 7) + 12);
        }
        return 0;

    case 0x5000: /* Down */
    case 0x5032:
        if (*y + 3 < 0x96) {
            *y = (i16)(*y + 3);
        } else {
            *y = (i16)(0x96 - (i16)((u16)(0x96 - *y) % 3U));
        }
        return 0;

    case 0x4D00: /* Right */
    case 0x4D36:
        if (*x + 8 < 0xDE) {
            *x = (i16)(*x + 8);
        } else {
            *x = (i16)(0xDE - ((0xDE - *x) & 7));
        }
        return 0;

    case 0x4900: /* PgUp */
    case 0x4939:
        if (*y >= 32) {
            *y = (i16)(*y - 24);
        } else {
            *y = (i16)(((u16)(*y - 7) % 3U) + 7U);
        }
        return 0;

    case 0x4700: /* Home */
    case 0x4737:
        if (*x >= 45) {
            *x = (i16)(*x - 32);
        } else {
            *x = (i16)(((*x - 12) & 7) + 12);
        }
        return 0;

    case 0x5100: /* PgDn */
    case 0x5133:
        if (*y + 24 < 0x96) {
            *y = (i16)(*y + 24);
        } else {
            *y = (i16)(0x96 - (i16)((u16)(0x96 - *y) % 3U));
        }
        return 0;

    case 0x4F00: /* End */
    case 0x4F31:
        if (*x + 32 < 0xDE) {
            *x = (i16)(*x + 32);
        } else {
            *x = (i16)(0xDE - ((0xDE - *x) & 7));
        }
        return 0;

    default:
        return 1;
    }
}

/* Interactive 2D drag-box unit command selector for `party`. */
void ovr34_command_region(u8 party)
{
    char fit_buf[120];
    char msg_buf[240];
    char dirty_parties[5];
    i8 cls;
    u8 reg_idx;
    u8 action;
    i16 p;
    i16 kx;
    i16 ky;
    i16 prev_kx;
    i16 prev_ky;
    i16 mx = 0;
    i16 my = 0;
    i16 prev_mx;
    i16 prev_my;
    i16 x1;
    i16 y1;
    i16 x2;
    i16 y2;
    i16 prev_x2;
    i16 prev_y2;
    i16 tx1;
    i16 ty1;
    i16 tx2;
    i16 ty2;
    i16 tmp;
    i16 found;
    u16 i;
    void *saved_bg;
    u8 *off_fb;
    RectBuf rect;
    u8 *u;

    if (!g_map_overlay_mode) {
        return;
    }

    ovr08_show_cursor(&g_screen_rect);
    reg_idx = (u8)g_party_exists[party];
    if (reg_idx == 0xFFU) {
        return;
    }
    cls = (i8)((u8 *)g_temp_allocs[reg_idx])[0x2F];
    if (cls == -1) {
        return;
    }

    ovr02_show_msg_vga(
        ovr17_vsprintf_ret(
            msg_buf,
            "Define region to command %s loyal to %s.",
            g_class_plural[cls],
            (char *)g_temp_allocs[reg_idx]
        )
    );

    while (ovr08_poll_mouse(&mx, &my)) {
    }
    while (plat_kbhit()) {
        (void)ovr01_wait_debug_key();
    }

    rect = g_view_rect;
    rect.fb = g_screen_fb;
    ovr08_hide_cursor(&rect);
    saved_bg = ovr06_capture_rle(g_screen_fb, 12, 7, 222, 150);
    ovr08_show_cursor(&rect);

    off_fb = (u8 *)ovr17_alloc(0xFA0FUL);

    prev_mx = mx;
    prev_my = my;
    kx = (i16)((g_map_seed_y - g_view_2d_x) * 2 + 7);
    ky = (i16)((g_map_seed_x - g_view_2d_y) * 3 + 8);
    x1 = kx;
    y1 = ky;
    prev_kx = -1;
    prev_ky = -1;
    action = 0;
    g_wait_aborted = 0;

    do {
        if (ovr34_handle_region_key(&kx, &ky, &action)) {
            goto abort_sel;
        }
        if (kx != prev_kx || ky != prev_ky) {
            prev_kx = kx;
            x1 = kx;
            prev_ky = ky;
            y1 = ky;
            rect.fb = off_fb;
            ovr06_blit_rle(saved_bg, 0x08CCU, off_fb);
            ovr06_blit_clipped(g_cursor_entries[3], (i16)(kx - 6), (i16)(ky - 5), &rect, 0);
            ovr08_show_cursor(&rect);
            ovr10_copy_rect(&rect);
            ovr08_flush_cursor();
            plat_video_present();
        }
        if (action == 0) {
            action = ovr08_poll_mouse(&mx, &my);
        }
        if (g_wait_aborted) {
            goto abort_sel;
        }
        if (mx != prev_mx || my != prev_my) {
            prev_mx = mx;
            x1 = mx;
            prev_my = my;
            y1 = my;
        }
    } while (action == 0);

    if (x1 >= 12 && x1 <= 222 && y1 >= 7 && y1 <= 150) {
        while (ovr08_poll_mouse(&mx, &my)) {
        }
        prev_x2 = -1;
        prev_y2 = -1;
        x2 = x1;
        y2 = y1;
        action = 0;

        do {
            if (ovr34_handle_region_key(&kx, &ky, &action)) {
                goto abort_sel;
            }
            if (kx != prev_kx || ky != prev_ky) {
                prev_kx = kx;
                prev_ky = ky;
                x2 = kx;
                y2 = ky;
            }
            if (x2 < 12) x2 = 12;
            if (x2 > 222) x2 = 222;
            if (y2 < 7) y2 = 7;
            if (y2 > 150) y2 = 150;

            if (prev_x2 != x2 || prev_y2 != y2) {
                rect.fb = off_fb;
                ovr06_blit_rle(saved_bg, 0x08CCU, off_fb);
                ovr00_draw_line_raw(x1, y1, x2, y1, 0xFF, off_fb);
                ovr00_draw_line_raw(x1, y1, x1, y2, 0xFF, off_fb);
                ovr00_draw_line_raw(x2, y1, x2, y2, 0xFF, off_fb);
                ovr00_draw_line_raw(x1, y2, x2, y2, 0xFF, off_fb);
                ovr08_show_cursor(&rect);
                ovr10_copy_rect(&rect);
                ovr08_flush_cursor();
                plat_video_present();

                ty2 = (i16)((y2 - 9) / 3 + g_view_2d_y);
                tx2 = (i16)((g_view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
                ty1 = (i16)((y1 - 9) / 3 + g_view_2d_y);
                tx1 = (i16)((g_view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
                if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
                if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

                found = 0;
                for (i = 0; i < g_unit_count; i++) {
                    u = (u8 *)g_units + (u32)i * 0x37U;
                    if (u[0x1A] == reg_idx &&
                        read_i16_le(u + 0) >= tx1 && read_i16_le(u + 0) <= tx2 &&
                        read_i16_le(u + 2) >= ty1 && read_i16_le(u + 2) <= ty2) {
                        found++;
                    }
                }

                ovr02_reset_msg_timer();
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s loyal to %s found. Left click: set triangles. R: ready. U: unassign. H: home. Right click: abort.",
                        (int)found,
                        g_class_unit_names[cls],
                        ovr41_plural_s(found),
                        ovr45_fit_text(fit_buf, (char *)g_temp_allocs[reg_idx], g_font, 0x43, 3)
                    ),
                    g_screen_fb
                );
            }

            prev_y2 = y2;
            prev_x2 = x2;
            if (action == 0) {
                action = ovr08_poll_mouse(&mx, &my);
            }
            if (g_wait_aborted) {
                goto abort_sel;
            }
            if (mx != prev_mx || my != prev_my) {
                prev_mx = mx;
                prev_my = my;
                x2 = mx;
                y2 = my;
            }
        } while (action == 0);

        ovr08_hide_cursor(&g_screen_rect);
        if (x2 >= 12 && x2 <= 222 && y2 >= 7 && y2 <= 150) {
            ty2 = (i16)((y2 - 9) / 3 + g_view_2d_y);
            tx2 = (i16)((g_view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
            ty1 = (i16)((y1 - 9) / 3 + g_view_2d_y);
            tx1 = (i16)((g_view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
            if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
            if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

            memset(dirty_parties, 0, sizeof(dirty_parties));
            found = 0;
            for (i = 0; i < g_unit_count; i++) {
                u = (u8 *)g_units + (u32)i * 0x37U;
                if (u[0x1A] == reg_idx &&
                    read_i16_le(u + 0) >= tx1 && read_i16_le(u + 0) <= tx2 &&
                    read_i16_le(u + 2) >= ty1 && read_i16_le(u + 2) <= ty2) {
                    if (action < 2U) {
                        ovr34_set_tile_stance(party, read_i16_le(u + 0), read_i16_le(u + 2));
                    } else {
                        ovr34_apply_unit_cmd((char)action, (i16)i, dirty_parties);
                    }
                    found++;
                }
            }

            for (p = 0; p < 5; p++) {
                if (dirty_parties[p] != 0) {
                    ovr41_redraw_party_slider(p);
                }
            }
            ovr10_redraw_minimap();
            ovr02_reset_msg_timer();

            if (action == 1U) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "Priorities adjusted for %d %s%s.",
                        (int)found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 2U) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s unassigned.",
                        (int)found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 3U) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s readied.",
                        (int)found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 4U) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s homed.",
                        (int)found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            }
            ovr02_wait_ticks((u32)g_msg_delay * 2UL + 36UL);
            goto cleanup;
        }
    }

abort_sel:
    ovr08_hide_cursor(&g_screen_rect);
    ovr02_show_msg_vga("Region selection aborted.");

cleanup:
    rect.fb = off_fb;
    ovr06_blit_rle(saved_bg, 0x08CCU, off_fb);
    ovr08_show_cursor(&rect);
    ovr10_copy_rect(&rect);
    ovr08_flush_cursor();
    plat_video_present();
    ovr17_free(saved_bg);
    ovr17_free(off_fb);
    ovr08_hide_cursor(&g_screen_rect);
}

/* Updates the 19-byte stance override entry for `(x, y)` in g_seg11_items. */
void ovr34_set_tile_stance(u8 party, i16 x, i16 y)
{
    u8 rec[19];
    i16 mx;
    u16 i;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_seg11_count; i++) {
        if (ovr24_tile_to_map_x(read_i16_le(&g_seg11_items[i][0])) == mx &&
            read_i16_le(&g_seg11_items[i][2]) == y) {
            memcpy(rec, g_seg11_items[i], 19);
            break;
        }
    }

    if (i >= g_seg11_count) {
        memcpy(rec, g_default_stance, 19);
    }

    write_i16_le(rec + 0, g_map_seed_y);
    write_i16_le(rec + 2, g_map_seed_x);
    rec[4 + party] = (u8)g_party_stance_x[party];
    rec[9 + party] = (u8)g_party_stance_y[party];

    if (i < g_seg11_count) {
        if (i + 1U < g_seg11_count) {
            memmove(g_seg11_items[i], g_seg11_items[i + 1], (size_t)(g_seg11_count - i - 1U) * 19U);
        }
        g_seg11_count--;
        if (memcmp(g_default_stance, rec, 19) == 0) {
            return;
        }
    } else {
        if (memcmp(g_default_stance, rec, 19) == 0) {
            return;
        }
        if (g_seg11_count >= 300U) {
            memmove(g_seg11_items[0], g_seg11_items[1], 299U * 19U);
            g_seg11_count = 299;
        }
    }

    write_i16_le(rec + 0, mx);
    write_i16_le(rec + 2, y);
    memcpy(g_seg11_items[g_seg11_count], rec, 19);
    g_seg11_count++;
}

/* Applies Unassign (2), Ready (3), or Home (4) to `unit_idx`. */
void ovr34_apply_unit_cmd(char cmd, i16 unit_idx, char *dirty_parties)
{
    u8 *u;

    u = (u8 *)g_units + (u32)(u16)unit_idx * 0x37U;
    u[0x33] &= 0xF8U;
    if (cmd == 3) {
        u[0x33] |= 1U;
        ovr14_update_unit_order(unit_idx, 0, 0, dirty_parties);
    } else if (cmd == 4) {
        u[0x33] |= 2U;
        write_i16_le(u + 4, read_i16_le(u + 0));
        write_i16_le(u + 6, read_i16_le(u + 2));
        u[0x33] &= 0xFAU;
        ovr14_update_unit_order(unit_idx, 0, 0, dirty_parties);
    }
}
