/*
 * entity_renderer.cpp: Read-only BattleFrameSnapshot entity, combat-star,
 *                      status-FX, projectile, lightning/web-beam & sparkle renderer.
 */
#include <cstdio>
#include <cstdlib>

#include "plat_video.hpp"
#include "strong.hpp"

namespace stronghold {

u16 ent_get_terrain_y(GameApp &app, i16 x)
{
    if (x < 12) {
        x = 12;
    }
    if (x > 222) {
        x = 222;
    }
    return app.hud.terrain_y[static_cast<size_t>(x - 12)];
}

/* Renders an animated jagged lightning bolt between (x1, y1) and (x2, y2). */
void spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static constexpr i16 bolt_y[16] = { 0, -1, -2, -3, -1, 1, 3, 4, 2, 0, -1, 0, 1, 2, 1, 0 };

    if (x2 < x1) {
        i16 tmp = x1;
        x1 = x2;
        x2 = tmp;
        tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    if (x1 < clip->x1) x1 = clip->x1;
    if (x2 > clip->x2) x2 = clip->x2;
    if (x1 > x2) {
        return;
    }

    i16 step_y, rem_y;
    if (x1 == x2) {
        step_y = 0;
        rem_y = 0;
    } else {
        step_y = static_cast<i16>((y2 - y1) / (x2 - x1));
        rem_y = static_cast<i16>(std::abs(static_cast<int>(y2 - y1) % static_cast<int>(x2 - x1)));
    }
    const i16 sgn_y = geom_sign_i16(static_cast<i16>(y2 - y1));
    i16 err = static_cast<i16>((x2 - x1) >> 1);
    u8 k = 0U;

    for (i16 x = x1; x <= x2; x++) {
        const i16 yc = static_cast<i16>(y1 + bolt_y[(k + phase) & 0x0FU]);
        const i16 yt = static_cast<i16>(yc - 1);
        const i16 yb = static_cast<i16>(yc + 1);
        k++;

        if (yt >= clip->y1 && yt <= clip->y2) {
            clip->fb[static_cast<i32>(yt) * 320 + x] = 0x0CU;
        }
        if (yc >= clip->y1 && yc <= clip->y2) {
            clip->fb[static_cast<i32>(yc) * 320 + x] = 0x0FU;
        }
        if (yb >= clip->y1 && yb <= clip->y2) {
            clip->fb[static_cast<i32>(yb) * 320 + x] = 0x0CU;
        }

        y1 = static_cast<i16>(y1 + step_y);
        err = static_cast<i16>(err + rem_y);
        if (err >= x2 - x1) {
            y1 = static_cast<i16>(y1 + sgn_y);
            err = static_cast<i16>(err - (x2 - x1));
        }
    }
}

/* Renders a speckled web/ray beam between (x1, y1) and (x2, y2). */
void spell_draw_web_beam(GameApp &app, i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static constexpr u8 beam_top[16] = {  0,  0,  4, 12, 13, 13, 13, 13, 12,  4,  0,  0,  0,  0,  0,  0 };
    static constexpr u8 beam_mid[16] = { 13, 13, 13, 13, 12,  4,  4, 12, 13, 13, 13, 13, 12,  4,  4, 12 };
    static constexpr u8 beam_bot[16] = { 12,  4,  0,  0,  0,  0,  0,  0,  0,  0,  4, 12, 13, 13, 13, 13 };

    if (x2 < x1) {
        i16 tmp = x1;
        x1 = x2;
        x2 = tmp;
        tmp = y1;
        y1 = y2;
        y2 = tmp;
    }
    if (x1 < clip->x1) x1 = clip->x1;
    if (x2 > clip->x2) x2 = clip->x2;
    if (x1 > x2) {
        return;
    }

    i16 step_y, rem_y;
    if (x1 == x2) {
        step_y = 0;
        rem_y = 0;
    } else {
        step_y = static_cast<i16>((y2 - y1) / (x2 - x1));
        rem_y = static_cast<i16>(std::abs(static_cast<int>(y2 - y1) % static_cast<int>(x2 - x1)));
    }
    const i16 sgn_y = geom_sign_i16(static_cast<i16>(y2 - y1));
    i16 err = static_cast<i16>((x2 - x1) >> 1);
    u8 k = phase;

    for (i16 x = x1; x <= x2; x++) {
        const i16 yt = static_cast<i16>(y1 - 1);
        const i16 yb = static_cast<i16>(y1 + 1);
        k = static_cast<u8>((k + 1U) & 0x0FU);

        if (yt >= clip->y1 && yt <= clip->y2 &&
            beam_top[k] != 0U && app.hud.visual_rng.range(3U) == 0U) {
            clip->fb[static_cast<i32>(yt) * 320 + x] = beam_top[k];
        }
        if (y1 >= clip->y1 && y1 <= clip->y2 &&
            beam_mid[k] != 0U && app.hud.visual_rng.range(3U) == 0U) {
            clip->fb[static_cast<i32>(y1) * 320 + x] = beam_mid[k];
        }
        if (yb >= clip->y1 && yb <= clip->y2 &&
            beam_bot[k] != 0U && app.hud.visual_rng.range(3U) == 0U) {
            clip->fb[static_cast<i32>(yb) * 320 + x] = beam_bot[k];
        }

        y1 = static_cast<i16>(y1 + step_y);
        err = static_cast<i16>(err + rem_y);
        if (err >= x2 - x1) {
            y1 = static_cast<i16>(y1 + sgn_y);
            err = static_cast<i16>(err - (x2 - x1));
        }
    }
}

/* Renders overlay status/spell FX sprite for one BattleEntityDrawCmd. */
static void ent_draw_fx_cmd(GameApp &app, const BattleEntityDrawCmd &cmd,
                            AnimTable *unit_tbl, const AnimSpec *base_spr, RectBuf *clip)
{
    if (cmd.fx_id == 0U || base_spr == nullptr) {
        return;
    }

    AnimTable *at = (unit_tbl->specs[cmd.fx_id] == nullptr) ? app.assets.fx_anim_table : unit_tbl;
    u8 *frame_hdr = static_cast<u8 *>(app.assets.get_frame(at->frames[cmd.fx_id], cmd.fx_frame));

    i16 sy;
    if (cmd.fx_id == 13U) {
        sy = cmd.screen_y;
    } else if (cmd.fx_id == 12U) {
        sy = static_cast<i16>(cmd.screen_y - base_spr->anchor_y);
    } else {
        sy = static_cast<i16>(cmd.screen_y - (base_spr->anchor_y >> 1));
    }

    sprite_blit(app, frame_hdr + 6, cmd.screen_x, sy, clip, 16, static_cast<char>(cmd.fx_flip));
}

/* Read-only battle frame renderer consuming BattleFrameSnapshot. */
void entity_renderer_draw_battle(GameApp &app, const BattleFrameSnapshot &snap)
{
    RectBuf clip = { 0x000C, 0x0007, 0x00DE, 0x0096, app.hud.combat_msg_fb };

    app.config.sub_err = 0x2BU;
    if (app.config.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(app.config.sub_err));
    }

