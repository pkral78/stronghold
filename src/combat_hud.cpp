/*
 * combat_hud.c: D&D combat resolution, turn undead, cure spells, XP/leveling,
 *               map scrolling, view toggle & HUD/panel refresh.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_input.hpp"
#include "plat_video.hpp"
#include "strong.hpp"
namespace stronghold {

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
const char *combat_plural_s(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Duplicate plural suffix helper. */
const char *combat_plural_s_alt(i16 count)
{
    return (count == 1) ? "" : "s";
}

/* Check a unit's XP against kXpTables and apply level-up + rolled HP gain. */
void combat_level_up_unit(GameEngine &engine, void *unit)
{
    Unit *u = (Unit *)unit;
    u8 cls = (u8)kUnitDefs[u->unit_type].char_class;
    u32 next_xp;
    u8 hp_gain;

    if (cls == 0xFFU) {
        cls = 0;
    }

    next_xp = kXpTables[cls][u->level];
    if (next_xp == 0UL) {
        u->xp = kXpTables[cls][u->level - 1] + 1UL;
    } else if (u->xp >= next_xp) {
        u->xp = next_xp + 1UL;
        u->level++;
        hp_gain = unit_roll_level_hp(engine, u);
        u->cur_hp = (u8)(u->cur_hp + hp_gain);
        u->max_hp = (u8)(u->max_hp + hp_gain);
    }
}

/* Award XP to killer for defeating count members of victim's unit. */
void combat_award_kill_xp(GameApp &app, void *victim, u8 count, void *killer)
{
    Unit *k = (Unit *)killer;
    u32 xp;

    if (count == 0) {
        return;
    }
    if (kUnitDefs[k->unit_type].char_class != -1) {
        xp = combat_get_monster_xp(victim) * (u32)count;
        xp = unit_apply_prime_req_xp(app.engine, k, xp);
        k->xp += xp;
        combat_level_up_unit(app.engine, k);
    }
}

/* Decrement the unit member count for display entity ent and flag combat dirty. */
void combat_dec_unit_count(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    Unit *u = e->unit;

    if (app.config.debug_flag) {
        printf("kill 4\r");
    }
    if (u->count != 0) {
        u->count--;
    }
    app.battle.combat_dirty = 1;
}

/* Decrement member count only if entity is not paralyzed/stoned/charmed/turned. */
void combat_dec_if_active(GameApp &app, void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    if ((e->status_flags & to_raw(EntStatus::Incapacitated)) == 0) {
        combat_dec_unit_count(app, ent);
    }
}

/* Increment the unit member count for display entity ent (e.g. uncharming). */
void combat_inc_unit_count(void *ent)
{
    DisplayEntity *e = (DisplayEntity *)ent;
    e->unit->count++;
}

/* Remove display entity ent_idx from battle.entities[], fixing target indices & grid. */
void combat_remove_entity(GameEngine &engine, i16 ent_idx, i16 flag)
{
    BattleScene &battle = engine.battle_mut();
    const WorldState &world = engine.world();
    DisplayEntity *e = &battle.entities[ent_idx];
    Unit *u = e->unit;
    i16 unit_idx = e->unit_idx;
    u8 still_present = 0;
    i16 i;

    ent_clear_from_grid(engine, (i16)(ent_idx + 1));

    for (i = 0; i < (i16)battle.entity_count; i++) {
        DisplayEntity *other = &battle.entities[i];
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

    if (ent_idx + 1 < (i16)battle.entity_count) {
        memmove(&battle.entities[ent_idx], &battle.entities[ent_idx + 1],
                (size_t)((i16)battle.entity_count - ent_idx - 1) * sizeof(DisplayEntity));
    }
    battle.entity_count--;

    if (flag && !still_present &&
        u->y == world.map_seed_x &&
        (u16)(world.map_seed_y - 2) <= (u16)u->x) {
        u->dest_x = u->home_x;
        u->dest_y = u->home_y;
        sim_on_unit_exit_view(engine, u, u->move_dir);
    }
}

/* Return singular or plural class name string for party slot (0..4). */
const char *combat_party_class_name(GameApp &app, u8 party, i16 singular)
{
    u8 cls;

    if (app.world.party_exists[party] == -1) {
        return "";
    }
    cls = (u8)app.world.regions[(u8)app.world.party_exists[party]]->char_class;
    return singular ? kClassSingular[cls] : kClassPlural[cls];
}

/* Return "is" for singular (count == 1) or "are" for plural. */
const char *combat_is_or_are(i16 count)
{
    return (count == 1) ? "is" : "are";
}

/* Display party stance allocation summary in the bottom message bar. */
void view_update_party_ui(GameApp &app, u8 party)
{
    char msg[120];
    u8 recruit;
    u8 train;
    u8 build;
    i16 count = 0;
    i16 i;
    i8 reg_id;

    reg_id = app.world.party_exists[party];
    if (reg_id == -1) {
        return;
    }

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        if ((i8)app.battle.entities[i].unit->region_idx == reg_id) {
            count++;
        }
    }

    orders_get_stance_pcts(app, party, &build, &train, &recruit);
    msg_show(app, 
        AssetStore::sprintf(
            msg,
            "The %d unit%s loyal to %s %s %d%% recruiting, %d%% training, and %d%% building.",
            (int)count,
            combat_plural_s(count),
            app.world.regions[(u8)reg_id]->name,
            combat_is_or_are(count),
            (int)recruit, (int)train, (int)build),
        app.screen_fb());
}

