/*
 * Stronghold (1993, Stormfront Studios / SSI)
 * OVR_41 - D&D Combat Resolution, Turn Undead, Cure Spells, XP/Leveling,
 *          Map Scrolling, View Toggle & HUD/Panel Refresh
 *
 * Reconstructed C source for Borland C++ 3.1 (-ml -2 -Y -G).
 * Original overlay size: 10867 bytes (37 functions, 37 thunks).
 */

#include <dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strong.h"
#include "globals.h"

/* Raw byte/word accessors for DisplayEntity (0x34 B) and Unit (0x37 B) */
#define ENT_PTR(idx)      ((byte far *)&g_entities[(idx)])
#define ENT_X(e)          (*(int far *)((byte far *)(e) + 0x00))
#define ENT_Y(e)          (*(int far *)((byte far *)(e) + 0x02))
#define ENT_VX(e)         (*((byte far *)(e) + 0x04))
#define ENT_VY(e)         (*((byte far *)(e) + 0x05))
#define ENT_ANIM_STEP(e)  (*(int far *)((byte far *)(e) + 0x06))
#define ENT_TARGET(e)     (*((byte far *)(e) + 0x0c))
#define ENT_ATK_MODE(e)   (*((byte far *)(e) + 0x0d))
#define ENT_FACING(e)     (*((byte far *)(e) + 0x0f))
#define ENT_FLAG_10(e)    (*((byte far *)(e) + 0x10))
#define ENT_IS_PROJ(e)    (*((byte far *)(e) + 0x11))
#define ENT_UNIT(e)       (*(byte far * far *)((byte far *)(e) + 0x17))
#define ENT_UNIT_IDX(e)   (*(int far *)((byte far *)(e) + 0x1b))
#define ENT_DEF(e)        (*(byte far * far *)((byte far *)(e) + 0x1d))
#define ENT_CUR_HP(e)     (*((byte far *)(e) + 0x21))
#define ENT_MAX_HP(e)     (*((byte far *)(e) + 0x22))
#define ENT_ACTION(e)     (*((byte far *)(e) + 0x23))
#define ENT_STATE(e)      (*((byte far *)(e) + 0x24))
#define ENT_STATUS(e)     (*(word far *)((byte far *)(e) + 0x2b))
#define ENT_SPELL(e)      (*((byte far *)(e) + 0x2e))
#define ENT_SIDE(e)       (*((byte far *)(e) + 0x2f))

#define UNIT_AT(idx)      ((byte far *)g_units + (idx) * 0x37)

/* Static tables matching DGROUP 0x6e00..0x6e73 */
static int s_lunge_dx[4] = { 54, 39, 29, 16 };

static byte s_nav_right_init[12] = { 1, 2, 3, 3, 0, 5, 4, 7, 7, 8, 9, 0 };
static byte s_nav_left_init[12]  = { 4, 0, 1, 2, 6, 4, 6, 8, 9, 10, 10, 6 };
static byte s_nav_down_init[12]  = { 9, 8, 8, 7, 11, 7, 10, 7, 8, 9, 10, 10 };
static byte s_nav_up_init[12]    = { 0, 1, 2, 3, 4, 3, 6, 3, 2, 0, 6, 4 };

static char far *s_cure_names[4] = {
    "cure light wounds",
    "cure serious wounds",
    "cure critical wounds",
    "cure all"
};

static word s_hd_xp_table[22] = {
       5,   10,   20,   35,   75,  175,  275,  450,
     650,  900, 1000, 1100, 1250, 1350, 1500, 1650,
    1850, 2000, 2125, 2250, 2375, 2500
};

/*
 * Return "" for singular (count == 1), "s" for plural.
 * Original address: OVR_41:0000 (thunk 05)
 */
char far * far ovr41_plural_s(int count)
{
    return (count == 1) ? "" : "s";
}

/*
 * Duplicate plural suffix helper.
 * Original address: OVR_41:0017 (thunk 06)
 */
char far * far ovr41_plural_s_alt(int count)
{
    return (count == 1) ? "" : "s";
}

/*
 * Check a unit's XP against g_xp_tables and apply level-up + rolled HP gain.
 * Original address: OVR_41:002e (thunk 04)
 */
void far ovr41_level_up_unit(void far *unit)
{
    byte far *u = (byte far *)unit;
    byte cls = ((byte far *)&g_unit_defs[u[0x0d]])[0x46];
    dword next_xp;
    byte hp_gain;

    if (cls == 0xFF) {
        cls = 0;
    }

    next_xp = g_xp_tables[cls][u[0x0f]];
    if (next_xp == 0UL) {
        *(dword far *)(u + 0x10) = g_xp_tables[cls][u[0x0f] - 1] + 1UL;
    } else if (*(dword far *)(u + 0x10) >= next_xp) {
        *(dword far *)(u + 0x10) = next_xp + 1UL;
        u[0x0f]++;
        hp_gain = ovr15_roll_level_hp(u);
        u[0x31] += hp_gain;
        u[0x32] += hp_gain;
    }
}

/*
 * Award XP to killer for defeating count members of victim's unit.
 * Original address: OVR_41:016b (thunk 07)
 */
void far ovr41_award_kill_xp(void far *victim, byte count, void far *killer)
{
    byte far *k = (byte far *)killer;
    dword xp;

    if (count == 0) {
        return;
    }
    if ((signed char)((byte far *)&g_unit_defs[k[0x0d]])[0x46] != -1) {
        xp = ovr41_get_monster_xp(victim) * (dword)count;
        xp = ovr15_apply_prime_req_xp(k, xp);
        *(dword far *)(k + 0x10) += xp;
        ovr41_level_up_unit(k);
    }
}

