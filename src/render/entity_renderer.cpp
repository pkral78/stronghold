/*
 * entity_renderer.cpp: Strictly read-only BattleFrameSnapshot entity,
 *                      combat-star, status-FX, projectile, lightning/web-beam
 *                      & sparkle renderer (owns visual_rng_ via GameRenderer).
 */
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

#include "adnd_rules.hpp"
#include "data_tables.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

namespace {

UnitStatusTone resolve_status_tone(const BattleEntityDrawCmd &cmd) noexcept
{
    if ((cmd.status_flags & to_raw(EntStatus::Stoned)) != 0U) {
        return UnitStatusTone::Petrified;
    }
    if (cmd.state == 2U && cmd.frame_idx != 0x12U) {
        return UnitStatusTone::AlphaDeath;
    }
    if ((cmd.status_flags & to_raw(EntStatus::Charmed)) != 0U) {
        return UnitStatusTone::Charmed;
    }
    if ((cmd.status_flags & (to_raw(EntStatus::Held) | to_raw(EntStatus::Paralyzed))) != 0U) {
        return UnitStatusTone::Held;
    }
    if ((cmd.status_flags & to_raw(EntStatus::Turned)) != 0U) {
        return UnitStatusTone::Turned;
    }
    return UnitStatusTone::None;
}

SpellFxProfile fx_id_style(const BattleEntityDrawCmd &cmd) noexcept
{
    switch (cmd.fx_id) {
    case 10U: return spell_fx_profile(4U);               /* Fireball orange-red */
    case 11U: return (cmd.fx_spell_id != 0U)               /* Finger of Death / Death / Disintegrate; cyan-white fallback */
                         ? spell_fx_profile(cmd.fx_spell_id)
                         : SpellFxProfile{ 110U, 210U, 255U, 10U, 130U, 256U };
    case 12U: return spell_fx_profile(7U);               /* Sleep indigo */
    case 13U: return spell_fx_profile(8U);               /* Web translucent silver */
    case 16U: return spell_fx_profile(6U);               /* Hold Person amber-gold */
    default:  return SpellFxProfile{ 0U, 0U, 0U, 0U, 0U, 256U };
    }
}

u32 mix_vfx_seed(u32 v) noexcept
{
    v ^= v >> 16;
    v *= 0x7FEB352DU;
    v ^= v >> 15;
    v *= 0x846CA68BU;
    v ^= v >> 16;
    return v;
}

bool ability_casts_effect_shadow(AbilityVfxKind kind) noexcept
{
    switch (kind) {
    case AbilityVfxKind::FireCone:
    case AbilityVfxKind::LightningCone:
    case AbilityVfxKind::SolarNova:
    case AbilityVfxKind::RadiantSmite:
    case AbilityVfxKind::StarfallArrows:
    case AbilityVfxKind::RicochetArc:
    case AbilityVfxKind::TongueWhip:
        return true;
    default:
        return false;
    }
}

u8 sample_sun_vis_clamped(const std::array<u8, 211> &sun_vis_lut, i32 x) noexcept
{
    return sun_vis_lut[static_cast<size_t>(std::clamp<i32>(x - 12, 0, 210))];
}

} // namespace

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

    blitter_.blit(frame_hdr + 6, cmd.screen_x, sy, clip, 16, static_cast<char>(cmd.fx_flip));
}

void EntityRenderer::reset_battle_vfx() noexcept
{
    vfx_pool_.clear();
    prev_vfx_track_.fill(EntityVfxTrack{});
}