/* Debug overlay: draw ground and air entity collision grids into bottom lines. */
void combat_debug_draw_grids(GameApp &app)
{
    i16 r, c;

    if (!app.config.debug_flag) {
        return;
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            app.screen_fb()[0xED80U + (u32)r * 320U + (u32)c] = (u8)(app.battle.ent_grid_gnd[r][c] + 0x40U);
        }
    }
    for (r = 0; r < 10; r++) {
        for (c = 0; c < 105; c++) {
            app.screen_fb()[0xEDF3U + (u32)r * 320U + (u32)c] = (u8)(app.battle.ent_grid_air[r][c] + 0x40U);
        }
    }
    app.plat.video.present();
}

/* Process an entity casualty: award XP to killer, transition state to dying/hurt,
 * notify casualty handler, and decrement unit count. */
u8 combat_kill_entity(GameApp &app, void *killer, void *victim)
{
    DisplayEntity *v = (DisplayEntity *)victim;
    Unit *vu = v->unit;
    const UnitDef *vd = v->unit_def;

    if (v->state == 2) {
        return 0;
    }

    if (killer != NULL) {
        DisplayEntity *k = (DisplayEntity *)killer;
        if (k->unit_def->side == k->side) {
            combat_award_kill_xp(app, vu, 1, k->unit);
        }
    }

    if (vu->count == 0 || (vu->count % 16U) == 1U ||
        (v->status_flags & to_raw(EntStatus::Incapacitated)) != 0 ||
        (vd->flags2 & UDEF2_DISEASE) != 0) {
        v->cur_hp = 0;
        v->action_timer = 10;
        v->state = 2;
        v->frame_num = 0;
    } else {
        v->cur_hp = vd->base_hp;
        v->action_timer = 6;
        v->state = 1;
        v->frame_num = 0;
    }

    ent_reset_anim(app.engine, v);
    ai_on_unit_casualty(app.engine, app.world.units[(u16)v->unit_idx].region_idx);

    if ((v->status_flags & to_raw(EntStatus::Incapacitated)) == 0) {
        combat_dec_unit_count(app, v);
        return 1;
    }
    return 0;
}

/* Debug key (Alt+Y): petrify the first active on-screen entity. */
void combat_debug_petrify(GameApp &app)
{
    i16 i;

    if (!app.battle.view_ents_synced) {
        return;
    }
    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        DisplayEntity *e = &app.battle.entities[i];
        if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0) {
            combat_dec_if_active(app, e);
            e->status_flags |= to_raw(EntStatus::Stoned);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
            sim_on_entity_stoned(app);
            return;
        }
    }
}

/* Blast spore / explosive death AoE (6d6 damage, save vs. death/breath for half). */
void combat_blast_spore_aoe(GameApp &app, i16 ent_idx)
{
    DisplayEntity *src = &app.battle.entities[ent_idx];
    i16 i;
    i16 dmg;

    if ((src->unit_def->flags2 & UDEF2_DISEASE) == 0) {
        return;
    }

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        DisplayEntity *dst = &app.battle.entities[i];
        if (i != ent_idx && abs((int)src->x - (int)dst->x) < 50) {
            dmg = (i16)lord_roll_dice(app.engine, 6, 6);
            if (spell_saving_throw(app, dst, 1)) {
                dmg >>= 1;
            }
            combat_apply_damage(app, src, dst, dmg);
        }
    }
}

