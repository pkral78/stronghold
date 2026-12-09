/*
 * STUBS: Temporary link-time placeholders for overlays not yet reconstructed.
 * Entries are deleted as each overlay is reconstructed until this file is empty.
 */
#include <stdio.h>
#include "strong.h"

/* OVR_22 */
char far * far ovr22_get_region_class_name(byte reg_idx) { (void)reg_idx; return ""; }
int  far ovr22_calc_bldg_food(byte bldg_id, byte reg_idx, int x, int y)
{ (void)bldg_id; (void)reg_idx; (void)x; (void)y; return 0; }
int  far ovr22_calc_bldg_income(byte bldg_id, byte reg_idx, int x, int y)
{ (void)bldg_id; (void)reg_idx; (void)x; (void)y; return 0; }
void far ovr22_init_region_ai(byte reg_idx) { (void)reg_idx; }
signed char far ovr22_wrap_mod6(signed char val) { return val; }
void far ovr22_economy_tick(void) {}
void far ovr22_expand_border(byte reg_idx, byte far *flag_ptr) { (void)reg_idx; (void)flag_ptr; }
void far ovr22_season_tick(void) {}
byte far ovr22_reveal_tile(byte x, byte y) { (void)x; (void)y; return 0; }

/* OVR_49 */
byte far ovr49_ent_collides(void far *ent) { (void)ent; return 0; }
byte far ovr49_col_blocked(int col) { (void)col; return 0; }
void far ovr49_mark_ent_grid(byte ent_id, void far *ent) { (void)ent_id; (void)ent; }
void far ovr49_update_ent_screen(void far *ent) { (void)ent; }
void far ovr49_render_entities(void) {}
