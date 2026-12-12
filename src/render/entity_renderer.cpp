/*
 * entity_renderer.cpp: Strictly read-only BattleFrameSnapshot entity,
 *                      combat-star, status-FX, projectile, lightning/web-beam
 *                      & sparkle renderer (owns visual_rng_ via GameRenderer).
 */
#include <cstdlib>

#include "data_tables.hpp"
#include "sim.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

void spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    EntityRenderer::draw_lightning(x1, y1, x2, y2, clip, phase);
}

u16 EntityRenderer::terrain_y(i16 x) const noexcept
{
    if (x < 12) {
        x = 12;
    }
    if (x > 222) {
        x = 222;
    }
    return hud_.terrain_y[static_cast<size_t>(x - 12)];
}

void EntityRenderer::draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static constexpr i16 bolt_y[16] = { 0, -1, -2, -3, -1, 1, 3, 4, 2, 0, -1, 0, 1, 2, 1, 0 };

    if (x2 < x1) {
        i16 tmp = x1; x1 = x2; x2 = tmp;
        tmp = y1; y1 = y2; y2 = tmp;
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

void EntityRenderer::draw_web_beam(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase)
{
    static constexpr u8 beam_top[16] = {  0,  0,  4, 12, 13, 13, 13, 13, 12,  4,  0,  0,  0,  0,  0,  0 };
    static constexpr u8 beam_mid[16] = { 13, 13, 13, 13, 12,  4,  4, 12, 13, 13, 13, 13, 12,  4,  4, 12 };
    static constexpr u8 beam_bot[16] = { 12,  4,  0,  0,  0,  0,  0,  0,  0,  0,  4, 12, 13, 13, 13, 13 };

    if (x2 < x1) {
        i16 tmp = x1; x1 = x2; x2 = tmp;
        tmp = y1; y1 = y2; y2 = tmp;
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
            beam_top[k] != 0U && visual_rng_.range(3U) == 0U) {
            clip->fb[static_cast<i32>(yt) * 320 + x] = beam_top[k];
        }
        if (y1 >= clip->y1 && y1 <= clip->y2 &&
            beam_mid[k] != 0U && visual_rng_.range(3U) == 0U) {
            clip->fb[static_cast<i32>(y1) * 320 + x] = beam_mid[k];
        }
        if (yb >= clip->y1 && yb <= clip->y2 &&
            beam_bot[k] != 0U && visual_rng_.range(3U) == 0U) {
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

void EntityRenderer::draw_fx_cmd(const BattleEntityDrawCmd &cmd, AnimTable *unit_tbl,
                                 const AnimSpec *base_spr, RectBuf *clip)
{
    if (cmd.fx_id == 0U || base_spr == nullptr) {
        return;
    }

    AnimTable *at = (unit_tbl->specs[cmd.fx_id] == nullptr) ? assets_.fx_anim_table : unit_tbl;
    u8 *frame_hdr = static_cast<u8 *>(assets_.get_frame(at->frames[cmd.fx_id], cmd.fx_frame));

    i16 sy;
    if (cmd.fx_id == 13U) {
        sy = cmd.screen_y;
    } else if (cmd.fx_id == 12U) {
        sy = static_cast<i16>(cmd.screen_y - base_spr->anchor_y);
    } else {
        sy = static_cast<i16>(cmd.screen_y - (base_spr->anchor_y >> 1));
    }

    sprite_blit(assets_, frame_hdr + 6, cmd.screen_x, sy, clip, 16, static_cast<char>(cmd.fx_flip));
}

void EntityRenderer::draw_debug_grids() const
{
    if (config_.debug_flag == 0U) {
        return;
    }
    u8 *fb = video_.screen_fb();
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            fb[0xED80U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(battle_.ent_grid_gnd[r][c] + 0x40U);
        }
    }
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            fb[0xEDF3U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(battle_.ent_grid_air[r][c] + 0x40U);
        }
    }
    video_.present();
}

void EntityRenderer::capture_view_backdrop()
{
    if (hud_.view_save_top != nullptr) {
        assets_.free(hud_.view_save_top);
        hud_.view_save_top = nullptr;
    }
    if (hud_.view_save_bot != nullptr) {
        assets_.free(hud_.view_save_bot);
        hud_.view_save_bot = nullptr;
    }
    hud_.view_save_top = sprite_capture_rle(assets_, hud_.view_rect.fb, 12, 7, 222, 77);
    hud_.view_save_bot = sprite_capture_rle(assets_, hud_.view_rect.fb, 12, 78, 222, 150);
    hud_.combat_msg_fb = hud_.view_rect.fb;
}

void EntityRenderer::draw_battle(const BattleFrameSnapshot &snap, Terrain3DRenderer &terrain)
{
    (void)world_;
    RectBuf clip = { 0x000C, 0x0007, 0x00DE, 0x0096, hud_.combat_msg_fb };

    sprite_blit_rle(assets_, hud_.view_save_top, 0x08CCU, hud_.combat_msg_fb);
    sprite_blit_rle(assets_, hud_.view_save_bot, 0x618CU, hud_.combat_msg_fb);

    terrain.draw_3d_overlays(&clip);

    for (u8 i = 0U; i < snap.count; i++) {
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        const UnitDef *udef = &kUnitDefs[cmd.unit_type];
        AnimTable *tbl = assets_.resolve_anim_table(cmd.unit_type, cmd.anim_variant);
        const AnimSpec *spec = unit_anim_spec(udef, cmd.frame_idx);
        u8 *frame = static_cast<u8 *>(assets_.get_frame(tbl->frames[cmd.frame_idx],
                                                        static_cast<u8>(cmd.frame_num)));

        if ((cmd.status_flags & to_raw(EntStatus::Stoned)) != 0U) {
            sprite_blit_tinted(assets_, hud_, frame + 6, cmd.screen_x, cmd.screen_y,
                               &clip, 0x10, static_cast<char>(cmd.facing), 0xFF, 0, 0);
        } else if (cmd.state == 0U) {
            sprite_blit(assets_, frame + 6, cmd.screen_x, cmd.screen_y,
                        &clip, 0x10, static_cast<char>(cmd.facing));
            if ((cmd.status_flags & (to_raw(EntStatus::Turned) | to_raw(EntStatus::Charmed) | to_raw(EntStatus::Held))) != 0U) {
                sprite_blit(assets_, assets_.combat_stars[cmd.action_timer & 3U],
                            cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                            &clip, 0x10, 0);
            }
        } else if (cmd.state == 1U) {
            if ((udef->flags3 & UDEF3_BURROWER) == 0U) {
                sprite_blit(assets_, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
                sprite_blit(assets_, assets_.combat_stars[cmd.action_timer & 3U],
                            cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                            &clip, 0x10, 0);
            } else {
                sprite_blit(assets_, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
            }
        } else if (cmd.state == 2U) {
            if (cmd.frame_idx == 0x12U) {
                sprite_blit(assets_, frame + 6, cmd.screen_x, cmd.screen_y,
                            &clip, 0x10, static_cast<char>(cmd.facing));
            } else {
                sprite_blit_tinted(assets_, hud_, frame + 6, cmd.screen_x, cmd.screen_y,
                                   &clip, 0x10, static_cast<char>(cmd.facing),
                                   1, static_cast<u8>(cmd.action_timer * 25U),
                                   static_cast<u8>(visual_rng_.range(0x100U)));
            }
        }

        if (cmd.fx_id != 0U) {
            draw_fx_cmd(cmd, tbl, spec, &clip);
        }

        if (static_cast<i8>(cmd.proj_frame) != -1) {
            if (cmd.spell_id == 0U || kSpells[cmd.spell_id - 1U].fx_anim != 0U) {
                const u8 fx_anim = (cmd.spell_id == 0U) ? 6U : kSpells[cmd.spell_id - 1U].fx_anim;
                AnimTable *fx_tbl = (tbl->specs[fx_anim] == nullptr) ? assets_.fx_anim_table : tbl;
                u8 *p_fr = static_cast<u8 *>(assets_.get_frame(fx_tbl->frames[fx_anim], cmd.proj_frame));
                sprite_blit(assets_, p_fr + 6, cmd.proj_x, static_cast<i16>(cmd.proj_y),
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
                        draw_lightning(bsx, static_cast<i16>(sp->proj_off_y + cmd.screen_y),
                                       cmd.target_screen_x,
                                       static_cast<i16>(cmd.target_screen_y - (cmd.target_anchor_y >> 1)),
                                       &clip, cmd.proj_frame);
                    }
                    sprite_blit(assets_, assets_.spell_bolts[cmd.proj_frame & 3U],
                                cmd.target_screen_x,
                                static_cast<i16>(cmd.target_screen_y - (cmd.target_anchor_y >> 1)),
                                &clip, 16, 0);
                } else {
                    const i16 tx = (cmd.beam_flip == 0U)
                                       ? static_cast<i16>(cmd.target_screen_x - 8)
                                       : static_cast<i16>(cmd.target_screen_x + 8);
                    if (cmd.proj_frame < 0xFBU) {
                        draw_web_beam(bsx, static_cast<i16>(sp->proj_off_y + cmd.screen_y),
                                      tx, static_cast<i16>(cmd.target_screen_y - 6),
                                      &clip, static_cast<u8>(cmd.proj_frame << 1));
                    }
                    if (cmd.proj_frame >= 0xF9U) {
                        u8 *fr = static_cast<u8 *>(assets_.get_frame(assets_.fx_anim_table->frames[13],
                                                                     static_cast<u8>(cmd.proj_frame + 7U)));
                        sprite_blit(assets_, fr + 6, cmd.target_screen_x, cmd.target_screen_y,
                                    &clip, 16, static_cast<char>(cmd.beam_flip));
                    }
                }
            }
        }
    }

    terrain.draw_front_walls(&clip);
    draw_debug_grids();
}

void EntityRenderer::draw_sparkle(const BattleFrameSnapshot &snap)
{
    if (hud_.sparkle_suppress != 0U && hud_.sparkle_frame != 0U && hud_.sparkle_frame <= 4U) {
        const i16 sx = snap.sparkle_active ? snap.sparkle_x : battle_.sel_ent_x;
        const i16 sy = snap.sparkle_active ? snap.sparkle_y : battle_.sel_ent_y;
        sprite_blit_rle(assets_, assets_.star_sparkle[hud_.sparkle_frame - 1U],
                        static_cast<u16>(static_cast<i32>(sy) * 320 + sx),
                        hud_.combat_msg_fb);
        hud_.sparkle_frame++;
        if (hud_.sparkle_frame > 4U) {
            hud_.sparkle_frame = 0U;
        }
    }
}

} // namespace stronghold