/* Position target entity relative to attacker during a lunge/knockback animation. */
void combat_position_lunge(GameApp &app, i16 ent_idx)
{
    DisplayEntity *src = &app.battle.entities[ent_idx];
    DisplayEntity *tgt = &app.battle.entities[src->target_idx];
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
u8 combat_turn_undead_target(u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ent_cleric_turn_rank(cleric_lv);

    if ((i16)undead_hd > (i16)rank + 2) return 13;
    if ((i16)undead_hd == (i16)rank + 2) return 11;
    if ((i16)undead_hd == (i16)rank + 1) return 9;
    if (undead_hd == rank) return 7;
    return 2;
}

/* Roll total HD of undead affected by a successful Turn Undead attempt. */
u8 combat_turn_undead_roll(GameApp &app, u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ent_cleric_turn_rank(cleric_lv);

    if ((i16)rank + 1 >= (i16)undead_hd + 15) {
        return lord_roll_dice(app.engine, 4, 6);
    }
    if ((i16)rank + 1 >= (i16)undead_hd + 10) {
        return lord_roll_dice(app.engine, 3, 6);
    }
    return lord_roll_dice(app.engine, 2, 6);
}

/* Return 1 if cleric destroys undead outright ("D" result on BECMI Turn table). */
u8 combat_turn_undead_destroys(u8 undead_hd, u8 cleric_lv)
{
    u8 rank = ent_cleric_turn_rank(cleric_lv);

    return ((i16)rank + 1 >= (i16)undead_hd + 4) ? 1 : 0;
}

/* Execute a cleric's Turn Undead action if status bit 0x0002 is set. */
u8 combat_try_turn_undead(GameApp &app, void *ent)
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

    if ((e->status_flags & to_raw(EntStatus::TurnPending)) == 0) {
        return 0;
    }

    e->action_state = 0;
    e->status_flags &= (u16)~to_raw(EntStatus::TurnPending);
    if (e->target_idx == 0xFFU) {
        return 0;
    }

    tgt = &app.battle.entities[e->target_idx];
    target_hd = tgt->unit_def->undead_hd;
    if (target_hd == 0) {
        return 0;
    }

    roll = lord_roll_dice(app.engine, 2, 6);
    if (roll < combat_turn_undead_target(target_hd, e->unit->level)) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg_buf, "%s fails to turn.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(e, title_buf))),
            app.hud.combat_msg_fb);
        ent_reset_anim(app.engine, e);
        return 1;
    }

    budget = (i16)combat_turn_undead_roll(app, target_hd, e->unit->level);
    destroys = combat_turn_undead_destroys(target_hd, e->unit->level);
    turned_cnt = 0;

    for (i = 0; i < (i16)app.battle.entity_count && budget != 0; i++) {
        cand = &app.battle.entities[i];
        if (cand->unit_def->undead_hd != 0 &&
            cand->side != e->side &&
            (cand->status_flags & to_raw(EntStatus::Turned)) == 0 &&
            cand->state == 0 &&
            (turned_cnt == 0 || (i16)cand->unit->level <= budget) &&
            cand->unit_def->undead_hd <= target_hd) {

            members = ((cand->status_flags & to_raw(EntStatus::Incapacitated)) == 0) ? cand->unit->count : 1;
            while (members != 0 && budget != 0) {
                if (!destroys) {
                    combat_dec_if_active(app, cand);
                    cand->dx = 0;
                    cand->dy = 0;
                    cand->status_flags |= to_raw(EntStatus::Turned);
                    cand->state = 1;
                    cand->frame_num = 0;
                    cand->action_timer = 5;
                    ent_reset_anim(app.engine, cand);
                } else {
                    combat_kill_entity(app, e, cand);
                }
                turned_cnt++;
                if (budget < (i16)cand->unit->level) {
                    budget = 0;
                } else {
                    budget = (i16)(budget - (i16)cand->unit->level);
                }
                members--;
            }
        }
    }

    if (turned_cnt == 0) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg_buf, "%s cannot turn.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(e, title_buf))),
            app.hud.combat_msg_fb);
    } else {
        if (destroys) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s destroys %d undead.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                app.hud.combat_msg_fb);
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg_buf, "%s turns %d undead.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(e, title_buf)),
                                   (int)turned_cnt),
                app.hud.combat_msg_fb);
        }
        app.play_sfx(0x3B, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
    }

    ent_reset_anim(app.engine, e);
    return 1;
}

/* Debug key (Alt+B / Alt+F): cycle building ID on the current tile by step. */
void combat_debug_add_gold(GameApp &app, i16 step)
{
    char buf[81];
    u16 tile_idx;
    u8 bldg;

    tile_idx = app.world.map_objs[(i32)(app.world.map_seed_y - 1) * 60 + app.world.map_seed_x];
    if (tile_idx > 247U) {
        bldg = (u8)(app.world.tile_defs[tile_idx].bldg_id + (u8)step);
        if (bldg > 247U) {
            bldg = 0;
        }
        app.world.tile_defs[tile_idx].bldg_id = bldg;
        render3d_redraw_minimap(app);
        msg_show_vga(app, 
            AssetStore::sprintf(buf, "Building %d %s.", (int)bldg, kBldgDefs[bldg].name));
    }
}

