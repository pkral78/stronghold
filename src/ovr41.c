/*
 * OVR_41: D&D Combat Resolution, Turn Undead, Cure Spells, XP/Leveling,
 *         Map Scrolling, View Toggle & HUD/Panel Refresh
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_input.h"
#include "plat_video.h"
#include "strong.h"
#include "globals.h"

#define UNIT_AT(idx) ((u8 *)g_units + (u32)(u16)(idx) * 0x37U)

static u16 read_u16_le(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static i16 read_i16_le(const u8 *p)
{
    return (i16)read_u16_le(p);
}

static u32 read_u32_le(const u8 *p)
{
    return (u32)p[0] |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

static void write_u16_le(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)(v >> 8);
}

static void write_u32_le(u8 *p, u32 v)
{
    p[0] = (u8)(v & 0xFFU);
    p[1] = (u8)((v >> 8) & 0xFFU);
    p[2] = (u8)((v >> 16) & 0xFFU);
    p[3] = (u8)((v >> 24) & 0xFFU);
}

static u16 udef_w3c(const UnitDef *d) { return read_u16_le(d->extra + 0x10); }
static u16 udef_w3e(const UnitDef *d) { return read_u16_le(d->extra + 0x12); }
static u16 udef_w40(const UnitDef *d) { return read_u16_le(d->extra + 0x14); }

static const i16 s_lunge_dx[4] = { 54, 39, 29, 16 };

static const u8 s_nav_right_init[12] = { 1, 2, 3, 3, 0, 5, 4, 7, 7, 8, 9, 0 };
static const u8 s_nav_left_init[12]  = { 4, 0, 1, 2, 6, 4, 6, 8, 9, 10, 10, 6 };
static const u8 s_nav_down_init[12]  = { 9, 8, 8, 7, 11, 7, 10, 7, 8, 9, 10, 10 };
static const u8 s_nav_up_init[12]    = { 0, 1, 2, 3, 4, 3, 6, 3, 2, 0, 6, 4 };

static const char *const s_cure_names[4] = {
    "cure light wounds",
    "cure serious wounds",
    "cure critical wounds",
    "cure all"
};

static const u16 s_hd_xp_table[22] = {
       5,   10,   20,   35,   75,  175,  275,  450,
     650,  900, 1000, 1100, 1250, 1350, 1500, 1650,
    1850, 2000, 2125, 2250, 2375, 2500
};

/* Return "" for singular (count == 1), "s" for plural. */
char *ovr41_plural_s(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Duplicate plural suffix helper. */
char *ovr41_plural_s_alt(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Check a unit's XP against g_xp_tables and apply level-up + rolled HP gain. */
void ovr41_level_up_unit(void *unit)
{
    u8 *u = (u8 *)unit;
    u8 cls = g_unit_defs[u[0x0D]].extra[0x1A];
    u32 next_xp;
    u8 hp_gain;

    if (cls == 0xFFU) {
        cls = 0;
    }

    next_xp = g_xp_tables[cls][u[0x0F]];
    if (next_xp == 0UL) {
        write_u32_le(u + 0x10, g_xp_tables[cls][u[0x0F] - 1] + 1UL);
    } else if (read_u32_le(u + 0x10) >= next_xp) {
        write_u32_le(u + 0x10, next_xp + 1UL);
        u[0x0F]++;
        hp_gain = ovr15_roll_level_hp(u);
        u[0x31] = (u8)(u[0x31] + hp_gain);
        u[0x32] = (u8)(u[0x32] + hp_gain);
    }
}

/* Award XP to killer for defeating count members of victim's unit. */
void ovr41_award_kill_xp(void *victim, u8 count, void *killer)
{
    u8 *k = (u8 *)killer;
    u32 xp;

    if (count == 0) {
        return;
    }
    if ((i8)g_unit_defs[k[0x0D]].extra[0x1A] != -1) {
        xp = ovr41_get_monster_xp(victim) * (u32)count;
        xp = ovr15_apply_prime_req_xp(k, xp);
        write_u32_le(k + 0x10, read_u32_le(k + 0x10) + xp);
        ovr41_level_up_unit(k);
    }
}

/* Decrement the unit member count for display entity ent and flag combat dirty. */
void ovr41_dec_unit_count(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    u8 *u = e->unit;

    if (g_debug_flag) {
        printf("kill 4\r");
    }
    if (u[0x0E] != 0) {
        u[0x0E]--;
    }
    g_combat_dirty = 1;
}

/* Decrement member count only if entity is not paralyzed/stoned/charmed/turned. */
void ovr41_dec_if_active(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    if ((e->status_flags & 0x0AE4U) == 0) {
        ovr41_dec_unit_count(ent);
    }
}

/* Increment the unit member count for display entity ent (e.g. uncharming). */
void ovr41_inc_unit_count(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    e->unit[0x0E]++;
}

/* Remove display entity ent_idx from g_entities[], fixing target indices & grid. */
void ovr41_remove_entity(i16 ent_idx, i16 flag)
{
    DisplayEntity *e = &g_entities[ent_idx];
    u8 *u = e->unit;
    i16 unit_idx = e->unit_idx;
    u8 still_present = 0;
    i16 i;

    ovr12_clear_ent_from_grid((i16)(ent_idx + 1));

    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *other = &g_entities[i];
        if (i != ent_idx && other->unit_idx == unit_idx) {
            still_present = 1;
        }
        if (other->target_idx != 0xFFU) {
            if ((i16)other->target_idx > ent_idx) {
                other->target_idx--;
            } else if ((i16)other->target_idx == ent_idx) {
                other->target_idx = 0xFF;
            }
        }
    }

    if (ent_idx + 1 < (i16)g_entity_count) {
        memmove(&g_entities[ent_idx], &g_entities[ent_idx + 1],
                (size_t)((i16)g_entity_count - ent_idx - 1) * sizeof(DisplayEntity));
    }
    g_entity_count--;

    if (flag && !still_present &&
        read_i16_le(u + 2) == g_map_seed_x &&
        (u16)(g_map_seed_y - 2) <= read_u16_le(u + 0)) {
        write_u16_le(u + 8, read_u16_le(u + 4));
        write_u16_le(u + 10, read_u16_le(u + 6));
        ovr14_on_unit_exit_view(u, u[0x0C]);
    }
}

/* Return singular or plural class name string for party slot (0..4). */
char *ovr41_party_class_name(u8 party, i16 singular)
{
    u8 cls;

    if (g_party_exists[party] == -1) {
        return "";
    }
    cls = ((u8 *)g_temp_allocs[(u8)g_party_exists[party]])[0x2F];
    return singular ? g_class_singular[cls] : g_class_plural[cls];
}

/* Return "is" for singular (count == 1) or "are" for plural. */
char *ovr41_is_or_are(i16 count)
{
    return (count == 1) ? "is" : "are";
}

/* Display party stance allocation summary in the bottom message bar. */
void ovr41_update_party_ui(u8 party)
{
    char msg[120];
    u8 recruit;
    u8 train;
    u8 build;
    i16 count = 0;
    i16 i;
    i8 reg_id;

    reg_id = g_party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i = 0; i < (i16)g_entity_count; i++) {
        if ((i8)g_entities[i].unit[0x1A] == reg_id) {
            count++;
        }
    }

    ovr14_get_stance_pcts(party, &build, &train, &recruit);
    ovr02_show_msg(
        ovr17_vsprintf_ret(
            msg,
            "The %d unit%s loyal to %s %s %d%% recruiting, %d%% training, and %d%% building.",
            (int)count,
            ovr41_plural_s(count),
            (char *)g_temp_allocs[(u8)reg_id],
            ovr41_is_or_are(count),
            (int)recruit, (int)train, (int)build),
        g_screen_fb);
}

