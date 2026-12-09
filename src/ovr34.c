/*
 * OVR_34: Fog-of-war visibility grid recomputation, 2D region command mode,
 *         per-tile stance override table, and batch unit commands.
 * Original overlay 34 (seg 0x6300, 5,091 bytes, 6 functions).
 */
#include <string.h>
#include <dos.h>
#include "strong.h"
#include "globals.h"

/* ------------------------------------------------------------------ *
 * 0000: ovr34_bldg_sight_radius  (thunk 02)                          *
 * Computes sight radius of building `tile_def_idx` with elevation    *
 * scaling and region bonus.                                          *
 * ------------------------------------------------------------------ */
int far ovr34_bldg_sight_radius(int tile_def_idx)
{
    byte far *td;
    int radius;
    byte slope;
    byte owner;

    td = g_tile_defs + tile_def_idx * 9;
    radius = *(int far *)(&g_bldg_defs[td[0]].props[18]);
    slope = ovr10_tile_slope_class(*(int far *)(td + 4), *(int far *)(td + 6));
    if (slope == 3) {
        radius = (radius * 3) >> 1;
    } else if (slope == 4) {
        radius <<= 1;
    }
    owner = td[2];
    if (owner != 0xFF && (((byte far *)g_temp_allocs[owner])[0x5D] & 8) != 0) {
        radius += 5;
    }
    return radius;
}

/* ------------------------------------------------------------------ *
 * 00d8: ovr34_clear_command_mode  (thunk 00)                         *
 * Recomputes bit 3 (0x0008, currently visible) of `g_map_flags` from *
 * all friendly units and lookout buildings when `g_units_dirty`.     *
 * ------------------------------------------------------------------ */
void far ovr34_clear_command_mode(void)
{
    word i;
    int x1;
    int y1;
    int x2;
    int y2;
    int ux;
    int uy;
    int rad;
    byte utype;
    byte owner;
    byte far *u;
    byte far *td;

    if (!g_units_dirty) {
        return;
    }
    g_units_dirty = 0;

    ovr00_fn_0a67(g_map_flags, 0, 0, 0x93, 0x3B, 0xFFF7U);

    for (i = 0; i < g_unit_count; i++) {
        u = (byte far *)g_units + i * 0x37;
        utype = u[0x0D];
        if (g_unit_defs[utype].stats[0] == 0) {
            if (utype == 3) {
                rad = 15;
            } else if (utype == 11) {
                rad = 8;
            } else {
                rad = 5;
            }
            ux = *(int far *)(u + 0);
            uy = *(int far *)(u + 2);
            x1 = ovr24_tile_to_map_x(ux - rad * 2) - 2;
            x2 = ovr24_tile_to_map_x(ux + rad * 2) + 1;
            if (x1 < 0) x1 = 0;
            if (x2 > 0x93) x2 = 0x93;
            y1 = uy - rad;
            y2 = uy + rad;
            if (y1 < 0) y1 = 0;
            if (y2 > 0x3B) y2 = 0x3B;
            ovr00_fn_0a24(g_map_flags, x1, y1, x2, y2, 8);
        }
    }

    for (i = 0xF8; i < g_tile_def_count; i++) {
        td = g_tile_defs + i * 9;
        if (*(int far *)(&g_bldg_defs[td[0]].props[18]) != 0) {
            owner = td[2];
            if (owner != 0xFF && ((byte far *)g_temp_allocs[owner])[0x3F] == 0) {
                rad = ovr34_bldg_sight_radius((int)i);
                ux = *(int far *)(td + 4);
                uy = *(int far *)(td + 6);
                x1 = ovr24_tile_to_map_x(ux - rad * 2) - 2;
                x2 = ovr24_tile_to_map_x(ux + rad * 2) + 1;
                if (x1 < 0) x1 = 0;
                if (x2 > 0x93) x2 = 0x93;
                y1 = uy - rad;
                y2 = uy + rad;
                if (y1 < 0) y1 = 0;
                if (y2 > 0x3B) y2 = 0x3B;
                ovr00_fn_0a24(g_map_flags, x1, y1, x2, y2, 8);
            }
        }
    }
}