/*
 * Decrement the unit member count for display entity ent and flag combat dirty.
 * Original address: OVR_41:01e7 (thunk 08)
 */
void far ovr41_dec_unit_count(void far *ent)
{
    byte far *u = ENT_UNIT(ent);

    if (g_debug_flag) {
        printf("kill 4\r");
    }
    if (u[0x0e] != 0) {
        u[0x0e]--;
    }
    g_combat_dirty = 1;
}

/*
 * Decrement member count only if entity is not paralyzed/stoned/charmed/turned.
 * Original address: OVR_41:0229 (thunk 33)
 */
void far ovr41_dec_if_active(void far *ent)
{
    if ((ENT_STATUS(ent) & 0x0AE4U) == 0) {
        ovr41_dec_unit_count(ent);
    }
}

/*
 * Increment the unit member count for display entity ent (e.g. uncharming).
 * Original address: OVR_41:0246 (thunk 35)
 */
void far ovr41_inc_unit_count(void far *ent)
{
    ENT_UNIT(ent)[0x0e]++;
}

/*
 * Remove display entity ent_idx from g_entities[], fixing target indices & grid.
 * Original address: OVR_41:0256 (thunk 09)
 */
void far ovr41_remove_entity(int ent_idx, int flag)
{
    byte far *e = ENT_PTR(ent_idx);
    word far *u = (word far *)ENT_UNIT(e);
    int unit_idx = ENT_UNIT_IDX(e);
    byte still_present = 0;
    int i;
    byte far *other;

    ovr12_clear_ent_from_grid(ent_idx + 1);

    for (i = 0; i < (int)g_entity_count; i++) {
        other = ENT_PTR(i);
        if (i != ent_idx && ENT_UNIT_IDX(other) == unit_idx) {
            still_present = 1;
        }
        if (ENT_TARGET(other) != 0xFF) {
            if ((int)ENT_TARGET(other) > ent_idx) {
                ENT_TARGET(other)--;
            } else if ((int)ENT_TARGET(other) == ent_idx) {
                ENT_TARGET(other) = 0xFF;
            }
        }
    }

    if (ent_idx + 1 < (int)g_entity_count) {
        memmove(&g_entities[ent_idx], &g_entities[ent_idx + 1],
                (g_entity_count - ent_idx - 1) * sizeof(DisplayEntity));
    }
    g_entity_count--;

    if (flag && !still_present &&
        (int)u[1] == g_map_seed_x &&
        (word)(g_map_seed_y - 2) <= u[0]) {
        u[4] = u[2];
        u[5] = u[3];
        ovr14_on_unit_exit_view(u, (byte)(u[6] & 0xFF));
    }
}

/*
 * Return singular or plural class name string for party slot (0..4).
 * Original address: OVR_41:0422 (thunk 10)
 */
char far * far ovr41_party_class_name(byte party, int singular)
{
    byte cls;

    if (g_party_exists[party] == -1) {
        return "";
    }
    cls = ((byte far *)g_temp_allocs[(byte)g_party_exists[party]])[0x2f];
    return singular ? g_class_singular[cls] : g_class_plural[cls];
}

/*
 * Return "is" for singular (count == 1) or "are" for plural.
 * Original address: OVR_41:04a9 (thunk 11)
 */
char far * far ovr41_is_or_are(int count)
{
    return (count == 1) ? "is" : "are";
}

/*
 * Display party stance allocation summary in the bottom message bar.
 * Original address: OVR_41:04c0 (thunk 12)
 */
void far ovr41_update_party_ui(byte party)
{
    char msg[120];
    byte recruit;
    byte train;
    byte build;
    int count = 0;
    int i;
    signed char reg_id;

    reg_id = g_party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i = 0; i < (int)g_entity_count; i++) {
        if ((signed char)ENT_UNIT(ENT_PTR(i))[0x1a] == reg_id) {
            count++;
        }
    }

    ovr14_get_stance_pcts(party, &build, &train, &recruit);
    ovr02_show_msg(
        ovr17_vsprintf_ret(
            msg,
            "The %d unit%s loyal to %s %s %d%% recruiting, %d%% training, and %d%% building.",
            count,
            ovr41_plural_s(count),
            (char far *)g_temp_allocs[(byte)reg_id],
            ovr41_is_or_are(count),
            (int)recruit, (int)train, (int)build),
        VGA_SEG);
}

/*
 * Debug overlay: draw ground and air entity collision grids into bottom VGA lines.
 * Original address: OVR_41:05ad (thunk 13)
 */
void far ovr41_debug_draw_grids(void)
{
    int r, c;
    byte far *vga = (byte far *)MK_FP(VGA_SEG, 0);

    if (!g_debug_flag) {
        return;
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            vga[0xED80U + r * 320 + c] = (byte)(g_ent_grid_gnd[r][c] + 0x40);
        }
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            vga[0xEDF3U + r * 320 + c] = (byte)(g_ent_grid_air[r][c] + 0x40);
        }
    }
}

/*
 * Process an entity casualty: award XP to killer, transition state to dying/hurt,
 * notify casualty handler, and decrement unit count.
 * Original address: OVR_41:063f (thunk 14)
 */
