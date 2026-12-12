/*
 * cmd_controller.cpp: CommandController — interactive 2D region command mode
 *                     (pure visibility & batch unit commands live in
 *                     src/core/unit_commands.cpp).
 */
#include <cstring>

#include "command_controller.hpp"
#include "asset_store.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "gfx.hpp"
#include "hud_state.hpp"
#include "mouse_cursor.hpp"
#include "platform.hpp"
#include "renderer.hpp"
#include "ui_controller.hpp"

namespace stronghold {

/* Processes keyboard cursor movement and action hotkeys in 2D region
 * command mode. Returns 1 to abort, 0 to continue. */
u8 CommandController::handle_region_key(i16 *x, i16 *y, u8 *action)
{
    u16 key;

    ui_.view_input().tick_fx();
    if (!ui_.plat().input.kbhit()) {
        return 0;
    }

    do {
        key = ui_.hud_input().wait_debug_key();
    } while (ui_.plat().input.kbhit());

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
            *y = static_cast<i16>(*y - 3);
        } else {
            *y = static_cast<i16>((static_cast<u16>(*y - 7) % 3U) + 7U);
        }
        return 0;

    case Key::Left:
    case Key::NumLeft:
        if (*x >= 21) {
            *x = static_cast<i16>(*x - 8);
        } else {
            *x = static_cast<i16>(((*x - 12) & 7) + 12);
        }
        return 0;

    case Key::Down:
    case Key::NumDown:
        if (*y + 3 < 0x96) {
            *y = static_cast<i16>(*y + 3);
        } else {
            *y = static_cast<i16>(0x96 - static_cast<i16>(static_cast<u16>(0x96 - *y) % 3U));
        }
        return 0;

    case Key::Right:
    case Key::NumRight:
        if (*x + 8 < 0xDE) {
            *x = static_cast<i16>(*x + 8);
        } else {
            *x = static_cast<i16>(0xDE - ((0xDE - *x) & 7));
        }
        return 0;

    case Key::PgUp:
    case Key::NumPgUp:
        if (*y >= 32) {
            *y = static_cast<i16>(*y - 24);
        } else {
            *y = static_cast<i16>((static_cast<u16>(*y - 7) % 3U) + 7U);
        }
        return 0;

    case Key::Home:
    case Key::NumHome:
        if (*x >= 45) {
            *x = static_cast<i16>(*x - 32);
        } else {
            *x = static_cast<i16>(((*x - 12) & 7) + 12);
        }
        return 0;

    case Key::PgDn:
    case Key::NumPgDn:
        if (*y + 24 < 0x96) {
            *y = static_cast<i16>(*y + 24);
        } else {
            *y = static_cast<i16>(0x96 - static_cast<i16>(static_cast<u16>(0x96 - *y) % 3U));
        }
        return 0;

    case Key::End:
    case Key::NumEnd:
        if (*x + 32 < 0xDE) {
            *x = static_cast<i16>(*x + 32);
        } else {
            *x = static_cast<i16>(0xDE - ((0xDE - *x) & 7));
        }
        return 0;

    default:
        return 1;
    }
}

