#ifndef STRONG_IO_H
#define STRONG_IO_H

/*
 * File I/O, resource cache, save/load, config & STRONG.DAT asset manifest prototypes.
 */

#include "types.h"
#include "game_types.h"

/* File I/O, in-RAM STRONG.DAT image, flat allocator & resource access (src/resource.c) */
int   ovr17_open_file(i16 file_id);
void  ovr17_close_file(i16 file_id);
u32   ovr17_read_file(i16 file_id, void *buf, u32 count);
void  ovr17_init_files(void);
u32   ovr17_load_dat_directory(void);
void  ovr17_shutdown(void);
void  ovr17_seek_file(i16 file_id, u32 pos);
u32   ovr17_tell_file(i16 file_id);
void  ovr17_free(void *ptr);
void *ovr17_alloc(u32 size);
void *ovr17_realloc(void *ptr, u32 new_size);
void *ovr17_alloc_cache(u32 size);
char *ovr17_fmt_temp(const char *fmt, ...);
char *ovr17_vsprintf_ret(char *dst, const char *fmt, ...);
void  ovr17_flush_msg(void);
void  ovr17_reset_file_sizes(void);
u32   ovr17_get_file_size(i16 file_id);
u16   ovr17_rand_range(i16 max_val);
void *ovr17_load_res(DatEntry *entry);
void *ovr17_load_res_copy(DatEntry *entry);
void *ovr17_get_frame(void *entry_or_list, u8 idx);
void  ovr17_evict_all(void);

/* Save / Load (src/save_load.c) */
u8   ovr19_read_exact(int fd, void *buf, u16 len);
void ovr19_post_load_fixup(void);
u8   ovr19_load_from_fd(int fd);
u8   ovr19_load_save(u8 slot);
u8   ovr19_load_demo_world(void);
u8   ovr19_write_exact(int fd, void *buf, u16 len);
u8   ovr19_auto_save(u8 slot);
void ovr19_delete_save(u8 slot);

/* Setup / config (src/config.c) */
int  ovr31_dos_creat(char *path);
int  ovr31_dos_open(char *path);
u8   ovr31_file_exists(char *path);
u8   ovr31_write_cfg(char dig_ch, char midi_ch, char irq_ch);
char ovr31_read_cfg_char(int fd);
u8   ovr31_valid_path_char(char *buf, char ch);
void ovr31_read_path_line(char *buf);
u8   ovr31_find_or_prompt_cfg(void);
void ovr31_detect_env(void);
void ovr31_check_memory(void);

/* Asset packer, STRONG.DAT builder & runtime asset bootstrap (src/asset_packer.c) */
void       ovr20_remap_lbm_palette(LbmImage *lbm);
void       ovr20_dump_lru_lists(void);
LbmImage  *ovr20_load_sprite_lbm(i16 res_id);
void       ovr20_free_lbm(LbmImage *lbm);
void       ovr20_copy_bldg_3x3(i16 src_row, i16 dst_row);
void       ovr20_copy_bldg_row(i16 src_row, i16 dst_row);
void       ovr20_mirror_bldg_row(i16 row);
void       ovr20_mirror_bldg_3x3(i16 row);
void       ovr20_write_large(int fd, void *buf, u32 len);
void       ovr20_read_large(int fd, void *buf, u32 len);
AnimTable *ovr20_build_anim_table(AnimSpec *specs, u16 count);
DatEntry  *ovr20_pack_raw(void *buf, u32 size);
DatEntry  *ovr20_pack_typed(void *buf);
u16        ovr20_voc_sample_rate(u8 sr_byte);
void       ovr20_load_sounds(char pack_mode);
DatEntry  *ovr20_alloc_dat_entry(u32 size);
DatEntry  *ovr20_write_dat_blob(void *buf, u32 size);
DatEntry  *ovr20_pack_file(char *path, char pad_para);
void       ovr20_unload_entry(DatEntry *entry);
void       ovr20_detach_entry(DatEntry *entry);
void       ovr20_init_gfx_assets(void);
void       ovr20_load_sound_drivers(char pack_mode);
void       ovr20_pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row);

/* STRONG.DAT sequential directory cursor & master asset manifest (src/manifest_core.c) */
DatEntry *ovr44_next_dat_entry(void);
void      ovr44_load_bldg_a(i16 base_row);
void      ovr44_load_bldg_ab(i16 base_row);
void      ovr44_init_dat(char pack_mode);

/* Building sprite asset manifest (src/manifest_bldg.c) */
void ovr46_load_buildings(char pack_mode);

/* Help text, UI, terrain & audio asset manifest (src/manifest_ui.c) */
void ovr48_load_help_texts(char pack_mode);
void ovr48_load_assets(char pack_mode);
void ovr48_pack_bldg_col1(i16 base_row, i16 lbm1, i16 lbm2);
void ovr48_load_bldg_col1(i16 base_row);

#endif /* STRONG_IO_H */