byte far ovr41_kill_entity(void far *killer, void far *victim)
{
    byte far *v = (byte far *)victim;
    byte far *vu = ENT_UNIT(v);
    byte far *vd = ENT_DEF(v);

    if (ENT_STATE(v) == 2) {
        return 0;
    }

    if (killer != NULL && ENT_DEF(killer)[0] == ENT_SIDE(killer)) {
        ovr41_award_kill_xp(vu, 1, ENT_UNIT(killer));
    }

    if (vu[0x0e] == 0 || (vu[0x0e] % 16) == 1 ||
        (ENT_STATUS(v) & 0x0AE4U) != 0 ||
        (*(word far *)(vd + 0x3e) & 4) != 0) {
        ENT_CUR_HP(v) = 0;
        ENT_ACTION(v) = 10;
        ENT_STATE(v) = 2;
        ENT_ANIM_STEP(v) = 0;
    } else {
        ENT_CUR_HP(v) = vd[0x3b];
        ENT_ACTION(v) = 6;
        ENT_STATE(v) = 1;
        ENT_ANIM_STEP(v) = 0;
    }

    ovr12_reset_ent_anim(v);
    ovr25_on_unit_casualty(UNIT_AT(ENT_UNIT_IDX(v))[0x1a]);

    if ((ENT_STATUS(v) & 0x0AE4U) == 0) {
        ovr41_dec_unit_count(v);
        return 1;
    }
    return 0;
}

/*
 * Debug key (Alt+Y): petrify the first active on-screen entity.
 * Original address: OVR_41:076f (thunk 00)
 */
void far ovr41_debug_win(void)
{
    int i;
    byte far *e;

    if (!g_world_flag_9096) {
        return;
    }
    for (i = 0; i < (int)g_entity_count; i++) {
        e = ENT_PTR(i);
        if ((ENT_STATUS(e) & 0x0800U) == 0) {
            ovr41_dec_if_active(e);
            ENT_STATUS(e) |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, ovr11_screen_x_to_pan((int far *)e));
            ovr14_on_entity_stoned();
            return;
        }
    }
}

/*
 * Blast spore / explosive death AoE (6d6 damage, save vs. death/breath for half).
 * Original address: OVR_41:0807 (thunk 01)
 */
void far ovr41_blast_spore_aoe(int ent_idx)
{
    byte far *src = ENT_PTR(ent_idx);
    byte far *dst;
    int i;
    int dmg;

    if ((*(word far *)(ENT_DEF(src) + 0x3e) & 4) == 0) {
        return;
    }

    for (i = 0; i < (int)g_entity_count; i++) {
        dst = ENT_PTR(i);
        if (i != ent_idx && abs(ENT_X(src) - ENT_X(dst)) < 50) {
            dmg = (int)ovr21_roll_dice(6, 6);
            if (ovr27_saving_throw(dst, 1)) {
                dmg >>= 1;
            }
            ovr41_apply_damage(src, dst, dmg);
        }
    }
}

/*
 * Position target entity relative to attacker during a lunge/knockback animation.
 * Original address: OVR_41:08c2 (thunk 02)
 */
void far ovr41_position_lunge(int ent_idx)
{
    int dx_tbl[4];
    byte far *src = ENT_PTR(ent_idx);
    byte far *tgt = ENT_PTR(ENT_TARGET(src));
    int step;

    memcpy(dx_tbl, s_lunge_dx, sizeof(dx_tbl));
    step = ENT_ANIM_STEP(src);
    if (step > 2) {
        step = 3;
    }

    if (ENT_FACING(src) == 0) {
        ENT_X(tgt) = ENT_X(src) + dx_tbl[step];
    } else {
        ENT_X(tgt) = ENT_X(src) - dx_tbl[step];
    }
    if (ENT_X(tgt) > 210) ENT_X(tgt) = 210;
    if (ENT_X(tgt) < 0) ENT_X(tgt) = 0;

    ENT_Y(tgt) = ENT_Y(src);
    ENT_VY(tgt) = 0;
    ENT_VX(tgt) = 0;
}

/*
 * Return 2d6 target number needed for a cleric to turn undead of rank undead_hd.
 * Original address: OVR_41:0a45 (thunk 29)
 */
byte far ovr41_turn_undead_target(byte undead_hd, byte cleric_lv)
{
    byte rank = ovr12_cleric_turn_rank(cleric_lv);

    if ((int)undead_hd > (int)rank + 2) return 13;
    if ((int)undead_hd == (int)rank + 2) return 11;
    if ((int)undead_hd == (int)rank + 1) return 9;
    if (undead_hd == rank) return 7;
    return 2;
}

/*
 * Roll total HD of undead affected by a successful Turn Undead attempt.
 * Original address: OVR_41:0aa7 (thunk 30)
 */
byte far ovr41_turn_undead_roll(byte undead_hd, byte cleric_lv)
{
    byte rank = ovr12_cleric_turn_rank(cleric_lv);

    if ((int)rank + 1 >= (int)undead_hd + 15) {
        return ovr21_roll_dice(4, 6);
    }
    if ((int)rank + 1 >= (int)undead_hd + 10) {
        return ovr21_roll_dice(3, 6);
    }
    return ovr21_roll_dice(2, 6);
}

/*
 * Return 1 if cleric destroys undead outright ("D" result on BECMI Turn table).
 * Original address: OVR_41:0b0a (thunk 31)
 */
byte far ovr41_turn_undead_destroys(byte undead_hd, byte cleric_lv)
{
    byte rank = ovr12_cleric_turn_rank(cleric_lv);

    return ((int)rank + 1 >= (int)undead_hd + 4) ? 1 : 0;
}

/*
 * Execute a cleric's Turn Undead action if status bit 0x0002 is set.
 * Original address: OVR_41:0b39 (thunk 15)
 */