/* Debug overlay: draw ground and air entity collision grids into bottom lines. */
void ovr41_debug_draw_grids(void)
{
    i16 r, c;

    if (!g_debug_flag) {
        return;
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            g_screen_fb[0xED80U + (u32)r * 320U + (u32)c] = (u8)(g_ent_grid_gnd[r][c] + 0x40U);
        }
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            g_screen_fb[0xEDF3U + (u32)r * 320U + (u32)c] = (u8)(g_ent_grid_air[r][c] + 0x40U);
        }
    }
    plat_video_present();
}

/* Process an entity casualty: award XP to killer, transition state to dying/hurt,
 * notify casualty handler, and decrement unit count. */
u8 ovr41_kill_entity(void *killer, void *victim)
{
    DisplayEntity *v = (DisplayEntity *)victim;
    u8 *vu = v->unit;
    UnitDef *vd = v->unit_def;

    if (v->state == 2) {
        return 0;
    }

    if (killer != NULL) {
        DisplayEntity *k = (DisplayEntity *)killer;
        if (k->unit_def->stats[0] == k->side) {
            ovr41_award_kill_xp(vu, 1, k->unit);
        }
    }

    if (vu[0x0E] == 0 || (vu[0x0E] % 16U) == 1U ||
        (v->status_flags & 0x0AE4U) != 0 ||
        (udef_w3e(vd) & 4U) != 0) {
        v->cur_hp = 0;
        v->action_timer = 10;
        v->state = 2;
        v->frame_num = 0;
    } else {
        v->cur_hp = vd->extra[0x0F];
        v->action_timer = 6;
        v->state = 1;
        v->frame_num = 0;
    }

    ovr12_reset_ent_anim(v);
    ovr25_on_unit_casualty(UNIT_AT(v->unit_idx)[0x1A]);

    if ((v->status_flags & 0x0AE4U) == 0) {
        ovr41_dec_unit_count(v);
        return 1;
    }
    return 0;
}

