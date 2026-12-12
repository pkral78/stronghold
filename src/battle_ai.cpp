/*
 * battle_ai.c: Entity AI, collision grid, animation selection & battle renderer.
 */
#include <stdio.h>
#include <string.h>
#include "strong.hpp"
#include "endian.hpp"

namespace stronghold {

static u8   battle_find_spell_target(GameApp &app, void *ent, u8 *out_id);
static u8   battle_find_melee_target(GameApp &app, void *ent, u8 *out_id);
static void battle_think_entity(GameApp &app, void *ent, u8 ent_idx);
static u8   battle_is_fleeing(GameApp &app, void *ent);

static u8 battle_find_spell_target(GameApp &app, void *ent_p, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const UnitDef *def = e->unit_def;
    const AnimSpec *spec;
    u8 side;
    i16 row, x_start, x_end, dy, r;
    i8 step_x, sgn_y;
    u8 tid;

    if (def->ranged_max_x == 0) {
        *out_id = 0;
        return 0;
    }
    side = e->side;
    spec = e->anim_spec();
    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e->facing == 0) {
        step_x = 1;
        x_start = (i16)((((i16)def->ranged_min_x + spec->half_width + e->x) >> 1) - 1);
        x_end = (i16)(x_start + (((i16)def->ranged_max_x - (i16)def->ranged_min_x) >> 1));
    } else {
        step_x = -1;
        x_start = (i16)((((-spec->half_width - (i16)def->ranged_min_x) + e->x) >> 1) + 1);
        x_end = (i16)(x_start - (((i16)def->ranged_max_x - (i16)def->ranged_min_x) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = (i16)(x_start + (i16)step_x)) {
        for (dy = 0; dy <= ((i16)def->ranged_max_y >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = (i16)(row + dy * (i16)sgn_y);
                if (r >= 0 && r < 10) {
                    tid = app.battle.ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= app.battle.entity_count &&
                        app.battle.entities[tid - 1].side != side &&
                        app.battle.entities[tid - 1].state == 0) {
                        *out_id = tid;
                        if (ent_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = app.battle.ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= app.battle.entity_count &&
                        app.battle.entities[tid - 1].side != side &&
                        app.battle.entities[tid - 1].state == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = (i8)(sgn_y + 2);
            }
        }
    }
    *out_id = 0;
    return 0;
}

static u8 battle_find_melee_target(GameApp &app, void *ent_p, u8 *out_id)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const UnitDef *def = e->unit_def;
    const AnimSpec *spec;
    u8 side;
    i16 row, x_start, x_end, dy, r;
    i8 step_x, sgn_y;
    u8 tid;

    if (def->melee_max_x == 0) {
        *out_id = 0;
        return 0;
    }
    side = e->side;
    spec = e->anim_spec();
    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 9) row = 9;

    if (e->facing == 0) {
        step_x = 1;
        x_start = (i16)((((i16)def->melee_min_x + spec->half_width + e->x) >> 1) - 1);
        x_end = (i16)(x_start + (((i16)def->melee_max_x - (i16)def->melee_min_x) >> 1));
    } else {
        step_x = -1;
        x_start = (i16)((((-spec->half_width - (i16)def->melee_min_x) + e->x) >> 1) + 1);
        x_end = (i16)(x_start - (((i16)def->melee_max_x - (i16)def->melee_min_x) >> 1));
    }
    if (x_start < 0) x_start = 0;
    if (x_end < 0) x_end = 0;
    if (x_start > 0x68) x_start = 0x68;
    if (x_end > 0x68) x_end = 0x68;

    for (; x_start != x_end; x_start = (i16)(x_start + (i16)step_x)) {
        for (dy = 0; dy <= ((i16)def->melee_max_y >> 1); dy++) {
            sgn_y = -1;
            while ((sgn_y < 2 && dy != 0) || (sgn_y == -1 && dy == 0)) {
                r = (i16)(row + dy * (i16)sgn_y);
                if (r >= 0 && r < 10) {
                    tid = app.battle.ent_grid_gnd[r][x_start];
                    if (tid != 0 && tid <= app.battle.entity_count &&
                        app.battle.entities[tid - 1].side != side &&
                        app.battle.entities[tid - 1].state == 0) {
                        *out_id = tid;
                        if (ent_target_nonzero(out_id)) {
                            return *out_id;
                        }
                    }
                    tid = app.battle.ent_grid_air[r][x_start];
                    if (tid != 0 && tid <= app.battle.entity_count &&
                        app.battle.entities[tid - 1].side != side &&
                        app.battle.entities[tid - 1].state == 0) {
                        *out_id = tid;
                        return *out_id;
                    }
                }
                sgn_y = (i8)(sgn_y + 2);
            }
        }
    }
    *out_id = 0;
    return 0;
}

u8 battle_ent_collides(GameEngine &engine, void *ent_p)
{
    const BattleScene &battle = engine.battle();
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const AnimSpec *spec = e->anim_spec();
    i16 row, x1, x2;

    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (i16)((e->x - spec->half_width) >> 1);
    x2 = (i16)((e->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    if (x2 < x1) {
        engine.fatal_error(0x1E);
    }

    if (e->is_flying == 0) {
        for (; x1 <= x2; x1++) {
            if (battle.ent_grid_gnd[row][x1] != 0 || battle.ent_grid_gnd[row + 1][x1] != 0) {
                return 1;
            }
        }
    } else {
        for (; x1 <= x2; x1++) {
            if (battle.ent_grid_air[row][x1] != 0 ||
                battle.ent_grid_air[row + 1][x1] != 0 ||
                battle.ent_grid_air[row + 2][x1] != 0) {
                return 1;
            }
        }
    }
    return 0;
}

u8 battle_col_blocked(GameEngine &engine, i16 col)
{
    if (col < 0 || col > 0xD2) {
        return 0;
    }
    return !engine.view().terrain_land_at(col) ? 1 : 0;
}

static void battle_think_entity(GameApp &app, void *ent_p, u8 ent_idx)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const UnitDef *def = e->unit_def;
    u8 tid;
    i16 dx_s, dy_s;
    u16 dist;
    char title[80];
    char msg[80];

    if (e->state != 0 || (i8)e->proj_frame != -1) {
        return;
    }

    /* Paralyze recovery */
    if ((e->status_flags & to_raw(EntStatus::Paralyzed)) != 0 && app.engine.rand_range(0x0C) == 0) {
        e->status_flags &= (u16)~to_raw(EntStatus::Paralyzed);
        msg_show_modal(app, 
            AssetStore::sprintf(msg, "%s is no longer paralyzed.",
                unit_capitalize_temp(app.engine, ent_format_unit_title(e, title))),
            app.hud.combat_msg_fb);
        combat_inc_unit_count(e);
        sim_refresh_bottom_bar(app);
    }

    /* Web recovery */
    if ((e->status_flags & to_raw(EntStatus::Webbed)) != 0 &&
        (app.engine.rand_range(0x40) == 0 ||
         ((def->flags3 & UDEF3_STRONG_WEB_BREAK) != 0 && app.engine.rand_range(0x20) == 0))) {
        e->status_flags &= (u16)~to_raw(EntStatus::Webbed);
        msg_show_modal(app, 
            AssetStore::sprintf(msg, "%s breaks free of the web.",
                unit_capitalize_temp(app.engine, ent_format_unit_title(e, title))),
            app.hud.combat_msg_fb);
        e->fx_id = 0;
        ent_refresh_fx(e);
        sim_refresh_bottom_bar(app);
    }

    if ((e->status_flags & to_raw(EntStatus::Immobilized)) != 0) {
        e->dx = 0;
        e->dy = 0;
        e->action_state = 0;
        return;
    }

    if (e->dy >= 0 && e->y >= 0x15 && !battle_is_fleeing(app, e)) {
        e->dy = -1;
        if (e->dx == 0) {
            e->dx = (i8)((i16)app.engine.rand_range(3) - 1);
        }
        return;
    }

    if (battle_is_fleeing(app, e)) {
        if (e->flee_state != 2 &&
            ((e->dy == 0 && e->dx == 0 && app.engine.rand_range(4) == 0) ||
             (e->dy < 0 || e->flee_state != 1 || app.engine.rand_range(8) == 0))) {
            e->flee_state = 1;
            e->dy = (i8)app.engine.rand_range(2);
            e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
            if (e->x < 0x2A) {
                e->dx = -1;
            } else if (e->x < 0xB5) {
                e->dy = 1;
            } else {
                e->dx = 1;
            }
        }
        return;
    }

    /* Flying entity AI */
    if (e->is_flying != 0 && ent_can_act(e)) {
        if ((def->flags1 & UDEF1_SPELLCASTER) != 0 && e->y <= 0x14 &&
            battle_find_spell_target(app, e, &tid) &&
            app.battle.entities[tid - 1].y <= 0x14 &&
            spell_should_cast(app, e, (i16)(tid - 1))) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 1;
        } else if (e->y <= 0x14 &&
                   spell_roll_cast_stat(app, e, 3) &&
                   battle_find_melee_target(app, e, &tid) &&
                   app.battle.entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 0;
        } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0 && e->y <= 0x14 &&
                   ent_find_attack_target(app, e, &tid) &&
                   app.battle.entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 4;
        } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0 && e->y <= 0x14 &&
                   ent_find_attack_target(app, e, &tid) &&
                   app.battle.entities[tid - 1].y <= 0x14) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 5;
        } else if (((e->dx > 0 && e->x > 0xAA) ||
                    (e->dx < 0 && e->x < 0x34)) &&
                   app.engine.rand_range(8) == 0) {
            if (!ent_find_nearest_enemy(app, e, &dx_s, &dy_s, &dist)) {
                e->dy = 0;
            } else {
                e->dy = (i8)dy_s;
            }
            e->dx = (i8)(-e->dx);
            app.battle.entities[ent_idx].action_state = 1;
            e->frame_num = 0;
        }
        return;
    }

    /* Ground entity AI */
    if (e->is_flying == 0 && ent_can_act(e) && e->flee_state == 0 && (i8)e->proj_frame == -1) {
        if ((def->flags1 & UDEF1_CLERIC) != 0 && spell_roll_cast_stat(app, e, 2) &&
            ent_find_turn_target(app, e, &tid)) {
            e->action_state = 3;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 6;
        } else if ((def->flags1 & UDEF1_CLERIC) != 0 && e->unit->level >= 2 &&
                   spell_roll_cast_stat(app, e, 2) &&
                   ent_find_heal_target(app, e, &tid, (char)ent_idx)) {
            e->action_state = 3;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->status_flags |= (to_raw(EntStatus::Healing) | to_raw(EntStatus::HealLock));
            e->atk_mode = 0;
        } else if ((def->flags1 & UDEF1_SPELLCASTER) != 0 && e->y <= 0x14 &&
                   battle_find_spell_target(app, e, &tid) &&
                   app.battle.entities[tid - 1].y <= 0x14 &&
                   spell_should_cast(app, e, (i16)(tid - 1))) {
            e->action_state = 2;
            e->frame_num = 0;
            e->target_idx = (u8)(tid - 1U);
            e->atk_mode = 1;
        } else if (e->y <= 0x14 && spell_roll_cast_stat(app, e, 3)) {
            if (battle_find_melee_target(app, e, &tid) &&
                app.battle.entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 0;
            } else if ((def->flags2 & UDEF2_RANGED_ATTACK) != 0 &&
                       ent_find_attack_target(app, e, &tid) &&
                       app.battle.entities[tid - 1].y <= 0x14 &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0 || app.engine.rand_range(0x14) == 0) &&
                       ent_weapon_hits_target(e, &app.battle.entities[tid - 1])) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 2;
            } else if ((def->flags2 & UDEF2_FIRE_BREATH) != 0 &&
                       ent_find_attack_target(app, e, &tid) &&
                       ((def->flags3 & UDEF3_RARE_RANGED) == 0 || app.engine.rand_range(0x14) == 0) &&
                       app.battle.entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 4;
            } else if ((def->flags3 & UDEF3_LIGHTNING_BREATH) != 0 &&
                       ent_find_attack_target(app, e, &tid) &&
                       app.battle.entities[tid - 1].y <= 0x14) {
                e->action_state = 2;
                e->frame_num = 0;
                e->target_idx = (u8)(tid - 1U);
                e->atk_mode = 5;
            }
        } else if (e->y <= 0x14 && app.engine.rand_range(0x20) == 0 &&
                   (def->flags1 & UDEF1_HOWL) != 0 && e->action_state != 4 &&
                   e->unit->in_combat != 0) {
            e->action_state = 4;
            e->frame_num = 0;
            app.play_sfx(0x32, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
        } else if (e->y <= 0x14 && app.engine.rand_range(8) == 0 &&
                   (def->flags2 & UDEF2_SWALLOW_SMALL) != 0 && e->action_state != 5 &&
                   battle_find_spell_target(app, e, &tid) &&
                   (app.battle.entities[tid - 1].unit_def->flags2 & UDEF2_SMALL_SIZE) != 0) {
            app.play_sfx(0x1E, 0, (u16)AudioEngine::screen_x_to_pan(app.battle.entities[ent_idx].x));
            e->target_idx = (u8)(tid - 1U);
            e->action_state = 5;
            e->frame_num = 0;
        } else if (e->y <= 0x14 && (def->flags2 & UDEF2_PETRIFY_GAZE) != 0 &&
                   e->action_state != 6 &&
                   battle_find_spell_target(app, e, &tid) &&
                   ent_facing_other(e, &app.battle.entities[tid - 1]) &&
                   (app.battle.entities[tid - 1].status_flags & to_raw(EntStatus::Stoned)) == 0 &&
                   (app.battle.entities[tid - 1].unit_def->flags1 & UDEF1_HUMANOID) != 0) {
            app.play_sfx(0x1F, 0, (u16)AudioEngine::screen_x_to_pan(app.battle.entities[ent_idx].x));
            e->target_idx = (u8)(tid - 1U);
            e->action_state = 6;
            e->frame_num = 0;
            e->atk_mode = 3;
        } else if ((def->flags3 & UDEF3_REGENERATE) != 0 &&
                   (u16)e->max_hp >= (u16)e->cur_hp + 3U &&
                   app.engine.rand_range(0x40) == 0) {
            e->cur_hp = (u8)(e->cur_hp + 3U);
            app.play_sfx(0x4A, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
            msg_show_modal(app, 
                AssetStore::sprintf(msg,
                    "%s regenerates 3 hitpoints to a total of %d hitpoints.",
                    unit_capitalize_temp(app.engine, ent_format_unit_title(e, title)),
                    (int)e->cur_hp),
                app.hud.combat_msg_fb);
        } else if (((e->dx == 0 && e->dy == 0) ||
                    app.engine.rand_range(8) == 0) &&
                   e->action_state != 4) {
            if (app.engine.rand_range(0x0C) == 0) {
                if (e->dx == 0 && e->dy == 0) {
                    e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                    e->dy = (i8)((i16)app.engine.rand_range(3) - 1);
                } else {
                    e->dx = 0;
                    e->dy = 0;
                }
            } else {
                if (!ent_find_nearest_enemy(app, e, &dx_s, &dy_s, &dist)) {
                    if (app.engine.rand_range(8) == 0) {
                        if (e->dx == 0) {
                            e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                        } else {
                            e->dx = 0;
                        }
                    }
                    e->dy = 0;
                } else {
                    e->dy = (i8)dy_s;
                    if (dist < 0x6EU && (def->flags3 & UDEF3_KITE_RANGED) != 0) {
                        if (dist < 0x30U) {
                            if ((u16)e->screen_x < 0x14U ||
                                (u16)e->screen_x > 0xBEU) {
                                e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                                e->dy = (i8)((i16)app.engine.rand_range(3) - 1);
                            } else if (dx_s == 0) {
                                e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                            } else {
                                e->dx = (i8)(-dx_s);
                            }
                        } else {
                            e->facing = (dx_s < 0) ? 1 : 0;
                            e->dx = 0;
                            e->dy = 0;
                        }
                    } else if (dist < 6U) {
                        e->facing = (dx_s < 0) ? 1 : 0;
                        e->dx = 0;
                        e->dy = 0;
                    } else if (dx_s == 0) {
                        e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                    } else {
                        e->dx = (i8)dx_s;
                    }
                }
            }
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            } else {
                e->action_state = 0;
            }
        }
    }
}

