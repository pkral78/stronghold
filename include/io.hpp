#pragma once

/*
 * File I/O, resource cache, save/load, config & STRONG.DAT asset manifest prototypes.
 */

#include "types.hpp"
#include "game_types.hpp"

namespace stronghold {

/* File I/O, in-RAM STRONG.DAT image, flat allocator & resource access (src/resource.c) */
int   res_open_file(i16 file_id);
void  res_close_file(i16 file_id);
u32   res_read_file(i16 file_id, void *buf, u32 count);
void  res_init_files(void);
u32   res_load_dat_directory(void);
void  res_shutdown(void);
void  res_seek_file(i16 file_id, u32 pos);
u32   res_tell_file(i16 file_id);
void  res_free(void *ptr);
void *res_alloc(u32 size);
void *res_realloc(void *ptr, u32 new_size);
void *res_alloc_cache(u32 size);
char *res_fmt_temp(const char *fmt, ...);
char *res_sprintf(char *dst, const char *fmt, ...);
void  res_flush_msg(void);
void  res_reset_file_sizes(void);
u32   res_get_file_size(i16 file_id);
u16   res_rand_range(i16 max_val);
void *res_load(DatEntry *entry);
void *res_load_copy(DatEntry *entry);
void *res_get_frame(void *entry_or_list, u8 idx);
void  res_evict_all(void);

/* Save / Load (src/save_load.c) */
u8   save_read_exact(int fd, void *buf, u16 len);
void save_post_load_fixup(void);
u8   save_load_from_fd(int fd);
u8   save_load_slot(u8 slot);
u8   save_load_demo_world(void);
u8   save_write_exact(int fd, void *buf, u16 len);
u8   save_write_slot(u8 slot);
void save_delete_slot(u8 slot);

/* Setup / config (src/config.cpp) */
int  cfg_file_create(const char *path);
int  cfg_file_open(const char *path);
u8   cfg_file_exists(const char *path);
u8   cfg_write(char dig_ch, char midi_ch, char irq_ch);
char cfg_read_char(int fd);
u8   cfg_valid_path_char(char *buf, char ch);
void cfg_read_path_line(char *buf);
u8   cfg_find_or_prompt(void);
void cfg_detect_env(void);
void cfg_check_memory(void);

/* Asset packer, STRONG.DAT builder & runtime asset bootstrap (src/asset_packer.c) */
void       packer_remap_lbm_palette(LbmImage *lbm);
void       packer_dump_lru_lists(void);
LbmImage  *packer_load_sprite_lbm(i16 res_id);
void       packer_free_lbm(LbmImage *lbm);
void       packer_copy_bldg_3x3(i16 src_row, i16 dst_row);
void       packer_copy_bldg_row(i16 src_row, i16 dst_row);
void       packer_mirror_bldg_row(i16 row);
void       packer_mirror_bldg_3x3(i16 row);
void       packer_write_large(int fd, void *buf, u32 len);
void       packer_read_large(int fd, void *buf, u32 len);
AnimTable *packer_build_anim_table(const AnimSpec *specs, u16 count);
DatEntry  *packer_pack_raw(void *buf, u32 size);
DatEntry  *packer_pack_typed(void *buf);
u16        packer_voc_sample_rate(u8 sr_byte);
void       assets_load_sounds(char pack_mode);
DatEntry  *packer_alloc_dat_entry(u32 size);
DatEntry  *packer_write_dat_blob(void *buf, u32 size);
DatEntry  *packer_pack_file(const char *path, char pad_para);
void       assets_unload_entry(DatEntry *entry);
void       assets_detach_entry(DatEntry *entry);
void       assets_init_gfx(void);
void       assets_load_sound_drivers(char pack_mode);
void       packer_pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row);

/* STRONG.DAT sequential directory cursor & master asset manifest (src/manifest_core.c) */
DatEntry *manifest_next_dat_entry(void);
void      manifest_load_bldg_a(i16 base_row);
void      manifest_load_bldg_ab(i16 base_row);
void      manifest_init_dat(char pack_mode);

/* Building sprite asset manifest (src/manifest_bldg.c) */
void manifest_load_buildings(char pack_mode);

/* Help text, UI, terrain & audio asset manifest (src/manifest_ui.c) */
void manifest_load_help_texts(char pack_mode);
void manifest_load_assets(char pack_mode);
void manifest_pack_bldg_col1(i16 base_row, i16 lbm1, i16 lbm2);
void manifest_load_bldg_col1(i16 base_row);


} // namespace stronghold
