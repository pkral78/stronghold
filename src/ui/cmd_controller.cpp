/*
 * cmd_controller.cpp: Interactive 2D region command mode (pure visibility
 *                     & batch unit commands live in src/core/unit_commands.cpp).
 */
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

/* Processes keyboard cursor movement and action hotkeys in 2D region
 * command mode. Returns 1 to abort, 0 to continue. */
u8 cmd_handle_region_key(GameApp &app, i16 *x, i16 *y, u8 *action)
{
    u16 key;

    render2d_tick_fx(app);
    if (!app.plat.input.kbhit()) {
        return 0;
    }

    do {
        key = input_wait_debug_key(app);
    } while (app.plat.input.kbhit());

    switch (to_key(key)) {
    case Key::Enter:
        *action = 1;
        return 0;

    case Key::UpperU:
    case Key::LowerU:
        *action = 2;
        return 0;

    case Key::UpperR:
    case Key::LowerR:
        *action = 3;
        return 0;

    case Key::UpperH:
    case Key::LowerH:
        *action = 4;
        return 0;

    case Key::Up:
    case Key::NumUp:
        if (*y >= 11) {
            *y = (i16)(*y - 3);
        } else {
            *y = (i16)(((u16)(*y - 7) % 3U) + 7U);
        }
        return 0;

    case Key::Left:
    case Key::NumLeft:
        if (*x >= 21) {
            *x = (i16)(*x - 8);
        } else {
            *x = (i16)(((*x - 12) & 7) + 12);
        }
        return 0;

    case Key::Down:
    case Key::NumDown:
        if (*y + 3 < 0x96) {
            *y = (i16)(*y + 3);
        } else {
            *y = (i16)(0x96 - (i16)((u16)(0x96 - *y) % 3U));
        }
        return 0;

    case Key::Right:
    case Key::NumRight:
        if (*x + 8 < 0xDE) {
            *x = (i16)(*x + 8);
        } else {
            *x = (i16)(0xDE - ((0xDE - *x) & 7));
        }
        return 0;

    case Key::PgUp:
    case Key::NumPgUp:
        if (*y >= 32) {
            *y = (i16)(*y - 24);
        } else {
            *y = (i16)(((u16)(*y - 7) % 3U) + 7U);
        }
        return 0;

    case Key::Home:
    case Key::NumHome:
        if (*x >= 45) {
            *x = (i16)(*x - 32);
        } else {
            *x = (i16)(((*x - 12) & 7) + 12);
        }
        return 0;

    case Key::PgDn:
    case Key::NumPgDn:
        if (*y + 24 < 0x96) {
            *y = (i16)(*y + 24);
        } else {
            *y = (i16)(0x96 - (i16)((u16)(0x96 - *y) % 3U));
        }
        return 0;

    case Key::End:
    case Key::NumEnd:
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
void cmd_command_region(GameApp &app, u8 party)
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
    Unit *u;

    if (!app.hud.map_overlay_mode) {
        return;
    }

    app.cursor.show(&app.hud.screen_rect);
    reg_idx = (u8)app.engine.world_mut().party_exists[party];
    if (reg_idx == 0xFFU) {
        return;
    }
    cls = app.engine.world_mut().regions[reg_idx]->char_class;
    if (cls == -1) {
        return;
    }

    app.ui.msg_wait().show_vga(
        AssetStore::sprintf(
            msg_buf,
            "Define region to command %s loyal to %s.",
            kClassPlural[cls],
            app.engine.world_mut().regions[reg_idx]->name
        )
    );

    while (app.cursor.poll(&mx, &my)) {
        app.plat.input.idle();
    }
    while (app.plat.input.kbhit()) {
        (void)input_wait_debug_key(app);
    }

    rect = app.hud.view_rect;
    rect.fb = app.screen_fb();
    app.cursor.hide(&rect);
    saved_bg = app.renderer.blitter().capture_rle(app.screen_fb(), 12, 7, 222, 150);
    app.cursor.show(&rect);

    off_fb = (u8 *)app.assets.alloc(0xFA0FUL);

    prev_mx = mx;
    prev_my = my;
    kx = (i16)((app.engine.world_mut().map_seed_y - app.hud.view_2d_x) * 2 + 7);
    ky = (i16)((app.engine.world_mut().map_seed_x - app.hud.view_2d_y) * 3 + 8);
    x1 = kx;
    y1 = ky;
    prev_kx = -1;
    prev_ky = -1;
    action = 0;
    app.cursor.wait_aborted = 0;

    do {
        if (cmd_handle_region_key(app, &kx, &ky, &action)) {
            goto abort_sel;
        }
        if (kx != prev_kx || ky != prev_ky) {
            prev_kx = kx;
            x1 = kx;
            prev_ky = ky;
            y1 = ky;
            rect.fb = off_fb;
            app.renderer.blitter().blit_rle(saved_bg, 0x08CCU, off_fb);
            app.renderer.blitter().blit_clipped(app.assets.cursor_entries[3], (i16)(kx - 6), (i16)(ky - 5), &rect, 0);
            app.cursor.show(&rect);
            app.renderer.terrain3d().copy_rect(&rect);
            app.cursor.flush();
            app.plat.video.present();
        }
        if (action == 0) {
            action = app.cursor.poll(&mx, &my);
        }
        if (app.cursor.wait_aborted) {
            goto abort_sel;
        }
        if (mx != prev_mx || my != prev_my) {
            prev_mx = mx;
            x1 = mx;
            prev_my = my;
            y1 = my;
        }
        if (action == 0) {
            app.plat.input.idle();
        }
    } while (action == 0);

    if (x1 >= 12 && x1 <= 222 && y1 >= 7 && y1 <= 150) {
        while (app.cursor.poll(&mx, &my)) {
        }
        prev_x2 = -1;
        prev_y2 = -1;
        x2 = x1;
        y2 = y1;
        action = 0;

        do {
            if (cmd_handle_region_key(app, &kx, &ky, &action)) {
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
                app.renderer.blitter().blit_rle(saved_bg, 0x08CCU, off_fb);
                gfx_draw_line_raw(x1, y1, x2, y1, 0xFF, off_fb);
                gfx_draw_line_raw(x1, y1, x1, y2, 0xFF, off_fb);
                gfx_draw_line_raw(x2, y1, x2, y2, 0xFF, off_fb);
                gfx_draw_line_raw(x1, y2, x2, y2, 0xFF, off_fb);
                app.cursor.show(&rect);
                app.renderer.terrain3d().copy_rect(&rect);
                app.cursor.flush();
                app.plat.video.present();

                ty2 = (i16)((y2 - 9) / 3 + app.hud.view_2d_y);
                tx2 = (i16)((app.hud.view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
                ty1 = (i16)((y1 - 9) / 3 + app.hud.view_2d_y);
                tx1 = (i16)((app.hud.view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
                if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
                if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

                found = 0;
                for (i = 0; i < app.engine.world_mut().unit_count; i++) {
                    u = &app.engine.world_mut().units[i];
                    if (u->region_idx == reg_idx &&
                        u->x >= tx1 && u->x <= tx2 &&
                        u->y >= ty1 && u->y <= ty2) {
                        found++;
                    }
                }

                app.ui.msg_wait().reset_timer();
                app.ui.msg_wait().show_modal(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s loyal to %s found. Left click: set triangles. R: ready. U: unassign. H: home. Right click: abort.",
                        (int)found,
                        kClassUnitNames[cls],
                        BattleSim::plural_s(found),
                        build_menu_fit_text(fit_buf, app.engine.world_mut().regions[reg_idx]->name, app.assets.font, 0x43, 3)
                    ),
                    app.screen_fb()
                );
            }

            prev_y2 = y2;
            prev_x2 = x2;
            if (action == 0) {
                action = app.cursor.poll(&mx, &my);
            }
            if (app.cursor.wait_aborted) {
                goto abort_sel;
            }
            if (mx != prev_mx || my != prev_my) {
                prev_mx = mx;
                prev_my = my;
                x2 = mx;
                y2 = my;
            }
            if (action == 0) {
                app.plat.input.idle();
            }
        } while (action == 0);

        app.cursor.hide(&app.hud.screen_rect);
        if (x2 >= 12 && x2 <= 222 && y2 >= 7 && y2 <= 150) {
            ty2 = (i16)((y2 - 9) / 3 + app.hud.view_2d_y);
            tx2 = (i16)((app.hud.view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
            ty1 = (i16)((y1 - 9) / 3 + app.hud.view_2d_y);
            tx1 = (i16)((app.hud.view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
            if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
            if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

            memset(dirty_parties, 0, sizeof(dirty_parties));
            found = 0;
            for (i = 0; i < app.engine.world_mut().unit_count; i++) {
                u = &app.engine.world_mut().units[i];
                if (u->region_idx == reg_idx &&
                    u->x >= tx1 && u->x <= tx2 &&
                    u->y >= ty1 && u->y <= ty2) {
                    if (action < 2U) {
                        app.engine.orders().set_tile_stance(party, u->x, u->y);
                    } else {
                        app.engine.orders().apply_unit((char)action, (i16)i, dirty_parties);
                    }
                    found++;
                }
            }

            for (p = 0; p < 5; p++) {
                if (dirty_parties[p] != 0) {
                    view_redraw_party_slider(app, p);
                }
            }
            render3d_redraw_minimap(app);
            app.ui.msg_wait().reset_timer();

            if (action == 1U) {
                app.ui.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "Priorities adjusted for %d %s%s.",
                        (int)found, kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 2U) {
                app.ui.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s unassigned.",
                        (int)found, kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 3U) {
                app.ui.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s readied.",
                        (int)found, kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 4U) {
                app.ui.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s homed.",
                        (int)found, kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            }
            app.ui.msg_wait().wait_ticks((u32)app.engine.config_mut().msg_delay * 2UL + 36UL);
            goto cleanup;
        }
    }

abort_sel:
    app.cursor.hide(&app.hud.screen_rect);
    app.ui.msg_wait().show_vga("Region selection aborted.");

cleanup:
    rect.fb = off_fb;
    app.renderer.blitter().blit_rle(saved_bg, 0x08CCU, off_fb);
    app.cursor.show(&rect);
    app.renderer.terrain3d().copy_rect(&rect);
    app.cursor.flush();
    app.plat.video.present();
    app.assets.free(saved_bg);
    app.assets.free(off_fb);
    app.cursor.hide(&app.hud.screen_rect);
}

} // namespace stronghold