static u8 battle_is_fleeing(GameApp &app, void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;

    if (e->flee_state < 2 &&
        ((e->status_flags & to_raw(EntStatus::Turned)) != 0 ||
         e->flee_state == 1 ||
         (e->flee_mode == 2 && app.battle.battle_both_sides != 0))) {
        return 1;
    }
    return 0;
}

void battle_mark_ent_grid(GameEngine &engine, u8 ent_id, void *ent_p)
{
    BattleScene &battle = engine.battle_mut();
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const AnimSpec *spec = e->anim_spec();
    i16 row, x1, x2;
    u16 len;

    row = (i16)(e->y >> 1);
    if (row < 0) row = 0;
    if (row > 7) row = 7;

    x1 = (i16)((e->x - spec->half_width) >> 1);
    x2 = (i16)((e->x + spec->half_width) >> 1);
    if (x1 < 0) x1 = 0;
    if (x2 < 0) x2 = 0;
    if (x1 > 0x68) x1 = 0x68;
    if (x2 > 0x68) x2 = 0x68;
    len = (u16)(x2 - x1 + 1);

    if (e->is_flying == 0) {
        memset(&battle.ent_grid_gnd[row][x1], ent_id, len);
        memset(&battle.ent_grid_gnd[row + 1][x1], ent_id, len);
    } else {
        memset(&battle.ent_grid_air[row][x1], ent_id, len);
        memset(&battle.ent_grid_air[row + 1][x1], ent_id, len);
        memset(&battle.ent_grid_air[row + 2][x1], ent_id, len);
    }
}