byte far ovr41_try_turn_undead(void far *ent)
{
    char title_buf[80];
    char msg_buf[80];
    byte far *e = (byte far *)ent;
    byte far *tgt;
    byte far *cand;
    byte target_hd;
    byte turned_cnt;
    byte destroys;
    byte members;
    int budget;
    int i;
    byte roll;

    if ((ENT_STATUS(e) & 2) == 0) {
        return 0;
    }

    ENT_FLAG_10(e) = 0;
    ENT_STATUS(e) &= ~2U;
    if (ENT_TARGET(e) == 0xFF) {
        return 0;
    }

    tgt = ENT_PTR(ENT_TARGET(e));
    target_hd = ENT_DEF(tgt)[0x42];
    if (target_hd == 0) {
        return 0;
    }

    roll = ovr21_roll_dice(2, 6);
    if (roll < ovr41_turn_undead_target(target_hd, ENT_UNIT(e)[0x0f])) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s fails to turn.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf))),
            g_combat_msg_seg);
        ovr12_reset_ent_anim(e);
        return 1;
    }

    budget = (int)ovr41_turn_undead_roll(target_hd, ENT_UNIT(e)[0x0f]);
    destroys = ovr41_turn_undead_destroys(target_hd, ENT_UNIT(e)[0x0f]);
    turned_cnt = 0;

    for (i = 0; i < (int)g_entity_count && budget != 0; i++) {
        cand = ENT_PTR(i);
        if (ENT_DEF(cand)[0x42] != 0 &&
            ENT_SIDE(cand) != ENT_SIDE(e) &&
            (ENT_STATUS(cand) & 4) == 0 &&
            ENT_STATE(cand) == 0 &&
            (turned_cnt == 0 || (int)ENT_UNIT(cand)[0x0f] <= budget) &&
            ENT_DEF(cand)[0x42] <= target_hd) {

            members = ((ENT_STATUS(cand) & 0x0AE4U) == 0) ? ENT_UNIT(cand)[0x0e] : 1;
            while (members != 0 && budget != 0) {
                if (!destroys) {
                    ovr41_dec_if_active(cand);
                    ENT_VX(cand) = 0;
                    ENT_VY(cand) = 0;
                    ENT_STATUS(cand) |= 4;
                    ENT_STATE(cand) = 1;
                    ENT_ANIM_STEP(cand) = 0;
                    ENT_ACTION(cand) = 5;
                    ovr12_reset_ent_anim(cand);
                } else {
                    ovr41_kill_entity(e, cand);
                }
                turned_cnt++;
                if (budget < (int)ENT_UNIT(cand)[0x0f]) {
                    budget = 0;
                } else {
                    budget -= (int)ENT_UNIT(cand)[0x0f];
                }
                members--;
            }
        }
    }

    if (turned_cnt == 0) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s cannot turn.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf))),
            g_combat_msg_seg);
    } else {
        if (destroys) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s destroys %d undead.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                g_combat_msg_seg);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s turns %d undead.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                g_combat_msg_seg);
        }
        ovr11_play_sound_pan(0x3B, 0, ovr11_screen_x_to_pan((int far *)e));
    }

    ovr12_reset_ent_anim(e);
    return 1;
}

/*
 * Debug key (Alt+B / Alt+F): cycle building ID on the current tile by step.
 * Original address: OVR_41:0fc1 (thunk 23)
 */
void far ovr41_debug_add_gold(int step)
{
    char buf[81];
    word tile_idx;
    byte bldg;

    tile_idx = g_map_objs[(g_map_seed_y - 1) * 60 + g_map_seed_x];
    if (tile_idx > 247) {
        bldg = (byte)(g_tile_defs[tile_idx * 9U] + (byte)step);
        if (bldg > 247) {
            bldg = 0;
        }
        g_tile_defs[tile_idx * 9U] = bldg;
        ovr10_redraw_minimap();
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(buf, "Building %d %s.", (int)bldg, g_bldg_defs[bldg].name));
    }
}

/*
 * Debug key (Alt+C): cycle unit/monster type IDs for units at the current tile.
 * Original address: OVR_41:108a (thunk 16)
 */
void far ovr41_debug_spawn_all(void)
{
    char buf[80];
    word i;
    byte far *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_AT(i);
        if (*(word far *)(u + 0) >= (word)(g_map_seed_y - 2) &&
            *(word far *)(u + 0) <= (word)(g_map_seed_y + 1) &&
            *(int far *)(u + 2) == g_map_seed_x) {
            u[0x0d]++;
            if (u[0x0d] > 41) {
                u[0x0d] = 0;
            }
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(buf, "Enemy %s.", g_unit_defs[u[0x0d]].name));
        }
    }
    g_msg_active = 0;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(1);
}

/*
 * Full main-screen rebuild: stop music, reset noise/entities, render 3D/2D
 * viewports, redraw party names/slots/nav graph/right panel/pause button.
 * Original address: OVR_41:11d2 (thunk 17)
 */