/* Debug key (Alt+Y): petrify the first active on-screen entity. */
void ovr41_debug_win(void)
{
    i16 i;

    if (!g_world_flag_9096) {
        return;
    }
    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *e = &g_entities[i];
        if ((e->status_flags & 0x0800U) == 0) {
            ovr41_dec_if_active(e);
            e->status_flags |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&e->x));
            ovr14_on_entity_stoned();
            return;
        }
    }
}

/* Blast spore / explosive death AoE (6d6 damage, save vs. death/breath for half). */
void ovr41_blast_spore_aoe(i16 ent_idx)
{
    DisplayEntity *src = &g_entities[ent_idx];
    i16 i;
    i16 dmg;

    if ((udef_w3e(src->unit_def) & 4U) == 0) {
        return;
    }

    for (i = 0; i < (i16)g_entity_count; i++) {
        DisplayEntity *dst = &g_entities[i];
        if (i != ent_idx && abs((int)src->x - (int)dst->x) < 50) {
            dmg = (i16)ovr21_roll_dice(6, 6);
            if (ovr27_saving_throw(dst, 1)) {
                dmg >>= 1;
            }
            ovr41_apply_damage(src, dst, dmg);
        }
    }
}

/* Position target entity relative to attacker during a lunge/knockback animation. */
void ovr41_position_lunge(i16 ent_idx)
{
    DisplayEntity *src = &g_entities[ent_idx];
    DisplayEntity *tgt = &g_entities[src->target_idx];
    i16 step;

    step = (i16)src->frame_num;
    if (step > 2) {
        step = 3;
    }

    if (src->facing == 0) {
        tgt->x = (i16)(src->x + s_lunge_dx[step]);
    } else {
        tgt->x = (i16)(src->x - s_lunge_dx[step]);
    }
    if (tgt->x > 210) tgt->x = 210;
    if (tgt->x < 0) tgt->x = 0;

    tgt->y = src->y;
    tgt->dy = 0;
    tgt->dx = 0;
}

/* Return 2d6 target number needed for a cleric to turn undead of rank undead_hd. */
u8 ovr41_turn_undead_target(u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ovr12_cleric_turn_rank(cleric_lv);

    if ((i16)undead_hd > (i16)rank + 2) return 13;
    if ((i16)undead_hd == (i16)rank + 2) return 11;
    if ((i16)undead_hd == (i16)rank + 1) return 9;
    if (undead_hd == rank) return 7;
    return 2;
}

/* Roll total HD of undead affected by a successful Turn Undead attempt. */
u8 ovr41_turn_undead_roll(u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ovr12_cleric_turn_rank(cleric_lv);

    if ((i16)rank + 1 >= (i16)undead_hd + 15) {
        return ovr21_roll_dice(4, 6);
    }
    if ((i16)rank + 1 >= (i16)undead_hd + 10) {
        return ovr21_roll_dice(3, 6);
    }
    return ovr21_roll_dice(2, 6);
}

/* Return 1 if cleric destroys undead outright ("D" result on BECMI Turn table). */
u8 ovr41_turn_undead_destroys(u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ovr12_cleric_turn_rank(cleric_lv);

    return ((i16)rank + 1 >= (i16)undead_hd + 4) ? 1 : 0;
}