/* Selects facing & animation slot for entity, and advances/loops frame counter. */
u8 battle_update_ent_screen(GameEngine &engine, void *ent_p)
{
    DisplayEntity *e = (DisplayEntity *)ent_p;
    const UnitDef *def = e->unit_def;
    const AnimSpec *spec;
    i16 slope, base_dir;
    u8 flip = e->facing;
    u8 anim = 0;

    slope = engine.view().terrain_slope_at(ent_clamp_x(e->x));

    if (e->state == 1) {
        if ((e->unit_def->flags3 & UDEF3_BURROWER) != 0) {
            anim = 0x12;
        } else if (e->is_flying == 0) {
            if (e->dx > 0) {
                if (e->dy < 0) base_dir = 0;
                else if (e->dy == 0) base_dir = 1;
                else base_dir = 2;
            } else {
                if (e->dy < 0) base_dir = 5;
                else if (e->dy == 0) base_dir = 4;
                else base_dir = 3;
            }
            switch (((i16)e->action_timer + base_dir) % 6) {
            case 0: flip = 0; anim = 2; break;
            case 1: flip = 0; anim = 0; break;
            case 2: flip = 0; anim = 1; break;
            case 3: flip = 1; anim = 1; break;
            case 4: flip = 1; anim = 0; break;
            case 5: flip = 1; anim = 2; break;
            }
        } else {
            switch (e->action_timer & 3U) {
            case 0: flip = 0; anim = 4; break;
            case 1: flip = 1; anim = 5; break;
            case 2: flip = 1; anim = 4; break;
            case 3: flip = 0; anim = 5; break;
            }
        }
    } else if (e->state == 2) {
        if (unit_anim_spec(def, 0x12) != NULL) {
            anim = 0x12;
        } else if (e->is_flying == 0) {
            anim = 0;
        } else {
            anim = 4;
        }
    } else {
        if (e->dx > 0) {
            flip = 0;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if (slope > 7) anim = 2;
            else if (slope < -7) anim = 1;
            else anim = 0;
        } else if (e->dx < 0) {
            flip = 1;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if (slope > 7) anim = 1;
            else if (slope < -7) anim = 2;
            else anim = 0;
        } else {
            flip = e->facing;
            if (e->dy > 0) anim = 1;
            else if (e->dy < 0) anim = 2;
            else if ((e->status_flags & to_raw(EntStatus::Webbed)) == 0) anim = 1;
            else {
                u16 r = engine.rand_range(3);
                if (r == 0) anim = 0;
                else if (r == 1) anim = 2;
                else if (r == 2) anim = 1;
            }
        }

        if (e->is_flying != 0) {
            anim = 4;
            if (e->action_state == 2) {
                anim = 0x0F;
            } else if (e->action_state == 1) {
                anim = 5;
            }
            if (unit_anim_spec(def, anim) == NULL) {
                anim = 4;
            }
        } else if (e->action_state == 2) {
            if (e->atk_mode == 1 && unit_anim_spec(def, 7) != NULL) {
                anim = 7;
            } else if (e->atk_mode == 2 && unit_anim_spec(def, 0x14) != NULL) {
                anim = 0x14;
            } else {
                anim = 3;
            }
        } else if (e->action_state == 3) {
            anim = (unit_anim_spec(def, 7) != NULL) ? 7 : 3;
        } else if (e->action_state == 1) {
            if (unit_anim_spec(def, 0x11) != NULL) anim = 0x11;
        } else if (e->action_state == 4) {
            if (unit_anim_spec(def, 0x13) != NULL) anim = 0x13;
        } else if (e->action_state == 5 || e->action_state == 6) {
            if (unit_anim_spec(def, 0x15) != NULL) anim = 0x15;
        }
    }

    if (unit_anim_spec(def, anim) == NULL) {
        anim = (e->is_flying != 0) ? 4 : 0;
    }

    if (e->is_flying == 0 && anim != 0x12 && e->action_state == 0 &&
        e->dy == 0 && e->dx == 0) {
        e->frame_num = 0;
    }

    e->facing = flip;
    e->frame_idx = anim;
    spec = unit_anim_spec(def, anim);

    if (spec->loop_frame == -1) {
        if ((i16)spec->num_frames <= (i16)e->frame_num + 1) {
            if ((e->unit_def->flags3 & UDEF3_HOLD_ATTACK_ANIM) != 0) {
                if ((i8)e->proj_frame == -1) {
                    engine.battle_mut().ent_step_flag = 1;
                    ent_end_attack(engine, e);
                } else {
                    e->action_state = 0;
                }
            } else {
                e->action_state = 0;
            }
            if ((i16)spec->num_frames <= (i16)e->frame_num) {
                e->frame_num = 0;
            }
        }
    } else if ((i16)spec->num_frames <= (i16)e->frame_num) {
        e->frame_num = (u16)spec->loop_frame;
    }

    return anim;
}