void far ovr41_draw_sky(int play_sfx)
{
    int i;

    ovr01_clear_card_bg();
    ovr11_stop_all();
    if (play_sfx && g_cfg_dig_char != '1' && g_cfg_dig_char != '4') {
        ovr11_play_music(6, 0);
    }

    ovr34_clear_command_mode();
    g_map_overlay_mode = g_party_flag_9b;
    if (!g_party_flag_9b && !ovr01_can_toggle_view()) {
        g_map_overlay_mode = 1;
    }

    ovr28_draw_view_btn();
    ovr06_init_noise();

    g_sub_err = 9;
    if (g_debug_flag) printf("%d \r", 9);
    ovr02_reset_msg_timer();

    g_sub_err = 10;
    if (g_debug_flag) printf("%d \r", 10);
    ovr15_clear_entities();

    g_sub_err = 11;
    if (g_debug_flag) printf("%d \r", 11);
    ovr10_redraw_scene_raw();

    g_sub_err = 12;
    if (g_debug_flag) printf("%d \r", 12);
    ovr14_draw_party_names();

    g_sub_err = 13;
    if (g_debug_flag) printf("%d \r", 13);
    g_vga_seg = VGA_SEG;

    if (!g_suppress_msgs) {
        for (i = 0; i < 5; i++) {
            ovr01_update_party_slot(i);
            ovr01_draw_party_btn(i, VGA_SEG);
        }
        g_sub_err = 14;
        if (g_debug_flag) printf("%d \r", 14);
    }

    g_sub_err = 15;
    if (g_debug_flag) printf("%d \r", 15);
    ovr18_update_nav_nodes();

    g_sub_err = 16;
    if (g_debug_flag) printf("%d \r", 16);
    ovr41_init_nav_graph();

    g_sub_err = 17;
    if (g_debug_flag) printf("%d \r", 17);
    if (!g_overview_unlocked) {
        ovr41_disable_nav_node(8);
    }

    g_sub_err = 18;
    if (g_debug_flag) printf("%d \r", 18);
    g_sub_err = 19;
    if (g_debug_flag) printf("%d \r", 19);
    ovr01_redraw_panel();

    g_sub_err = 20;
    if (g_debug_flag) printf("%d \r", 20);
    if (g_paused && !g_map_overlay_mode) {
        ovr28_update_pause_btn();
    }
}

/*
 * Refresh right-hand party panels, nav graph, and active party selection.
 * Original address: OVR_41:1520 (thunk 18)
 */
void far ovr41_refresh_panels(void)
{
    int i;

    ovr06_init_noise();
    ovr02_reset_msg_timer();
    ovr15_clear_entities();
    ovr14_draw_party_names();
    g_vga_seg = VGA_SEG;

    for (i = 0; i < 5; i++) {
        ovr01_update_party_slot(i);
        ovr01_draw_party_btn(i, VGA_SEG);
    }

    ovr18_update_nav_nodes();
    ovr41_init_nav_graph();
    if (!g_overview_unlocked) {
        ovr41_disable_nav_node(8);
    }
    g_active_party = g_saved_active_party;
    ovr01_redraw_panel();
}

/*
 * Scroll camera North(0)/East(1)/South(2)/West(3) by normal or fast step.
 * Original address: OVR_41:15a0 (thunk 19)
 */
void far ovr41_scroll_map(int dir, int fast)
{
    byte d = (byte)dir;

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, VGA_SEG);

    if (fast) {
        switch (d) {
            case 0:
                if (g_map_seed_x > 8) {
                    g_compass_dir = 0;
                    ovr01_redraw_panel();
                    ovr14_main_menu();
                    g_map_seed_x -= 8;
                    d = 0xFF;
                }
                break;
            case 1:
                if (g_map_seed_y + 17 < 148) {
                    g_compass_dir = 2;
                    ovr01_redraw_panel();
                    ovr14_main_menu();
                    g_map_seed_y += 16;
                    d = 0xFF;
                }
                break;
            case 2:
                if (g_map_seed_x + 8 <= 57) {
                    g_compass_dir = 4;
                    ovr01_redraw_panel();
                    ovr14_main_menu();
                    g_map_seed_x += 8;
                    d = 0xFF;
                }
                break;
            case 3:
                if (g_map_seed_y - 17 >= 0) {
                    g_compass_dir = 6;
                    ovr01_redraw_panel();
                    ovr14_main_menu();
                    g_map_seed_y -= 16;
                    d = 0xFF;
                }
                break;
        }
    }

    switch (d) {
        case 0:
            if (g_map_seed_x <= 1) return;
            g_compass_dir = 0;
            ovr01_redraw_panel();
            ovr14_main_menu();
            g_map_seed_x--;
            break;
        case 1:
            if (g_map_seed_y + 5 >= 148) return;
            g_compass_dir = 2;
            ovr01_redraw_panel();
            ovr14_main_menu();
            g_map_seed_y += 4;
            break;
        case 2:
            if (g_map_seed_x + 1 > 57) return;
            g_compass_dir = 4;
            ovr01_redraw_panel();
            ovr14_main_menu();
            g_map_seed_x++;
            break;
        case 3:
            if (g_map_seed_y - 6 < 0) return;
            g_compass_dir = 6;
            ovr01_redraw_panel();
            ovr14_main_menu();
            g_map_seed_y -= 4;
            break;
    }

    if (g_msg_active) {
        ovr02_show_msg_vga("");
    }
    g_msg_active = 0;
    g_world_flag_9096 = 0;

    g_sub_err = 0x33;
    if (g_debug_flag) printf("%d \r", 0x33);
    ovr41_draw_sky(1);

    g_sub_err = 0x35;
    if (g_debug_flag) printf("%d \r", 0x35);
}

/*
 * Toggle between 3D isometric terrain view and 2D strategic map view.
 * Original address: OVR_41:1847 (thunk 20)
 */
void far ovr41_toggle_view(void)
{
    g_party_flag_9b = (byte)!g_party_flag_9b;
    g_map_overlay_mode = g_party_flag_9b;
    ovr28_toggle_view_btn();

    if (!ovr01_can_toggle_view()) {
        g_map_overlay_mode = 1;
        ovr02_show_msg_vga("You cannot see the terrain here.");
        ovr11_stop_all();
    } else {
        ovr15_clear_entities();
        ovr10_redraw_scene_raw();
        if (g_map_overlay_mode) {
            ovr11_stop_all();
        }
        ovr28_update_pause_btn();
    }
}