/* Execute a cleric's Turn Undead action if status bit 0x0002 is set. */
u8 ovr41_try_turn_undead(void *ent)
{
    char title_buf[80];
    char msg_buf[80];
    DisplayEntity *e = (DisplayEntity *)ent;
    DisplayEntity *tgt;
    DisplayEntity *cand;
    u8 target_hd;
    u8 turned_cnt;
    u8 destroys;
    u8 members;
    i16 budget;
    i16 i;
    u8 roll;

    if ((e->status_flags & 2U) == 0) {
        return 0;
    }

    e->action_state = 0;
    e->status_flags &= (u16)~2U;
    if (e->target_idx == 0xFFU) {
        return 0;
    }

    tgt = &g_entities[e->target_idx];
    target_hd = tgt->unit_def->extra[0x16];
    if (target_hd == 0) {
        return 0;
    }

    roll = ovr21_roll_dice(2, 6);
    if (roll < ovr41_turn_undead_target(target_hd, e->unit[0x0F])) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s fails to turn.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf))),
            g_combat_msg_fb);
        ovr12_reset_ent_anim(e);
        return 1;
    }

    budget = (i16)ovr41_turn_undead_roll(target_hd, e->unit[0x0F]);
    destroys = ovr41_turn_undead_destroys(target_hd, e->unit[0x0F]);
    turned_cnt = 0;

    for (i = 0; i < (i16)g_entity_count && budget != 0; i++) {
        cand = &g_entities[i];
        if (cand->unit_def->extra[0x16] != 0 &&
            cand->side != e->side &&
            (cand->status_flags & 4U) == 0 &&
            cand->state == 0 &&
            (turned_cnt == 0 || (i16)cand->unit[0x0F] <= budget) &&
            cand->unit_def->extra[0x16] <= target_hd) {

            members = ((cand->status_flags & 0x0AE4U) == 0) ? cand->unit[0x0E] : 1;
            while (members != 0 && budget != 0) {
                if (!destroys) {
                    ovr41_dec_if_active(cand);
                    cand->dx = 0;
                    cand->dy = 0;
                    cand->status_flags |= 4U;
                    cand->state = 1;
                    cand->frame_num = 0;
                    cand->action_timer = 5;
                    ovr12_reset_ent_anim(cand);
                } else {
                    ovr41_kill_entity(e, cand);
                }
                turned_cnt++;
                if (budget < (i16)cand->unit[0x0F]) {
                    budget = 0;
                } else {
                    budget = (i16)(budget - (i16)cand->unit[0x0F]);
                }
                members--;
            }
        }
    }

    if (turned_cnt == 0) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg_buf, "%s cannot turn.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf))),
            g_combat_msg_fb);
    } else {
        if (destroys) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s destroys %d undead.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                g_combat_msg_fb);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg_buf, "%s turns %d undead.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                g_combat_msg_fb);
        }
        ovr11_play_sound_pan(0x3B, 0, (u16)ovr11_screen_x_to_pan(&e->x));
    }

    ovr12_reset_ent_anim(e);
    return 1;
}

/* Debug key (Alt+B / Alt+F): cycle building ID on the current tile by step. */
void ovr41_debug_add_gold(i16 step)
{
    char buf[81];
    u16 tile_idx;
    u8 bldg;

    tile_idx = g_map_objs[(i32)(g_map_seed_y - 1) * 60 + g_map_seed_x];
    if (tile_idx > 247U) {
        bldg = (u8)(g_tile_defs[(u32)tile_idx * 9U] + (u8)step);
        if (bldg > 247U) {
            bldg = 0;
        }
        g_tile_defs[(u32)tile_idx * 9U] = bldg;
        ovr10_redraw_minimap();
        ovr02_show_msg_vga(
            ovr17_vsprintf_ret(buf, "Building %d %s.", (int)bldg, g_bldg_defs[bldg].name));
    }
}

/* Debug key (Alt+C): cycle unit/monster type IDs for units at the current tile. */
void ovr41_debug_spawn_all(void)
{
    char buf[80];
    u16 i;
    u8 *u;

    for (i = 0; i < g_unit_count; i++) {
        u = UNIT_AT(i);
        if (read_u16_le(u + 0) >= (u16)(g_map_seed_y - 2) &&
            read_u16_le(u + 0) <= (u16)(g_map_seed_y + 1) &&
            read_i16_le(u + 2) == g_map_seed_x) {
            u[0x0D]++;
            if (u[0x0D] > 41) {
                u[0x0D] = 0;
            }
            ovr02_show_msg_vga(
                ovr17_vsprintf_ret(buf, "Enemy %s.", g_unit_defs[u[0x0D]].name));
        }
    }
    g_msg_active = 0;
    g_world_flag_9096 = 0;
    ovr41_draw_sky(1);
}

/* Full main-screen rebuild: stop music, reset noise/entities, render 3D/2D
 * viewports, redraw party names/slots/nav graph/right panel/pause button. */