/* Debug key (Alt+C): cycle unit/monster type IDs for units at the current tile. */
void combat_debug_spawn_all(GameApp &app)
{
    char buf[80];
    u16 i;
    Unit *u;

    for (i = 0; i < app.world.unit_count; i++) {
        u = &app.world.units[i];
        if ((u16)u->x >= (u16)(app.world.map_seed_y - 2) &&
            (u16)u->x <= (u16)(app.world.map_seed_y + 1) &&
            u->y == app.world.map_seed_x) {
            u->unit_type++;
            if (u->unit_type > 41) {
                u->unit_type = 0;
            }
            msg_show_vga(app, 
                AssetStore::sprintf(buf, "Enemy %s.", kUnitDefs[u->unit_type].name));
        }
    }
    app.hud.msg_active = 0;
    app.battle.view_ents_synced = 0;
    view_rebuild_screen(app, 1);
}

/* Full main-screen rebuild: stop music, reset noise/entities, render 3D/2D
 * viewports, redraw party names/slots/nav graph/right panel/pause button. */
void view_rebuild_screen(GameApp &app, i16 play_sfx)
{
    i16 i;

    hud_clear_card_bg(app);
    app.stop_audio();
    if (play_sfx && app.hud.cfg_dig_char != '1' && app.hud.cfg_dig_char != '4') {
        app.play_music(6, 0);
    }

    cmd_clear_mode(app.engine);
    app.hud.map_overlay_mode = app.hud.view_2d_pref;
    if (!app.hud.view_2d_pref && !hud_can_toggle_view(app.engine)) {
        app.hud.map_overlay_mode = 1;
    }

    menu_draw_view_btn(app);
    /* Preserve classic v1.0 camera-tile entry RNG anchor while keeping pure rendering/dissolve/beam/inspector refreshes 100% isolated on visual_rng. */
    app.engine.sync_camera_rng();
    sprite_init_noise(app);

    app.config.sub_err = 9;
    if (app.config.debug_flag) printf("%d \r", 9);
    msg_reset_timer(app);

    app.config.sub_err = 10;
    if (app.config.debug_flag) printf("%d \r", 10);
    unit_clear_entities(app);

    app.config.sub_err = 11;
    if (app.config.debug_flag) printf("%d \r", 11);
    render3d_redraw_scene_raw(app);

    app.config.sub_err = 12;
    if (app.config.debug_flag) printf("%d \r", 12);
    orders_load_cur_tile(app);

    app.config.sub_err = 13;
    if (app.config.debug_flag) printf("%d \r", 13);
    app.hud.vga_fb = app.screen_fb();

    if (!app.config.suppress_msgs) {
        for (i = 0; i < 5; i++) {
            hud_update_party_slot(app, i);
            hud_draw_party_btn(app, i, app.screen_fb());
        }
        app.config.sub_err = 14;
        if (app.config.debug_flag) printf("%d \r", 14);
    }

    app.config.sub_err = 15;
    if (app.config.debug_flag) printf("%d \r", 15);
    stronghold_update_nav_nodes(app);

    app.config.sub_err = 16;
    if (app.config.debug_flag) printf("%d \r", 16);
    view_init_nav_graph(app);

    app.config.sub_err = 17;
    if (app.config.debug_flag) printf("%d \r", 17);
    if (!app.hud.overview_unlocked) {
        view_disable_nav_node(app, 8);
    }

    app.config.sub_err = 18;
    if (app.config.debug_flag) printf("%d \r", 18);
    app.config.sub_err = 19;
    if (app.config.debug_flag) printf("%d \r", 19);
    hud_redraw_panel(app);

    app.config.sub_err = 20;
    if (app.config.debug_flag) printf("%d \r", 20);
    if (app.world.paused && !app.hud.map_overlay_mode) {
        menu_update_pause_btn(app);
    }
    app.plat.video.present();
}

/* Refresh right-hand party panels, nav graph, and active party selection. */
void view_refresh_panels(GameApp &app)
{
    i16 i;

    sprite_init_noise(app);
    msg_reset_timer(app);
    unit_clear_entities(app);
    orders_load_cur_tile(app);
    app.hud.vga_fb = app.screen_fb();

    for (i = 0; i < 5; i++) {
        hud_update_party_slot(app, i);
        hud_draw_party_btn(app, i, app.screen_fb());
    }

    stronghold_update_nav_nodes(app);
    view_init_nav_graph(app);
    if (!app.hud.overview_unlocked) {
        view_disable_nav_node(app, 8);
    }
    app.hud.active_party = app.hud.saved_active_party;
    hud_redraw_panel(app);
    app.plat.video.present();
}