/*
 * Restore saved party selection, redraw screen/panel/sparkle, and reset sim timer.
 * Original address: OVR_41:18c6 (thunk 21)
 */
void far ovr41_redraw_all(void)
{
    ovr01_clear_sparkle();
    g_active_party = g_saved_active_party;
    g_party_mode = g_saved_party_mode;
    ovr41_draw_sky(0);

    if (g_active_party > 5) {
        g_active_party = 5;
    }
    while (g_active_party != 5 && g_party_exists[g_active_party] == -1) {
        if (g_active_party == 0) {
            g_active_party = 5;
        } else {
            g_active_party--;
        }
    }

    if (!g_suppress_msgs) {
        ovr01_redraw_panel();
    }
    ovr01_redraw_view();
    g_sim_last_tick = *g_bios_ticks;
}

/*
 * Open the bottom-left main menu dialog with button press/release animation.
 * Original address: OVR_41:199c (thunk 22)
 */
void far ovr41_refresh_hud(void)
{
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;

    ovr06_blit_rle(g_res_89a9[4], 0xE249U, VGA_SEG);
    ovr06_blit_rle(g_res_89a9[5], 0xE249U, VGA_SEG);
    ovr16_run_menu_dialog();
    ovr06_blit_rle(g_res_89a9[4], 0xE249U, VGA_SEG);
    ovr06_blit_rle(g_res_89a9[6], 0xE249U, VGA_SEG);

    ovr41_redraw_all();
}

/*
 * Reset the 12-node keyboard focus navigation graph (right/left/down/up).
 * Original address: OVR_41:1a4c (thunk 24)
 */
void far ovr41_init_nav_graph(void)
{
    memcpy(g_nav_right, s_nav_right_init, 12);
    memcpy(g_nav_left,  s_nav_left_init,  12);
    memcpy(g_nav_down,  s_nav_down_init,  12);
    memcpy(g_nav_up,    s_nav_up_init,    12);
}

/*
 * Bypass a disabled UI node in the 12-node keyboard focus navigation graph.
 * Original address: OVR_41:1aa1 (thunk 25)
 */
void far ovr41_disable_nav_node(int node)
{
    int i;

    for (i = 0; i < 12; i++) {
        if (i == node) {
            continue;
        }
        if (g_nav_right[i] == (byte)node) {
            g_nav_right[i] = (g_nav_right[node] == (byte)node) ? (byte)i : g_nav_right[node];
        }
        if (g_nav_left[i] == (byte)node) {
            g_nav_left[i] = (g_nav_left[node] == (byte)node) ? (byte)i : g_nav_left[node];
        }
        if (g_nav_down[i] == (byte)node) {
            g_nav_down[i] = (g_nav_down[node] == (byte)node) ? (byte)i : g_nav_down[node];
        }
        if (g_nav_up[i] == (byte)node) {
            g_nav_up[i] = (g_nav_up[node] == (byte)node) ? (byte)i : g_nav_up[node];
        }
    }
}

/*
 * Redraw a party's priority slider & mini bar while protecting the mouse cursor.
 * Original address: OVR_41:1be0 (thunk 03)
 */
void far ovr41_redraw_party_slider(int party)
{
    byte need_hide = (g_cursor_busy == 0);

    if (need_hide) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    g_vga_seg = VGA_SEG;
    if ((int)g_active_party == party) {
        ovr01_set_priority((int)g_party_priority[g_active_party], VGA_SEG);
    }
    ovr01_draw_party_btn(party, VGA_SEG);
    if (need_hide) {
        ovr08_show_cursor(&g_screen_rect);
    }
}

/*
 * Apply damage from atk to def, checking paralysis, petrification, hit SFX,
 * uncharming on hit, and death. Returns 1 if def died, 0 otherwise.
 * Original address: OVR_41:1c74 (thunk 26)
 */