/* Interactive 2D drag-box unit command selector for `party`. */
void CommandController::command_region(u8 party)
{
    char fit_buf[120];
    char msg_buf[240];
    u8 dirty_parties[5];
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
    RectBuf rect;
    Unit *u;

    if (!ui_.hud().map_overlay_mode) {
        return;
    }

    WorldState &world = ui_.engine().world_mut();
    ui_.cursor().show(&ui_.hud().screen_rect);
    reg_idx = static_cast<u8>(world.party_exists[party]);
    if (reg_idx == 0xFFU) {
        return;
    }
    cls = world.regions[reg_idx]->char_class;
    if (cls == -1) {
        return;
    }

    ui_.msg_wait().show_vga(
        AssetStore::sprintf(
            msg_buf,
            "Define region to command %s loyal to %s.",
            kClassPlural[cls],
            world.regions[reg_idx]->name
        )
    );

    while (ui_.cursor().poll(&mx, &my)) {
        ui_.plat().input.idle();
    }
    while (ui_.plat().input.kbhit()) {
        (void)ui_.hud_input().wait_debug_key();
    }

    rect = ui_.hud().view_rect;
    rect.fb = ui_.screen_fb();
    ui_.cursor().hide(&rect);
    ScopedAssetPtr<u8> saved_bg{ ui_.assets(),
                                 ui_.renderer().blitter().capture_rle(ui_.screen_fb(), 12, 7, 222, 150) };
    ui_.cursor().show(&rect);

    auto off_fb = ScopedAssetPtr<u8>::alloc(ui_.assets(), 0xFA0FUL);

    prev_mx = mx;
    prev_my = my;
    kx = static_cast<i16>((world.map_seed_y - ui_.hud().view_2d_x) * 2 + 7);
    ky = static_cast<i16>((world.map_seed_x - ui_.hud().view_2d_y) * 3 + 8);
    x1 = kx;
    y1 = ky;
    prev_kx = -1;
    prev_ky = -1;
    action = 0;
    ui_.cursor().wait_aborted = 0;

    do {
        if (handle_region_key(&kx, &ky, &action)) {
            goto abort_sel;
        }
        if (kx != prev_kx || ky != prev_ky) {
            prev_kx = kx;
            x1 = kx;
            prev_ky = ky;
            y1 = ky;
            rect.fb = off_fb.get();
            ui_.renderer().blitter().blit_rle(saved_bg.get(), 0x08CCU, off_fb.get());
            ui_.renderer().blitter().blit_clipped(ui_.assets().cursor_entries[3], static_cast<i16>(kx - 6), static_cast<i16>(ky - 5), &rect, 0);
            ui_.cursor().show(&rect);
            ui_.renderer().terrain3d().copy_rect(&rect);
            ui_.cursor().flush();
            ui_.plat().video.present();
        }
        if (action == 0) {
            action = ui_.cursor().poll(&mx, &my);
        }
        if (ui_.cursor().wait_aborted) {
            goto abort_sel;
        }
        if (mx != prev_mx || my != prev_my) {
            prev_mx = mx;
            x1 = mx;
            prev_my = my;
            y1 = my;
        }
        if (action == 0) {
            ui_.plat().input.idle();
        }
    } while (action == 0);

    if (x1 >= 12 && x1 <= 222 && y1 >= 7 && y1 <= 150) {
        while (ui_.cursor().poll(&mx, &my)) {
        }
        prev_x2 = -1;
        prev_y2 = -1;
        x2 = x1;
        y2 = y1;
        action = 0;

        do {
            if (handle_region_key(&kx, &ky, &action)) {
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
                rect.fb = off_fb.get();
                ui_.renderer().blitter().blit_rle(saved_bg.get(), 0x08CCU, off_fb.get());
                gfx_draw_line_raw(x1, y1, x2, y1, 0xFF, off_fb.get());
                gfx_draw_line_raw(x1, y1, x1, y2, 0xFF, off_fb.get());
                gfx_draw_line_raw(x2, y1, x2, y2, 0xFF, off_fb.get());
                gfx_draw_line_raw(x1, y2, x2, y2, 0xFF, off_fb.get());
                ui_.cursor().show(&rect);
                ui_.renderer().terrain3d().copy_rect(&rect);
                ui_.cursor().flush();
                ui_.plat().video.present();

                ty2 = static_cast<i16>((y2 - 9) / 3 + ui_.hud().view_2d_y);
                tx2 = static_cast<i16>((ui_.hud().view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
                ty1 = static_cast<i16>((y1 - 9) / 3 + ui_.hud().view_2d_y);
                tx1 = static_cast<i16>((ui_.hud().view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
                if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
                if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

                found = 0;
                for (i = 0; i < world.unit_count; i++) {
                    u = &world.units[i];
                    if (u->region_idx == reg_idx &&
                        u->x >= tx1 && u->x <= tx2 &&
                        u->y >= ty1 && u->y <= ty2) {
                        found++;
                    }
                }

                ui_.msg_wait().reset_timer();
                ui_.msg_wait().show_modal(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s loyal to %s found. Left click: set triangles. R: ready. U: unassign. H: home. Right click: abort.",
                        static_cast<int>(found),
                        kClassUnitNames[cls],
                        BattleSim::plural_s(found),
                        BuildMenu::fit_text(fit_buf, world.regions[reg_idx]->name, ui_.assets().font, 0x43, 3)
                    ),
                    ui_.screen_fb()
                );
            }

            prev_y2 = y2;
            prev_x2 = x2;
            if (action == 0) {
                action = ui_.cursor().poll(&mx, &my);
            }
            if (ui_.cursor().wait_aborted) {
                goto abort_sel;
            }
            if (mx != prev_mx || my != prev_my) {
                prev_mx = mx;
                prev_my = my;
                x2 = mx;
                y2 = my;
            }
            if (action == 0) {
                ui_.plat().input.idle();
            }
        } while (action == 0);

        ui_.cursor().hide(&ui_.hud().screen_rect);
        if (x2 >= 12 && x2 <= 222 && y2 >= 7 && y2 <= 150) {
            ty2 = static_cast<i16>((y2 - 9) / 3 + ui_.hud().view_2d_y);
            tx2 = static_cast<i16>((ui_.hud().view_2d_x + ((x2 - 12) >> 1) + 2) & ~3);
            ty1 = static_cast<i16>((y1 - 9) / 3 + ui_.hud().view_2d_y);
            tx1 = static_cast<i16>((ui_.hud().view_2d_x + ((x1 - 12) >> 1) + 2) & ~3);
            if (tx2 < tx1) { tmp = tx2; tx2 = tx1; tx1 = tmp; }
            if (ty2 < ty1) { tmp = ty2; ty2 = ty1; ty1 = tmp; }

            std::memset(dirty_parties, 0, sizeof(dirty_parties));
            found = 0;
            for (i = 0; i < world.unit_count; i++) {
                u = &world.units[i];
                if (u->region_idx == reg_idx &&
                    u->x >= tx1 && u->x <= tx2 &&
                    u->y >= ty1 && u->y <= ty2) {
                    if (action < 2U) {
                        ui_.engine().orders().set_tile_stance(party, u->x, u->y);
                    } else {
                        ui_.engine().orders().apply_unit(static_cast<char>(action), static_cast<i16>(i), dirty_parties);
                    }
                    found++;
                }
            }

            for (p = 0; p < 5; p++) {
                if (dirty_parties[p] != 0) {
                    ui_.view_input().redraw_party_slider(p);
                }
            }
            ui_.view_input().redraw_minimap();
            ui_.msg_wait().reset_timer();

            if (action == 1U) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "Priorities adjusted for %d %s%s.",
                        static_cast<int>(found), kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 2U) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s unassigned.",
                        static_cast<int>(found), kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 3U) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s readied.",
                        static_cast<int>(found), kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            } else if (action == 4U) {
                ui_.msg_wait().show_vga(
                    AssetStore::sprintf(
                        msg_buf,
                        "%d %s%s homed.",
                        static_cast<int>(found), kClassUnitNames[cls], BattleSim::plural_s(found)
                    )
                );
            }
            ui_.msg_wait().wait_ticks(static_cast<u32>(ui_.engine().config().msg_delay) * 2UL + 36UL);
            goto cleanup;
        }
    }

abort_sel:
    ui_.cursor().hide(&ui_.hud().screen_rect);
    ui_.msg_wait().show_vga("Region selection aborted.");

cleanup:
    rect.fb = off_fb.get();
    ui_.renderer().blitter().blit_rle(saved_bg.get(), 0x08CCU, off_fb.get());
    ui_.cursor().show(&rect);
    ui_.renderer().terrain3d().copy_rect(&rect);
    ui_.cursor().flush();
    ui_.plat().video.present();
    saved_bg.reset();
    off_fb.reset();
    ui_.cursor().hide(&ui_.hud().screen_rect);
}

} // namespace stronghold
