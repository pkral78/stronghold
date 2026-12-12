#pragma once

/*
 * GameApp-layer boot, interactive playback (messages, cutscenes, FLI),
 * HUD/view orchestration, and transitional GameApp& forwarding shims to
 * pure src/render/ functions (never included by src/core/ or src/render/).
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "core/sim.hpp"
#include "gfx.hpp"
#include "game_app.hpp"

namespace stronghold {

/* App boot, config, directories, manual check & demo save (src/app_boot.cpp) */
char *app_replace_fname(GameApp &app, char *path, const char *fname);
char *app_strip_slash(char *path);
char *app_add_slash(char *path);
void  app_cleanup(char *path);
void  app_setup_dirs(GameApp &app);
void  app_enable_mouse(GameApp &app);
void  app_load_config(GameApp &app);
void  app_init(GameApp &app);
void  world_alloc(GameApp &app);
void  world_free_temp_buffers(GameApp &app);
void  app_check_manual(GameApp &app);

/* Interactive wait loops & message banners (src/msg_wait.cpp) */
u8   wait_ticks(GameApp &app, u32 ticks);
u8   wait_sound(GameApp &app, u8 fallback_ticks);
void msg_show(GameApp &app, const char *msg, u8 *fb);
void msg_show_delayed(GameApp &app, const char *msg, u8 *fb);
void msg_show_vga(GameApp &app, const char *msg);
void msg_reset_timer(GameApp &app);
void msg_show_modal(GameApp &app, const char *msg, u8 *fb);

/* Interactive palette fades & parallax cutscene/promotion player (src/cutscene_player.cpp) */
void cutscene_draw_banner_line(GameApp &app, const char *text, const char *short_text, u8 line, u8 color);
void fade_out_palette(GameApp &app, u8 *pal);
void fade_in_palette(GameApp &app, u8 *pal);
u8  *cutscene_load_scene_pal(GameApp &app, u8 scene);
void fade_game_palette(GameApp &app, i16 dir);
void cutscene_draw_parallax(GameApp &app, u8 scene, i16 scroll_x, RectBuf *rect);
void cutscene_flush_input(GameApp &app);
u8   cutscene_show_promotion(GameApp &app, i16 scene, const char *lord_name, const char *title, u8 mode);

/* Interactive FLI video player (src/fli_player.cpp) */
void video_fli_decode_frame(GameApp &app, void *frame_hdr, u8 *chunk_ptr, u8 *pal_out);
void video_fli_read_frame(GameApp &app, u8 *pal_out, i16 file_id, u8 *buf);
u8   video_fli_play_stream(GameApp &app, i16 file_id, u8 *pal_out, u8 delay_ticks);
u8   video_fli_play(GameApp &app, DatEntry *entry, u8 *pal, i16 delay_ticks);
u8   video_fli_play_intro(GameApp &app, i16 res_id, u8 *pal);

/* Stronghold nav prompt bar (src/hud_input.cpp) */
void stronghold_update_nav_nodes(GameApp &app);

/* Interactive 2D region unit command mode (src/visibility_cmd.cpp) */
u8   cmd_handle_region_key(GameApp &app, i16 *x, i16 *y, u8 *action);
void cmd_command_region(GameApp &app, u8 party);

/* Interactive HUD/view orchestration, map scroll/click, cursor-safe redraws & debug (src/combat_hud_input.cpp) */
void build_refresh_sprites(GameApp &app);
void render2d_tick_fx(GameApp &app);
void render2d_click_overview(GameApp &app, i16 x, i16 y, i16 btn);
void minimap_click(GameApp &app, i16 x, i16 y, i16 btn);
void minimap_refresh_2d(GameApp &app);
void render3d_draw_2d_views(GameApp &app);
void render3d_capture_rect(GameApp &app, RectBuf *rect);
void render3d_refresh_2d_views(GameApp &app);
void render3d_render_scene(GameApp &app);
void render3d_redraw_minimap(GameApp &app);
void render3d_redraw_mini_3d(GameApp &app);
void render3d_redraw_scene_raw(GameApp &app);
void render3d_render_mini_3d(GameApp &app);
void entity_renderer_draw_battle(GameApp &app, const BattleFrameSnapshot &snap);
void battle_render_entities(GameApp &app);
void ent_draw_all(GameApp &app);
void ent_step_all(GameApp &app);
void ent_draw_sparkle(GameApp &app);
void view_update_party_ui(GameApp &app, u8 party);
void orders_focus_party(GameApp &app, u8 party, i16 force);
void sim_refresh_bottom_bar(GameApp &app);
void combat_debug_draw_grids(GameApp &app);
void combat_debug_petrify(GameApp &app);
void combat_debug_add_gold(GameApp &app, i16 mult);
void combat_debug_spawn_all(GameApp &app);
void view_rebuild_screen(GameApp &app, i16 flag);
void view_refresh_panels(GameApp &app);
void view_scroll_map(GameApp &app, i16 dir, i16 fast);
void view_toggle(GameApp &app);
void view_redraw_all(GameApp &app);
void view_refresh_hud(GameApp &app);
void view_init_nav_graph(GameApp &app);
void view_disable_nav_node(GameApp &app, i16 node);
void view_redraw_party_slider(GameApp &app, i16 party);
void view_debug_reveal_map(GameApp &app);

