/*
 * FARBSS: Uninitialized far data arrays (seg[6..10, 14, 19]).
 * Reconstructed from original STRONG.EXE far BSS layout.
 */
#include "strong.h"
#include "globals.h"

/* seg[6] (0529:0000, 256 bytes) */
byte far g_noise_lut[256];

/* seg[7] (0539:0000, 6,048 bytes) */
word far g_proj_sq_side[432];
int  far g_proj_sq_col[432];
int  far g_proj_sq_x2[432];
int  far g_proj_sq_x1[432];
int  far g_proj_sq_y2[432];
int  far g_proj_sq_y1[432];

/* seg[8] (06b3:0000, 1,266 bytes = 3 * 211 * 2) */
word far g_terrain_land[211];
int  far g_terrain_slope[211];
word far g_terrain_y[211];

/* seg[9] (0703:0000, 552 bytes) */
void far * far g_snd_entries[138];

/* seg[10] (0726:0000, 3,348 bytes = 24*52 + 10*105 + 10*105) */
DisplayEntity far g_entities[24];
byte far          g_ent_grid_air[10][105];
byte far          g_ent_grid_gnd[10][105];

/* seg[11] (07f8:0000, 5,700 bytes = 300 * 19) */
byte far          g_seg11_items[300][19];

/* seg[14] (117a:0000, 320 bytes) */
void far * far g_temp_allocs[80];

/* seg[17] (11f2:0000, 900 bytes = 50 * 18) */
BuildQueueEntry far g_build_queue[50];

/* seg[19] (124a:0000, 289 bytes) */
byte far g_cursor_save_buf[289];