void EntityRenderer::ingest_battle_vfx_events(
    const BattleFrameSnapshot &snap,
    const std::array<bool, kMaxBattleEntities> &valid_mask) noexcept
{
    const u8 count = std::min<u8>(snap.count, static_cast<u8>(snap.cmds.size()));
    std::array<EntityVfxTrack, kMaxBattleEntities> next_track{};

    for (u8 i = 0U; i < count; i++) {
        if (!valid_mask[i]) {
            continue;
        }
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        const u32 key = (cmd.vfx_uid != 0U)
            ? static_cast<u32>(cmd.vfx_uid)
            : (0x10000U | static_cast<u32>(i));

        const EntityVfxTrack *prev = nullptr;
        for (size_t p = 0U; p < prev_vfx_track_.size(); p++) {
            if (prev_vfx_track_[p].valid && prev_vfx_track_[p].track_key == key) {
                prev = &prev_vfx_track_[p];
                break;
            }
        }

        const u8 prev_vfx       = (prev != nullptr) ? prev->ability_vfx : 0U;
        const u8 prev_vfx_timer = (prev != nullptr) ? prev->ability_vfx_timer : 0U;
        const u8 prev_hit_flash = (prev != nullptr) ? prev->hit_flash : 0U;
        const u8 prev_clash     = (prev != nullptr) ? prev->clash_spark : 0U;
        const u8 prev_cue       = (prev != nullptr) ? prev->prev_combat_cue : 0U;
        const u8 prev_cue_timer = (prev != nullptr) ? prev->prev_combat_cue_timer : 0U;

        if (cmd.clash_spark > prev_clash) {
            const u32 seed = mix_vfx_seed(
                (key * 97U) ^
                (static_cast<u32>(static_cast<u16>(cmd.clash_x)) * 37U) ^
                (static_cast<u32>(static_cast<u16>(cmd.clash_y)) * 73U) ^
                (anim_tick_ * 17U));
            vfx_pool_.spawn_clash_sparks(cmd.clash_x, cmd.clash_y,
                                         static_cast<i16>(terrain_y(cmd.clash_x)), seed);
        }

        if (cmd.hit_flash > prev_hit_flash) {
            const u32 seed = mix_vfx_seed(
                (key * 131U) ^
                (static_cast<u32>(static_cast<u16>(cmd.screen_x)) * 41U) ^
                (static_cast<u32>(static_cast<u16>(cmd.screen_y)) * 89U) ^
                (anim_tick_ * 29U));
            vfx_pool_.spawn_hit_sparks(cmd.screen_x, static_cast<i16>(cmd.screen_y - 8),
                                       static_cast<i16>(terrain_y(cmd.screen_x)),
                                       static_cast<u8>(cmd.facing ^ 1U), seed);
        }

        if (cmd.ability_vfx != 0U &&
            cmd.ability_vfx < static_cast<u8>(AbilityVfxKind::Count) &&
            cmd.ability_vfx_timer > 0U &&
            cmd.ability_vfx_count > 0U &&
            (cmd.ability_vfx != prev_vfx || cmd.ability_vfx_timer > prev_vfx_timer)) {
            const u8 pt_cnt = std::min<u8>(cmd.ability_vfx_count, 3U);
            const AbilityVfxKind kind = static_cast<AbilityVfxKind>(cmd.ability_vfx);
            for (u8 k = 0U; k < pt_cnt; k++) {
                const i16 hx = cmd.ability_vfx_x[k];
                const i16 hy = cmd.ability_vfx_y[k];
                const i16 gy = static_cast<i16>(terrain_y(hx));
                const u32 seed = mix_vfx_seed(
                    (key * 193U) ^
                    (static_cast<u32>(cmd.ability_vfx) * 97U) ^
                    (static_cast<u32>(static_cast<u16>(hx)) * 37U) ^
                    (static_cast<u32>(static_cast<u16>(hy)) * 73U) ^
                    (static_cast<u32>(k) * 311U));
                vfx_pool_.spawn_ability_burst(kind, cmd.screen_x, static_cast<i16>(cmd.screen_y - 10),
                                              hx, static_cast<i16>(hy - 8), gy, seed);
            }
        }

        if (cmd.combat_cue != 0U &&
            cmd.combat_cue_timer > 0U &&
            (cmd.combat_cue != prev_cue || cmd.combat_cue_timer > prev_cue_timer)) {
            const u32 seed = mix_vfx_seed(
                (key * 211U) ^
                (static_cast<u32>(cmd.combat_cue) * 97U) ^
                (static_cast<u32>(static_cast<u16>(cmd.screen_x)) * 43U) ^
                (static_cast<u32>(static_cast<u16>(cmd.screen_y)) * 83U) ^
                (anim_tick_ * 31U));
            const i16 cue_dir = (cmd.facing == 0U) ? 1 : -1;
            const i16 cue_x   = (cmd.combat_cue == static_cast<u8>(adnd::CombatCue::Block))
                ? static_cast<i16>(cmd.screen_x + cue_dir * 7)
                : cmd.screen_x;
            const i16 cue_y   = static_cast<i16>(cmd.screen_y - 10);
            vfx_pool_.spawn_combat_cue_burst(cmd.combat_cue, cue_x, cue_y,
                                             static_cast<i16>(terrain_y(cue_x)), seed);
        }

        next_track[i] = {
            key,
            cmd.ability_vfx,
            cmd.ability_vfx_timer,
            cmd.hit_flash,
            cmd.clash_spark,
            cmd.combat_cue,
            cmd.combat_cue_timer,
            true
        };
    }

    prev_vfx_track_ = next_track;
}

