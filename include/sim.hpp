#pragma once

/*
 * GameApp-layer simulation, boot, projection, rendering, and interactive UI
 * prototypes. Pure headless core (GameEngine&) prototypes live in
 * include/core/sim.hpp.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "core/sim.hpp"

namespace stronghold {

class GameApp;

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

/* Isometric projection tables, remap LUT, backdrop & seasonal palette (src/projection.cpp) */
void      app_draw_backdrop(GameApp &app);
void      world_build_proj_tables(GameApp &app);
void      world_build_remap_lut(GameApp &app);
DatEntry *season_unpack_palette(GameApp &app, void *src, u8 *pal_out);

/* 3D construction overlays & viewport build-slot sync (src/render_bldg.cpp) */
void build_refresh_sprites(GameApp &app);
void build_draw_3d_overlays(GameApp &app, RectBuf *clip);

/* Stronghold action button / nav prompt bar (src/hud_input.cpp) */
void stronghold_draw_action_btn(GameApp &app);
void stronghold_draw_msg_frame(GameApp &app);
void stronghold_update_nav_nodes(GameApp &app);

/* Unit animation table slicing, packing & loading (src/unit_anims.cpp) */
AnimTable *unit_slice_anim_table(GameApp &app, u8 *pixels, const AnimSpec *specs, u16 count);
AnimTable *unit_load_anim_table(GameApp &app, i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode);
void       unit_alloc_anim_tables(GameApp &app);
void       unit_load_anims(GameApp &app, char pack_mode);
void       unit_pack_anim_table(GameApp &app, AnimTable *tbl, const AnimSpec *specs, i16 count);

/* Read-only battle entity, FX, beam & sparkle renderer (src/entity_renderer.cpp) */
u16  ent_get_terrain_y(GameApp &app, i16 x);
void spell_draw_lightning(i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void spell_draw_web_beam(GameApp &app, i16 x1, i16 y1, i16 x2, i16 y2, RectBuf *clip, u8 phase);
void entity_renderer_draw_battle(GameApp &app, const BattleFrameSnapshot &snap);
void battle_render_entities(GameApp &app);
void ent_draw_all(GameApp &app);
void ent_step_all(GameApp &app);
void ent_draw_sparkle(GameApp &app);

/* Interactive 2D region unit command mode (src/visibility_cmd.cpp) */
u8   cmd_handle_region_key(GameApp &app, i16 *x, i16 *y, u8 *action);
void cmd_command_region(GameApp &app, u8 party);

/* HUD/view refresh, map scroll, view toggle, bottom bar & debug helpers (src/combat_hud.cpp) */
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

} // namespace stronghold