/* Scroll camera North(0)/East(1)/South(2)/West(3) by normal or fast step. */
void view_scroll_map(GameApp &app, i16 dir, i16 fast)
{
    u8 d = (u8)dir;

    sprite_blit_rle(app, app.assets.msg_box_sprite, 0xC31DU, app.screen_fb());

    if (fast) {
        switch (d) {
        case 0:
            if (app.world.map_seed_x > 8) {
                app.hud.compass_dir = 0;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app);
                app.world.map_seed_x = (i16)(app.world.map_seed_x - 8);
                d = 0xFF;
            }
            break;
        case 1:
            if (app.world.map_seed_y + 17 < 148) {
                app.hud.compass_dir = 2;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app);
                app.world.map_seed_y = (i16)(app.world.map_seed_y + 16);
                d = 0xFF;
            }
            break;
        case 2:
            if (app.world.map_seed_x + 8 <= 57) {
                app.hud.compass_dir = 4;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app);
                app.world.map_seed_x = (i16)(app.world.map_seed_x + 8);
                d = 0xFF;
            }
            break;
        case 3:
            if (app.world.map_seed_y - 17 >= 0) {
                app.hud.compass_dir = 6;
                hud_redraw_panel(app);
                orders_flush_cur_tile(app);
                app.world.map_seed_y = (i16)(app.world.map_seed_y - 16);
                d = 0xFF;
            }
            break;
        }
    }

    switch (d) {
    case 0:
        if (app.world.map_seed_x <= 1) return;
        app.hud.compass_dir = 0;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app);
        app.world.map_seed_x--;
        break;
    case 1:
        if (app.world.map_seed_y + 5 >= 148) return;
        app.hud.compass_dir = 2;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app);
        app.world.map_seed_y = (i16)(app.world.map_seed_y + 4);
        break;
    case 2:
        if (app.world.map_seed_x + 1 > 57) return;
        app.hud.compass_dir = 4;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app);
        app.world.map_seed_x++;
        break;
    case 3:
        if (app.world.map_seed_y - 6 < 0) return;
        app.hud.compass_dir = 6;
        hud_redraw_panel(app);
        orders_flush_cur_tile(app);
        app.world.map_seed_y = (i16)(app.world.map_seed_y - 4);
        break;
    }

    if (app.hud.msg_active) {
        msg_show_vga(app, "");
    }
    app.hud.msg_active = 0;
    app.battle.view_ents_synced = 0;

    app.config.sub_err = 0x33;
    if (app.config.debug_flag) printf("%d \r", 0x33);
    view_rebuild_screen(app, 1);

    app.config.sub_err = 0x35;
    if (app.config.debug_flag) printf("%d \r", 0x35);
}

/* Toggle between 3D isometric terrain view and 2D strategic map view. */
void view_toggle(GameApp &app)
{
    app.hud.view_2d_pref = (u8)(!app.hud.view_2d_pref);
    app.hud.map_overlay_mode = app.hud.view_2d_pref;
    menu_toggle_view_btn(app);

    if (!hud_can_toggle_view(app.engine)) {
        app.hud.map_overlay_mode = 1;
        msg_show_vga(app, "You cannot see the terrain here.");
        app.stop_audio();
    } else {
        unit_clear_entities(app);
        render3d_redraw_scene_raw(app);
        if (app.hud.map_overlay_mode) {
            app.stop_audio();
        }
        menu_update_pause_btn(app);
    }
    app.plat.video.present();
}

/* Restore saved party selection, redraw screen/panel/sparkle, and reset sim timer. */
void view_redraw_all(GameApp &app)
{
    hud_clear_sparkle(app);
    app.hud.active_party = app.hud.saved_active_party;
    app.hud.party_mode = app.hud.saved_party_mode;
    view_rebuild_screen(app, 0);

    if (app.hud.active_party > 5) {
        app.hud.active_party = 5;
    }
    while (app.hud.active_party != 5 && app.world.party_exists[app.hud.active_party] == -1) {
        if (app.hud.active_party == 0) {
            app.hud.active_party = 5;
        } else {
            app.hud.active_party--;
        }
    }

    if (!app.config.suppress_msgs) {
        hud_redraw_panel(app);
    }
    hud_redraw_view(app);
    app.world.sim_last_tick = app.plat.input.ticks();
}

/* Open the bottom-left main menu dialog with button press/release animation. */
void view_refresh_hud(GameApp &app)
{
    hud_clear_card_bg(app);
    app.stop_audio();
    app.hud.saved_active_party = app.hud.active_party;
    app.hud.saved_party_mode = app.hud.party_mode;

    sprite_blit_rle(app, app.assets.hud_buttons[4], 0xE249U, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_buttons[5], 0xE249U, app.screen_fb());
    app.plat.video.present();
    dialog_run_system_menu(app);
    sprite_blit_rle(app, app.assets.hud_buttons[4], 0xE249U, app.screen_fb());
    sprite_blit_rle(app, app.assets.hud_buttons[6], 0xE249U, app.screen_fb());
    app.plat.video.present();

    view_redraw_all(app);
}

/* Reset the 12-node keyboard focus navigation graph (right/left/down/up). */
void view_init_nav_graph(GameApp &app)
{
    memcpy(app.hud.nav_right.data(), s_nav_right_init, 12);
    memcpy(app.hud.nav_left.data(),  s_nav_left_init,  12);
    memcpy(app.hud.nav_down.data(),  s_nav_down_init,  12);
    memcpy(app.hud.nav_up.data(),    s_nav_up_init,    12);
}