void EntityRenderer::capture_view_backdrop()
{
    reset_battle_vfx();
    hud_.view_save_top.reset();
    hud_.view_save_bot.reset();
    hud_.view_save_top.reset(assets_, blitter_.capture_rle(hud_.view_rect.fb, 12, 7, 222, 77));
    hud_.view_save_bot.reset(assets_, blitter_.capture_rle(hud_.view_rect.fb, 12, 78, 222, 150));
    hud_.combat_msg_fb = hud_.view_rect.fb;

    const u32 *tc_back = video_.truecolor_back_fb();
    if (config_.sota_terrain_3d != 0U && video_.supports_truecolor() && tc_back != nullptr) {
        static constexpr size_t kVpW = 211U;
        static constexpr size_t kVpH = 144U;
        if (tc_view_save_.size() != kVpW * kVpH) {
            tc_view_save_.resize(kVpW * kVpH);
        }
        for (i16 y = 7; y <= 150; y++) {
            std::memcpy(tc_view_save_.data() + static_cast<size_t>(y - 7) * kVpW,
                        tc_back + static_cast<size_t>(y) * 320U + 12U,
                        kVpW * sizeof(u32));
        }
        tc_view_save_valid_ = true;
    } else {
        tc_view_save_valid_ = false;
    }
}

void EntityRenderer::draw_fx_cmd_sota(const BattleEntityDrawCmd &cmd, AnimTable *unit_tbl,
                                      const AnimSpec *base_spr, u32 *rgb_fb,
                                      const RectBuf &clip, const u32 *pal_lut)
{
    if (cmd.fx_id == 0U || cmd.fx_id >= 22U || base_spr == nullptr || unit_tbl == nullptr) {
        return;
    }

    AnimTable *at = (unit_tbl->specs[cmd.fx_id] == nullptr) ? assets_.fx_anim_table : unit_tbl;
    if (at == nullptr || at->frames[cmd.fx_id] == nullptr) {
        return;
    }

    u8 *frame_hdr = static_cast<u8 *>(assets_.get_frame(at->frames[cmd.fx_id], cmd.fx_frame));
    i16 sy;
    if (cmd.fx_id == 13U) {
        sy = cmd.screen_y;
    } else if (cmd.fx_id == 12U) {
        sy = static_cast<i16>(cmd.screen_y - base_spr->anchor_y);
    } else {
        sy = static_cast<i16>(cmd.screen_y - (base_spr->anchor_y >> 1));
    }

    const SpellFxProfile fx_prof = fx_id_style(cmd);
    fx_compositor_.decode_sprite_scratch(blitter_, frame_hdr + 6, static_cast<char>(cmd.fx_flip));
    fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut, cmd.screen_x, sy,
                                  fx_prof.sprite_alpha_256,
                                  fx_prof.r, fx_prof.g, fx_prof.b,
                                  fx_prof.radius, fx_prof.intensity_256);
}

