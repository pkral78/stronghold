/*
 * STUBS: Temporary link-time placeholders for overlays not yet reconstructed.
 * Entries are deleted as each overlay is reconstructed until this file is empty.
 */
#include <stdio.h>
#include "strong.h"

/* OVR_01 */
void far ovr01_tick_anim(void) {}
byte far ovr01_check_input(void) { return 0; }
void far ovr01_set_priority(int level, word vga_seg) { (void)level; (void)vga_seg; }
void far ovr01_wait_debug_key(void) {}
int  far ovr01_poll_event(void) { return 0; }
void far ovr01_handle_click(void) {}
void far ovr01_redraw_panel(void) {}
void far ovr01_redraw_view(void) {}
void far ovr01_set_stance(int a, int b) { (void)a; (void)b; }

/* OVR_10 */
byte far ovr10_tile_flat(int x, int y) { (void)x; (void)y; return 0; }
void far ovr10_copy_rect(RectSeg far *rect) { (void)rect; }
byte far ovr10_tile_slope_class(int x, int y) { (void)x; (void)y; return 0; }

/* OVR_14 */
void  far ovr14_init_regions(void) {}
void  far ovr14_main_menu(void) {}
dword far ovr14_elapsed_ticks(dword start_tick) { (void)start_tick; return 0; }
void  far ovr14_focus_party(byte party, int flag) { (void)party; (void)flag; }

/* OVR_15 */
void far ovr15_alloc_anim_tables(void) {}
void far ovr15_load_unit_anims(char pack_mode) { (void)pack_mode; }
byte far ovr15_battle_active(void) { return 0; }

/* OVR_16 */
void far       ovr16_clear_dialog(void) {}
char far * far ovr16_prompt_text(int a, int b, int max_len, char far *hint)
{ (void)a; (void)b; (void)max_len; (void)hint; return NULL; }

/* OVR_19 */
void far ovr19_load_save(int slot) { (void)slot; }
void far ovr19_auto_save(int slot) { (void)slot; }

/* OVR_21 */
void far       ovr21_reset_kingdom_ui(void) {}
void far       ovr21_overview(void) {}
char far * far ovr21_fmt_commas(char far *buf, dword val) { (void)val; return buf; }
void far       ovr21_clear_help(void) {}

/* OVR_23 */
byte far ovr23_edge_steep(int x, int y, byte dir) { (void)x; (void)y; (void)dir; return 0; }

/* OVR_24 */
void far ovr24_reset_world_sim(void) {}

/* OVR_28 */
byte far ovr28_run_menu(void *items, int count, int a, int b, int c)
{ (void)items; (void)count; (void)a; (void)b; (void)c; return 0; }
void far ovr28_toggle_pause(void) {}
void far ovr28_step_time(int steps) { (void)steps; }
void far ovr28_update_pause_btn(void) {}

/* OVR_34 */
void far ovr34_command_region(byte party) { (void)party; }

/* OVR_37 */
DatEntry far * far ovr37_unpack_palette(void far *src, byte far *pal_out)
{ (void)src; (void)pal_out; return NULL; }

/* OVR_41 */
void far ovr41_update_party_ui(byte party) { (void)party; }
void far ovr41_scroll_map(int dir, int fast) { (void)dir; (void)fast; }
void far ovr41_toggle_view(void) {}
void far ovr41_refresh_hud(void) {}

/* OVR_42 */
byte far ovr42_title_screen(void) { return 0; }

/* OVR_47 */
void far ovr47_open_tab(int tab) { (void)tab; }
