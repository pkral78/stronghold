/*
 * hud_renderer.cpp: Pure read-only HUD, backdrop, hourglass/sun dial,
 *                   combat power bar, action button, message box & debug grids.
 */
#include "sim.hpp"
#include "gfx.hpp"
#include "renderer.hpp"

namespace stronghold {

void HudRenderer::draw_backdrop()
{
    sprite_blit_rle(assets_, assets_.backdrop_sprite, 0U, video_.screen_fb());
    sprite_blit_rle(assets_, assets_.hud_frame_sprite, 0x09AFU, video_.screen_fb());
    sprite_blit(assets_, assets_.hud_overlay_sprite, 0, 0, &hud_.screen_rect, 16, 0);
    if (config_.suppress_msgs == 0U) {
        sprite_blit_rle(assets_, assets_.bottom_bar_sprite, 0xC51DU, video_.screen_fb());
        hud_.bottom_bar_mode = 0U;
    }
    video_.present();
}

void HudRenderer::draw_sun_dial(Map2DRenderer &map2d, u32 current_ticks)
{
    hud_.bottom_bar_mode = 1U;
    u16 idx = (world_.season_day < 15U)
                  ? static_cast<u16>(world_.season_day)
                  : static_cast<u16>(world_.season_day - 15U);
    if (idx > 14U) {
        idx = 14U;
    }
    sprite_blit_rle(assets_, assets_.hourglass_frames[(idx * 12U) / 15U], 0xC510U, video_.screen_fb());
    map2d.step_sun_anim(current_ticks);
}

void HudRenderer::draw_power_bar_chrome()
{
    sprite_blit_rle(assets_, assets_.powerbar_bg, 0xC510U, video_.screen_fb());
    sprite_blit_rle(assets_, assets_.bottom_bar_sprite, 0xC51DU, video_.screen_fb());
}

u16 HudRenderer::compute_power_bar_height(u32 friendly_power, u32 enemy_power) const
{
    if (friendly_power == 0U && enemy_power == 0U) {
        return 0U;
    }

    u16 h1;
    if (friendly_power == 0U && enemy_power != 0U) {
        h1 = 0U;
    } else if (friendly_power != 0U && enemy_power == 0U) {
        h1 = 0x26U;
    } else {
        h1 = static_cast<u16>((friendly_power * 36UL) / (friendly_power + enemy_power) + 1UL);
    }

    if (battle_.view_ents_synced != 0U) {
        u32 friendly_hp = 0U;
        u32 enemy_hp = 0U;
        sim_sum_ent_hp(engine_, &friendly_hp, &enemy_hp);
        if (friendly_hp != 0U || enemy_hp != 0U) {
            u16 h2;
            if (friendly_hp == 0U && enemy_hp != 0U) {
                h2 = 0U;
            } else if (friendly_hp != 0U && enemy_hp == 0U) {
                h2 = 0x26U;
            } else {
                h2 = static_cast<u16>((friendly_hp * 36UL) / (friendly_hp + enemy_hp) + 1UL);
            }
            h1 = static_cast<u16>((h1 + h2) >> 1);
        }
    }
    return h1;
}

void HudRenderer::draw_power_bar_fill(u16 h1)
{
    hud_.bottom_bar_mode = 0U;
    if (static_cast<i16>(0xC4 - h1) >= 0x9F) {
        gfx_fill_rect(0xDF, 0x9F, 0xE2, static_cast<i16>(0xC4 - h1), 0x24U, video_.screen_fb());
    }
    if (h1 != 0U) {
        gfx_fill_rect(0xDF, static_cast<i16>(0xC5 - h1), 0xE2, 0xC4, 7U, video_.screen_fb());
    }
}

void HudRenderer::draw_action_btn()
{
    sprite_blit_rle(assets_, assets_.hud_buttons[7], 0xC306U, video_.screen_fb());
    hud_.overview_unlocked = 1U;
}

void HudRenderer::draw_msg_frame()
{
    if (!config_.suppress_msgs) {
        sprite_blit_rle(assets_, assets_.msg_frame_icon, 0xC306U, video_.screen_fb());
    }
}

void HudRenderer::draw_debug_grids(const BattleScene &battle, const EngineConfig &config, IVideo &video)
{
    if (config.debug_flag == 0U) {
        return;
    }
    u8 *fb = video.screen_fb();
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            fb[0xED80U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(battle.ent_grid_gnd.at(c, r) + 0x40U);
        }
    }
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            fb[0xEDF3U + static_cast<u32>(r) * 320U + static_cast<u32>(c)] =
                static_cast<u8>(battle.ent_grid_air.at(c, r) + 0x40U);
        }
    }
    video.present();
}

void HudRenderer::draw_debug_grids() const
{
    draw_debug_grids(battle_, config_, video_);
}

void HudRenderer::draw_msg_box(const char *msg, u8 *fb)
{
    msg_render_box(assets_, hud_, video_, config_, msg, fb);
}

} // namespace stronghold