void EntityRenderer::draw_projectile_sota(const BattleEntityDrawCmd &cmd, const UnitDef *udef,
                                          AnimTable *tbl, const UnitFxProfile &prof,
                                          u32 *rgb_fb, const RectBuf &clip, const u32 *pal_lut)
{
    if (static_cast<i8>(cmd.proj_frame) == -1 || cmd.spell_id > 15U) {
        return;
    }

    if (cmd.spell_id == 0U || kSpells[cmd.spell_id - 1U].fx_anim != 0U) {
        const u8 fx_anim = (cmd.spell_id == 0U) ? 6U : kSpells[cmd.spell_id - 1U].fx_anim;
        if (fx_anim >= 22U) {
            return;
        }
        AnimTable *fx_tbl = (tbl == nullptr || tbl->specs[fx_anim] == nullptr) ? assets_.fx_anim_table : tbl;
        if (fx_tbl == nullptr || fx_tbl->frames[fx_anim] == nullptr) {
            return;
        }
        u8 *p_fr = static_cast<u8 *>(assets_.get_frame(fx_tbl->frames[fx_anim], cmd.proj_frame));
        fx_compositor_.decode_sprite_scratch(blitter_, p_fr + 6, static_cast<char>(cmd.proj_facing));
        if (cmd.spell_id == 0U) {
            const u8 inten = (prof.proj_glow_rad > 0U) ? 150U : 0U;
            fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut,
                                          cmd.proj_x, static_cast<i16>(cmd.proj_y), 256U,
                                          prof.proj_glow_r, prof.proj_glow_g, prof.proj_glow_b,
                                          prof.proj_glow_rad, inten);
        } else {
            const SpellFxProfile &sp_fx = spell_fx_profile(cmd.spell_id);
            fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut,
                                          cmd.proj_x, static_cast<i16>(cmd.proj_y),
                                          sp_fx.sprite_alpha_256,
                                          sp_fx.r, sp_fx.g, sp_fx.b,
                                          sp_fx.radius, sp_fx.intensity_256);
        }
        return;
    }

    const AnimSpec *sp = (cmd.is_flying == 0U)
                             ? unit_anim_spec(udef, 3U)
                             : unit_anim_spec(udef, 4U);
    if (sp == nullptr) {
        return;
    }

    const i16 bsx = (cmd.facing == 0U)
                        ? static_cast<i16>(cmd.screen_x + sp->proj_off_x)
                        : static_cast<i16>(cmd.screen_x - sp->proj_off_x);
    const i16 bsy = static_cast<i16>(sp->proj_off_y + cmd.screen_y);

    if (cmd.spell_id == 1U) {
        const i16 tx = cmd.target_screen_x;
        const i16 ty = static_cast<i16>(cmd.target_screen_y - (cmd.target_anchor_y >> 1));
        void *bolt_spr = assets_.spell_bolts[cmd.proj_frame & 3U];
        if (cmd.proj_frame < 0xFCU) {
            fx_compositor_.draw_lightning_tc(rgb_fb, clip, bsx, bsy, tx, ty,
                                             cmd.proj_frame, bolt_spr == nullptr);
        }
        if (bolt_spr != nullptr) {
            const SpellFxProfile &l_fx = spell_fx_profile(1U);
            fx_compositor_.decode_sprite_scratch(blitter_, bolt_spr, 0);
            fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut, tx, ty,
                                          l_fx.sprite_alpha_256,
                                          l_fx.r, l_fx.g, l_fx.b,
                                          l_fx.radius, l_fx.intensity_256);
        }
    } else {
        const i16 tx = (cmd.beam_flip == 0U)
                           ? static_cast<i16>(cmd.target_screen_x - 8)
                           : static_cast<i16>(cmd.target_screen_x + 8);
        if (cmd.proj_frame < 0xFBU) {
            fx_compositor_.draw_web_beam_tc(rgb_fb, clip, bsx, bsy,
                                            tx, static_cast<i16>(cmd.target_screen_y - 6),
                                            static_cast<u8>(cmd.proj_frame << 1));
        }
        if (cmd.proj_frame >= 0xF9U && assets_.fx_anim_table != nullptr &&
            assets_.fx_anim_table->frames[13] != nullptr) {
            u8 *fr = static_cast<u8 *>(assets_.get_frame(assets_.fx_anim_table->frames[13],
                                                         static_cast<u8>(cmd.proj_frame + 7U)));
            const SpellFxProfile &w_fx = spell_fx_profile(8U);
            fx_compositor_.decode_sprite_scratch(blitter_, fr + 6, static_cast<char>(cmd.beam_flip));
            fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut,
                                          cmd.target_screen_x, cmd.target_screen_y,
                                          w_fx.sprite_alpha_256,
                                          w_fx.r, w_fx.g, w_fx.b,
                                          w_fx.radius, w_fx.intensity_256);
        }
    }
}