/* ------------------------------------------------------------------ *
 * 03bd: ovr34_handle_region_key  (thunk 05)                          *
 * Processes keyboard cursor movement and action hotkeys in 2D region *
 * command mode. Returns 1 to abort, 0 to continue.                   *
 * ------------------------------------------------------------------ */
byte far ovr34_handle_region_key(int far *x, int far *y, byte far *action)
{
    word key;

    ovr13_tick_fx();
    if (!ovr00_kbhit()) {
        return 0;
    }

    do {
        key = ovr01_wait_debug_key();
    } while (ovr00_kbhit());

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
            *y -= 3;
        } else {
            *y = (int)(((word)(*y - 7) % 3) + 7);
        }
        return 0;

    case 0x4B00: /* Left */
    case 0x4B34:
        if (*x >= 21) {
            *x -= 8;
        } else {
            *x = (int)(((*x - 12) & 7) + 12);
        }
        return 0;

    case 0x5000: /* Down */
    case 0x5032:
        if (*y + 3 < 0x96) {
            *y += 3;
        } else {
            *y = 0x96 - (int)((word)(0x96 - *y) % 3);
        }
        return 0;

    case 0x4D00: /* Right */
    case 0x4D36:
        if (*x + 8 < 0xDE) {
            *x += 8;
        } else {
            *x = 0xDE - ((0xDE - *x) & 7);
        }
        return 0;

    case 0x4900: /* PgUp */
    case 0x4939:
        if (*y >= 32) {
            *y -= 24;
        } else {
            *y = (int)(((word)(*y - 7) % 3) + 7);
        }
        return 0;

    case 0x4700: /* Home */
    case 0x4737:
        if (*x >= 45) {
            *x -= 32;
        } else {
            *x = (int)(((*x - 12) & 7) + 12);
        }
        return 0;

    case 0x5100: /* PgDn */
    case 0x5133:
        if (*y + 24 < 0x96) {
            *y += 24;
        } else {
            *y = 0x96 - (int)((word)(0x96 - *y) % 3);
        }
        return 0;

    case 0x4F00: /* End */
    case 0x4F31:
        if (*x + 32 < 0xDE) {
            *x += 32;
        } else {
            *x = 0xDE - ((0xDE - *x) & 7);
        }
        return 0;

    default:
        return 1;
    }
}

/* ------------------------------------------------------------------ *
 * 0689: ovr34_command_region  (thunk 01)                             *
 * Interactive 2D drag-box unit command selector for `party`.         *
 * ------------------------------------------------------------------ */
