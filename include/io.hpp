#pragma once

/*
 * File I/O, resource cache, save/load, config & STRONG.DAT asset manifest prototypes.
 */

#include "types.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"

namespace stronghold {

class GameApp;

/* File I/O, in-RAM STRONG.DAT image, flat allocator & resource access (src/resource.c) */

/* Save / Load (src/save_load.c) */
u8   save_read_exact(GameApp &app, int fd, void *buf, u16 len);
void save_post_load_fixup(GameApp &app);
u8   save_load_from_fd(GameApp &app, int fd);
u8   save_load_slot(GameApp &app, u8 slot);
u8   save_load_demo_world(GameApp &app);
u8   save_write_exact(GameApp &app, int fd, const void *buf, u16 len);
u8   save_write_slot(GameApp &app, u8 slot);
void save_delete_slot(GameApp &app, u8 slot);

/* Setup / config (src/config.cpp) */
int  cfg_file_create(GameApp &app, const char *path);
int  cfg_file_open(GameApp &app, const char *path);
u8   cfg_file_exists(GameApp &app, const char *path);
u8   cfg_write(GameApp &app, char dig_ch, char midi_ch, char irq_ch);
char cfg_read_char(GameApp &app, int fd);
u8   cfg_valid_path_char(char *buf, char ch);
void cfg_read_path_line(GameApp &app, char *buf);
u8   cfg_find_or_prompt(GameApp &app);
void cfg_detect_env(GameApp &app);
void cfg_check_memory(void);

/* Asset packer, STRONG.DAT builder & runtime asset bootstrap (src/asset_packer.c) */
void       packer_remap_lbm_palette(LbmImage *lbm);
void       packer_dump_lru_lists(GameApp &app);
LbmImage  *packer_load_sprite_lbm(GameApp &app, i16 res_id);
void       packer_free_lbm(GameApp &app, LbmImage *lbm);
void       packer_copy_bldg_3x3(GameApp &app, i16 src_row, i16 dst_row);
void       packer_copy_bldg_row(GameApp &app, i16 src_row, i16 dst_row);
void       packer_mirror_bldg_row(GameApp &app, i16 row);
void       packer_mirror_bldg_3x3(GameApp &app, i16 row);
void       packer_write_large(GameApp &app, int fd, void *buf, u32 len);
void       packer_read_large(GameApp &app, int fd, void *buf, u32 len);
AnimTable *packer_build_anim_table(GameApp &app, const AnimSpec *specs, u16 count);
DatEntry  *packer_pack_raw(GameApp &app, void *buf, u32 size);
DatEntry  *packer_pack_typed(GameApp &app, void *buf);
u16        packer_voc_sample_rate(u8 sr_byte);
void       assets_load_sounds(GameApp &app, char pack_mode);
DatEntry  *packer_alloc_dat_entry(GameApp &app, u32 size);
DatEntry  *packer_write_dat_blob(GameApp &app, void *buf, u32 size);
DatEntry  *packer_pack_file(GameApp &app, const char *path, char pad_para);
void       assets_unload_entry(GameApp &app, DatEntry *entry);
void       assets_detach_entry(DatEntry *entry);
void       assets_init_gfx(GameApp &app);
void       assets_load_sound_drivers(GameApp &app, char pack_mode);
void       packer_pack_bldg_pair(GameApp &app, i16 lbm1_id, i16 lbm2_id, i16 base_row);

/* STRONG.DAT sequential directory cursor & master asset manifest (src/manifest_core.c) */
DatEntry *manifest_next_dat_entry(GameApp &app);
void      manifest_load_bldg_a(GameApp &app, i16 base_row);
void      manifest_load_bldg_ab(GameApp &app, i16 base_row);
void      manifest_init_dat(GameApp &app, char pack_mode);

/* Building sprite asset manifest (src/manifest_bldg.c) */
void manifest_load_buildings(GameApp &app, char pack_mode);

/* Help text, UI, terrain & audio asset manifest (src/manifest_ui.c) */
void manifest_load_help_texts(GameApp &app, char pack_mode);
void manifest_load_assets(GameApp &app, char pack_mode);
void manifest_pack_bldg_col1(GameApp &app, i16 base_row, i16 lbm1, i16 lbm2);
void manifest_load_bldg_col1(GameApp &app, i16 base_row);


} // namespace stronghold