/* Bypass a disabled UI node in the 12-node keyboard focus navigation graph. */
void view_disable_nav_node(GameApp &app, i16 node)
{
    i16 i;

    for (i = 0; i < 12; i++) {
        if (i == node) {
            continue;
        }
        if (app.hud.nav_right[i] == (u8)node) {
            app.hud.nav_right[i] = (app.hud.nav_right[node] == (u8)node) ? (u8)i : app.hud.nav_right[node];
        }
        if (app.hud.nav_left[i] == (u8)node) {
            app.hud.nav_left[i] = (app.hud.nav_left[node] == (u8)node) ? (u8)i : app.hud.nav_left[node];
        }
        if (app.hud.nav_down[i] == (u8)node) {
            app.hud.nav_down[i] = (app.hud.nav_down[node] == (u8)node) ? (u8)i : app.hud.nav_down[node];
        }
        if (app.hud.nav_up[i] == (u8)node) {
            app.hud.nav_up[i] = (app.hud.nav_up[node] == (u8)node) ? (u8)i : app.hud.nav_up[node];
        }
    }
}

/* Redraw a party's priority slider & mini bar while protecting the mouse cursor. */
void view_redraw_party_slider(GameApp &app, i16 party)
{
    u8 need_hide = (u8)(app.cursor.busy == 0);

    if (need_hide) {
        app.cursor.hide(&app.hud.screen_rect);
    }
    app.hud.vga_fb = app.screen_fb();
    if ((i16)app.hud.active_party == party) {
        hud_set_priority(app, (i16)app.world.cur_stance.priority[app.hud.active_party], app.screen_fb());
    }
    hud_draw_party_btn(app, party, app.screen_fb());
    if (need_hide) {
        app.cursor.show(&app.hud.screen_rect);
    }
    app.plat.video.present();
}

/* Apply damage from atk to def, checking paralysis, petrification, hit SFX,
 * uncharming on hit, and death. Returns 1 if def died, 0 otherwise. */
u8 combat_apply_damage(GameApp &app, void *atk, void *def, i16 dmg)
{
    char atk_title[80];
    char def_title[80];
    char msg[120];
    u8 killed = 0;
    DisplayEntity *a = (DisplayEntity *)atk;
    DisplayEntity *d = (DisplayEntity *)def;
    const UnitDef *ad = a->unit_def;
    const UnitDef *dd = d->unit_def;

    if ((d->status_flags & to_raw(EntStatus::Asleep)) != 0) {
        dmg = (i16)d->cur_hp;
    }

    if (dmg < (i16)d->cur_hp) {
        d->action_timer = 6;
        d->state = 1;
        d->frame_num = 0;
        ent_reset_anim(app.engine, d);

        /* Paralysis touch */
        if (d->is_flying == 0 && (d->status_flags & to_raw(EntStatus::Paralyzed)) == 0 &&
            (ad->flags1 & UDEF1_PARALYZE_TOUCH) != 0) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s is paralyzed by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(d, def_title)),
                                   ent_format_unit_title(a, atk_title)),
                app.hud.combat_msg_fb);
            app.play_sfx(3, 0, (u16)AudioEngine::screen_x_to_pan(d->x));
            combat_dec_if_active(app, d);
            d->status_flags |= to_raw(EntStatus::Paralyzed);
            sim_refresh_bottom_bar(app);
            return killed;
        }

        /* Petrification gaze/touch */
        if (d->is_flying == 0 && (d->status_flags & to_raw(EntStatus::Stoned)) == 0 &&
            (ad->flags3 & UDEF3_PETRIFY_TOUCH) != 0 &&
            !spell_saving_throw(app, d, 2)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s is stoned by %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(d, def_title)),
                                   ent_format_unit_title(a, atk_title)),
                app.hud.combat_msg_fb);
            d->status_flags |= to_raw(EntStatus::Stoned);
            app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(d->x));
            combat_dec_if_active(app, d);
            sim_refresh_bottom_bar(app);
            return killed;
        }

        d->cur_hp = (u8)(d->cur_hp - (u8)dmg);

        /* Hit sound effect */
        if ((ad->flags1 & UDEF1_METAL_CLASH) != 0 &&
            (dd->flags1 & UDEF1_METAL_CLASH) != 0) {
            app.play_sfx((u8)(0x14U + app.engine.rand_range(2)), 0,
                                 (u16)AudioEngine::screen_x_to_pan(d->x));
        } else if (ad->attack_snd == 0) {
            app.play_sfx((u8)(0x3DU + app.engine.rand_range(2)), 0,
                                 (u16)AudioEngine::screen_x_to_pan(d->x));
        } else if (ad->attack_snd == 0x15U) {
            app.play_music(app.engine.rand_range(2) == 0 ? 0x15 : 0x47, 0);
        } else if (ad->attack_snd == 3U) {
            app.play_sfx((u8)(0x14U + app.engine.rand_range(2)), 0,
                                 (u16)AudioEngine::screen_x_to_pan(d->x));
        } else {
            app.play_music(ad->attack_snd, 0);
        }

        /* Charmed attacker breaks charm when landing a blow */
        if ((a->status_flags & to_raw(EntStatus::Charmed)) != 0) {
            a->status_flags &= (u16)~to_raw(EntStatus::Charmed);
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s is no longer charmed.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(d, def_title))),
                app.hud.combat_msg_fb);
            a->side = ad->side;
            combat_inc_unit_count(a);
            sim_refresh_bottom_bar(app);
        }
    } else {
        if (dd->death_snd == -1) {
            app.play_sfx(4, 0, (u16)AudioEngine::screen_x_to_pan(d->x));
        } else {
            app.play_sfx((u8)dd->death_snd, 0, (u16)AudioEngine::screen_x_to_pan(d->x));
        }
        combat_kill_entity(app, a, d);
        killed = 1;
    }

    sim_refresh_bottom_bar(app);
    return killed;
}