void EntityRenderer::draw_battle_sota(const BattleFrameSnapshot &snap, Terrain3DRenderer &terrain,
                                      RectBuf &clip)
{
    anim_tick_++;

    blitter_.blit_rle(hud_.view_save_top.get(), 0x08CCU, hud_.combat_msg_fb);
    blitter_.blit_rle(hud_.view_save_bot.get(), 0x618CU, hud_.combat_msg_fb);

    u32 *rgb_fb = video_.truecolor_back_fb();
    static constexpr size_t kVpW = 211U;
    for (i16 y = 7; y <= 150; y++) {
        std::memcpy(rgb_fb + static_cast<size_t>(y) * 320U + 12U,
                    tc_view_save_.data() + static_cast<size_t>(y - 7) * kVpW,
                    kVpW * sizeof(u32));
    }

    terrain.draw_3d_overlays(&clip);

    struct ResolvedUnitDraw {
        const UnitDef       *udef    = nullptr;
        AnimTable           *tbl     = nullptr;
        const AnimSpec      *spec    = nullptr;
        const UnitFxProfile *prof    = nullptr;
        u8                  *frame   = nullptr;
        const RgbaSprite    *strip   = nullptr;
        u8                   sun_vis = 0U;
        bool                 valid   = false;
    };

    const SotaTerrain3D &sota    = terrain.sota();
    const u32           *pal_lut = sota.active_pal_lut();
    const u8             count   = std::min<u8>(snap.count, static_cast<u8>(snap.cmds.size()));
    if (count == 0U) {
        reset_battle_vfx();
        terrain.draw_front_walls(&clip);
        HudRenderer::draw_debug_grids(battle_, config_, video_);
        return;
    }

    std::array<ResolvedUnitDraw, kMaxBattleEntities> resolved{};
    std::array<bool, kMaxBattleEntities>             valid_mask{};
    for (u8 i = 0U; i < count; i++) {
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        if (cmd.unit_type >= 42U || cmd.frame_idx >= 22U) {
            continue;
        }
        const UnitDef  *udef = &kUnitDefs[cmd.unit_type];
        AnimTable      *tbl  = assets_.resolve_anim_table(cmd.unit_type, cmd.anim_variant);
        const AnimSpec *spec = unit_anim_spec(udef, cmd.frame_idx);
        const RgbaSprite *strip = (cmd.ability_id != 0U)
                                      ? assets_.get_ability_strip(cmd.ability_id)
                                      : nullptr;
        if (strip != nullptr && (strip->width < 4U || strip->height < 4U)) {
            strip = nullptr;
        }

        u8 *frame = nullptr;
        if (strip == nullptr) {
            if (tbl == nullptr || spec == nullptr || tbl->frames[cmd.frame_idx] == nullptr) {
                continue;
            }
            frame = static_cast<u8 *>(assets_.get_frame(tbl->frames[cmd.frame_idx],
                                                        static_cast<u8>(cmd.frame_num)));
            if (frame == nullptr) {
                continue;
            }
        } else if (spec == nullptr) {
            spec = unit_anim_spec(udef, 0U);
            if (spec == nullptr) {
                continue;
            }
        }

        resolved[i] = {
            udef,
            tbl,
            spec,
            &unit_fx_profile(cmd.unit_type),
            frame,
            strip,
            sota.row0_sun_vis(cmd.screen_x),
            true
        };
        valid_mask[i] = true;
    }

    ingest_battle_vfx_events(snap, valid_mask);

    std::array<u8, 211> sun_vis_lut{};
    for (i16 x = 12; x <= 222; x++) {
        sun_vis_lut[static_cast<size_t>(x - 12)] = sota.row0_sun_vis(x);
    }

    /* Pass 1a: ground and altitude shadows underneath all unit sprites */
    for (u8 i = 0U; i < count; i++) {
        if (!resolved[i].valid) {
            continue;
        }
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        fx_compositor_.draw_unit_shadow(rgb_fb, clip, cmd,
                                        static_cast<i16>(terrain_y(cmd.screen_x)),
                                        resolved[i].sun_vis);
    }

    /* Pass 1b: terrain-aligned decals + effect-cast ground shadows */
    vfx_pool_.draw_decals(rgb_fb, clip);
    vfx_pool_.draw_particle_shadows(rgb_fb, clip, sun_vis_lut.data());

    for (u8 i = 0U; i < count; i++) {
        if (!resolved[i].valid) {
            continue;
        }
        const BattleEntityDrawCmd &cmd = snap.cmds[i];

        if (static_cast<i8>(cmd.proj_frame) != -1 && cmd.spell_id <= 15U &&
            (cmd.spell_id == 0U || kSpells[cmd.spell_id - 1U].fx_anim != 0U)) {
            const i16 px    = cmd.proj_x;
            const i16 py    = static_cast<i16>(cmd.proj_y);
            const i16 pgy   = static_cast<i16>(terrain_y(px));
            const i32 p_alt = std::max<i32>(0, static_cast<i32>(pgy) - static_cast<i32>(py));
            const i32 p_sx  = static_cast<i32>(px) + (p_alt >> 2);
            const bool magic = (cmd.spell_id != 0U || resolved[i].prof->proj_glow_rad > 0U);
            fx_compositor_.draw_cast_effect_shadow(
                rgb_fb, clip, px, py, pgy, magic ? 6 : 3,
                sample_sun_vis_clamped(sun_vis_lut, p_sx),
                magic ? 112U : 88U);
        }

        if (cmd.ability_vfx != 0U && cmd.ability_vfx_timer > 0U && cmd.ability_vfx_count > 0U &&
            ability_casts_effect_shadow(static_cast<AbilityVfxKind>(cmd.ability_vfx))) {
            const u8 pt_cnt = std::min<u8>(cmd.ability_vfx_count, 3U);
            const i32 fade_dark = std::clamp<i32>(48 + static_cast<i32>(cmd.ability_vfx_timer) * 10, 48, 108);
            const AbilityVfxKind kind = static_cast<AbilityVfxKind>(cmd.ability_vfx);
            const bool span_shadow = (kind == AbilityVfxKind::FireCone ||
                                      kind == AbilityVfxKind::LightningCone ||
                                      kind == AbilityVfxKind::TongueWhip);
            for (u8 k = 0U; k < pt_cnt; k++) {
                const i16 hx    = cmd.ability_vfx_x[k];
                const i16 hy    = static_cast<i16>(cmd.ability_vfx_y[k] - 10);
                const i16 hgy   = static_cast<i16>(terrain_y(hx));
                const i32 h_alt = std::max<i32>(0, static_cast<i32>(hgy) - static_cast<i32>(hy));
                fx_compositor_.draw_cast_effect_shadow(
                    rgb_fb, clip, hx, hy, hgy, 7,
                    sample_sun_vis_clamped(sun_vis_lut, static_cast<i32>(hx) + (h_alt >> 2)),
                    static_cast<u8>(fade_dark));
                if (span_shadow) {
                    const i16 mx    = static_cast<i16>((cmd.screen_x + hx) >> 1);
                    const i16 my    = static_cast<i16>(((cmd.screen_y - 10) + (cmd.ability_vfx_y[k] - 8)) >> 1);
                    const i16 mgy   = static_cast<i16>(terrain_y(mx));
                    const i32 m_alt = std::max<i32>(0, static_cast<i32>(mgy) - static_cast<i32>(my));
                    fx_compositor_.draw_cast_effect_shadow(
                        rgb_fb, clip, mx, my, mgy, 5,
                        sample_sun_vis_clamped(sun_vis_lut, static_cast<i32>(mx) + (m_alt >> 2)),
                        static_cast<u8>((fade_dark * 3) >> 2));
                }
            }
        }
    }

    /* Pass 2: unit sprites, lighting/status tones, glows, combat stars, particles, FX & beams */
    for (u8 i = 0U; i < count; i++) {
        const ResolvedUnitDraw &draw = resolved[i];
        if (!draw.valid) {
            continue;
        }
        const BattleEntityDrawCmd &cmd   = snap.cmds[i];
        const UnitDef             *udef  = draw.udef;
        AnimTable                 *tbl   = draw.tbl;
        const AnimSpec            *spec  = draw.spec;
        const UnitFxProfile       &prof  = *draw.prof;
        u8                        *frame = draw.frame;

        u8 sun_vis = draw.sun_vis;
        if (cmd.is_flying != 0U) {
            sun_vis = std::max<u8>(sun_vis, 215U);
        }

        const UnitStatusTone tone = resolve_status_tone(cmd);
        const bool stone_or_dying = (tone == UnitStatusTone::Petrified ||
                                     tone == UnitStatusTone::AlphaDeath);
        const u16 alpha_256 = (tone == UnitStatusTone::AlphaDeath)
            ? static_cast<u16>(std::clamp<i32>(static_cast<i32>(cmd.action_timer) * 25, 16, 256))
            : 256U;
        const bool glow_enabled = !stone_or_dying &&
                                  UnitFxCompositor::is_glow_enabled(prof, cmd.anim_variant);

        /* Lesser Phoenix (37) asymmetric flickering flame wisps suppressed when petrified or dying */
        if (cmd.unit_type == 37U && !stone_or_dying) {
            const u32 phoenix_seed = (cmd.vfx_uid != 0U)
                ? static_cast<u32>(cmd.vfx_uid)
                : (static_cast<u32>(i) + 1U);
            fx_compositor_.draw_flame_wisps(rgb_fb, clip, cmd.screen_x,
                                            static_cast<i16>(cmd.screen_y - (spec->anchor_y >> 1)),
                                            phoenix_seed ^ 0x37F1A3U, anim_tick_);
        }

        if (draw.strip != nullptr) {
            fx_compositor_.blit_rgba_unit_sprite(rgb_fb, clip, *draw.strip,
                                                 cmd.ability_frame, 4U, cmd.facing != 0U,
                                                 cmd.screen_x, cmd.screen_y,
                                                 sun_vis, alpha_256, tone, cmd.hit_flash,
                                                 prof.glow_rule, glow_enabled);
        } else {
            fx_compositor_.decode_sprite_scratch(blitter_, frame + 6, static_cast<char>(cmd.facing));
            fx_compositor_.blit_unit_sprite(rgb_fb, clip, pal_lut, cmd.screen_x, cmd.screen_y,
                                            sun_vis, alpha_256, tone, cmd.hit_flash,
                                            prof.glow_rule, glow_enabled);
        }

        if (cmd.buff_flags != 0U) {
            fx_compositor_.draw_buff_overlay(rgb_fb, clip, cmd, anim_tick_);
        }

        if (tone == UnitStatusTone::AlphaDeath) {
            fx_compositor_.draw_death_embers(rgb_fb, clip, cmd.screen_x, cmd.screen_y,
                                             i, cmd.action_timer, anim_tick_);
        }

        const bool show_stars = ((cmd.status_flags & to_raw(EntStatus::Stoned)) == 0U) &&
            ((cmd.state == 0U && (cmd.status_flags & (to_raw(EntStatus::Turned) |
                                                      to_raw(EntStatus::Charmed) |
                                                      to_raw(EntStatus::Held))) != 0U) ||
             (cmd.state == 1U && (udef->flags3 & UDEF3_BURROWER) == 0U));
        if (show_stars && assets_.combat_stars[cmd.action_timer & 3U] != nullptr) {
            fx_compositor_.decode_sprite_scratch(blitter_, assets_.combat_stars[cmd.action_timer & 3U], 0);
            fx_compositor_.blit_fx_sprite(rgb_fb, clip, pal_lut,
                                          cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                                          256U, 255U, 215U, 85U, 7U, 95U);
        }

        if (cmd.heal_glow > 0U) {
            fx_compositor_.draw_heal_glow(rgb_fb, clip, cmd.screen_x,
                                          static_cast<i16>(cmd.screen_y - (spec->anchor_y >> 1)),
                                          cmd.heal_glow);
        }

        if (!stone_or_dying) {
            fx_compositor_.draw_ambient_particles(rgb_fb, clip, cmd, anim_tick_);
        }

        if (cmd.clash_spark > 0U) {
            fx_compositor_.draw_clash_spark(rgb_fb, clip, cmd.clash_x, cmd.clash_y, cmd.clash_spark);
        }

        if (cmd.fx_id != 0U) {
            draw_fx_cmd_sota(cmd, tbl, spec, rgb_fb, clip, pal_lut);
        }

        draw_projectile_sota(cmd, udef, tbl, prof, rgb_fb, clip, pal_lut);
    }

    /* Pass 3: Hit-only organic ability VFX overlays + ballistic particle layer */
    for (u8 i = 0U; i < count; i++) {
        if (!resolved[i].valid) {
            continue;
        }
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        if (cmd.ability_vfx != 0U && cmd.ability_vfx_timer != 0U) {
            fx_compositor_.draw_ability_vfx(rgb_fb, clip, cmd, anim_tick_, hud_.terrain_y.data());
        }
        if (cmd.combat_cue != 0U && cmd.combat_cue_timer != 0U) {
            fx_compositor_.draw_combat_cue(rgb_fb, clip, cmd, anim_tick_);
        }
    }
    vfx_pool_.draw_particles(rgb_fb, clip);
    vfx_pool_.step();

    terrain.draw_front_walls(&clip);
    HudRenderer::draw_debug_grids(battle_, config_, video_);
}