void battle_render_entities(GameApp &app)
{
    RectBuf clip = { 0x000C, 0x0007, 0x00DE, 0x0096, app.screen_fb() };
    i16 sy, sx, i, uidx;
    i16 old_x, old_y;
    u8 sides_present[2];
    u8 anim_id, fx_anim, tid;
    u8 moved, in_bounds, in_depth;
    u8 has_f, has_e, battle_over, any_recovered;
    u16 frame_idx;
    AnimTable *tbl;
    AnimTable *fx_tbl;
    const AnimSpec *spec;
    u8 *frame;
    DisplayEntity *e;

    app.battle.combat_dirty = 0;
    clip.fb = app.hud.combat_msg_fb;

    app.config.sub_err = 0x2B;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    sprite_blit_rle(app, app.hud.view_save_top, 0x08CCU, app.hud.combat_msg_fb);
    sprite_blit_rle(app, app.hud.view_save_bot, 0x618CU, app.hud.combat_msg_fb);

    app.config.sub_err = 0x2C;
    build_draw_3d_overlays(app, &clip);

    sides_present[0] = 0;
    sides_present[1] = 0;
    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        sides_present[app.battle.entities[i].side] = 1;
    }
    app.battle.battle_both_sides = (sides_present[0] != 0 && sides_present[1] != 0) ? 1 : 0;

    app.config.sub_err = 0x2D;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Phase 1: Think, move, collide, and depth-sort entities */
    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        e = &app.battle.entities[i];
        tbl = app.assets.resolve_anim_table(e->unit_def->unit_id, e->anim_variant);
        battle_mark_ent_grid(app.engine, 0, e);
        battle_think_entity(app, e, (u8)i);

        old_x = e->x;
        old_y = e->y;
        anim_id = battle_update_ent_screen(app.engine, e);
        spec = unit_anim_spec(e->unit_def, anim_id);
        frame = (u8 *)app.assets.get_frame(tbl->frames[anim_id], (u8)e->frame_num);

        if (e->dx > 0) {
            e->x = (i16)(e->x + (i16)(i8)frame[5]);
        } else if (e->dx < 0) {
            e->x = (i16)(e->x - (i16)(i8)frame[5]);
        }

        moved = 1;
        if (e->dy > 0) {
            e->y = (i16)(e->y + spec->move_dy);
        } else if (e->dy < 0) {
            e->y = (i16)(e->y - spec->move_dy);
        } else {
            moved = 0;
        }

        if (e->y > 0x14) {
            if (e->dy > 0) {
                e->y = (i16)(e->y + spec->move_dy);
            } else if (e->dy < 0) {
                e->y = (i16)(e->y - spec->move_dy);
            }
        }

        if (e->x < 0 || e->x > 0xD2 ||
            e->y < 0 ||
            (e->is_flying == 0 && battle_col_blocked(app.engine, e->x))) {
            in_bounds = 0;
        } else {
            in_bounds = 1;
        }
        in_depth = (in_bounds != 0 && e->y <= 0x14) ? 1 : 0;

        if (e->is_flying == 0) {
            sy = (i16)((i16)app.hud.terrain_y[ent_clamp_x(e->x)] + e->y + 3);
        } else {
            sy = (i16)((i16)app.hud.terrain_y[ent_clamp_x(e->x)] + e->y - 0x16);
        }
        e->screen_y = sy;

        if (e->action_state == 5 && (i8)e->target_idx != -1) {
            combat_position_lunge(app, i);
        }

        if (battle_is_fleeing(app, e) && e->y >= 0 &&
            (e->x < 0 || e->x >= 0xD3 ||
             (u16)(e->screen_y - rd_i16_le(frame + 9)) >= 0x96U)) {
            e->flee_state = 2;
        } else if (e->is_flying == 0 && battle_col_blocked(app.engine, e->x)) {
            e->x = old_x;
            e->y = old_y;
            if (e->dx == 0) {
                e->dx = (i8)((i16)app.engine.rand_range(3) - 1);
            } else {
                e->dx = (i8)(-e->dx);
            }
            if (!battle_is_fleeing(app, e)) {
                e->dy = (i8)((i16)app.engine.rand_range(3) - 1);
            } else {
                e->dy = (i8)app.engine.rand_range(2);
            }
            if (e->dx == 0) {
                e->dy = 0;
            }
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            }
            moved = 0;
            e->frame_num = 0;
            battle_update_ent_screen(app.engine, e);
        } else if (!in_bounds ||
                   (!in_depth && e->dy >= 0 && !battle_is_fleeing(app, e))) {
            if (e->flee_state != 2) {
                e->x = old_x;
                e->y = old_y;
                if ((e->status_flags & to_raw(EntStatus::Immobilized)) == 0) {
                    if (e->dx == 0) {
                        e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
                    } else {
                        e->dx = (i8)(-e->dx);
                    }
                    e->dy = (i8)((i16)app.engine.rand_range(3) - 1);
                }
                if ((e->dx > 0 && e->facing != 0) ||
                    (e->dx < 0 && e->facing == 0)) {
                    e->action_state = 1;
                }
                moved = 0;
                e->frame_num = 0;
                battle_update_ent_screen(app.engine, e);
            }
        } else if (battle_ent_collides(app.engine, e)) {
            e->x = old_x;
            e->y = old_y;
            if (e->is_flying != 0 && e->dx == 0) {
                e->dx = (i8)((i16)app.engine.rand_range(2) * 2 - 1);
            } else if (e->is_flying == 0) {
                e->dx = 0;
            } else {
                e->dx = (i8)(-e->dx);
            }
            e->dy = 0;
            e->frame_num = 0;
            if ((e->dx > 0 && e->facing != 0) ||
                (e->dx < 0 && e->facing == 0)) {
                e->action_state = 1;
            }
            moved = 0;
            battle_update_ent_screen(app.engine, e);
        }

        battle_mark_ent_grid(app.engine, (u8)(i + 1), e);
        if (moved != 0 && ent_sort_depth(app, i)) {
            i--;
        }
    }

    app.config.sub_err = 0x2E;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    /* Phase 2: Render entities, trigger attack/spell frames, step projectiles */
    for (i = 0; i < (i16)app.battle.entity_count; i++) {
        e = &app.battle.entities[i];
        tbl = app.assets.resolve_anim_table(e->unit_def->unit_id, e->anim_variant);
        frame_idx = e->frame_num;
        anim_id = e->frame_idx;
        spec = unit_anim_spec(e->unit_def, anim_id);

        app.config.sub_err = 0x37;
        if (app.config.debug_flag != 0) {
            printf("%d \r", (int)app.config.sub_err);
        }
        frame = (u8 *)app.assets.get_frame(tbl->frames[anim_id], (u8)frame_idx);

        app.config.sub_err = 0x38;
        if (app.config.debug_flag != 0) {
            printf("%d \r", (int)app.config.sub_err);
        }

        sx = (i16)(e->x + 0x0C);
        if (e->is_flying == 0) {
            sy = (i16)((i16)app.hud.terrain_y[ent_clamp_x(e->x)] + e->y + 3);
        } else {
            sy = (i16)((i16)app.hud.terrain_y[ent_clamp_x(e->x)] + e->y +
                       (i16)e->unit_def->fly_y_offset - 0x16);
        }
        e->screen_x = sx;
        e->screen_y = sy;

        if ((e->status_flags & to_raw(EntStatus::Stoned)) != 0) {
            sprite_blit_tinted(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing, 0xFF, 0, 0);
        } else if (e->state == 0) {
            app.config.sub_err = 0x32;
            sprite_blit(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
            app.config.sub_err = 0x33;
            if ((e->status_flags & (to_raw(EntStatus::Turned) | to_raw(EntStatus::Charmed) | to_raw(EntStatus::Held))) != 0) {
                u8 st = e->action_timer;
                e->action_timer--;
                sprite_blit(app, app.assets.combat_stars[st & 3U], sx, (i16)(sy - spec->anchor_y),
                           &clip, 0x10, 0);
            }
        } else if (e->state == 1) {
            if ((e->unit_def->flags3 & UDEF3_BURROWER) == 0) {
                sprite_blit(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                sprite_blit(app, app.assets.combat_stars[e->action_timer & 3U], sx,
                           (i16)(sy - spec->anchor_y),
                           &clip, 0x10, 0);
                if (e->action_timer == 0) {
                    e->state = 0;
                } else {
                    e->action_timer--;
                }
            } else {
                sprite_blit(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                if ((i16)spec->num_frames <= (i16)e->frame_num + 1) {
                    e->state = 0;
                }
            }
        } else if (e->state == 2) {
            if (anim_id == 0x12U) {
                sprite_blit(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing);
                if ((i16)spec->num_frames <= (i16)e->frame_num + 1) {
                    e->flee_state = 2;
                    combat_blast_spore_aoe(app, i);
                }
            } else {
                sprite_blit_tinted(app, frame + 6, sx, sy, &clip, 0x10, (char)e->facing,
                                  1, (u8)(e->action_timer * 25U), (u8)app.hud.visual_rng.range(0x100U));
                if (e->action_timer == 0) {
                    e->flee_state = 2;
                    combat_blast_spore_aoe(app, i);
                } else {
                    e->action_timer--;
                }
            }
        }

        if (e->fx_id != 0) {
            ent_draw_fx(app, (u8)i, &clip);
        }

        if ((e->status_flags & to_raw(EntStatus::Healing)) != 0 && (u16)spec->hit_frame == e->frame_num) {
            combat_finish_attack(app, e, (i16)e->target_idx);
        } else if ((u16)spec->hit_frame == e->frame_num &&
                   e->state == 0 && (i8)e->proj_frame == -1) {
            if (e->atk_mode == 0) {
                if (!battle_find_melee_target(app, e, &tid)) {
                    if (e->frame_idx == 3 || e->frame_idx == 0x0F) {
                        app.play_sfx(0x33, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                    }
                    app.battle.ent_step_flag = 9;
                    ent_end_attack(app.engine, e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            } else if (e->atk_mode == 1) {
                if (!battle_find_spell_target(app, e, &tid) ||
                    !spell_can_cast_at(app, e, (i16)(tid - 1))) {
                    app.battle.ent_step_flag = 10;
                    ent_end_attack(app.engine, e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            } else if (e->atk_mode == 2 || e->atk_mode == 4 || e->atk_mode == 5) {
                if (!ent_find_attack_target(app, e, &tid)) {
                    app.battle.ent_step_flag = 11;
                    ent_end_attack(app.engine, e);
                } else {
                    e->target_idx = (u8)(tid - 1U);
                }
            }

            tid = (u8)((i8)e->target_idx + 1);
            if (tid == 0 || app.battle.entities[tid - 1].state != 0 ||
                (e->atk_mode != 6 &&
                 (e->y > 0x14 || app.battle.entities[tid - 1].y > 0x14))) {
                app.battle.ent_step_flag = 12;
                ent_end_attack(app.engine, e);
            } else if (e->atk_mode == 1) {
                if (!spell_begin_cast(app, i)) {
                    app.battle.ent_step_flag = 15;
                    ent_end_attack(app.engine, e);
                }
            } else if ((e->atk_mode == 2 || e->atk_mode == 4) && (i8)e->proj_frame == -1) {
                app.play_sfx(spec->sfx_id, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                e->proj_frame = 0;
                e->spell_id = 0;
                e->proj_y = (u8)((i8)spec->proj_off_y + (i8)sy);
                if (e->facing == 0) {
                    e->proj_x = (i16)(sx + spec->proj_off_x);
                } else {
                    e->proj_x = (i16)(sx - spec->proj_off_x);
                }
                e->proj_facing = e->facing;
            } else if (e->atk_mode == 0 && (e->unit_def->flags1 & UDEF1_NO_MELEE_WPN) == 0) {
                app.play_sfx(spec->sfx_id, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                combat_finish_attack(app, e, (i16)e->target_idx);
            } else if (e->atk_mode == 3) {
                DisplayEntity *te = &app.battle.entities[tid - 1];
                if (ent_facing_other(e, te) && (te->status_flags & to_raw(EntStatus::Stoned)) == 0) {
                    if ((te->unit->status_flags & to_raw(UnitStatus::Mirror)) == 0 ||
                        app.engine.rand_range(2) != 0 ||
                        (e->status_flags & to_raw(EntStatus::Stoned)) == 0) {
                        combat_dec_if_active(app, te);
                        te->status_flags |= to_raw(EntStatus::Stoned);
                        app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(te->x));
                    } else {
                        app.play_sfx(0x1B, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                        combat_dec_if_active(app, te);
                        e->status_flags |= to_raw(EntStatus::Stoned);
                    }
                }
                app.battle.ent_step_flag = 13;
                ent_end_attack(app.engine, e);
            } else if (e->atk_mode == 5) {
                app.play_sfx(spec->sfx_id, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                e->proj_frame = 0xF5;
                e->spell_id = 1;
            } else if (e->atk_mode == 6) {
                app.play_sfx(spec->sfx_id, 0, (u16)AudioEngine::screen_x_to_pan(e->x));
                combat_finish_attack(app, e, (i16)e->target_idx);
            } else {
                app.battle.ent_step_flag = 14;
                ent_end_attack(app.engine, e);
            }
        }

        app.config.sub_err = 0x39;
        if (app.config.debug_flag != 0) {
            printf("%d \r", (int)app.config.sub_err);
        }

        e->frame_num++;

        if ((i8)e->proj_frame != -1) {
            if ((i8)e->target_idx == -1) {
                ent_reset_anim(app.engine, e);
                app.battle.ent_step_flag = 7;
            } else if (e->spell_id == 0 || kSpells[e->spell_id - 1].fx_anim != 0) {
                frame_idx = e->proj_frame;
                fx_tbl = tbl;
                fx_anim = (e->spell_id == 0) ? 6 : kSpells[e->spell_id - 1].fx_anim;
                if (tbl->specs[fx_anim] == NULL) {
                    fx_tbl = app.assets.fx_anim_table;
                }
                spec = fx_tbl->specs[fx_anim];
                if (spec == NULL) {
                    app.fatal_error(0x0F);
                    return;
                }
                frame = (u8 *)app.assets.get_frame(fx_tbl->frames[fx_anim], (u8)frame_idx);
                app.config.sub_err = 0x30;
                sprite_blit(app, frame + 6, e->proj_x, (i16)e->proj_y, &clip, 0x10, (char)e->proj_facing);
                app.config.sub_err = 0x31;
                if ((spec->flags & ANIM_FLAG_PROJECTILE) == 0) {
                    if (e->proj_facing == 0) {
                        e->proj_x = (i16)(e->proj_x + (i16)(i8)frame[5]);
                    } else {
                        e->proj_x = (i16)(e->proj_x - (i16)(i8)frame[5]);
                    }
                    frame_idx++;
                    if ((u16)spec->hit_frame + 1U == frame_idx) {
                        combat_resolve_attack(app, e, (i16)e->target_idx);
                    }
                    if ((i16)frame_idx < (i16)spec->num_frames) {
                        e->proj_frame = (u8)frame_idx;
                    } else {
                        app.battle.ent_step_flag = 8;
                        ent_reset_anim(app.engine, e);
                    }
                } else {
                    ent_step_projectile(app, e, spec, frame);
                }
            } else {
                spell_step_beam(app, i, &clip);
            }
        }
    }

    app.config.sub_err = 0x3A;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }
    render3d_draw_front_walls(app, &clip);

    app.config.sub_err = 0x2F;
    if (app.config.debug_flag != 0) {
        printf("%d \r", (int)app.config.sub_err);
    }

    if (app.battle.combat_dirty != 0) {
        sim_on_entity_stoned(app);
        app.battle.combat_dirty = 0;
    }

    has_f = 0;
    has_e = 0;
    for (i = (i16)((i16)app.battle.entity_count - 1); i >= 0; i--) {
        e = &app.battle.entities[i];
        if ((e->status_flags & to_raw(EntStatus::Incapacitated)) == 0 && e->flee_state != 2) {
            if (e->side == 0) has_f = 1;
            else has_e = 1;
            if (has_f && has_e) break;
        }
    }
    battle_over = (!has_f || !has_e) ? 1 : 0;

    any_recovered = 0;
    for (i = (i16)((i16)app.battle.entity_count - 1); i >= 0; i--) {
        e = &app.battle.entities[i];
        if (e->flee_state == 2) {
            combat_remove_entity(app.engine, i, 0);
            app.battle.combat_dirty = 1;
        } else if (battle_over && (e->status_flags & to_raw(EntStatus::Incapacitated)) != 0) {
            any_recovered = 1;
            e->fx_id = 0;
            if ((e->status_flags & to_raw(EntStatus::Stoned)) == 0 &&
                (e->unit_def->side == 0 || has_e != 0) &&
                (e->unit_def->side != 0 || has_f != 0)) {
                e->status_flags &= (u16)~to_raw(EntStatus::Incapacitated);
                e->side = e->unit_def->side;
                combat_inc_unit_count(e);
            } else {
                e->status_flags &= (u16)~to_raw(EntStatus::Incapacitated);
                e->cur_hp = 0;
                e->action_timer = 10;
                e->state = 2;
                e->frame_num = 0;
            }
            app.battle.combat_dirty = 1;
        }
    }

    if (app.battle.combat_dirty != 0) {
        sim_on_entity_stoned(app);
        app.battle.combat_dirty = 0;
    }
    if (any_recovered != 0) {
        app.play_sfx(0x3B, 0, 0x80);
    }

    /* Clean up depleted in-view units that have no remaining display entities */
    for (uidx = (i16)((i16)app.world.unit_count - 1); uidx >= 0; uidx--) {
        Unit *u = &app.world.units[(u16)uidx];
        if (u->count == 0 && build_tile_in_view(app.engine, u->x, u->y)) {
            for (i = (i16)((i16)app.battle.entity_count - 1); i >= 0; i--) {
                if (app.battle.entities[i].unit_idx == uidx) {
                    break;
                }
            }
            if (i < 0) {
                unit_remove(app.engine, (u16)uidx);
                app.battle.ent_map_dirty = 1;
            }
        }
    }
    combat_debug_draw_grids(app);
}

} // namespace stronghold