void far ovr34_command_region(byte party)
{
    char fit_buf[120];
    char msg_buf[240];
    char dirty_parties[5];
    signed char cls;
    byte reg_idx;
    byte action;
    int p;
    int kx;
    int ky;
    int prev_kx;
    int prev_ky;
    int mx;
    int my;
    int prev_mx;
    int prev_my;
    int x1;
    int y1;
    int x2;
    int y2;
    int prev_x2;
    int prev_y2;
    int tx1;
    int ty1;
    int tx2;
    int ty2;
    int tmp;
    int found;
    word i;
    void far *saved_bg;
    void far *raw_buf;
    word off_seg;
    RectSeg rect;
    byte far *u;

    if (!g_map_overlay_mode) {
        return;
    }

    ovr08_show_cursor(&g_screen_rect);
    reg_idx = (byte)g_party_exists[party];
    if (reg_idx == 0xFF) {
        return;
    }
    cls = (signed char)((byte far *)g_temp_allocs[reg_idx])[0x2F];
    if (cls == -1) {
        return;
    }

    ovr02_show_msg_vga(
        ovr17_vsprintf_ret(
            msg_buf,
            "Define region to command %s loyal to %s.",
            g_class_plural[cls],
            (char far *)g_temp_allocs[reg_idx]
        )
    );

    while (ovr08_poll_mouse(&mx, &my)) {
    }
    while (ovr00_kbhit()) {
        ovr01_wait_debug_key();
    }

    memcpy(&rect, &g_view_rect, sizeof(RectSeg));
    rect.seg = VGA_SEG;
    ovr08_hide_cursor(&rect);
    saved_bg = ovr06_capture_rle((byte far *)0xA0000000UL, 12, 7, 222, 150);
    ovr08_show_cursor(&rect);

    raw_buf = ovr17_alloc(0xFA0FUL);
    off_seg = FP_SEG(ovr03_align_seg(raw_buf));

    prev_mx = mx;
    prev_my = my;
    kx = (g_map_seed_y - g_view_2d_x) * 2 + 7;
    ky = (g_map_seed_x - g_view_2d_y) * 3 + 8;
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
            rect.seg = off_seg;
            ovr06_blit_rle(saved_bg, 0x08CCU, off_seg);
            ovr06_blit_clipped(g_cursor_entries[3], kx - 6, ky - 5, &rect, 0);
            ovr08_show_cursor(&rect);
            ovr10_copy_rect(&rect);
            ovr08_flush_cursor();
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
                rect.seg = off_seg;
                ovr06_blit_rle(saved_bg, 0x08CCU, off_seg);
                ovr00_draw_line_raw(x1, y1, x2, y1, 0xFF, off_seg);
                ovr00_draw_line_raw(x1, y1, x1, y2, 0xFF, off_seg);
                ovr00_draw_line_raw(x2, y1, x2, y2, 0xFF, off_seg);
                ovr00_draw_line_raw(x1, y2, x2, y2, 0xFF, off_seg);
                ovr08_show_cursor(&rect);
                ovr10_copy_rect(&rect);
                ovr08_flush_cursor();

                ty2 = (y2 - 9) / 3 + g_view_2d_y;
                tx2 = (g_view_2d_x + ((x2 - 12) >> 1) + 2) & ~3;
                ty1 = (y1 - 9) / 3 + g_view_2d_y;
                tx1 = (g_view_2d_x + ((x1 - 12) >> 1) + 2) & ~3;
                if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
                if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

                found = 0;
                for (i = 0; i < g_unit_count; i++) {
                    u = (byte far *)g_units + i * 0x37;
                    if (u[0x1A] == reg_idx &&
                        *(int far *)(u + 0) >= tx1 && *(int far *)(u + 0) <= tx2 &&
                        *(int far *)(u + 2) >= ty1 && *(int far *)(u + 2) <= ty2) {
                        found++;
                    }
                }

                ovr02_reset_msg_timer();
                ovr02_show_msg_modal(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s loyal to %s found. Left click: set triangles. R: ready. U: unassign. H: home. Right click: abort.",
                        found,
                        g_class_unit_names[cls],
                        ovr41_plural_s(found),
                        ovr45_fit_text(fit_buf, (char far *)g_temp_allocs[reg_idx], g_font, 0x43, 3)
                    ),
                    VGA_SEG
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
            ty2 = (y2 - 9) / 3 + g_view_2d_y;
            tx2 = (g_view_2d_x + ((x2 - 12) >> 1) + 2) & ~3;
            ty1 = (y1 - 9) / 3 + g_view_2d_y;
            tx1 = (g_view_2d_x + ((x1 - 12) >> 1) + 2) & ~3;
            if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
            if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

            memset(dirty_parties, 0, sizeof(dirty_parties));
            found = 0;
            for (i = 0; i < g_unit_count; i++) {
                u = (byte far *)g_units + i * 0x37;
                if (u[0x1A] == reg_idx &&
                    *(int far *)(u + 0) >= tx1 && *(int far *)(u + 0) <= tx2 &&
                    *(int far *)(u + 2) >= ty1 && *(int far *)(u + 2) <= ty2) {
                    if (action < 2) {
                        ovr34_set_tile_stance(party, *(int far *)(u + 0), *(int far *)(u + 2));
                    } else {
                        ovr34_apply_unit_cmd((char)action, (int)i, dirty_parties);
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

            if (action == 1) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "Priorities adjusted for %d %s%s.",
                        found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 2) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s unassigned.",
                        found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 3) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s readied.",
                        found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            } else if (action == 4) {
                ovr02_show_msg_vga(
                    ovr17_vsprintf_ret(
                        msg_buf,
                        "%d %s%s homed.",
                        found, g_class_unit_names[cls], ovr41_plural_s(found)
                    )
                );
            }
            ovr02_wait_ticks((dword)g_msg_delay * 2UL + 36UL);
            goto cleanup;
        }
    }