void EntityRenderer::draw_battle(const BattleFrameSnapshot &snap, Terrain3DRenderer &terrain)
{
    (void)world_;
    RectBuf clip = { 0x000C, 0x0007, 0x00DE, 0x0096, hud_.combat_msg_fb };

    if (terrain.use_sota() && tc_view_save_valid_ &&
        video_.truecolor_back_fb() != nullptr &&
        terrain.sota().active_pal_lut() != nullptr) {
        draw_battle_sota(snap, terrain, clip);
        return;
    }

    blitter_.blit_rle(hud_.view_save_top.get(), 0x08CCU, hud_.combat_msg_fb);
    blitter_.blit_rle(hud_.view_save_bot.get(), 0x618CU, hud_.combat_msg_fb);

    terrain.draw_3d_overlays(&clip);

    for (u8 i = 0U; i < snap.count; i++) {
        const BattleEntityDrawCmd &cmd = snap.cmds[i];
        const UnitDef *udef = &kUnitDefs[cmd.unit_type];
        AnimTable *tbl = assets_.resolve_anim_table(cmd.unit_type, cmd.anim_variant);
        const AnimSpec *spec = unit_anim_spec(udef, cmd.frame_idx);
        u8 *frame = static_cast<u8 *>(assets_.get_frame(tbl->frames[cmd.frame_idx],
                                                        static_cast<u8>(cmd.frame_num)));

        if ((cmd.status_flags & to_raw(EntStatus::Stoned)) != 0U) {
            blitter_.blit_tinted(frame + 6, cmd.screen_x, cmd.screen_y,
                                 &clip, 0x10, static_cast<char>(cmd.facing), 0xFF, 0, 0);
        } else if (cmd.state == 0U) {
            blitter_.blit(frame + 6, cmd.screen_x, cmd.screen_y,
                          &clip, 0x10, static_cast<char>(cmd.facing));
            if ((cmd.status_flags & (to_raw(EntStatus::Turned) | to_raw(EntStatus::Charmed) | to_raw(EntStatus::Held))) != 0U) {
                blitter_.blit(assets_.combat_stars[cmd.action_timer & 3U],
                              cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                              &clip, 0x10, 0);
            }
        } else if (cmd.state == 1U) {
            if ((udef->flags3 & UDEF3_BURROWER) == 0U) {
                blitter_.blit(frame + 6, cmd.screen_x, cmd.screen_y,
                              &clip, 0x10, static_cast<char>(cmd.facing));
                blitter_.blit(assets_.combat_stars[cmd.action_timer & 3U],
                              cmd.screen_x, static_cast<i16>(cmd.screen_y - spec->anchor_y),
                              &clip, 0x10, 0);
            } else {
                blitter_.blit(frame + 6, cmd.screen_x, cmd.screen_y,
                              &clip, 0x10, static_cast<char>(cmd.facing));
            }
        } else if (cmd.state == 2U) {
            if (cmd.frame_idx == 0x12U) {
                blitter_.blit(frame + 6, cmd.screen_x, cmd.screen_y,
                              &clip, 0x10, static_cast<char>(cmd.facing));
            } else {
                blitter_.blit_tinted(frame + 6, cmd.screen_x, cmd.screen_y,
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
                blitter_.blit(p_fr + 6, cmd.proj_x, static_cast<i16>(cmd.proj_y),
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
                    blitter_.blit(assets_.spell_bolts[cmd.proj_frame & 3U],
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
                        blitter_.blit(fr + 6, cmd.target_screen_x, cmd.target_screen_y,
                                      &clip, 16, static_cast<char>(cmd.beam_flip));
                    }
                }
            }
        }
    }

    terrain.draw_front_walls(&clip);
    HudRenderer::draw_debug_grids(battle_, config_, video_);
}

void EntityRenderer::draw_sparkle(const BattleFrameSnapshot &snap)
{
    if (hud_.sparkle_suppress != 0U && hud_.sparkle_frame != 0U && hud_.sparkle_frame <= 4U) {
        const i16 sx = snap.sparkle_active ? snap.sparkle_x : battle_.sel_ent_x;
        const i16 sy = snap.sparkle_active ? snap.sparkle_y : battle_.sel_ent_y;
        if (config_.sota_terrain_3d != 0U && video_.supports_truecolor() && tc_view_save_valid_ && video_.truecolor_back_fb() != nullptr) {
            const RectBuf vp{ 12, 7, 222, 150, nullptr };
            fx_compositor_.draw_sparkle_tc(video_.truecolor_back_fb(), vp,
                                           static_cast<i16>(sx + 6), static_cast<i16>(sy + 4),
                                           hud_.sparkle_frame);
        }
        if (hud_.combat_msg_fb != nullptr && assets_.star_sparkle[hud_.sparkle_frame - 1U] != nullptr) {
            blitter_.blit_rle(assets_.star_sparkle[hud_.sparkle_frame - 1U],
                              static_cast<u16>(static_cast<i32>(sy) * 320 + sx),
                              hud_.combat_msg_fb);
        }
        hud_.sparkle_frame++;
        if (hud_.sparkle_frame > 4U) {
            hud_.sparkle_frame = 0U;
        }
    }
}

} // namespace stronghold