void ovr41_draw_sky(i16 play_sfx)
{
    i16 i;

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
    g_vga_fb = g_screen_fb;

    if (!g_suppress_msgs) {
        for (i = 0; i < 5; i++) {
            ovr01_update_party_slot(i);
            ovr01_draw_party_btn(i, g_screen_fb);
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
    plat_video_present();
}

/* Refresh right-hand party panels, nav graph, and active party selection. */
void ovr41_refresh_panels(void)
{
    i16 i;

    ovr06_init_noise();
    ovr02_reset_msg_timer();
    ovr15_clear_entities();
    ovr14_draw_party_names();
    g_vga_fb = g_screen_fb;

    for (i = 0; i < 5; i++) {
        ovr01_update_party_slot(i);
        ovr01_draw_party_btn(i, g_screen_fb);
    }

    ovr18_update_nav_nodes();
    ovr41_init_nav_graph();
    if (!g_overview_unlocked) {
        ovr41_disable_nav_node(8);
    }
    g_active_party = g_saved_active_party;
    ovr01_redraw_panel();
    plat_video_present();
}

/* Scroll camera North(0)/East(1)/South(2)/West(3) by normal or fast step. */
void ovr41_scroll_map(i16 dir, i16 fast)
{
    u8 d = (u8)dir;

    ovr06_blit_rle(g_msg_box_sprite, 0xC31DU, g_screen_fb);

    if (fast) {
        switch (d) {
        case 0:
            if (g_map_seed_x > 8) {
                g_compass_dir = 0;
                ovr01_redraw_panel();
                ovr14_main_menu();
                g_map_seed_x = (i16)(g_map_seed_x - 8);
                d = 0xFF;
            }
            break;
        case 1:
            if (g_map_seed_y + 17 < 148) {
                g_compass_dir = 2;
                ovr01_redraw_panel();
                ovr14_main_menu();
                g_map_seed_y = (i16)(g_map_seed_y + 16);
                d = 0xFF;
            }
            break;
        case 2:
            if (g_map_seed_x + 8 <= 57) {
                g_compass_dir = 4;
                ovr01_redraw_panel();
                ovr14_main_menu();
                g_map_seed_x = (i16)(g_map_seed_x + 8);
                d = 0xFF;
            }
            break;
        case 3:
            if (g_map_seed_y - 17 >= 0) {
                g_compass_dir = 6;
                ovr01_redraw_panel();
                ovr14_main_menu();
                g_map_seed_y = (i16)(g_map_seed_y - 16);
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
        g_map_seed_y = (i16)(g_map_seed_y + 4);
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
        g_map_seed_y = (i16)(g_map_seed_y - 4);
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

/* Toggle between 3D isometric terrain view and 2D strategic map view. */
void ovr41_toggle_view(void)
{
    g_party_flag_9b = (u8)(!g_party_flag_9b);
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
    plat_video_present();
}

/* Restore saved party selection, redraw screen/panel/sparkle, and reset sim timer. */
void ovr41_redraw_all(void)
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
    g_sim_last_tick = plat_ticks();
}

/* Open the bottom-left main menu dialog with button press/release animation. */
void ovr41_refresh_hud(void)
{
    ovr01_clear_card_bg();
    ovr11_stop_all();
    g_saved_active_party = g_active_party;
    g_saved_party_mode = g_party_mode;

    ovr06_blit_rle(g_res_89a9[4], 0xE249U, g_screen_fb);
    ovr06_blit_rle(g_res_89a9[5], 0xE249U, g_screen_fb);
    plat_video_present();
    ovr16_run_menu_dialog();
    ovr06_blit_rle(g_res_89a9[4], 0xE249U, g_screen_fb);
    ovr06_blit_rle(g_res_89a9[6], 0xE249U, g_screen_fb);
    plat_video_present();

    ovr41_redraw_all();
}

/* Reset the 12-node keyboard focus navigation graph (right/left/down/up). */
void ovr41_init_nav_graph(void)
{
    memcpy(g_nav_right, s_nav_right_init, 12);
    memcpy(g_nav_left,  s_nav_left_init,  12);
    memcpy(g_nav_down,  s_nav_down_init,  12);
    memcpy(g_nav_up,    s_nav_up_init,    12);
}

/* Bypass a disabled UI node in the 12-node keyboard focus navigation graph. */
void ovr41_disable_nav_node(i16 node)
{
    i16 i;

    for (i = 0; i < 12; i++) {
        if (i == node) {
            continue;
        }
        if (g_nav_right[i] == (u8)node) {
            g_nav_right[i] = (g_nav_right[node] == (u8)node) ? (u8)i : g_nav_right[node];
        }
        if (g_nav_left[i] == (u8)node) {
            g_nav_left[i] = (g_nav_left[node] == (u8)node) ? (u8)i : g_nav_left[node];
        }
        if (g_nav_down[i] == (u8)node) {
            g_nav_down[i] = (g_nav_down[node] == (u8)node) ? (u8)i : g_nav_down[node];
        }
        if (g_nav_up[i] == (u8)node) {
            g_nav_up[i] = (g_nav_up[node] == (u8)node) ? (u8)i : g_nav_up[node];
        }
    }
}

/* Redraw a party's priority slider & mini bar while protecting the mouse cursor. */
void ovr41_redraw_party_slider(i16 party)
{
    u8 need_hide = (u8)(g_cursor_busy == 0);

    if (need_hide) {
        ovr08_hide_cursor(&g_screen_rect);
    }
    g_vga_fb = g_screen_fb;
    if ((i16)g_active_party == party) {
        ovr01_set_priority((i16)g_party_priority[g_active_party], g_screen_fb);
    }
    ovr01_draw_party_btn(party, g_screen_fb);
    if (need_hide) {
        ovr08_show_cursor(&g_screen_rect);
    }
    plat_video_present();
}

/* Apply damage from atk to def, checking paralysis, petrification, hit SFX,
 * uncharming on hit, and death. Returns 1 if def died, 0 otherwise. */
u8 ovr41_apply_damage(void *atk, void *def, i16 dmg)
{
    char atk_title[80];
    char def_title[80];
    char msg[120];
    u8 killed = 0;
    DisplayEntity *a = (DisplayEntity *)atk;
    DisplayEntity *d = (DisplayEntity *)def;
    UnitDef *ad = a->unit_def;
    UnitDef *dd = d->unit_def;

    if ((d->status_flags & 0x0080U) != 0) {
        dmg = (i16)d->cur_hp;
    }

    if (dmg < (i16)d->cur_hp) {
        d->action_timer = 6;
        d->state = 1;
        d->frame_num = 0;
        ovr12_reset_ent_anim(d);

        /* Paralysis touch */
        if (d->is_flying == 0 && (d->status_flags & 0x0200U) == 0 &&
            (udef_w3c(ad) & 0x0040U) != 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is paralyzed by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title)),
                                   ovr12_format_unit_title(a, atk_title)),
                g_combat_msg_fb);
            ovr11_play_sound_pan(3, 0, (u16)ovr11_screen_x_to_pan(&d->x));
            ovr41_dec_if_active(d);
            d->status_flags |= 0x0200U;
            ovr14_refresh_bottom_bar();
            return killed;
        }

        /* Petrification gaze/touch */
        if (d->is_flying == 0 && (d->status_flags & 0x0800U) == 0 &&
            (udef_w40(ad) & 0x0100U) != 0 &&
            !ovr27_saving_throw(d, 2)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is stoned by %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title)),
                                   ovr12_format_unit_title(a, atk_title)),
                g_combat_msg_fb);
            d->status_flags |= 0x0800U;
            ovr11_play_sound_pan(0x1B, 0, (u16)ovr11_screen_x_to_pan(&d->x));
            ovr41_dec_if_active(d);
            ovr14_refresh_bottom_bar();
            return killed;
        }

        d->cur_hp = (u8)(d->cur_hp - (u8)dmg);

        /* Hit sound effect */
        if ((udef_w3c(ad) & 0x8000U) != 0 &&
            (udef_w3c(dd) & 0x8000U) != 0) {
            ovr11_play_sound_pan((u8)(0x14U + ovr17_rand_range(2)), 0,
                                 (u16)ovr11_screen_x_to_pan(&d->x));
        } else if (ad->extra[0x24] == 0) {
            ovr11_play_sound_pan((u8)(0x3DU + ovr17_rand_range(2)), 0,
                                 (u16)ovr11_screen_x_to_pan(&d->x));
        } else if (ad->extra[0x24] == 0x15U) {
            ovr11_play_music(ovr17_rand_range(2) == 0 ? 0x15 : 0x47, 0);
        } else if (ad->extra[0x24] == 3U) {
            ovr11_play_sound_pan((u8)(0x14U + ovr17_rand_range(2)), 0,
                                 (u16)ovr11_screen_x_to_pan(&d->x));
        } else {
            ovr11_play_music(ad->extra[0x24], 0);
        }

        /* Charmed attacker breaks charm when landing a blow */
        if ((a->status_flags & 0x0020U) != 0) {
            a->status_flags &= (u16)~0x0020U;
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s is no longer charmed.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(d, def_title))),
                g_combat_msg_fb);
            a->side = ad->stats[0];
            ovr41_inc_unit_count(a);
            ovr14_refresh_bottom_bar();
        }
    } else {
        if ((i8)dd->extra[0x25] == -1) {
            ovr11_play_sound_pan(4, 0, (u16)ovr11_screen_x_to_pan(&d->x));
        } else {
            ovr11_play_sound_pan(dd->extra[0x25], 0, (u16)ovr11_screen_x_to_pan(&d->x));
        }
        ovr41_kill_entity(a, d);
        killed = 1;
    }

    ovr14_refresh_bottom_bar();
    return killed;
}