abort_sel:
    ovr08_hide_cursor(&g_screen_rect);
    ovr02_show_msg_vga("Region selection aborted.");

cleanup:
    rect.seg = off_seg;
    ovr06_blit_rle(saved_bg, 0x08CCU, off_seg);
    ovr08_show_cursor(&rect);
    ovr10_copy_rect(&rect);
    ovr08_flush_cursor();
    ovr17_free(saved_bg);
    ovr17_free(raw_buf);
    ovr08_hide_cursor(&g_screen_rect);
}

/* ------------------------------------------------------------------ *
 * 10d5: ovr34_set_tile_stance  (thunk 04)                            *
 * Updates the 19-byte stance override entry for `(x, y)` in seg[11]. *
 * ------------------------------------------------------------------ */
void far ovr34_set_tile_stance(byte party, int x, int y)
{
    byte rec[19];
    int mx;
    word i;

    mx = ovr24_tile_to_map_x(x);
    for (i = 0; i < g_seg11_count; i++) {
        if (ovr24_tile_to_map_x(*(int far *)&g_seg11_items[i][0]) == mx &&
            *(int far *)&g_seg11_items[i][2] == y) {
            memcpy(rec, g_seg11_items[i], 19);
            break;
        }
    }

    if (i >= g_seg11_count) {
        memcpy(rec, g_default_stance, 19);
    }

    *(int far *)(rec + 0) = g_map_seed_y;
    *(int far *)(rec + 2) = g_map_seed_x;
    rec[4 + party] = (byte)g_party_stance_x[party];
    rec[9 + party] = (byte)g_party_stance_y[party];

    if (i < g_seg11_count) {
        if (i + 1 < g_seg11_count) {
            memmove(g_seg11_items[i], g_seg11_items[i + 1], (g_seg11_count - i - 1) * 19);
        }
        g_seg11_count--;
        if (memcmp(g_default_stance, rec, 19) == 0) {
            return;
        }
    } else {
        if (memcmp(g_default_stance, rec, 19) == 0) {
            return;
        }
        if (g_seg11_count >= 300) {
            memmove(g_seg11_items[0], g_seg11_items[1], 299 * 19);
            g_seg11_count = 299;
        }
    }

    *(int far *)(rec + 0) = mx;
    *(int far *)(rec + 2) = y;
    memcpy(g_seg11_items[g_seg11_count], rec, 19);
    g_seg11_count++;
}

/* ------------------------------------------------------------------ *
 * 12ce: ovr34_apply_unit_cmd  (thunk 03)                             *
 * Applies Unassign (2), Ready (3), or Home (4) to `unit_idx`.        *
 * ------------------------------------------------------------------ */
void far ovr34_apply_unit_cmd(char cmd, int unit_idx, char far *dirty_parties)
{
    byte far *u;

    u = (byte far *)g_units + unit_idx * 0x37;
    u[0x33] &= 0xF8;
    if (cmd == 3) {
        u[0x33] |= 1;
        ovr14_update_unit_order(unit_idx, 0, 0, dirty_parties);
    } else if (cmd == 4) {
        u[0x33] |= 2;
        *(int far *)(u + 4) = *(int far *)(u + 0);
        *(int far *)(u + 6) = *(int far *)(u + 2);
        u[0x33] &= 0xFA;
        ovr14_update_unit_order(unit_idx, 0, 0, dirty_parties);
    }
}
