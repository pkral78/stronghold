/*
 * visibility_cmd.c: Fog-of-war visibility grid recomputation, 2D region command mode,
 *                   per-tile stance override table, and batch unit commands.
 */
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

/* Computes sight radius of building `tile_def_idx` with elevation
 * scaling and region bonus. */
i16 vis_bldg_sight_radius(GameEngine &engine, i16 tile_def_idx)
{
    const WorldState &world = engine.world();
    const TileDef *td = &world.tile_defs[static_cast<u16>(tile_def_idx)];
    i16 radius = kBldgDefs[td->bldg_id].sight_radius;
    u8 slope = render3d_tile_slope_class(engine, td->x, td->y);
    if (slope == 3) {
        radius = static_cast<i16>((radius * 3) >> 1);
    } else if (slope == 4) {
        radius = static_cast<i16>(radius << 1);
    }
    u8 owner = td->region_idx;
    if (owner != 0xFFU && (world.regions[owner]->flags & to_raw(RegionFlag::Observatory)) != 0) {
        radius = static_cast<i16>(radius + 5);
    }
    return radius;
}

/* Recomputes bit 3 (0x0008, currently visible) of `world.map_flags` from
 * all friendly units and lookout buildings when `world.units_dirty`. */
void cmd_clear_mode(GameEngine &engine)
{
    WorldState &world = engine.world_mut();

    if (!world.units_dirty) {
        return;
    }
    world.units_dirty = 0;

    gfx_map_flags_and_rect(world.map_flags.data(), 0, 0, 0x93, 0x3B, 0xFFF7U);

    for (u16 i = 0; i < world.unit_count; i++) {
        const Unit *u = &world.units[i];
        u8 utype = u->unit_type;
        if (kUnitDefs[utype].side == 0) {
            i16 rad;
            if (utype == 3) {
                rad = 15;
            } else if (utype == 11) {
                rad = 8;
            } else {
                rad = 5;
            }
            i16 ux = u->x;
            i16 uy = u->y;
            i16 x1 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux - rad * 2)) - 2);
            i16 x2 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux + rad * 2)) + 1);
            if (x1 < 0) x1 = 0;
            if (x2 > 0x93) x2 = 0x93;
            i16 y1 = static_cast<i16>(uy - rad);
            i16 y2 = static_cast<i16>(uy + rad);
            if (y1 < 0) y1 = 0;
            if (y2 > 0x3B) y2 = 0x3B;
            gfx_map_flags_or_rect(world.map_flags.data(), x1, y1, x2, y2, 8);
        }
    }

    for (u16 i = 0xF8U; i < world.tile_def_count; i++) {
        const TileDef *td = &world.tile_defs[i];
        if (kBldgDefs[td->bldg_id].sight_radius != 0) {
            u8 owner = td->region_idx;
            if (owner != 0xFFU && world.regions[owner]->side == 0) {
                i16 rad = vis_bldg_sight_radius(engine, static_cast<i16>(i));
                i16 ux = td->x;
                i16 uy = td->y;
                i16 x1 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux - rad * 2)) - 2);
                i16 x2 = static_cast<i16>(offscreen_tile_to_map_x(static_cast<i16>(ux + rad * 2)) + 1);
                if (x1 < 0) x1 = 0;
                if (x2 > 0x93) x2 = 0x93;
                i16 y1 = static_cast<i16>(uy - rad);
                i16 y2 = static_cast<i16>(uy + rad);
                if (y1 < 0) y1 = 0;
                if (y2 > 0x3B) y2 = 0x3B;
                gfx_map_flags_or_rect(world.map_flags.data(), x1, y1, x2, y2, 8);
            }
        }
    }
}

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
    reg_idx = (u8)app.world.party_exists[party];
    if (reg_idx == 0xFFU) {
        return;
    }
    cls = app.world.regions[reg_idx]->char_class;
    if (cls == -1) {
        return;
    }

    msg_show_vga(app, 
        AssetStore::sprintf(
            msg_buf,
            "Define region to command %s loyal to %s.",
            kClassPlural[cls],
            app.world.regions[reg_idx]->name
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
    saved_bg = sprite_capture_rle(app, app.screen_fb(), 12, 7, 222, 150);
    app.cursor.show(&rect);

    off_fb = (u8 *)app.assets.alloc(0xFA0FUL);

    prev_mx = mx;
    prev_my = my;
    kx = (i16)((app.world.map_seed_y - app.hud.view_2d_x) * 2 + 7);
    ky = (i16)((app.world.map_seed_x - app.hud.view_2d_y) * 3 + 8);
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
            sprite_blit_rle(app, saved_bg, 0x08CCU, off_fb);
            sprite_blit_clipped(app, app.assets.cursor_entries[3], (i16)(kx - 6), (i16)(ky - 5), &rect, 0);
            app.cursor.show(&rect);
            render3d_copy_rect(app, &rect);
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
                sprite_blit_rle(app, saved_bg, 0x08CCU, off_fb);
                gfx_draw_line_raw(x1, y1, x2, y1, 0xFF, off_fb);
                gfx_draw_line_raw(x1, y1, x1, y2, 0xFF, off_fb);
                gfx_draw_line_raw(x2, y1, x2, y2, 0xFF, off_fb);
                gfx_draw_line_raw(x1, y2, x2, y2, 0xFF, off_fb);
                app.cursor.show(&rect);
                render3d_copy_rect(app, &rect);
                app.cursor.flush();
                app.plat.video.present();

                ty2 = (i16)((y2 - 9) / 3 + app.hud.view_2d_y);
                tx2 = (i16)((app.hud.view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
                ty1 = (i16)((y1 - 9) / 3 + app.hud.view_2d_y);
                tx1 = (i16)((app.hud.view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
                if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
                if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

                found = 0;
                for (i = 0; i < app.world.unit_count; i++) {
                    u = &app.world.units[i];
                    if (u->region_idx == reg_idx &&
                        u->x >= tx1 && u->x <= tx2 &&
                        u->y >= ty1 && u->y <= ty2) {
                        found++;
                    }
                }

                msg_reset_timer(app);
                msg_show_modal(app, 
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s loyal to %s found. Left click: set triangles. R: ready. U: unassign. H: home. Right click: abort.",
                        (int)found,
                        kClassUnitNames[cls],
                        combat_plural_s(found),
                        build_menu_fit_text(fit_buf, app.world.regions[reg_idx]->name, app.assets.font, 0x43, 3)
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
            for (i = 0; i < app.world.unit_count; i++) {
                u = &app.world.units[i];
                if (u->region_idx == reg_idx &&
                    u->x >= tx1 && u->x <= tx2 &&
                    u->y >= ty1 && u->y <= ty2) {
                    if (action < 2U) {
                        cmd_set_tile_stance(app, party, u->x, u->y);
                    } else {
                        cmd_apply_unit(app, (char)action, (i16)i, dirty_parties);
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
            msg_reset_timer(app);

            if (action == 1U) {
                msg_show_vga(app, 
                    AssetStore::sprintf(
                        msg_buf,
                        "Priorities adjusted for %d %s%s.",
                        (int)found, kClassUnitNames[cls], combat_plural_s(found)
                    )
                );
            } else if (action == 2U) {
                msg_show_vga(app, 
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s unassigned.",
                        (int)found, kClassUnitNames[cls], combat_plural_s(found)
                    )
                );
            } else if (action == 3U) {
                msg_show_vga(app, 
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s readied.",
                        (int)found, kClassUnitNames[cls], combat_plural_s(found)
                    )
                );
            } else if (action == 4U) {
                msg_show_vga(app, 
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s homed.",
                        (int)found, kClassUnitNames[cls], combat_plural_s(found)
                    )
                );
            }
            wait_ticks(app, (u32)app.config.msg_delay * 2UL + 36UL);
            goto cleanup;
        }
    }

abort_sel:
    app.cursor.hide(&app.hud.screen_rect);
    msg_show_vga(app, "Region selection aborted.");

cleanup:
    rect.fb = off_fb;
    sprite_blit_rle(app, saved_bg, 0x08CCU, off_fb);
    app.cursor.show(&rect);
    render3d_copy_rect(app, &rect);
    app.cursor.flush();
    app.plat.video.present();
    app.assets.free(saved_bg);
    app.assets.free(off_fb);
    app.cursor.hide(&app.hud.screen_rect);
}

/* Updates the 19-byte stance override entry for `(x, y)` in engine_ctx().world.tile_orders. */
void cmd_set_tile_stance(GameApp &app, u8 party, i16 x, i16 y)
{
    TileOrderRec rec;
    i16 mx;
    u16 i;

    mx = offscreen_tile_to_map_x(x);
    for (i = 0; i < app.world.tile_order_count; i++) {
        if (offscreen_tile_to_map_x(app.world.tile_orders[i].x) == mx &&
            app.world.tile_orders[i].y == y) {
            rec = app.world.tile_orders[i];
            break;
        }
    }

    if (i >= app.world.tile_order_count) {
        rec = app.world.default_stance;
    }

    rec.x = app.world.map_seed_y;
    rec.y = app.world.map_seed_x;
    rec.stance_x[party] = app.world.cur_stance.stance_x[party];
    rec.stance_y[party] = app.world.cur_stance.stance_y[party];

    if (i < app.world.tile_order_count) {
        if (i + 1U < app.world.tile_order_count) {
            memmove(&app.world.tile_orders[i], &app.world.tile_orders[i + 1],
                    (size_t)(app.world.tile_order_count - i - 1U) * sizeof(TileOrderRec));
        }
        app.world.tile_order_count--;
        if (memcmp(&app.world.default_stance, &rec, sizeof(TileOrderRec)) == 0) {
            return;
        }
    } else {
        if (memcmp(&app.world.default_stance, &rec, sizeof(TileOrderRec)) == 0) {
            return;
        }
        if (app.world.tile_order_count >= 300U) {
            memmove(&app.world.tile_orders[0], &app.world.tile_orders[1], 299U * sizeof(TileOrderRec));
            app.world.tile_order_count = 299;
        }
    }

    rec.x = mx;
    rec.y = y;
    app.world.tile_orders[app.world.tile_order_count] = rec;
    app.world.tile_order_count++;
}

/* Applies Unassign (2), Ready (3), or Home (4) to `unit_idx`. */
void cmd_apply_unit(GameApp &app, char cmd, i16 unit_idx, char *dirty_parties)
{
    Unit *u = &app.world.units[(u16)unit_idx];

    u->order_flags &= (u8)~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Home) | to_raw(UnitOrder::Rally));
    if (cmd == 3) {
        u->order_flags |= to_raw(UnitOrder::Ready);
        sim_update_unit_order(app.engine, unit_idx, 0, 0, dirty_parties);
    } else if (cmd == 4) {
        u->order_flags |= to_raw(UnitOrder::Home);
        u->home_x = u->x;
        u->home_y = u->y;
        u->order_flags &= (u8)~(to_raw(UnitOrder::Ready) | to_raw(UnitOrder::Rally));
        sim_update_unit_order(app.engine, unit_idx, 0, 0, dirty_parties);
    }
}

} // namespace stronghold