/* Cast a cleric Cure spell on target_idx scaled by caster's level. */
void ovr41_cast_cure_spell(void *caster, i16 target_idx)
{
    char target_title[80];
    char caster_title[80];
    char msg[120];
    DisplayEntity *tgt = &g_entities[target_idx];
    DisplayEntity *c = (DisplayEntity *)caster;
    u8 prev_hp;
    i16 heal = 0;
    u8 tier;
    i16 healed;

    if ((tgt->status_flags & 0x0820U) != 0) {
        return;
    }

    c->status_flags &= (u16)~0x0008U;
    if (c->unit[0x0F] < 8) {
        tier = 0;
    } else if (c->unit[0x0F] < 10) {
        tier = 1;
    } else if (c->unit[0x0F] < 12) {
        tier = 2;
    } else {
        tier = 3;
    }

    switch (tier) {
    case 0:
        heal = (i16)((i16)ovr21_roll_dice(1, 6) + 1);
        break;
    case 1:
        heal = (i16)((i16)ovr21_roll_dice(2, 6) + 2);
        break;
    case 2:
        heal = (i16)((i16)ovr21_roll_dice(3, 6) + 3);
        break;
    case 3:
        heal = (i16)((i16)tgt->max_hp - (i16)tgt->cur_hp - (i16)ovr21_roll_dice(1, 6));
        if (heal < 6) {
            heal = (i16)((i16)ovr21_roll_dice(3, 6) + 3);
            tier = 2;
        }
        break;
    }

    prev_hp = tgt->cur_hp;
    tgt->cur_hp = (u8)(tgt->cur_hp + (u8)heal);
    if (tgt->cur_hp > tgt->max_hp) {
        tgt->cur_hp = tgt->max_hp;
    }
    if (tgt->cur_hp == prev_hp) {
        return;
    }

    ovr11_play_sound_pan(0x3B, 0, (u16)ovr11_screen_x_to_pan(&c->x));
    healed = (i16)((i16)tgt->cur_hp - (i16)prev_hp);
    ovr02_show_msg_modal(
        ovr17_vsprintf_ret(msg,
                           "%s casts %s on %s to heal %d hitpoint%s for a total of %d hitpoint%s.",
                           ovr15_capitalize_temp(ovr12_format_unit_title(c, caster_title)),
                           s_cure_names[tier],
                           ovr12_format_unit_title(tgt, target_title),
                           (int)healed, ovr41_plural_s(healed),
                           (int)tgt->cur_hp, ovr41_plural_s((i16)tgt->cur_hp)),
        g_combat_msg_fb);
}