/* --- Transitional GameApp& inline forwarding shims to pure src/render/ APIs --- */

inline u8 *font_parse(GameApp &app, u8 *lbm_pixels)
{
    return font_parse(app.assets, lbm_pixels);
}
inline u8 *font_load(GameApp &app, i16 res_id)
{
    return font_load(app.assets, res_id, app.config.debug_flag);
}
inline void font_draw_char(GameApp &app, char ch, u8 *font, u8 color)
{
    font_draw_char(app.assets, app.hud, ch, font, color);
}
inline u16 font_draw_line(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    return font_draw_line(app.assets, app.hud, text, font, max_x, color);
}
inline u16 font_draw_clipped(GameApp &app, const char *text, void *font, i16 max_x, u8 color)
{
    return font_draw_clipped(app.assets, app.hud, text, font, max_x, color);
}

inline LbmImage *lbm_load(GameApp &app, i16 res_id, i16 a, i16 b)
{
    return lbm_load(app.assets, res_id, a, b, app.config.debug_flag);
}

inline u8 *sprite_compress_rect(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, u16 hdr_len)
{
    return sprite_compress_rect(app.assets, src, x1, y1, x2, y2, hdr_len);
}
inline u8 *sprite_capture_rle(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2)
{
    return sprite_capture_rle(app.assets, src, x1, y1, x2, y2);
}
inline u8 *sprite_capture_anchored(GameApp &app, u8 *src, i16 x1, i16 y1, i16 x2, i16 y2, i16 ax, i16 ay)
{
    return sprite_capture_anchored(app.assets, src, x1, y1, x2, y2, ax, ay);
}
inline void sprite_blit_rle(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb)
{
    sprite_blit_rle(app.assets, sprite, dst_off, dst_fb);
}
inline void sprite_blit_rle_dir(GameApp &app, void *sprite, u16 dst_off, u8 *dst_fb, char flip)
{
    sprite_blit_rle_dir(app.assets, sprite, dst_off, dst_fb, flip);
}
inline void sprite_blit_clipped(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, char flip)
{
    sprite_blit_clipped(app.assets, sprite, x, y, clip, flip);
}
inline void sprite_blit_opaque(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip)
{
    sprite_blit_opaque(app.assets, sprite, x, y, clip);
}
inline void sprite_blit_scaled(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    sprite_blit_scaled(app.assets, sprite, x, y, clip, scale, flip);
}
inline void sprite_dissolve_row(GameApp &app, u8 *row, i16 count, u8 color, u8 thresh)
{
    sprite_dissolve_row(app.renderer.visual_rng(), row, count, color, thresh);
}
inline void sprite_remap_row(GameApp &app, u8 *row, i16 count)
{
    sprite_remap_row(app.hud, row, count);
}
inline void sprite_blit_tinted(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip,
                               u8 scale, char flip, u8 color, u8 thresh, u8 seed)
{
    sprite_blit_tinted(app.assets, app.hud, sprite, x, y, clip, scale, flip, color, thresh, seed);
}
inline void sprite_blit(GameApp &app, void *sprite, i16 x, i16 y, RectBuf *clip, u8 scale, char flip)
{
    sprite_blit(app.assets, sprite, x, y, clip, scale, flip);
}
inline void sprite_init_noise(GameApp &app)
{
    app.renderer.init_noise();
}

inline void app_draw_backdrop(GameApp &app)
{
    app.renderer.hud_renderer().draw_backdrop();
}
inline void world_build_proj_tables(GameApp &app)
{
    app.renderer.build_proj_tables();
}
inline void world_build_remap_lut(GameApp &app)
{
    app.renderer.build_remap_lut();
}
inline DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out)
{
    return app.renderer.unpack_season_palette(src, pal_out);
}
inline void stronghold_draw_action_btn(GameApp &app)
{
    app.renderer.hud_renderer().draw_action_btn();
}
inline void stronghold_draw_msg_frame(GameApp &app)
{
    app.renderer.hud_renderer().draw_msg_frame();
}
inline void render3d_copy_rect(GameApp &app, RectBuf *rect)
{
    app.renderer.terrain().copy_rect(rect);
}
inline void render2d_step_sun_anim(GameApp &app)
{
    app.renderer.map2d().step_sun_anim(app.plat.input.ticks());
}
inline void minimap_draw_2d(GameApp &app)
{
    app.renderer.map2d().draw_minimap();
}
inline void render2d_draw_overview_map(GameApp &app)
{
    app.renderer.map2d().draw_overview_map();
}
inline u16 ent_get_terrain_y(GameApp &app, i16 x)
{
    return app.renderer.entities().terrain_y(x);
}
inline void assets_unload_entry(GameApp &app, DatEntry *entry)
{
    assets_unload_entry(app.assets, entry);
}
inline void manifest_init_dat(GameApp &app, char pack_mode)
{
    manifest_init_dat(app.assets, app.hud, pack_mode, app.config.debug_flag);
}

} // namespace stronghold