/* Cast a cleric Cure spell on target_idx scaled by caster's level. */
void combat_cast_cure_spell(GameApp &app, void *caster, i16 target_idx)
{
    char target_title[80];
    char caster_title[80];
    char msg[120];
    DisplayEntity *tgt = &app.battle.entities[target_idx];
    DisplayEntity *c = (DisplayEntity *)caster;
    u8 prev_hp;
    i16 heal = 0;
    u8 tier;
    i16 healed;

    if ((tgt->status_flags & (to_raw(EntStatus::Charmed) | to_raw(EntStatus::Stoned))) != 0) {
        return;
    }

    c->status_flags &= (u16)~to_raw(EntStatus::Healing);
    if (c->unit->level < 8) {
        tier = 0;
    } else if (c->unit->level < 10) {
        tier = 1;
    } else if (c->unit->level < 12) {
        tier = 2;
    } else {
        tier = 3;
    }

    switch (tier) {
    case 0:
        heal = (i16)((i16)lord_roll_dice(app.engine, 1, 6) + 1);
        break;
    case 1:
        heal = (i16)((i16)lord_roll_dice(app.engine, 2, 6) + 2);
        break;
    case 2:
        heal = (i16)((i16)lord_roll_dice(app.engine, 3, 6) + 3);
        break;
    case 3:
        heal = (i16)((i16)tgt->max_hp - (i16)tgt->cur_hp - (i16)lord_roll_dice(app.engine, 1, 6));
        if (heal < 6) {
            heal = (i16)((i16)lord_roll_dice(app.engine, 3, 6) + 3);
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

    app.play_sfx(0x3B, 0, (u16)AudioEngine::screen_x_to_pan(c->x));
    healed = (i16)((i16)tgt->cur_hp - (i16)prev_hp);
    msg_show_modal(app, 
        AssetStore::sprintf(msg,
                           "%s casts %s on %s to heal %d hitpoint%s for a total of %d hitpoint%s.",
                           unit_capitalize_temp(app.engine, ent_format_unit_title(c, caster_title)),
                           s_cure_names[tier],
                           ent_format_unit_title(tgt, target_title),
                           (int)healed, combat_plural_s(healed),
                           (int)tgt->cur_hp, combat_plural_s((i16)tgt->cur_hp)),
        app.hud.combat_msg_fb);
}

/* Resolve a melee, missile, breath, spell, poison, disease, or energy-drain attack. */
void combat_resolve_attack(GameApp &app, void *atk, i16 target_idx)
{
    char tgt_title[80];
    char atk_title[80];
    char msg[120];
    DisplayEntity *a = (DisplayEntity *)atk;
    DisplayEntity *t;
    const UnitDef *ad;
    const UnitDef *td;
    i16 dmg;
    u8 killed;

    if (combat_try_turn_undead(app, a)) {
        return;
    }
    if (target_idx < 0 || target_idx >= (i16)app.battle.entity_count) {
        return;
    }

    t = &app.battle.entities[target_idx];
    if (t->is_flying == 0) {
        t->dx = 0;
        t->dy = 0;
    }

    if ((a->status_flags & to_raw(EntStatus::Healing)) != 0) {
        combat_cast_cure_spell(app, a, target_idx);
        return;
    }

    if (a->spell_id != 0) {
        spell_resolve_hit(app, a, target_idx);
        return;
    }

    ad = a->unit_def;
    td = t->unit_def;

    /* Breath weapon vs. normal weapon damage roll */
    if (a->atk_mode == 4 && (ad->flags2 & UDEF2_FIRE_BREATH) != 0) {
        dmg = (i16)a->cur_hp;
        if (spell_save_vs_breath(app, t)) {
            dmg >>= 1;
        }
    } else {
        dmg = (i16)((i16)lord_roll_dice(app.engine, (i16)ad->dmg_dice_num, (i16)ad->dmg_dice_sides) +
                    (i16)ad->dmg_bonus + (i16)ent_get_weapon_bonus(a));
    }

    if (dmg != 0 && (ad->flags3 & UDEF3_STR_DMG_BONUS) != 0) {
        dmg = (i16)(dmg + (i16)ent_get_stat_mod(app.engine, a->unit->region_idx, 0));
        if (dmg < 1) {
            dmg = 1;
        }
    }

    /* Immunity checks: non-magical, < +2 magical, missile immunity */
    if ((td->flags2 & UDEF2_REQ_MAGIC_WPN) != 0 && ent_get_weapon_bonus(a) <= 0) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg, "%s takes no damage from non-magical weapons.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(t, atk_title))),
            app.hud.combat_msg_fb);
        app.play_sfx(0x16, 0, (u16)AudioEngine::screen_x_to_pan(t->x));
        return;
    }
    if ((td->flags3 & UDEF3_REQ_PLUS2_WPN) != 0 && ent_get_weapon_bonus(a) <= 1) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg, "%s takes no damage from less than +2 weapons.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(t, atk_title))),
            app.hud.combat_msg_fb);
        app.play_sfx(0x16, 0, (u16)AudioEngine::screen_x_to_pan(t->x));
        return;
    }
    if ((td->flags2 & UDEF2_MISSILE_IMMUNE) != 0 && a->atk_mode == 2) {
        msg_show_modal(app, 
            AssetStore::sprintf(msg, "%s takes no damage from missile attacks.",
                               unit_capitalize_temp(app.engine, ent_format_unit_title(t, atk_title))),
            app.hud.combat_msg_fb);
        app.play_sfx(0x16, 0, (u16)AudioEngine::screen_x_to_pan(t->x));
        return;
    }

    killed = combat_apply_damage(app, a, t, dmg);

    /* Poison */
    if (!killed && a->atk_mode == 0 && (ad->flags2 & UDEF2_POISON) != 0) {
        if (!spell_saving_throw(app, t, 0)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s poisons %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
            app.play_sfx(0x55, 0, (u16)AudioEngine::screen_x_to_pan(a->x));
            combat_kill_entity(app, a, t);
            killed = 1;
        }
    }

    /* Blast spore disease */
    if (!killed && (ad->flags2 & UDEF2_DISEASE) != 0) {
        if (!spell_saving_throw(app, t, 0) && (t->unit->status_flags & to_raw(UnitStatus::Diseased)) == 0) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s infects %s with blast spore disease.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
            app.play_sfx(5, 0, (u16)AudioEngine::screen_x_to_pan(t->x));
            t->unit->status_flags |= to_raw(UnitStatus::Diseased);
        }
    }

    /* Single energy drain */
    if (!killed && (ad->flags2 & UDEF2_DRAIN_1_LVL) != 0 &&
        app.engine.rand_range((i16)a->unit->count) == 0) {
        if (spell_drain_levels(app, a, t, 1)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s drains all energy from %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s drains a level from %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
        }
    }

    /* Double energy drain */
    if (!killed && (ad->flags2 & UDEF2_DRAIN_2_LVL) != 0 &&
        app.engine.rand_range((i16)a->unit->count) == 0) {
        if (spell_drain_levels(app, a, t, 2)) {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s drains all energy from %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
        } else {
            msg_show_modal(app, 
                AssetStore::sprintf(msg, "%s drains two levels from %s.",
                                   unit_capitalize_temp(app.engine, ent_format_unit_title(a, atk_title)),
                                   ent_format_unit_title(t, tgt_title)),
                app.hud.combat_msg_fb);
        }
    }
}

/* Resolve an entity's attack and transition it out of the attack state. */
void combat_finish_attack(GameApp &app, void *atk, i16 target_idx)
{
    combat_resolve_attack(app, atk, target_idx);
    ent_end_attack(app.engine, atk);
}

/* Debug key (Alt+Z): kill all hostile (side != 0) entities on screen. */
void view_debug_reveal_map(GameApp &app)
{
    i16 i;

    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        if (app.battle.entities[i].side != 0) {
            combat_kill_entity(app, NULL, &app.battle.entities[i]);
        }
    }
}

/* Return XP value for defeating a single member of unit. */
u32 combat_get_monster_xp(void *unit)
{
    Unit *u = (Unit *)unit;
    u8 uid = u->unit_type;
    const UnitDef *def = &kUnitDefs[uid];
    u8 lv;

    if (def->char_class == -1) {
        return (u32)def->xp_value;
    }

    lv = u->level;
    if (lv < 22) {
        return (u32)s_hd_xp_table[lv];
    }
    return (u32)((i32)lv * 250 - 2750);
}

} // namespace stronghold