/* Resolve a melee, missile, breath, spell, poison, disease, or energy-drain attack. */
void ovr41_resolve_attack(void *atk, i16 target_idx)
{
    char tgt_title[80];
    char atk_title[80];
    char msg[120];
    DisplayEntity *a = (DisplayEntity *)atk;
    DisplayEntity *t;
    UnitDef *ad;
    UnitDef *td;
    i16 dmg;
    u8 killed;

    if (ovr41_try_turn_undead(a)) {
        return;
    }
    if (target_idx < 0 || target_idx >= (i16)g_entity_count) {
        return;
    }

    t = &g_entities[target_idx];
    if (t->is_flying == 0) {
        t->dx = 0;
        t->dy = 0;
    }

    if ((a->status_flags & 8U) != 0) {
        ovr41_cast_cure_spell(a, target_idx);
        return;
    }

    if (a->spell_id != 0) {
        ovr27_resolve_spell_hit(a, target_idx);
        return;
    }

    ad = a->unit_def;
    td = t->unit_def;

    /* Breath weapon vs. normal weapon damage roll */
    if (a->atk_mode == 4 && (udef_w3e(ad) & 0x0200U) != 0) {
        dmg = (i16)a->cur_hp;
        if (ovr27_save_vs_breath(t)) {
            dmg >>= 1;
        }
    } else {
        dmg = (i16)((i16)ovr21_roll_dice((i16)ad->extra[0x0C], (i16)ad->extra[0x0D]) +
                    (i16)ad->extra[0x0E] + (i16)ovr12_get_weapon_bonus(a));
    }

    if (dmg != 0 && (udef_w40(ad) & 8U) != 0) {
        dmg = (i16)(dmg + (i16)ovr12_get_stat_mod(a->unit[0x1A], 0));
        if (dmg < 1) {
            dmg = 1;
        }
    }

    /* Immunity checks: non-magical, < +2 magical, missile immunity */
    if ((udef_w3e(td) & 8U) != 0 && ovr12_get_weapon_bonus(a) <= 0) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from non-magical weapons.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_fb);
        ovr11_play_sound_pan(0x16, 0, (u16)ovr11_screen_x_to_pan(&t->x));
        return;
    }
    if ((udef_w40(td) & 0x0040U) != 0 && ovr12_get_weapon_bonus(a) <= 1) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from less than +2 weapons.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_fb);
        ovr11_play_sound_pan(0x16, 0, (u16)ovr11_screen_x_to_pan(&t->x));
        return;
    }
    if ((udef_w3e(td) & 0x0010U) != 0 && a->atk_mode == 2) {
        ovr02_show_msg_modal(
            ovr17_vsprintf_ret(msg, "%s takes no damage from missile attacks.",
                               ovr15_capitalize_temp(ovr12_format_unit_title(t, atk_title))),
            g_combat_msg_fb);
        ovr11_play_sound_pan(0x16, 0, (u16)ovr11_screen_x_to_pan(&t->x));
        return;
    }

    killed = ovr41_apply_damage(a, t, dmg);

    /* Poison */
    if (!killed && a->atk_mode == 0 && (udef_w3e(ad) & 2U) != 0) {
        if (!ovr27_saving_throw(t, 0)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s poisons %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
            ovr11_play_sound_pan(0x55, 0, (u16)ovr11_screen_x_to_pan(&a->x));
            ovr41_kill_entity(a, t);
            killed = 1;
        }
    }

    /* Blast spore disease */
    if (!killed && (udef_w3e(ad) & 4U) != 0) {
        if (!ovr27_saving_throw(t, 0) && (read_u16_le(t->unit + 0x14) & 1U) == 0) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s infects %s with blast spore disease.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
            ovr11_play_sound_pan(5, 0, (u16)ovr11_screen_x_to_pan(&t->x));
            write_u16_le(t->unit + 0x14, (u16)(read_u16_le(t->unit + 0x14) | 1U));
        }
    }

    /* Single energy drain */
    if (!killed && (udef_w3e(ad) & 0x0400U) != 0 &&
        ovr17_rand_range((i16)a->unit[0x0E]) == 0) {
        if (ovr27_drain_levels(a, t, 1)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains all energy from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains a level from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
        }
    }

    /* Double energy drain */
    if (!killed && (udef_w3e(ad) & 0x0800U) != 0 &&
        ovr17_rand_range((i16)a->unit[0x0E]) == 0) {
        if (ovr27_drain_levels(a, t, 2)) {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains all energy from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
        } else {
            ovr02_show_msg_modal(
                ovr17_vsprintf_ret(msg, "%s drains two levels from %s.",
                                   ovr15_capitalize_temp(ovr12_format_unit_title(a, atk_title)),
                                   ovr12_format_unit_title(t, tgt_title)),
                g_combat_msg_fb);
        }
    }
}

/* Resolve an entity's attack and transition it out of the attack state. */
void ovr41_finish_attack(void *atk, i16 target_idx)
{
    ovr41_resolve_attack(atk, target_idx);
    ovr12_end_ent_attack(atk);
}

/* Debug key (Alt+Z): kill all hostile (side != 0) entities on screen. */
void ovr41_debug_reveal_map(void)
{
    i16 i;

    for (i = 0; i < (i16)g_entity_count; i++) {
        if (g_entities[i].side != 0) {
            ovr41_kill_entity(NULL, &g_entities[i]);
        }
    }
}

/* Return XP value for defeating a single member of unit. */
u32 ovr41_get_monster_xp(void *unit)
{
    u8 *u = (u8 *)unit;
    u8 uid = u[0x0D];
    UnitDef *def = &g_unit_defs[uid];
    u8 lv;

    if ((i8)def->extra[0x1A] == -1) {
        return (u32)read_u16_le(def->extra + 0x1C);
    }

    lv = u[0x0F];
    if (lv < 22) {
        return (u32)s_hd_xp_table[lv];
    }
    return (u32)((i32)lv * 250 - 2750);
}