byte far ovr41_apply_damage(void far *atk, void far *def, int dmg)
{
    char atk_title[80];
    char def_title[80];
    char msg[120];
    byte killed = 0;
    byte far *a = (byte far *)atk;
    byte far *d = (byte far *)def;
    byte far *ad = ENT_DEF(a);
    byte far *dd = ENT_DEF(d);

    if (ENT_STATUS(d) & 0x0080U) {
        dmg = (int)ENT_CUR_HP(d);
    }

    if (dmg < (int)ENT_CUR_HP(d)) {
        ENT_ACTION(d) = 6;
        ENT_STATE(d) = 1;
        ENT_ANIM_STEP(d) = 0;
        ovr12_reset_ent_anim(d);

        /* Paralysis touch */
        if (ENT_IS_PROJ(d) == 0 && (ENT_STATUS(d) & 0x0200U) == 0 &&
            (*(word far *)(ad + 0x3c) & 0x0040U) != 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is paralyzed by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title)),
                                   ovr12_format_unit_title(a, atk_title)),
                g_combat_msg_seg);
            ovr11_play_sound_pan(3, 0, ovr11_screen_x_to_pan((int far *)d));
            ovr41_dec_if_active(d);
            ENT_STATUS(d) |= 0x0200U;
            ovr14_refresh_bottom_bar();
            return killed;
        }

        /* Petrification gaze/touch */
        if (ENT_IS_PROJ(d) == 0 && (ENT_STATUS(d) & 0x0800U) == 0 &&
            (*(word far *)(ad + 0x40) & 0x0100U) != 0 &&
            !ovr27_saving_throw(d, 2)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is stoned by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title)),
                                   ovr12_format_unit_title(a, atk_title)),
                g_combat_msg_seg);
            ENT_STATUS(d) |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, ovr11_screen_x_to_pan((int far *)d));
            ovr41_dec_if_active(d);
            ovr14_refresh_bottom_bar();
            return killed;
        }

        ENT_CUR_HP(d) = (byte)(ENT_CUR_HP(d) - (byte)dmg);

        /* Hit sound effect */
        if ((*(word far *)(ad + 0x3c) & 0x8000U) &&
            (*(word far *)(dd + 0x3c) & 0x8000U)) {
            ovr11_play_sound_pan((byte)(0x14 + ovr17_rand_range(2)), 0,
                                 ovr11_screen_x_to_pan((int far *)d));
        } else if (ad[0x50] == 0) {
            ovr11_play_sound_pan((byte)(0x3D + ovr17_rand_range(2)), 0,
                                 ovr11_screen_x_to_pan((int far *)d));
        } else if (ad[0x50] == 0x15) {
            ovr11_play_music(ovr17_rand_range(2) == 0 ? 0x15 : 0x47, 0);
        } else if (ad[0x50] == 3) {
            ovr11_play_sound_pan((byte)(0x14 + ovr17_rand_range(2)), 0,
                                 ovr11_screen_x_to_pan((int far *)d));
        } else {
            ovr11_play_music(ad[0x50], 0);
        }

        /* Charmed attacker breaks charm when landing a blow */
        if (ENT_STATUS(a) & 0x0020U) {
            ENT_STATUS(a) &= ~0x0020U;
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is no longer charmed.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title))),
                g_combat_msg_seg);
            ENT_SIDE(a) = ad[0];
            ovr41_inc_unit_count(a);
            ovr14_refresh_bottom_bar();
        }
    } else {
        if ((signed char)dd[0x51] == -1) {
            ovr11_play_sound_pan(4, 0, ovr11_screen_x_to_pan((int far *)d));
        } else {
            ovr11_play_sound_pan(dd[0x51], 0, ovr11_screen_x_to_pan((int far *)d));
        }
        ovr41_kill_entity(a, d);
        killed = 1;
    }

    ovr14_refresh_bottom_bar();
    return killed;
}

/*
 * Cast a cleric Cure spell on target_idx scaled by caster's level.
 * Original address: OVR_41:2084 (thunk 36)
 */
void far ovr41_cast_cure_spell(void far *caster, int target_idx)
{
    char target_title[80];
    char caster_title[80];
    char msg[120];
    char far *cure_names[4];
    byte far *tgt = ENT_PTR(target_idx);
    byte far *c = (byte far *)caster;
    byte prev_hp;
    int heal;
    byte tier;
    int healed;

    memcpy(cure_names, s_cure_names, sizeof(cure_names));

    if (ENT_STATUS(tgt) & 0x0820U) {
        return;
    }

    ENT_STATUS(c) &= ~0x0008U;
    if (ENT_UNIT(c)[0x0f] < 8) {
        tier = 0;
    } else if (ENT_UNIT(c)[0x0f] < 10) {
        tier = 1;
    } else if (ENT_UNIT(c)[0x0f] < 12) {
        tier = 2;
    } else {
        tier = 3;
    }

    switch (tier) {
        case 0:
            heal = (int)ovr21_roll_dice(1, 6) + 1;
            break;
        case 1:
            heal = (int)ovr21_roll_dice(2, 6) + 2;
            break;
        case 2:
            heal = (int)ovr21_roll_dice(3, 6) + 3;
            break;
        case 3:
            heal = (int)ENT_MAX_HP(tgt) - (int)ENT_CUR_HP(tgt) - (int)ovr21_roll_dice(1, 6);
            if (heal < 6) {
                heal = (int)ovr21_roll_dice(3, 6) + 3;
                tier = 2;
            }
            break;
    }

    prev_hp = ENT_CUR_HP(tgt);
    ENT_CUR_HP(tgt) = (byte)(ENT_CUR_HP(tgt) + (byte)heal);
    if (ENT_CUR_HP(tgt) > ENT_MAX_HP(tgt)) {
        ENT_CUR_HP(tgt) = ENT_MAX_HP(tgt);
    }
    if (ENT_CUR_HP(tgt) == prev_hp) {
        return;
    }

    ovr11_play_sound_pan(0x3B, 0, ovr11_screen_x_to_pan((int far *)c));
    healed = (int)ENT_CUR_HP(tgt) - (int)prev_hp;
    ovr02_show_msg_modal(
        ovr17_vsprintf_ret(msg,
                           "%s casts %s on %s to heal %d hitpoint%s for a total of %d hitpoint%s.",
                           ovr15_capitalize_temp(ovr12_format_unit_title(c, caster_title)),
                           cure_names[tier],
                           ovr12_format_unit_title(tgt, target_title),
                           healed, ovr41_plural_s(healed),
                           (int)ENT_CUR_HP(tgt), ovr41_plural_s((int)ENT_CUR_HP(tgt))),
        g_combat_msg_seg);
}

/*
 * Resolve a melee, missile, breath, spell, poison, disease, or energy-drain attack.
 * Original address: OVR_41:22cb (thunk 28)
 */