    sprite_blit_rle(app, app.hud.view_save_top, 0x08CCU, app.hud.combat_msg_fb);
    sprite_blit_rle(app, app.hud.view_save_bot, 0x618CU, app.hud.combat_msg_fb);

    app.config.sub_err = 0x2CU;
    build_draw_3d_overlays(app, &clip);

    for (u8 i = 0U; i < snap.count; i++) {
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        const UnitDef *udef = &kUnitDefs[cmd.unit_type];
        AnimTable *tbl = app.assets.resolve_anim_table(cmd.unit_type, cmd.anim_variant);
        const AnimSpec *spec = unit_anim_spec(udef, cmd.frame_idx);
        u8 *frame = static_cast<u8 *>(app.assets.get_frame(tbl->frames[cmd.frame_idx],
                                                           static_cast<u8>(cmd.frame_num)));

        if ((cmd.status_flags & to_raw(EntStatus::Stoned)) != 0U) {
            sprite_blit_tinted(app, frame + 6, cmd.screen_x, cmd.screen_y,
                               &clip, 0x10, static_cast<char>(cmd.facing), 0xFF, 0, 0);
        } else if (cmd.state == 0U) {
            sprite_blit(app, frame + 6, cmd.screen_x, cmd.screen_y,
                        &clip, 0x10, static_cast<char>(cmd.facing));
            if ((cmd.status_flags & (to_raw(EntStatus::Turned) | to_raw(EntStatus::Charmed) | to_raw(EntStatus::Held))) != 0U) {
                sprite_blit(app, app.assets.combat_stars[cmd.action_timer & 3U],
                            cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                            &clip, 0x10, 0);
            }
        } else if (cmd.state == 1U) {
            if ((udef->flags3 & UDEF3_BURROWER) == 0U) {
                sprite_blit(app, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
                sprite_blit(app, app.assets.combat_stars[cmd.action_timer & 3U],
                            cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                            &clip, 0x10, 0);
            } else {
                sprite_blit(app, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
            }
        } else if (cmd.state == 2U) {
            if (cmd.frame_idx == 0x12U) {
                sprite_blit(app, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
            } else {
                sprite_blit_tinted(app, frame + 6, cmd.screen_x, cmd.screen_y,
                                   &clip, 0x10, static_cast<char>(cmd.facing),
                                   1, static_cast<u8>(cmd.action_timer * 25U),
                                   static_cast<u8>(app.hud.visual_rng.range(0x100U)));
            }
        }

        if (cmd.fx_id != 0U) {
            ent_draw_fx_cmd(app, cmd, tbl, spec, &clip);
        }

        if (static_cast<i8>(cmd.proj_frame) != -1) {
            if (cmd.spell_id == 0U || kSpells[cmd.spell_id - 1U].fx_anim != 0U) {
                const u8 fx_anim = (cmd.spell_id == 0U) ? 6U : kSpells[cmd.spell_id - 1U].fx_anim;
                AnimTable *fx_tbl = (tbl->specs[fx_anim] == nullptr) ? app.assets.fx_anim_table : tbl;
                u8 *p_fr = static_cast<u8 *>(app.assets.get_frame(fx_tbl->frames[fx_anim], cmd.proj_frame));
                sprite_blit(app, p_fr + 6, cmd.proj_x, static_cast<i16>(cmd.proj_y),
                            &clip, 0x10, static_cast<char>(cmd.proj_facing));
            } else {
                const AnimSpec *sp = (cmd.is_flying == 0U)
                                         ? unit_anim_spec(udef, 3U)
                                         : unit_anim_spec(udef, 4U);
                const i16 bsx = (cmd.facing == 0U)
                                    ? static_cast<i16>(cmd.screen_x + sp->proj_off_x)
                                    : static_cast<i16>(cmd.screen_x - sp->proj_off_x);
                if (cmd.spell_id == 1U) {
                    if (cmd.proj_frame < 0xFCU) {
                        spell_draw_lightning(bsx, static_cast<i16>(sp->proj_off_y + cmd.screen_y),
                                             cmd.target_screen_x,
                                             static_cast<i16>(cmd.target_screen_y - (cmd.target_anchor_y >> 1)),
                                             &clip, cmd.proj_frame);
                    }
                    sprite_blit(app, app.assets.spell_bolts[cmd.proj_frame & 3U],
                                cmd.target_screen_x,
                                static_cast<i16>(cmd.target_screen_y - (cmd.target_anchor_y >> 1)),
                                &clip, 16, 0);
                } else {
                    const i16 tx = (cmd.beam_flip == 0U)
                                       ? static_cast<i16>(cmd.target_screen_x - 8)
                                       : static_cast<i16>(cmd.target_screen_x + 8);
                    if (cmd.proj_frame < 0xFBU) {
                        spell_draw_web_beam(app, bsx, static_cast<i16>(sp->proj_off_y + cmd.screen_y),
                                            tx, static_cast<i16>(cmd.target_screen_y - 6),
                                            &clip, static_cast<u8>(cmd.proj_frame << 1));
                    }
                    if (cmd.proj_frame >= 0xF9U) {
                        u8 *fr = static_cast<u8 *>(app.assets.get_frame(app.assets.fx_anim_table->frames[13],
                                                                        static_cast<u8>(cmd.proj_frame + 7U)));
                        sprite_blit(app, fr + 6, cmd.target_screen_x, cmd.target_screen_y,
                                    &clip, 16, static_cast<char>(cmd.beam_flip));
                    }
                }
            }
        }
    }

    app.config.sub_err = 0x3AU;
    if (app.config.debug_flag != 0U) {
        std::printf("%d \r", static_cast<int>(app.config.sub_err));
    }
    render3d_draw_front_walls(app, &clip);
    combat_debug_draw_grids(app);
}

/* Classic combined step + render helper. */
void battle_render_entities(GameApp &app)
{
    battle_step_entities(app.engine);
    entity_renderer_draw_battle(app, app.engine.last_battle_snapshot());
}

/* Captures viewport backdrop strips, syncs visible entities, and renders them. */
void ent_draw_all(GameApp &app)
{
    if (app.hud.view_save_top != nullptr) {
        app.assets.free(app.hud.view_save_top);
        app.hud.view_save_top = nullptr;
    }
    if (app.hud.view_save_bot != nullptr) {
        app.assets.free(app.hud.view_save_bot);
        app.hud.view_save_bot = nullptr;
    }

    app.config.sub_err = 0x28U;
    app.audio.purge(static_cast<char>(app.config.suppress_msgs == 0U));

    app.hud.view_save_top = sprite_capture_rle(app, app.hud.view_rect.fb, 12, 7, 222, 77);
    app.hud.view_save_bot = sprite_capture_rle(app, app.hud.view_rect.fb, 12, 78, 222, 150);
    app.config.sub_err = 0x29U;

    app.hud.combat_msg_fb = app.hud.view_rect.fb;
    app.config.sub_err = 0x2AU;

    app.engine.sync_and_step_battle();
    entity_renderer_draw_battle(app, app.engine.last_battle_snapshot());
}

/* Double-buffers one animation tick of the 3D viewport entities to screen. */
void ent_step_all(GameApp &app)
{
    RectBuf view_clip = { 12, 7, 222, 150, app.screen_fb() };

    app.battle.ent_map_dirty = 0U;
    if (ent_any_anim_active(app.engine) != 0U) {
        app.battle.ent_anim_active = 1U;
    }

    if (app.battle.ent_anim_active != 0U && app.hud.map_overlay_mode == 0U) {
        app.battle.ent_frame_skip++;
        if (app.battle.ent_frame_skip >= 3U) {
            app.hud.fli_buf = app.assets.alloc(0xFA0FUL);
            app.hud.combat_msg_fb = static_cast<u8 *>(app.hud.fli_buf);
            view_clip.fb = app.hud.combat_msg_fb;

            if (ent_any_anim_active(app.engine) == 0U) {
                app.battle.ent_anim_active = 0U;
            }
            battle_render_entities(app);
            app.battle.ent_frame_skip = 0U;
            ent_draw_sparkle(app);

            app.cursor.show(&view_clip);
            gfx_blit_rect(12, 7, 222, 150, app.hud.combat_msg_fb, app.screen_fb());
            app.plat.video.present_rect(12, 7, 222, 150);
            app.cursor.flush();
            app.assets.free(app.hud.fli_buf);
            app.hud.fli_buf = nullptr;

            if (app.battle.ent_map_dirty != 0U) {
                render3d_refresh_2d_views(app);
            }
        }
    }
}

/* Blits the active selection sparkle frame into combat_msg_fb. */
void ent_draw_sparkle(GameApp &app)
{
    if (app.hud.sparkle_suppress != 0U && app.hud.sparkle_frame != 0U && app.hud.sparkle_frame <= 4U) {
        sprite_blit_rle(app, app.assets.star_sparkle[app.hud.sparkle_frame - 1U],
                        static_cast<u16>(static_cast<i32>(app.battle.sel_ent_y) * 320 + app.battle.sel_ent_x),
                        app.hud.combat_msg_fb);
        app.hud.sparkle_frame++;
        if (app.hud.sparkle_frame > 4U) {
            app.hud.sparkle_frame = 0U;
        }
    }
}

} // namespace stronghold