void far ovr41_resolve_attack(void far *atk, int target_idx)
{
    char tgt_title[80];
    char atk_title[80];
    char msg[120];
    byte far *a = (byte far *)atk;
    byte far *t;
    byte far *ad;
    byte far *td;
    int dmg;
    byte killed;

    if (ovr41_try_turn_undead(a)) {
        return;
    }
    if (target_idx < 0 || target_idx >= (int)g_entity_count) {
        return;
    }

    t = ENT_PTR(target_idx);
    if (ENT_IS_PROJ(t) == 0) {
        ENT_VX(t) = 0;
        ENT_VY(t) = 0;
    }

    if (ENT_STATUS(a) & 8) {
        ovr41_cast_cure_spell(a, target_idx);
        return;
    }

    if (ENT_SPELL(a) != 0) {
        ovr27_resolve_spell_hit(a, target_idx);
        return;
    }

    ad = ENT_DEF(a);
    td = ENT_DEF(t);

    /* Breath weapon vs. normal weapon damage roll */
    if (ENT_ATK_MODE(a) == 4 && (*(word far *)(ad + 0x3e) & 0x0200U) != 0) {
        dmg = (int)ENT_CUR_HP(a);
        if (ovr27_save_vs_breath(t)) {
            dmg >>= 1;
        }
    } else {
        dmg = (int)ovr21_roll_dice((int)ad[0x38], (int)ad[0x39]) +
              (int)ad[0x3a] + (int)ovr12_get_weapon_bonus(a);
    }

    if (dmg != 0 && (*(word far *)(ad + 0x40) & 8) != 0) {
        dmg += (int)ovr12_get_stat_mod(ENT_UNIT(a)[0x1a], 0);
        if (dmg < 1) {
            dmg = 1;
        }
    }

    /* Immunity checks: non-magical, < +2 magical, missile immunity */
    if ((*(word far *)(td + 0x3e) & 8) != 0 && ovr12_get_weapon_bonus(a) <= 0) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from non-magical weapons.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_seg);
        ovr11_play_sound_pan(0x16, 0, ovr11_screen_x_to_pan((int far *)t));
        return;
    }
    if ((*(word far *)(td + 0x40) & 0x0040U) != 0 && ovr12_get_weapon_bonus(a) <= 1) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from less than +2 weapons.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_seg);
        ovr11_play_sound_pan(0x16, 0, ovr11_screen_x_to_pan((int far *)t));
        return;
    }
    if ((*(word far *)(td + 0x3e) & 0x0010U) != 0 && ENT_ATK_MODE(a) == 2) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from missile attacks.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_seg);
        ovr11_play_sound_pan(0x16, 0, ovr11_screen_x_to_pan((int far *)t));
        return;
    }

    killed = ovr41_apply_damage(a, t, dmg);

    /* Poison */
    if (!killed && ENT_ATK_MODE(a) == 0 && (*(word far *)(ad + 0x3e) & 2) != 0) {
        if (!ovr27_saving_throw(t, 0)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s poisons %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
            ovr11_play_sound_pan(0x55, 0, ovr11_screen_x_to_pan((int far *)a));
            ovr41_kill_entity(a, t);
            killed = 1;
        }
    }

    /* Blast spore disease */
    if (!killed && (*(word far *)(ad + 0x3e) & 4) != 0) {
        if (!ovr27_saving_throw(t, 0) && (*(word far *)(ENT_UNIT(t) + 0x14) & 1) == 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s infects %s with blast spore disease.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
            ovr11_play_sound_pan(5, 0, ovr11_screen_x_to_pan((int far *)t));
            *(word far *)(ENT_UNIT(t) + 0x14) |= 1;
        }
    }

    /* Single energy drain */
    if (!killed && (*(word far *)(ad + 0x3e) & 0x0400U) != 0 &&
        ovr17_rand_range((int)ENT_UNIT(a)[0x0e]) == 0) {
        if (ovr27_drain_levels(a, t, 1)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains all energy from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains a level from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
        }
    }

    /* Double energy drain */
    if (!killed && (*(word far *)(ad + 0x3e) & 0x0800U) != 0 &&
        ovr17_rand_range((int)ENT_UNIT(a)[0x0e]) == 0) {
        if (ovr27_drain_levels(a, t, 2)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains all energy from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains two levels from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_seg);
        }
    }
}

/*
 * Resolve an entity's attack and transition it out of the attack state.
 * Original address: OVR_41:297d (thunk 27)
 */
void far ovr41_finish_attack(void far *atk, int target_idx)
{
    ovr41_resolve_attack(atk, target_idx);
    ovr12_end_ent_attack(atk);
}

/*
 * Debug key (Alt+Z): kill all hostile (side != 0) entities on screen.
 * Original address: OVR_41:29a0 (thunk 32)
 */
void far ovr41_debug_reveal_map(void)
{
    int i;

    for (i = 0; i < (int)g_entity_count; i++) {
        if (ENT_SIDE(ENT_PTR(i)) != 0) {
            ovr41_kill_entity(NULL, ENT_PTR(i));
        }
    }
}

/*
 * Return XP value for defeating a single member of unit.
 * Original address: OVR_41:29ea (thunk 34)
 */
dword far ovr41_get_monster_xp(void far *unit)
{
    word xp_tbl[22];
    byte far *u = (byte far *)unit;
    byte uid = u[0x0d];
    byte far *def = (byte far *)&g_unit_defs[uid];
    byte lv;

    memcpy(xp_tbl, s_hd_xp_table, sizeof(xp_tbl));

    if ((signed char)def[0x46] == -1) {
        return (dword)(*(word far *)(def + 0x48));
    }

    lv = u[0x0f];
    if (lv < 22) {
        return (dword)xp_tbl[lv];
    }
    return (dword)((int)lv * 250 - 2750);
}
