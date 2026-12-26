/*
 * test_battle_balance.cpp: Tier-1 headless unit tests for BECMI AD&D rules
 * module (adnd_rules.hpp/.cpp), runtime entity morale/cue tracking fields,
 * ability level scaling, enemy tier caps, and off-screen power helpers.
 *
 * Compiled strictly with HOST_CORE_CXXFLAGS (-Iinclude/core -Isrc/plat/fs) + -Isrc/plat/host
 * and linked ONLY against libstronghold_core.a + plat_fs_host.o.
 */
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <type_traits>
#include <vector>

#include "ability_defs.hpp"
#include "adnd_rules.hpp"
#include "data_tables.hpp"
#include "game_engine.hpp"
#include "plat_fs_host.hpp"

using namespace stronghold;

namespace {

class TestFatalHandler final : public IFatalHandler {
public:
    [[noreturn]] void fatal_error(int err) override
    {
        std::fprintf(stderr, "Unexpected core fatal_error(%d)\n", err);
        throw GameExit{ err };
    }
};

class RecordingGameEvents final : public NullGameEvents {
public:
    u32 sfx_14_count = 0U;

    void on_sfx(u8 id, i16) override
    {
        if (id == 0x14U) {
            sfx_14_count++;
        }
    }
};

void init_test_engine(GameEngine &engine, u32 seed)
{
    engine.new_game(seed);
    WorldState &world = engine.world_mut();
    world.reset_session();
    world.clear_units();

    world.regions[0] = std::make_unique<Region>();
    std::memset(world.regions[0].get(), 0, sizeof(Region));
    world.regions[0]->is_active  = 1U;
    world.regions[0]->side       = 0U;
    world.regions[0]->char_class = 0;
    world.regions[0]->self_idx   = 0U;
    world.regions[0]->morale     = 50U;
    for (u8 a = 0U; a < 6U; a++) {
        world.regions[0]->abilities[a] = 12U;
    }

    world.regions[1] = std::make_unique<Region>();
    std::memset(world.regions[1].get(), 0, sizeof(Region));
    world.regions[1]->is_active  = 1U;
    world.regions[1]->side       = 1U;
    world.regions[1]->char_class = -1;
    world.regions[1]->self_idx   = 1U;
    world.region_count = 2U;

    engine.set_camera_tile(40, 20);
    for (i16 dx = -2; dx <= 2; dx++) {
        world.map.set_obj(static_cast<i16>(40 + dx), 20, 0U);
    }
    engine.battle_mut().reset();
}

Unit make_unit(u8 unit_type, u8 level, u8 region_idx = 0U, u8 count = 1U,
               i8 wpn_bonus = 0, i8 arm_bonus = 0)
{
    Unit u{};
    u.unit_type  = unit_type;
    u.level      = level;
    u.region_idx = region_idx;
    u.count      = count;
    u.cur_hp     = kUnitDefs[unit_type].base_hp;
    u.max_hp     = kUnitDefs[unit_type].base_hp;
    const u8 w = static_cast<u8>((wpn_bonus + 6) % 6);
    const u8 a = static_cast<u8>((arm_bonus + 6) % 6);
    u.equip_packed = static_cast<u8>(w + 6U * a);
    return u;
}

DisplayEntity make_ent(Unit *u, u8 side, i16 x, i16 y, u8 facing = 0U)
{
    DisplayEntity e{};
    e.unit       = u;
    e.unit_def   = &kUnitDefs[u->unit_type];
    e.side       = side;
    e.x          = x;
    e.y          = y;
    e.facing     = facing;
    e.cur_hp     = u->cur_hp;
    e.max_hp     = u->max_hp;
    e.target_idx = 0xFFU;
    e.proj_frame = 0xFFU;
    return e;
}

void test_adnd_thac0_ac_flanking_and_roll_outcomes()
{
    static_assert(std::is_trivially_copyable_v<DisplayEntity>,
                  "DisplayEntity must remain trivially copyable");
    static_assert(std::is_trivially_copyable_v<BattleEntityDrawCmd>,
                  "BattleEntityDrawCmd must remain trivially copyable");

    DisplayEntity zero_ent{};
    assert(zero_ent.morale_flags == 0U);
    assert(zero_ent.start_count == 0U);
    assert(zero_ent.combat_cue == 0U);
    assert(zero_ent.combat_cue_timer == 0U);

    BattleEntityDrawCmd zero_cmd;
    assert(zero_cmd.combat_cue == 0U);
    assert(zero_cmd.combat_cue_timer == 0U);

    /* BECMI THAC0 exact values */
    Unit u = make_unit(0U, 1U); /* Fighter */
    assert(adnd::thac0(&u) == 19);
    u.level = 4U;  assert(adnd::thac0(&u) == 17);
    u.level = 7U;  assert(adnd::thac0(&u) == 15);
    u.level = 10U; assert(adnd::thac0(&u) == 13);
    u.level = 28U; assert(adnd::thac0(&u) == 2);

    u = make_unit(10U, 10U); /* Dwarf */
    assert(adnd::thac0(&u) == 13);
    u = make_unit(8U, 7U);   /* Elf */
    assert(adnd::thac0(&u) == 15);
    u = make_unit(11U, 4U);  /* Halfling */
    assert(adnd::thac0(&u) == 17);

    u = make_unit(2U, 1U); /* Cleric */
    assert(adnd::thac0(&u) == 19);
    u.level = 5U;  assert(adnd::thac0(&u) == 17);
    u.level = 9U;  assert(adnd::thac0(&u) == 15);
    u.level = 33U; assert(adnd::thac0(&u) == 3);

    u = make_unit(3U, 9U); /* Thief */
    assert(adnd::thac0(&u) == 15);

    u = make_unit(1U, 1U); /* Mage */
    assert(adnd::thac0(&u) == 19);
    u.level = 6U;  assert(adnd::thac0(&u) == 17);
    u.level = 11U; assert(adnd::thac0(&u) == 15);
    u.level = 36U; assert(adnd::thac0(&u) == 5);

    u = make_unit(41U, 36U, 1U); /* Mindark (Mage class) */
    assert(adnd::thac0(&u) == 5);

    u = make_unit(22U, 1U, 1U); /* Monster (char_class == -1) */
    assert(adnd::thac0(&u) == 19);
    u.level = 4U;  assert(adnd::thac0(&u) == 16);
    u.level = 10U; assert(adnd::thac0(&u) == 10);
    u.level = 15U; assert(adnd::thac0(&u) == 8);
    u.level = 22U; assert(adnd::thac0(&u) == 4);
    u.level = 0U;  assert(adnd::thac0(&u) == 19);
    assert(adnd::thac0(nullptr) == 19);

    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 12345U);

    /* effective_ac() checks */
    engine.world_mut().regions[0]->abilities[3] = 16U; /* DEX +2 */
    Unit fighter_u = make_unit(0U, 5U, 0U, 1U, 0, 2);  /* base 5 - armor 2 - DEX 2 = 1 */
    DisplayEntity fighter_e = make_ent(&fighter_u, 0U, 80, 10);
    assert(adnd::effective_ac(engine, &fighter_e) == 1);

    fighter_e.buff_flags |= to_raw(BuffFlag::Braced);
    assert(adnd::effective_ac(engine, &fighter_e) == 0);
    fighter_e.buff_flags |= to_raw(BuffFlag::Sanctuary);
    assert(adnd::effective_ac(engine, &fighter_e) == -2);

    /* Chilled / Rooted / Webbed non-stacking +2 */
    fighter_e.buff_flags |= to_raw(BuffFlag::Chilled);
    assert(adnd::effective_ac(engine, &fighter_e) == 0);
    fighter_e.buff_flags |= to_raw(BuffFlag::Rooted);
    fighter_e.status_flags |= to_raw(EntStatus::Webbed);
    assert(adnd::effective_ac(engine, &fighter_e) == 0);

    /* Clamping [-10, 10] and safe region_idx == 0xFFU */
    Unit wild_u = make_unit(0U, 1U, 0xFFU, 1U, 0, 0);
    DisplayEntity wild_e = make_ent(&wild_u, 0U, 80, 10);
    assert(adnd::effective_ac(engine, &wild_e) == 5);
    wild_e.buff_flags = to_raw(BuffFlag::Chilled);
    assert(adnd::effective_ac(engine, &wild_e) == 7);

    Unit low_u = make_unit(41U, 36U, 1U, 1U, 0, 4); /* Mindark base_ac = -2, armor +4 */
    DisplayEntity low_e = make_ent(&low_u, 1U, 80, 10);
    engine.world_mut().regions[1]->abilities[3] = 18U; /* DEX +3 */
    low_e.buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary); /* -3 => -12 -> clamp -10 */
    assert(adnd::effective_ac(engine, &low_e) == -10);

    Unit mage_u = make_unit(1U, 1U, 0U, 1U, 0, 0);
    engine.world_mut().regions[0]->abilities[3] = 3U; /* DEX -3 => AC 12 -> clamp 10 */
    DisplayEntity mage_e = make_ent(&mage_u, 0U, 80, 10);
    assert(adnd::effective_ac(engine, &mage_e) == 10);

    Unit dragon_u = make_unit(4U, 10U, 1U, 1U, 0, 0); /* base_ac = -1 */
    DisplayEntity dragon_e = make_ent(&dragon_u, 1U, 80, 10);
    dragon_e.buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary);
    assert(adnd::effective_ac(engine, &dragon_e) == -4);

    /* is_flanked() checks */
    BattleScene &battle = engine.battle_mut();
    battle.reset();
    Unit def_u = make_unit(0U, 5U, 0U);
    Unit atk_u = make_unit(7U, 1U, 1U);
    Unit ally_u = make_unit(7U, 1U, 1U);

    DisplayEntity def_e = make_ent(&def_u, 0U, 100, 10, 0U); /* facing right */
    DisplayEntity atk_front = make_ent(&atk_u, 1U, 112, 10, 1U);
    DisplayEntity atk_back  = make_ent(&atk_u, 1U, 88, 10, 0U);
    assert(!adnd::is_flanked(battle, &atk_front, &def_e));
    assert(adnd::is_flanked(battle, &atk_back, &def_e));

    def_e.is_flying = 1U;
    assert(!adnd::is_flanked(battle, &atk_back, &def_e));
    def_e.is_flying = 0U;

    /* Pincer left + right within dx <= 28, dy <= 10 */
    battle.entities[0] = def_e;
    battle.entities[1] = atk_front;
    battle.entities[2] = make_ent(&ally_u, 1U, 72, 20, 0U); /* dx=28, dy=10 */
    battle.entity_count = 3U;
    assert(adnd::is_flanked(battle, &battle.entities[1], &battle.entities[0]));

    /* Outside dy -> no pincer flank from the front */
    battle.entities[2].y = 21; /* dy=11 */
    assert(!adnd::is_flanked(battle, &battle.entities[1], &battle.entities[0]));

    /* attack_modifier() checks */
    engine.world_mut().regions[0]->abilities[0] = 16U; /* STR +2 */
    engine.world_mut().regions[0]->abilities[3] = 18U; /* DEX +3 */
    Unit hero_u = make_unit(0U, 5U, 0U, 1U, 1, 0);     /* weapon +1 */
    DisplayEntity hero_e = make_ent(&hero_u, 0U, 88, 10, 0U);
    DisplayEntity target_e = make_ent(&atk_u, 1U, 100, 10, 0U); /* facing right => hero behind target */
    assert(adnd::attack_modifier(engine, &hero_e, &target_e, false, 0) == 5); /* wpn 1 + str 2 + flank 2 */
    assert(adnd::attack_modifier(engine, &hero_e, &target_e, true, 0) == 4);  /* wpn 1 + dex 3 */
    hero_e.buff_flags |= to_raw(BuffFlag::Chilled);
    assert(adnd::attack_modifier(engine, &hero_e, &target_e, false, 2) == 6); /* 5 - 1 + extra 2 */

    /* Safe on region_idx == 0xFFU */
    Unit wild_atk = make_unit(0U, 1U, 0xFFU, 1U, 1, 0);
    DisplayEntity wild_atk_e = make_ent(&wild_atk, 0U, 112, 10, 1U);
    assert(adnd::attack_modifier(engine, &wild_atk_e, &target_e, false, 0) == 1);

    /* roll_attack_check(): incapacitated auto-hit consumes zero RNG */
    battle.reset();
    Unit t_ac9_u = make_unit(17U, 1U, 1U); /* blast spore base_ac = 9 */
    Unit t_ac0_u = make_unit(31U, 10U, 1U); /* blue dragon base_ac = 0 */
    Unit a_lv1_u = make_unit(0U, 1U, 0U, 1U, 0, 0);
    DisplayEntity t_ac9_e = make_ent(&t_ac9_u, 1U, 112, 10, 1U);
    DisplayEntity t_ac0_e = make_ent(&t_ac0_u, 1U, 112, 10, 1U);
    DisplayEntity a_lv1_e = make_ent(&a_lv1_u, 0U, 100, 10, 0U);
    engine.world_mut().regions[0]->abilities[0] = 12U; /* STR 0 */

    t_ac0_e.status_flags = to_raw(EntStatus::Paralyzed);
    engine.rng().seed(777U);
    const u16 expected_next = engine.rand_range(20);
    engine.rng().seed(777U);
    assert(adnd::roll_attack_check(engine, &a_lv1_e, &t_ac0_e, false) == adnd::AttackOutcome::Hit);
    assert(engine.rand_range(20) == expected_next);
    t_ac0_e.status_flags = 0U;

    /* Exact nat-1 miss vs AC 9 and nat-20 crit vs AC -10 */
    Unit super_u = make_unit(0U, 28U, 0U, 1U, 3, 0);
    DisplayEntity super_e = make_ent(&super_u, 0U, 100, 10, 0U);
    /* Force AC <= -10 via player unit with armor + DEX + buffs */
    engine.world_mut().regions[0]->abilities[3] = 18U; /* DEX +3 */
    Unit tank_u = make_unit(0U, 10U, 0U, 1U, 0, 4);    /* base 5 - 4 - 3 = -2 */
    DisplayEntity tank_e = make_ent(&tank_u, 0U, 112, 10, 1U);
    tank_e.buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary); /* -5 */
    engine.world_mut().regions[0]->abilities[0] = 12U;

    bool saw_nat1_miss = false;
    bool saw_nat20_crit = false;
    bool saw_ac0_block = false;
    u32 hits_ac9 = 0U;
    u32 hits_ac0 = 0U;

    for (u32 i = 0U; i < 400U; i++) {
        engine.rng().seed(1000U + i);
        const i16 d20 = static_cast<i16>(engine.rand_range(20) + 1U);

        engine.rng().seed(1000U + i);
        const adnd::AttackOutcome out9 = adnd::roll_attack_check(engine, &super_e, &t_ac9_e, false, 10);
        if (d20 == 1) {
            assert(out9 == adnd::AttackOutcome::Miss);
            saw_nat1_miss = true;
        }

        engine.rng().seed(1000U + i);
        const adnd::AttackOutcome out_tank = adnd::roll_attack_check(engine, &a_lv1_e, &tank_e, false, -5);
        if (d20 == 20) {
            assert(out_tank == adnd::AttackOutcome::Crit);
            saw_nat20_crit = true;
        }

        engine.rng().seed(1000U + i);
        const adnd::AttackOutcome r9 = adnd::roll_attack_check(engine, &a_lv1_e, &t_ac9_e, false);
        if (r9 == adnd::AttackOutcome::Hit || r9 == adnd::AttackOutcome::Crit) {
            hits_ac9++;
        }

        engine.rng().seed(1000U + i);
        const adnd::AttackOutcome r0 = adnd::roll_attack_check(engine, &a_lv1_e, &t_ac0_e, false);
        if (r0 == adnd::AttackOutcome::Hit || r0 == adnd::AttackOutcome::Crit) {
            hits_ac0++;
        }
        if (r0 == adnd::AttackOutcome::Block) {
            saw_ac0_block = true;
        }
    }
    assert(saw_nat1_miss);
    assert(saw_nat20_crit);
    assert(saw_ac0_block);
    assert(hits_ac0 < hits_ac9);

    std::printf("PASS: test_adnd_thac0_ac_flanking_and_roll_outcomes\n");
}

void test_adnd_morale_ability_scaling_and_enemy_tiers()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 24680U);

    /* Morale immunities & enemy scores */
    Unit skel_u   = make_unit(6U, 1U, 1U);
    Unit wight_u  = make_unit(30U, 3U, 1U);
    Unit vamp_u   = make_unit(40U, 7U, 1U);
    Unit obs_u    = make_unit(19U, 6U, 1U);
    Unit golem_u  = make_unit(25U, 2U, 1U);
    Unit rdrag_u  = make_unit(4U, 10U, 1U);
    Unit bdrag_u  = make_unit(31U, 10U, 1U);
    Unit mind_u   = make_unit(41U, 36U, 1U);
    Unit kobold_u = make_unit(18U, 1U, 1U);
    Unit goblin_u = make_unit(22U, 1U, 1U);
    Unit orc_u    = make_unit(7U, 1U, 1U);
    Unit medusa_u = make_unit(27U, 4U, 1U);
    Unit fgi_u    = make_unit(36U, 11U, 1U);

    DisplayEntity e_skel   = make_ent(&skel_u, 1U, 50, 10);
    DisplayEntity e_wight  = make_ent(&wight_u, 1U, 50, 10);
    DisplayEntity e_vamp   = make_ent(&vamp_u, 1U, 50, 10);
    DisplayEntity e_obs    = make_ent(&obs_u, 1U, 50, 10);
    DisplayEntity e_golem  = make_ent(&golem_u, 1U, 50, 10);
    DisplayEntity e_rdrag  = make_ent(&rdrag_u, 1U, 50, 10);
    DisplayEntity e_bdrag  = make_ent(&bdrag_u, 1U, 50, 10);
    DisplayEntity e_mind   = make_ent(&mind_u, 1U, 50, 10);
    DisplayEntity e_kobold = make_ent(&kobold_u, 1U, 50, 10);
    DisplayEntity e_goblin = make_ent(&goblin_u, 1U, 50, 10);
    DisplayEntity e_orc    = make_ent(&orc_u, 1U, 50, 10);
    DisplayEntity e_medusa = make_ent(&medusa_u, 1U, 50, 10);
    DisplayEntity e_fgi    = make_ent(&fgi_u, 1U, 50, 10);

    assert(adnd::morale_score(engine, &e_skel) == 12U);
    assert(adnd::morale_score(engine, &e_wight) == 12U);
    assert(adnd::morale_score(engine, &e_vamp) == 12U);
    assert(adnd::morale_score(engine, &e_obs) == 12U);
    assert(adnd::morale_score(engine, &e_golem) == 12U);
    assert(adnd::morale_score(engine, &e_rdrag) == 12U);
    assert(adnd::morale_score(engine, &e_bdrag) == 12U);
    assert(adnd::morale_score(engine, &e_mind) == 12U);
    assert(adnd::morale_score(engine, &e_kobold) == 6U);
    assert(adnd::morale_score(engine, &e_goblin) == 7U);
    assert(adnd::morale_score(engine, &e_orc) == 8U);
    assert(adnd::morale_score(engine, &e_medusa) == 9U);
    assert(adnd::morale_score(engine, &e_fgi) == 10U);

    e_kobold.buff_flags = to_raw(BuffFlag::Braced);
    assert(adnd::morale_score(engine, &e_kobold) == 12U);
    e_kobold.buff_flags = to_raw(BuffFlag::Sanctuary);
    assert(adnd::morale_score(engine, &e_kobold) == 12U);

    /* Player morale: home +2, region morale +/-1, clamped [6, 11], safe on 0xFFU */
    Unit pf_u = make_unit(0U, 1U, 0U);
    DisplayEntity pf_e = make_ent(&pf_u, 0U, 50, 10);
    assert(adnd::morale_score(engine, &pf_e) == 8U);
    pf_u.set_order(UnitOrder::Home);
    assert(adnd::morale_score(engine, &pf_e) == 10U);
    engine.world_mut().regions[0]->morale = 80U;
    assert(adnd::morale_score(engine, &pf_e) == 11U);
    pf_u.level = 12U;
    assert(adnd::morale_score(engine, &pf_e) == 11U); /* clamped */
    pf_u.region_idx = 0xFFU;
    pf_u.clear_order(UnitOrder::Home);
    pf_u.level = 1U;
    assert(adnd::morale_score(engine, &pf_e) == 8U);

    /* ability_level_pct() */
    const AbilityDef *swoop  = ability_def(AbilityId::SwoopInferno);
    const AbilityDef *charge = ability_def(AbilityId::ShieldCharge);
    const AbilityDef *evade  = ability_def(AbilityId::NimbleEvade);
    const AbilityDef *reasm  = ability_def(AbilityId::BoneReassemble);
    const AbilityDef *rebirth = ability_def(AbilityId::RebirthFlare);

    assert(adnd::ability_level_pct(&rdrag_u, swoop) == 100);
    Unit f_u = make_unit(0U, 2U, 0U);
    assert(adnd::ability_level_pct(&f_u, charge) == 100);
    f_u.level = 6U;  assert(adnd::ability_level_pct(&f_u, charge) == 110);
    f_u.level = 12U; assert(adnd::ability_level_pct(&f_u, charge) == 125);
    f_u.level = 20U; assert(adnd::ability_level_pct(&f_u, charge) == 135);

    /* scaled_ability_cooldown() */
    f_u.level = 1U;  assert(adnd::scaled_ability_cooldown(&f_u, charge) == 28U);
    f_u.level = 5U;  assert(adnd::scaled_ability_cooldown(&f_u, charge) == 28U);
    f_u.level = 6U;  assert(adnd::scaled_ability_cooldown(&f_u, charge) == 24U);
    f_u.level = 10U; assert(adnd::scaled_ability_cooldown(&f_u, charge) == 24U);
    f_u.level = 11U; assert(adnd::scaled_ability_cooldown(&f_u, charge) == 21U);

    Unit th_u = make_unit(3U, 15U, 0U);
    assert(adnd::scaled_ability_cooldown(&th_u, evade) >= 14U);
    assert(adnd::scaled_ability_cooldown(&skel_u, reasm) == 0U);
    Unit phx_u = make_unit(37U, 9U, 1U);
    assert(adnd::scaled_ability_cooldown(&phx_u, rebirth) == 0U);
    Unit rdrag_hi = make_unit(4U, 20U, 1U);
    assert(adnd::scaled_ability_cooldown(&rdrag_hi, swoop) == 100U);

    /* Enemy tier caps, lair limits, and Wave-2 squads */
    assert(adnd::enemy_squad_cap(18U, 20U) == 10U); /* Kobold */
    assert(adnd::enemy_squad_cap(22U, 20U) == 10U); /* Goblin */
    assert(adnd::enemy_lair_limits(18U).soft_limit == 20U);
    assert(adnd::enemy_lair_limits(18U).hard_cap == 28U);
    assert(adnd::enemy_wave2_squads(22U, 4U) == 4U);

    assert(adnd::enemy_squad_cap(15U, 20U) == 6U); /* Dire Wolf */
    assert(adnd::enemy_squad_cap(9U, 20U) == 6U);  /* Evil Fighter */
    assert(adnd::enemy_lair_limits(15U).soft_limit == 12U);
    assert(adnd::enemy_lair_limits(15U).hard_cap == 16U);
    assert(adnd::enemy_wave2_squads(9U, 6U) == 3U);

    assert(adnd::enemy_squad_cap(17U, 20U) == 4U); /* Blast Spore */
    assert(adnd::enemy_lair_limits(17U).soft_limit == 8U);
    assert(adnd::enemy_lair_limits(17U).hard_cap == 10U);

    assert(adnd::enemy_squad_cap(30U, 20U) == 4U); /* Wight */
    assert(adnd::enemy_squad_cap(12U, 20U) == 4U); /* Carrion Crawler */
    assert(adnd::enemy_squad_cap(24U, 20U) == 3U); /* Giant Scorpion */
    assert(adnd::enemy_squad_cap(27U, 20U) == 3U); /* Medusa */
    assert(adnd::enemy_squad_cap(39U, 20U) == 3U); /* Cockatrice */
    assert(adnd::enemy_squad_cap(23U, 20U) == 2U); /* Manscorpion */
    assert(adnd::enemy_squad_cap(40U, 20U) == 2U); /* Vampire */
    assert(adnd::enemy_lair_limits(23U).soft_limit == 4U);
    assert(adnd::enemy_lair_limits(23U).hard_cap == 6U);
    assert(adnd::enemy_lair_limits(27U).soft_limit == 6U);
    assert(adnd::enemy_lair_limits(27U).hard_cap == 8U);
    assert(adnd::enemy_wave2_squads(27U, 6U) == 2U);

    assert(adnd::enemy_squad_cap(33U, 20U) == 3U); /* Griffon */
    assert(adnd::enemy_lair_limits(33U).soft_limit == 6U);
    assert(adnd::enemy_lair_limits(33U).hard_cap == 8U);
    assert(adnd::enemy_squad_cap(34U, 20U) == 2U); /* Stone Giant */
    assert(adnd::enemy_squad_cap(36U, 20U) == 2U); /* Fire Giant */
    assert(adnd::enemy_squad_cap(32U, 20U) == 2U); /* Purple Worm */
    assert(adnd::enemy_squad_cap(4U, 5U) == 1U);   /* Red Dragon threat < 6 */
    assert(adnd::enemy_squad_cap(4U, 6U) == 2U);   /* Red Dragon threat >= 6 */
    assert(adnd::enemy_squad_cap(31U, 6U) == 2U);  /* Blue Dragon */
    assert(adnd::enemy_squad_cap(37U, 5U) == 1U);  /* Lesser Phoenix */
    assert(adnd::enemy_squad_cap(37U, 6U) == 2U);
    assert(adnd::enemy_lair_limits(4U).soft_limit == 4U);
    assert(adnd::enemy_lair_limits(4U).hard_cap == 6U);
    assert(adnd::enemy_wave2_squads(4U, 4U) == 1U);
    assert(adnd::enemy_squad_cap(41U, 20U) == 1U); /* Mindark */
    assert(adnd::enemy_wave2_squads(41U, 6U) == 1U);

    /* Off-screen bonus, combat rating & sub-quadratic power */
    f_u.level = 1U;  assert(adnd::ability_offscreen_bonus(&f_u) == 0);
    f_u.level = 2U;  assert(adnd::ability_offscreen_bonus(&f_u) == 1);
    f_u.level = 10U; assert(adnd::ability_offscreen_bonus(&f_u) == 2);
    f_u.level = 14U; assert(adnd::ability_offscreen_bonus(&f_u) == 3);

    Unit wild_fighter = make_unit(0U, 5U, 0xFFU, 1U, 1, 1);
    assert(adnd::unit_combat_rating(engine, &wild_fighter) >= 1);
    assert(adnd::unit_combat_rating(engine, &rdrag_u) > adnd::unit_combat_rating(engine, &goblin_u));
    /* Red Dragon (melee_max_x == 0) must not get phantom +2 multi-strike bonus in rating */
    assert(adnd::unit_combat_rating(engine, &rdrag_u) == 38);
    assert(adnd::offscreen_unit_power(20U, 4U) == static_cast<i32>((20U * 32U * 4U) / 4U));

    /* BattleScene::morale_first_loss reset & place_entity start_count snapshot */
    BattleScene &battle = engine.battle_mut();
    battle.morale_first_loss[0] = 1U;
    battle.morale_first_loss[1] = 1U;
    battle.reset();
    assert(battle.morale_first_loss[0] == 0U);
    assert(battle.morale_first_loss[1] == 0U);

    Unit *placed_u = engine.units().spawn(40, 20, 40, 20, 0U, 7U, 0U);
    assert(placed_u != nullptr);
    DisplayEntity pe = make_ent(placed_u, 0U, 80, 10, 0U);
    assert(engine.units().place_entity(&pe, 0, 1U, 0U) == 1U);
    assert(battle.entity_count == 1U);
    assert(battle.entities[0].start_count == 7U);

    /* Mid-battle relocation (keep_pos == 1U with non-zero start_count) preserves entry count */
    placed_u->count = 4U;
    DisplayEntity reloc = battle.entities[0];
    battle.reset();
    assert(engine.units().place_entity(&reloc, 0, 1U, 0U) == 1U);
    assert(battle.entities[0].start_count == 7U);

    std::printf("PASS: test_adnd_morale_ability_scaling_and_enemy_tiers\n");
}

void test_onscreen_adnd_combat_morale_saves_and_levelup()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    RecordingGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 55555U);

    /* 1. AC 0 vs AC 9 Fighter over 200 resolve_attack() calls (no flanking) */
    BattleScene &b = engine.battle_mut();
    b.reset();
    engine.world_mut().regions[0]->abilities[3] = 18U; /* DEX +3 */
    engine.world_mut().regions[1]->abilities[0] = 12U; /* neutral Orc STR 0 */
    Unit *orc_u = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);  /* Orc lv1 THAC0 19 */
    Unit *f0_u  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);  /* Fighter +2 arm, DEX +3 => AC 0 */
    Unit *f9_u  = engine.units().spawn(40, 20, 40, 20, 17U, 1U, 1U); /* Blast Spore base_ac 9 */
    assert(orc_u != nullptr && f0_u != nullptr && f9_u != nullptr);
    f0_u->equip_packed = static_cast<u8>(0 + 6 * 2); /* wpn 0, arm +2 => AC 0 */
    f0_u->cur_hp = 200U;
    f0_u->max_hp = 200U;
    f9_u->cur_hp = 200U;
    f9_u->max_hp = 200U;

    b.entities[0] = make_ent(orc_u, 1U, 112, 10, 1U);
    b.entities[0].unit_idx = 0;
    b.entities[0].atk_mode = 0U;
    b.entities[1] = make_ent(f0_u, 0U, 100, 10, 0U);
    b.entities[1].unit_idx = 1;
    b.entities[2] = make_ent(f9_u, 0U, 100, 10, 0U);
    b.entities[2].unit_idx = 2;
    b.entity_count = 3U;

    u32 hits_ac0 = 0U;
    u32 hits_ac9 = 0U;
    u32 blocks_ac0 = 0U;
    u32 misses_ac0 = 0U;
    for (u32 i = 0U; i < 200U; i++) {
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].hit_flash = 0U;
        b.entities[1].combat_cue = 0U;
        b.entities[1].combat_cue_timer = 0U;
        engine.rng().seed(2000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 1);
        if (b.entities[1].cur_hp < 200U) {
            hits_ac0++;
        } else {
            assert(b.entities[1].hit_flash == 0U);
            if (b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Block)) {
                blocks_ac0++;
            } else if (b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Miss)) {
                misses_ac0++;
            }
        }

        b.entities[2].cur_hp = 200U;
        b.entities[2].state = 0U;
        b.entities[2].hit_flash = 0U;
        b.entities[2].combat_cue = 0U;
        b.entities[2].combat_cue_timer = 0U;
        engine.rng().seed(2000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 2);
        if (b.entities[2].cur_hp < 200U) {
            hits_ac9++;
        }
    }
    assert(blocks_ac0 > 20U);
    assert(misses_ac0 > 10U);
    assert(events.sfx_14_count >= blocks_ac0);
    assert(hits_ac0 * 2U < hits_ac9);

    /* Giant Scorpion poison is gated behind THAC0 vs AC (no poison on Miss/Block) */
    Unit *scorp_u = engine.units().spawn(40, 20, 40, 20, 24U, 1U, 1U);
    assert(scorp_u != nullptr);
    b.entities[3] = make_ent(scorp_u, 1U, 112, 10, 1U);
    b.entities[3].unit_idx = 3;
    b.entities[3].atk_mode = 0U;
    b.entity_count = 4U;
    bool saw_blocked_scorp = false;
    for (u32 i = 0U; i < 100U; i++) {
        f0_u->count = 1U;
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].hit_flash = 0U;
        b.entities[1].combat_cue = 0U;
        engine.rng().seed(5000U + i);
        engine.battle_sim().resolve_attack(&b.entities[3], 1);
        if (b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Miss) ||
            b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Block)) {
            assert(b.entities[1].cur_hp == 200U);
            assert(b.entities[1].state == 0U);
            assert(f0_u->count == 1U);
            saw_blocked_scorp = true;
        }
    }
    assert(saw_blocked_scorp);

    /* 2. Nat-20 Crit triggers CombatCue::Crit, timer 4U, hit_flash 4U, and 2x damage */
    bool saw_crit = false;
    for (u32 s = 1U; s <= 500U; s++) {
        engine.rng().seed(s);
        const i16 base_dmg = static_cast<i16>(engine.kingdom().roll_dice(1, 6));
        const i16 d20 = static_cast<i16>(engine.rand_range(20) + 1U);
        if (d20 == 20) {
            b.entities[1].cur_hp = 200U;
            b.entities[1].state = 0U;
            b.entities[1].hit_flash = 0U;
            b.entities[1].combat_cue = 0U;
            b.entities[1].combat_cue_timer = 0U;
            engine.rng().seed(s);
            engine.battle_sim().resolve_attack(&b.entities[0], 1);
            assert(b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Crit));
            assert(b.entities[1].combat_cue_timer == 4U);
            assert(b.entities[1].hit_flash == 4U);
            assert(b.entities[1].cur_hp == static_cast<u8>(200 - base_dmg * 2));
            saw_crit = true;
            break;
        }
    }
    assert(saw_crit);

    /* 3. UDEF3_FIRE_IMMUNE: SwoopInferno / MagmaCleave / SolarDive deal 0 dmg & 0 hit_flash */
    for (u8 caster_uid : { 4U, 36U, 37U }) {
        const AbilityId aid = (caster_uid == 4U)
                                  ? AbilityId::SwoopInferno
                                  : ((caster_uid == 36U) ? AbilityId::MagmaCleave : AbilityId::SolarDive);
        const AbilityDef *ab = ability_def(aid);
        assert(ab != nullptr);
        for (u8 target_uid : { 36U, 37U }) {
            engine.world_mut().clear_units();
            b.reset();
            Unit *cu = engine.units().spawn(40, 20, 40, 20, caster_uid, 1U, 1U);
            Unit *tu = engine.units().spawn(40, 20, 40, 20, target_uid, 1U, 0U);
            assert(cu != nullptr && tu != nullptr);
            b.entities[0] = make_ent(cu, 1U, 100, 10, 0U);
            b.entities[0].unit_idx = 0;
            b.entities[0].is_flying = (caster_uid == 4U || caster_uid == 37U) ? 1U : 0U;
            b.entities[0].ability_id = static_cast<u8>(aid);
            b.entities[0].ability_frame = ab->impact_frame;
            b.entities[0].ability_subtick = 0U;
            b.entities[0].target_idx = 1U;
            b.entities[1] = make_ent(tu, 0U, 112, 10, 1U);
            b.entities[1].unit_idx = 1;
            b.entities[1].cur_hp = 60U;
            b.entities[1].max_hp = 60U;
            b.entities[1].hit_flash = 0U;
            b.entity_count = 2U;

            engine.abilities().step_active_ability(0U);
            assert(b.entities[1].cur_hp == 60U);
            assert(b.entities[1].hit_flash == 0U);
        }
    }

    /* 4. Carrion Crawler Save vs Paralysis (Lv 12 Dwarf resists >= 75% of hits) */
    engine.world_mut().clear_units();
    b.reset();
    engine.world_mut().regions[0]->abilities[3] = 12U;
    Unit *cc_u = engine.units().spawn(40, 20, 40, 20, 12U, 1U, 1U);
    Unit *dw_u = engine.units().spawn(40, 20, 40, 20, 10U, 1U, 0U);
    assert(cc_u != nullptr && dw_u != nullptr);
    cc_u->level = 12U; /* high HD so enough strikes land */
    dw_u->level = 12U;
    dw_u->cur_hp = 80U;
    dw_u->max_hp = 80U;
    b.entities[0] = make_ent(cc_u, 1U, 112, 10, 1U);
    b.entities[0].unit_idx = 0;
    b.entities[0].atk_mode = 0U;
    b.entities[1] = make_ent(dw_u, 0U, 100, 10, 0U);
    b.entities[1].unit_idx = 1;
    b.entities[1].cur_hp = 80U;
    b.entities[1].max_hp = 80U;
    b.entity_count = 2U;

    u32 cc_hits = 0U;
    u32 dw_paralyzed = 0U;
    for (u32 i = 0U; i < 400U && cc_hits < 120U; i++) {
        dw_u->count = 1U;
        b.entities[1].cur_hp = 80U;
        b.entities[1].state = 0U;
        b.entities[1].status_flags = 0U;
        b.entities[1].combat_cue = 0U;
        engine.rng().seed(8000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 1);
        if (b.entities[1].cur_hp < 80U ||
            (b.entities[1].status_flags & to_raw(EntStatus::Paralyzed)) != 0U) {
            cc_hits++;
            if ((b.entities[1].status_flags & to_raw(EntStatus::Paralyzed)) != 0U) {
                dw_paralyzed++;
            }
        }
    }
    assert(cc_hits >= 100U);
    assert((cc_hits - dw_paralyzed) * 100U >= cc_hits * 75U);

    /* Multi-attack: Giant Ant (13) and Lv 12 Fighter follow-up swings */
    engine.world_mut().clear_units();
    b.reset();
    Unit *ant_u = engine.units().spawn(40, 20, 40, 20, 13U, 1U, 1U);
    Unit *tgt_u = engine.units().spawn(40, 20, 40, 20, 17U, 1U, 0U); /* AC 9 */
    Unit *f12_u = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f2_u  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    assert(ant_u != nullptr && tgt_u != nullptr && f12_u != nullptr && f2_u != nullptr);
    f12_u->level = 12U;
    f2_u->level  = 2U;
    engine.world_mut().regions[0]->abilities[0] = 12U; /* STR 0 */

    b.entities[0] = make_ent(ant_u, 1U, 112, 10, 1U);
    b.entities[0].unit_idx = 0;
    b.entities[0].atk_mode = 0U;
    b.entities[1] = make_ent(tgt_u, 0U, 100, 10, 0U);
    b.entities[1].unit_idx = 1;
    b.entities[2] = make_ent(f12_u, 0U, 100, 10, 0U);
    b.entities[2].unit_idx = 2;
    b.entities[2].atk_mode = 0U;
    b.entities[3] = make_ent(f2_u, 0U, 100, 10, 0U);
    b.entities[3].unit_idx = 3;
    b.entities[3].atk_mode = 0U;
    b.entity_count = 4U;

    const i16 ant_single_max = static_cast<i16>(
        kUnitDefs[13].dmg_dice_num * kUnitDefs[13].dmg_dice_sides + kUnitDefs[13].dmg_bonus);
    bool ant_multi_hit = false;
    bool f12_multi_hit = false;
    for (u32 i = 0U; i < 200U; i++) {
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].combat_cue = 0U;
        engine.rng().seed(9000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 1);
        if (b.entities[1].combat_cue != static_cast<u8>(adnd::CombatCue::Crit) &&
            (200 - static_cast<i16>(b.entities[1].cur_hp)) > ant_single_max) {
            ant_multi_hit = true;
        }

        b.entities[1].side = 1U;
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].combat_cue = 0U;
        engine.rng().seed(9000U + i);
        engine.battle_sim().resolve_attack(&b.entities[2], 1);
        if (b.entities[1].combat_cue != static_cast<u8>(adnd::CombatCue::Crit) &&
            (200 - static_cast<i16>(b.entities[1].cur_hp)) > 6) {
            f12_multi_hit = true;
        }
        b.entities[1].side = 0U;
    }
    assert(ant_multi_hit);
    assert(f12_multi_hit);

    /* Dragons (Red 4, Blue 31) carry UDEF1_MULTI_STRIKE + UDEF1_DRAGON and must NOT double-strike in melee */
    for (u8 dragon_uid : { 4U, 31U }) {
        engine.world_mut().clear_units();
        b.reset();
        Unit *dr_u  = engine.units().spawn(40, 20, 40, 20, dragon_uid, 1U, 1U);
        Unit *dtg_u = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        assert(dr_u != nullptr && dtg_u != nullptr);
        dtg_u->equip_packed = static_cast<u8>(0 + 6 * 2); /* AC 0 with DEX +3 */
        b.entities[0] = make_ent(dr_u, 1U, 112, 10, 1U);
        b.entities[0].unit_idx = 0;
        b.entities[0].atk_mode = 0U;
        b.entities[1] = make_ent(dtg_u, 0U, 100, 10, 0U);
        b.entities[1].unit_idx = 1;
        b.entity_count = 2U;

        const UnitDef *dd = &kUnitDefs[dragon_uid];
        const i16 dr_single_max = static_cast<i16>(dd->dmg_dice_num * dd->dmg_dice_sides + dd->dmg_bonus);
        bool saw_dragon_miss_rng_exact = false;
        for (u32 i = 0U; i < 100U; i++) {
            engine.rng().seed(9500U + i);
            (void)engine.kingdom().roll_dice(static_cast<i16>(dd->dmg_dice_num),
                                             static_cast<i16>(dd->dmg_dice_sides));
            (void)engine.rand_range(20);
            const u16 expected_next_byte = engine.rng().next_byte();

            b.entities[1].cur_hp = 200U;
            b.entities[1].state = 0U;
            b.entities[1].combat_cue = 0U;
            b.entities[1].combat_cue_timer = 0U;
            engine.rng().seed(9500U + i);
            engine.battle_sim().resolve_attack(&b.entities[0], 1);
            if (b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Miss) ||
                b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::Block)) {
                assert(engine.rng().next_byte() == expected_next_byte); /* zero follow-up RNG */
                saw_dragon_miss_rng_exact = true;
            } else if (b.entities[1].combat_cue != static_cast<u8>(adnd::CombatCue::Crit)) {
                assert((200 - static_cast<i16>(b.entities[1].cur_hp)) <= dr_single_max);
            }
        }
        assert(saw_dragon_miss_rng_exact);

        /* MoraleBreak (timer == 4U) is not overwritten by a same-tick Miss/Block (3U) */
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].combat_cue = static_cast<u8>(adnd::CombatCue::MoraleBreak);
        b.entities[1].combat_cue_timer = 4U;
        bool kept_morale_cue = false;
        for (u32 i = 0U; i < 100U && !kept_morale_cue; i++) {
            engine.rng().seed(9500U + i);
            engine.battle_sim().resolve_attack(&b.entities[0], 1);
            if (b.entities[1].cur_hp == 200U) {
                assert(b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::MoraleBreak));
                assert(b.entities[1].combat_cue_timer == 4U);
                kept_morale_cue = true;
            }
        }
        assert(kept_morale_cue);
    }

    /* 5. SpellSystem::save_vs_breath() in enhanced vs classic mode */
    Unit sf_u = make_unit(0U, 12U, 0U);
    Unit sd_u = make_unit(10U, 12U, 0U);
    Unit sc_u = make_unit(2U, 12U, 0U);
    DisplayEntity sf_e = make_ent(&sf_u, 0U, 50, 10);
    DisplayEntity sd_e = make_ent(&sd_u, 0U, 50, 10);
    DisplayEntity sc_e = make_ent(&sc_u, 0U, 50, 10);
    u32 sf_ok = 0U, sd_ok = 0U, sc_ok = 0U;
    for (u32 i = 0U; i < 200U; i++) {
        engine.rng().seed(12000U + i);
        sf_ok += engine.spells().save_vs_breath(&sf_e);
        engine.rng().seed(12000U + i);
        sd_ok += engine.spells().save_vs_breath(&sd_e);
        engine.rng().seed(12000U + i);
        sc_ok += engine.spells().save_vs_breath(&sc_e);
    }
    assert(sf_ok > 100U); /* Fighter Lv 12: target 9 => 60% */
    assert(sd_ok > 140U); /* Dwarf Lv 12: target 4 => 85% */
    assert(sc_ok > 60U);  /* Cleric Lv 12: target 12 => 45% */

    engine.config_mut().enhanced_combat = 0U;
    for (u32 i = 0U; i < 40U; i++) {
        engine.rng().seed(12000U + i);
        assert(engine.spells().save_vs_breath(&sf_e) == 0U);
        assert(engine.spells().save_vs_breath(&sd_e) == 0U);
        assert(engine.spells().save_vs_breath(&sc_e) == 0U);
    }
    engine.config_mut().enhanced_combat = 1U;

    /* 6. Morale checks: Kobolds break & keep count; immunities & invalid states never break */
    bool kobold_broke = false;
    for (u32 s = 1U; s <= 100U && !kobold_broke; s++) {
        engine.world_mut().clear_units();
        b.reset();
        Unit *k_dead = engine.units().spawn(40, 20, 40, 20, 18U, 1U, 1U);
        Unit *k_surv = engine.units().spawn(40, 20, 40, 20, 18U, 4U, 1U);
        Unit *sk_u   = engine.units().spawn(40, 20, 40, 20, 6U, 2U, 1U);
        Unit *gol_u  = engine.units().spawn(40, 20, 40, 20, 25U, 2U, 1U);
        Unit *rd_u   = engine.units().spawn(40, 20, 40, 20, 4U, 1U, 1U);
        Unit *kb_br  = engine.units().spawn(40, 20, 40, 20, 18U, 2U, 1U);
        Unit *kb_rev = engine.units().spawn(40, 20, 40, 20, 18U, 2U, 1U);
        Unit *kb_inc = engine.units().spawn(40, 20, 40, 20, 18U, 2U, 1U);
        Unit *kb_fl  = engine.units().spawn(40, 20, 40, 20, 18U, 2U, 1U);
        assert(k_dead && k_surv && sk_u && gol_u && rd_u && kb_br && kb_rev && kb_inc && kb_fl);

        b.entities[0] = make_ent(k_dead, 1U, 80, 10); b.entities[0].unit_idx = 0; b.entities[0].start_count = 1U;
        b.entities[1] = make_ent(k_surv, 1U, 90, 10); b.entities[1].unit_idx = 1; b.entities[1].start_count = 4U;
        b.entities[2] = make_ent(sk_u,   1U, 100, 10); b.entities[2].unit_idx = 2; b.entities[2].start_count = 2U;
        b.entities[3] = make_ent(gol_u,  1U, 110, 10); b.entities[3].unit_idx = 3; b.entities[3].start_count = 2U;
        b.entities[4] = make_ent(rd_u,   1U, 120, 10); b.entities[4].unit_idx = 4; b.entities[4].start_count = 1U;
        b.entities[5] = make_ent(kb_br,  1U, 130, 10); b.entities[5].unit_idx = 5; b.entities[5].start_count = 2U;
        b.entities[5].buff_flags = to_raw(BuffFlag::Braced);
        b.entities[6] = make_ent(kb_rev, 1U, 140, 10); b.entities[6].unit_idx = 6; b.entities[6].start_count = 2U;
        b.entities[6].buff_flags = to_raw(BuffFlag::Reviving);
        b.entities[7] = make_ent(kb_inc, 1U, 150, 10); b.entities[7].unit_idx = 7; b.entities[7].start_count = 2U;
        b.entities[7].status_flags = to_raw(EntStatus::Paralyzed);
        b.entities[8] = make_ent(kb_fl,  1U, 160, 10); b.entities[8].unit_idx = 8; b.entities[8].start_count = 2U;
        b.entities[8].flee_state = 2U;
        b.entity_count = 9U;

        engine.rng().seed(15000U + s);
        engine.battle_sim().kill_entity(nullptr, &b.entities[0]);
        assert(b.entities[0].state == 2U && b.entities[0].flee_state == 0U && b.entities[0].combat_cue == 0U);
        assert(b.entities[2].flee_state == 0U);
        assert(b.entities[3].flee_state == 0U);
        assert(b.entities[4].flee_state == 0U);
        assert(b.entities[5].flee_state == 0U);
        assert(b.entities[6].flee_state == 0U && b.entities[6].combat_cue == 0U);
        assert(b.entities[7].flee_state == 0U && b.entities[7].combat_cue == 0U);
        assert(b.entities[8].flee_state == 2U && b.entities[8].combat_cue == 0U);

        if (b.entities[1].flee_state == 1U) {
            assert(b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::MoraleBreak));
            assert(b.entities[1].combat_cue_timer == 4U);
            assert(k_surv->count == 4U); /* broken squad stays intact */
            kobold_broke = true;
        }
    }
    assert(kobold_broke);

    /* start_count == 0 entity must not trigger Trigger 2 wraparound/false break */
    engine.world_mut().clear_units();
    b.reset();
    b.morale_first_loss[1] = 1U;
    Unit *k_zero = engine.units().spawn(40, 20, 40, 20, 18U, 2U, 1U);
    assert(k_zero != nullptr);
    b.entities[0] = make_ent(k_zero, 1U, 100, 10);
    b.entities[0].unit_idx = 0;
    b.entities[0].start_count = 0U;
    b.entities[0].cur_hp = 20U;
    b.entities[0].max_hp = 20U;
    b.entity_count = 1U;
    engine.battle_sim().apply_damage(nullptr, &b.entities[0], 19, false);
    assert(b.entities[0].flee_state == 0U);
    assert(b.entities[0].morale_flags == 0U);

    /* step_entities() copies/latches combat_cue into BattleFrameSnapshot and decrements timer */
    b.entities[0].combat_cue = static_cast<u8>(adnd::CombatCue::Block);
    b.entities[0].combat_cue_timer = 1U;
    b.entities[0].state = 0U;
    engine.battle_sim().step_entities();
    assert(engine.last_battle_snapshot().count == 1U);
    assert(engine.last_battle_snapshot().cmds[0].combat_cue == static_cast<u8>(adnd::CombatCue::Block));
    assert(engine.last_battle_snapshot().cmds[0].combat_cue_timer == 1U);
    assert(b.entities[0].combat_cue == 0U);
    assert(b.entities[0].combat_cue_timer == 0U);

    /* Trigger 2: half-strength (start_count >= 2) and critical HP (start_count == 1) */
    bool trig2_half_broke = false;
    bool trig2_crit_broke = false;
    for (u32 s = 1U; s <= 100U && (!trig2_half_broke || !trig2_crit_broke); s++) {
        engine.world_mut().clear_units();
        b.reset();
        b.morale_first_loss[1] = 1U;
        Unit *kh = engine.units().spawn(40, 20, 40, 20, 18U, 3U, 1U);
        Unit *kc = engine.units().spawn(40, 20, 40, 20, 18U, 1U, 1U);
        assert(kh && kc);
        b.entities[0] = make_ent(kh, 1U, 100, 10); b.entities[0].unit_idx = 0; b.entities[0].start_count = 4U;
        b.entities[1] = make_ent(kc, 1U, 112, 10); b.entities[1].unit_idx = 1; b.entities[1].start_count = 1U;
        b.entities[1].cur_hp = 20U;
        b.entities[1].max_hp = 20U;
        b.entity_count = 2U;

        engine.rng().seed(16000U + s);
        engine.battle_sim().kill_entity(nullptr, &b.entities[0]);
        if (b.entities[0].flee_state == 1U) {
            assert(b.entities[0].combat_cue == static_cast<u8>(adnd::CombatCue::MoraleBreak));
            assert(kh->count == 2U);
            trig2_half_broke = true;
        }
        engine.rng().seed(17000U + s);
        engine.battle_sim().apply_damage(nullptr, &b.entities[1], 16, false); /* 4 <= 20/4 = 5 */
        if (b.entities[1].flee_state == 1U) {
            assert(b.entities[1].combat_cue == static_cast<u8>(adnd::CombatCue::MoraleBreak));
            trig2_crit_broke = true;
        }
    }
    assert(trig2_half_broke);
    assert(trig2_crit_broke);

    /* 7. Mid-battle level_up_unit() syncs live DisplayEntity HP & clamps at 255U */
    engine.world_mut().clear_units();
    b.reset();
    engine.world_mut().regions[0]->abilities[4] = 18U; /* CON +3 */
    Unit *lu_u = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    assert(lu_u != nullptr);
    lu_u->level = 1U;
    lu_u->xp = kXpTables[0][1];
    lu_u->cur_hp = 10U;
    lu_u->max_hp = 10U;
    b.entities[0] = make_ent(lu_u, 0U, 80, 10);
    b.entities[0].unit_idx = 0;
    b.entities[0].state = 0U;
    b.entities[0].heal_glow = 0U;
    b.entities[1] = make_ent(lu_u, 0U, 90, 10);
    b.entities[1].unit_idx = 0;
    b.entities[1].state = 2U;
    b.entities[1].cur_hp = 0U;
    b.entities[1].max_hp = 10U;
    b.entity_count = 2U;

    engine.battle_sim().level_up_unit(lu_u);
    assert(lu_u->level == 2U);
    assert(lu_u->max_hp > 10U);
    assert(b.entities[0].cur_hp == lu_u->cur_hp);
    assert(b.entities[0].max_hp == lu_u->max_hp);
    assert(b.entities[0].heal_glow == 4U);
    assert(b.entities[1].cur_hp == 0U);
    assert(b.entities[1].heal_glow == 0U);

    /* Clamp at 255U without u8 wraparound */
    lu_u->level = 2U;
    lu_u->xp = kXpTables[0][2];
    lu_u->cur_hp = 252U;
    lu_u->max_hp = 253U;
    b.entities[0].cur_hp = 252U;
    b.entities[0].max_hp = 253U;
    engine.rng().seed(1U);
    engine.battle_sim().level_up_unit(lu_u);
    assert(lu_u->cur_hp == 255U);
    assert(lu_u->max_hp == 255U);
    assert(b.entities[0].cur_hp == 255U);
    assert(b.entities[0].max_hp == 255U);

    /* 8. Ability level scaling & CD haste: ShieldCharge Lv 12 vs Lv 2 */
    const AbilityDef *sc_def = ability_def(AbilityId::ShieldCharge);
    assert(sc_def != nullptr);
    u32 lv2_dmg_sum = 0U, lv12_dmg_sum = 0U;
    u32 lv2_hits = 0U, lv12_hits = 0U;
    for (u32 i = 0U; i < 120U; i++) {
        engine.world_mut().clear_units();
        b.reset();
        engine.world_mut().regions[0]->abilities[0] = 12U;
        Unit *fa = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
        Unit *tg = engine.units().spawn(40, 20, 40, 20, 17U, 1U, 1U); /* AC 9 */
        assert(fa && tg);
        fa->level = 2U;
        b.entities[0] = make_ent(fa, 0U, 80, 10, 0U);
        b.entities[0].unit_idx = 0;
        b.entities[1] = make_ent(tg, 1U, 104, 10, 1U);
        b.entities[1].unit_idx = 1;
        b.entities[1].cur_hp = 100U;
        b.entities[1].max_hp = 100U;
        b.entity_count = 2U;
        assert(engine.abilities().try_trigger_ability(0U));
        assert(b.entities[0].ability_cd[0] == 28U);
        b.entities[0].ability_frame = sc_def->impact_frame;
        b.entities[0].ability_subtick = 0U;
        engine.rng().seed(20000U + i);
        engine.abilities().step_active_ability(0U);
        if (b.entities[1].cur_hp < 100U) {
            lv2_dmg_sum += static_cast<u32>(100U - b.entities[1].cur_hp);
            lv2_hits++;
        } else {
            assert(b.entities[0].ability_vfx == 0U); /* hit-only VFX on Miss/Block */
        }

        fa->level = 12U;
        b.entities[0].ability_id = 0U;
        b.entities[0].ability_cd[0] = 0U;
        b.entities[0].ability_vfx = 0U;
        b.entities[0].x = 80;
        b.entities[1].x = 104;
        b.entities[1].cur_hp = 100U;
        b.entities[1].state = 0U;
        b.entities[1].combat_cue = 0U;
        assert(engine.abilities().try_trigger_ability(0U));
        assert(b.entities[0].ability_cd[0] == 21U);
        b.entities[0].ability_frame = sc_def->impact_frame;
        b.entities[0].ability_subtick = 0U;
        engine.rng().seed(20000U + i);
        engine.abilities().step_active_ability(0U);
        if (b.entities[1].cur_hp < 100U) {
            lv12_dmg_sum += static_cast<u32>(100U - b.entities[1].cur_hp);
            lv12_hits++;
        }
    }
    assert(lv2_hits > 0U && lv12_hits > 0U);
    assert(lv12_dmg_sum * lv2_hits > lv2_dmg_sum * lv12_hits);

    /* 9. Classic mode isolation: bypasses THAC0, crit, morale, multi-strike, save vs paralyze, live HP sync */
    engine.config_mut().enhanced_combat = 0U;
    engine.world_mut().clear_units();
    b.reset();
    Unit *cl_orc = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
    Unit *cl_f0  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *cl_cc  = engine.units().spawn(40, 20, 40, 20, 12U, 1U, 1U);
    Unit *cl_dw  = engine.units().spawn(40, 20, 40, 20, 10U, 1U, 0U);
    assert(cl_orc && cl_f0 && cl_cc && cl_dw);
    cl_f0->equip_packed = static_cast<u8>(0 + 6 * 2);
    cl_dw->level = 12U;
    b.entities[0] = make_ent(cl_orc, 1U, 112, 10, 1U); b.entities[0].unit_idx = 0; b.entities[0].atk_mode = 0U;
    b.entities[1] = make_ent(cl_f0,  0U, 100, 10, 0U); b.entities[1].unit_idx = 1;
    b.entities[2] = make_ent(cl_cc,  1U, 112, 10, 1U); b.entities[2].unit_idx = 2; b.entities[2].atk_mode = 0U;
    b.entities[3] = make_ent(cl_dw,  0U, 100, 10, 0U); b.entities[3].unit_idx = 3;
    b.entity_count = 4U;

    for (u32 i = 0U; i < 100U; i++) {
        b.entities[1].cur_hp = 200U;
        b.entities[1].state = 0U;
        b.entities[1].combat_cue = 0U;
        engine.rng().seed(30000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 1);
        assert(b.entities[1].cur_hp < 200U); /* 100% auto-hit in classic */
        assert(b.entities[1].combat_cue == 0U);

        cl_dw->count = 1U;
        b.entities[3].cur_hp = 80U;
        b.entities[3].state = 0U;
        b.entities[3].status_flags = 0U;
        engine.rng().seed(30000U + i);
        engine.battle_sim().resolve_attack(&b.entities[2], 3);
        assert((b.entities[3].status_flags & to_raw(EntStatus::Paralyzed)) != 0U); /* no save in classic */
    }
    cl_f0->level = 1U;
    cl_f0->xp = kXpTables[0][1];
    b.entities[1].cur_hp = 10U;
    b.entities[1].max_hp = 10U;
    b.entities[1].heal_glow = 0U;
    engine.battle_sim().level_up_unit(cl_f0);
    assert(b.entities[1].cur_hp == 10U);
    assert(b.entities[1].max_hp == 10U);
    assert(b.entities[1].heal_glow == 0U);
    engine.config_mut().enhanced_combat = 1U;

    std::printf("PASS: test_onscreen_adnd_combat_morale_saves_and_levelup\n");
}

void recount_region_units(WorldState &world)
{
    for (u16 r = 0U; r < world.region_count; r++) {
        Region *reg = world.regions[r].get();
        if (reg == nullptr || reg->is_active == 0U) {
            continue;
        }
        reg->total_units = 0U;
        reg->home_units  = 0U;
        const i16 home_xm = BattleSim::tile_to_map_x(reg->castle_x);
        for (u16 i = 0U; i < world.unit_count; i++) {
            const Unit &u = world.units[i];
            if (u.region_idx == static_cast<u8>(r)) {
                reg->total_units++;
                if (u.y == reg->castle_y && BattleSim::tile_to_map_x(u.x) == home_xm) {
                    reg->home_units++;
                }
            }
        }
    }
}

void test_enemy_caps_seasonal_growth_and_offscreen_parity()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 77777U);

    WorldState &world = engine.world_mut();
    engine.config_mut().enhanced_combat = 1U;
    world.monster_threat = 20U;

    auto setup_enemy_reg = [&](u8 reg_idx, u8 unit_type, i16 cx, i16 cy) -> Region * {
        world.regions[reg_idx] = std::make_unique<Region>();
        Region *reg = world.regions[reg_idx].get();
        std::memset(reg, 0, sizeof(Region));
        reg->is_active  = 1U;
        reg->side       = 1U;
        reg->char_class = -1;
        reg->self_idx   = reg_idx;
        reg->unit_type  = unit_type;
        reg->castle_x   = cx;
        reg->castle_y   = cy;
        reg->gold       = 500;
        reg->food_stored = 5000;
        reg->granary_cap = 10000;
        reg->vault_cap  = 5000;
        reg->abilities[5] = 255U;
        for (u8 t = 0U; t < 3U; t++) {
            reg->recruit_cap[t]   = 5U;
            reg->recruit_avail[t] = 5;
        }
        if (reg_idx >= world.region_count) {
            world.region_count = static_cast<u8>(reg_idx + 1U);
        }
        const u16 td_idx = static_cast<u16>(0xF8U + reg_idx);
        world.tile_defs[td_idx].bldg_id    = 6U; /* inn: housing = 75 */
        world.tile_defs[td_idx].region_idx = reg_idx;
        world.tile_defs[td_idx].x          = cx;
        world.tile_defs[td_idx].y          = cy;
        world.tile_defs[td_idx].condition  = 100U;
        if (world.tile_def_count <= td_idx) {
            world.tile_def_count = static_cast<u16>(td_idx + 1U);
        }
        world.map.set_flags(BattleSim::tile_to_map_x(cx), cy, 0x2000U);
        return reg;
    };

    /* 1. Enhanced calc_unit_cap() & try_recruit() tier caps with zero recruit_avail overshoot */
    const struct { u8 uid; u8 expected_cap; } kCapCases[] = {
        { 22U, 10U }, /* Goblin */
        { 15U,  6U }, /* Dire Wolf */
        { 24U,  3U }, /* Giant Scorpion */
        { 27U,  3U }, /* Medusa */
        {  4U,  2U }, /* Red Dragon (threat >= 6) */
        { 40U,  2U }, /* Vampire */
        { 41U,  1U }, /* Mindark */
    };
    for (const auto &tc : kCapCases) {
        world.clear_units();
        Region *reg = setup_enemy_reg(1U, tc.uid, 40, 20);
        engine.economy().init_region_ai(1U);
        assert(reg->unit_size_cap == tc.expected_cap);

        Unit *u = engine.units().spawn(40, 20, 40, 20, tc.uid, 1U, 1U);
        assert(u != nullptr);
        u->dest_x = u->dest_y = 0;
        for (int k = 0; k < 15; k++) {
            world.econ_unit_cursor = 0U;
            engine.economy().tick();
        }
        assert(u->count == tc.expected_cap);
        assert(reg->recruit_avail[0] == 5 && reg->recruit_avail[1] == 5 && reg->recruit_avail[2] == 5);
    }

    /* Red Dragon at threat < 6 stays at 1 */
    world.monster_threat = 5U;
    world.clear_units();
    Region *rd_reg = setup_enemy_reg(1U, 4U, 40, 20);
    engine.economy().init_region_ai(1U);
    assert(rd_reg->unit_size_cap == 1U);
    Unit *rd_low = engine.units().spawn(40, 20, 40, 20, 4U, 1U, 1U);
    assert(rd_low != nullptr);
    rd_low->dest_x = rd_low->dest_y = 0;
    world.econ_unit_cursor = 0U;
    engine.economy().tick();
    assert(rd_low->count == 1U);

    /* 2. Mixed-unit Mindark region: EconomySim::tick() preserves per-unit caps */
    world.monster_threat = 20U;
    world.clear_units();
    world.econ_unit_cursor = 0U;
    Region *mreg = setup_enemy_reg(1U, 41U, 40, 20);
    engine.economy().init_region_ai(1U);
    assert(mreg->unit_size_cap == 1U);

    Unit *u_mind  = engine.units().spawn(40, 20, 40, 20, 41U, 3U, 1U); /* overshoot -> clamp to 1 */
    Unit *u_skel  = engine.units().spawn(40, 20, 40, 20,  6U, 5U, 1U); /* cap 10: must NOT drop to 1 */
    Unit *u_emage = engine.units().spawn(40, 20, 40, 20, 26U, 5U, 1U); /* cap 6: must NOT drop to 1 */
    Unit *u_obs   = engine.units().spawn(40, 20, 40, 20, 19U, 8U, 1U); /* cap 6: clamp from 8 to 6 */
    assert(u_mind && u_skel && u_emage && u_obs);
    u_mind->dest_x = u_mind->dest_y = 0;
    u_skel->dest_x = u_skel->dest_y = 0;
    u_emage->dest_x = u_emage->dest_y = 0;
    u_obs->dest_x = u_obs->dest_y = 0;
    world.econ_unit_cursor = 0U;

    /* Run economy tick (recruit_avail remains {5,5,5} since econ_unit_cursor < unit_count) */
    engine.economy().tick();
    assert(u_mind->count == 1U);
    assert(u_skel->count >= 5U && u_skel->count <= 10U);
    assert(u_emage->count >= 5U && u_emage->count <= 6U);
    assert(u_obs->count == 6U);
    assert(mreg->recruit_avail[0] == 5 && mreg->recruit_avail[1] == 5 && mreg->recruit_avail[2] == 5);

    /* ConstructionSim::spawn_undead_minion() caps each spawned unit by its own tier */
    world.clear_units();
    mreg = setup_enemy_reg(1U, 41U, 40, 20);
    mreg->unit_size_cap = 1U;
    bool saw_skel_10 = false;
    bool saw_tier2_6 = false;
    for (u32 s = 1U; s <= 40U; s++) {
        engine.rng().seed(s * 17U);
        engine.construction().spawn_undead_minion(40, 20, 40, 20, 1U, 1U, 0U);
        engine.construction().spawn_undead_minion(40, 20, 40, 20, 1U, 1U, 2U);
    }
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit &u = world.units[i];
        const u8 expected = adnd::enemy_squad_cap(u.unit_type, world.monster_threat);
        assert(u.count == expected);
        if (u.unit_type == 6U && u.count == 10U) {
            saw_skel_10 = true;
        } else if ((u.unit_type == 19U || u.unit_type == 25U || u.unit_type == 26U) && u.count == 6U) {
            saw_tier2_6 = true;
        }
    }
    assert(saw_skel_10 && saw_tier2_6);

    /* UDEF2_SPAWN_UNDEAD lord (Evil Mage 26, unit_size_cap=6) spawns Skeleton at cap 10 */
    world.clear_units();
    Region *ereg = setup_enemy_reg(1U, 26U, 40, 20);
    ereg->unit_size_cap = 6U;
    engine.construction().spawn_undead_minion(40, 20, 40, 20, 1U, 1U, 0U);
    assert(world.unit_count == 1U);
    assert(world.units[0].unit_type == 6U);
    assert(world.units[0].count == 10U);

    /* 3. KingdomAI::create_enemy_lord() Wave 2 tier-scaled squad counts & sizes */
    auto clear_land_map = [&]() {
        world.map.clear_all();
    };
    world.clear_units();
    clear_land_map();
    for (u16 r = 1U; r < world.region_count; r++) {
        world.regions[r].reset();
    }
    world.region_count = 1U;
    world.regions[0]->castle_x = 12;
    world.regions[0]->castle_y = 12;
    world.enemy_wave = 2U;
    world.difficulty = 2U;
    world.spawn_params[28 + world.difficulty] = 6U; /* wave2_unit_count() == 10 */
    world.monster_threat = 12U;
    world.spawn_x = 30;
    world.spawn_y = 80;

    const u8 r_rd  = engine.ai().create_enemy_lord(4U,  1, 0, 0);
    const u8 r_med = engine.ai().create_enemy_lord(27U, 1, 0, 0);
    const u8 r_gob = engine.ai().create_enemy_lord(22U, 1, 0, 0);
    const u8 r_mnd = engine.ai().create_enemy_lord(41U, 1, 0, 0);
    assert(r_rd != 0xFFU && r_med != 0xFFU && r_gob != 0xFFU && r_mnd != 0xFFU);

    u16 rd_sq = 0U, med_sq = 0U, gob_sq = 0U, mnd_boss = 0U, mnd_escorts = 0U;
    for (u16 i = 0U; i < world.unit_count; i++) {
        const Unit &u = world.units[i];
        if (u.region_idx == r_rd) {
            rd_sq++;
            assert(u.count <= 2U);
        } else if (u.region_idx == r_med) {
            med_sq++;
            assert(u.count <= 3U);
        } else if (u.region_idx == r_gob) {
            gob_sq++;
            assert(u.count <= 10U);
        } else if (u.region_idx == r_mnd) {
            if (u.unit_type == 41U) {
                mnd_boss++;
                assert(u.count == 1U);
            } else {
                mnd_escorts++;
                assert(u.count == adnd::enemy_squad_cap(u.unit_type, world.monster_threat));
            }
        }
    }
    assert(rd_sq >= 1U && rd_sq <= 2U);
    assert(med_sq >= 1U && med_sq <= 3U);
    assert(gob_sq >= 1U && gob_sq <= 10U);
    assert(mnd_boss == 1U);
    assert(mnd_escorts == std::max<u16>(2U, engine.ai().wave2_unit_count()));

    /* 4. 12-season EconomySim::season_tick() with world.unit_count < 540U */
    world.clear_units();
    clear_land_map();
    for (u16 r = 1U; r < world.region_count; r++) {
        world.regions[r].reset();
    }
    world.region_count = 1U;
    Region *la_rd  = setup_enemy_reg(1U,  4U, 20, 12);
    Region *la_med = setup_enemy_reg(2U, 27U, 50, 12);
    Region *la_gob = setup_enemy_reg(3U, 22U, 80, 12);
    assert(la_rd && la_med && la_gob);
    for (int season = 0; season < 12; season++) {
        recount_region_units(world);
        assert(world.unit_count < 540U);
        engine.economy().season_tick();
        recount_region_units(world);
        assert(la_rd->total_units  <= adnd::enemy_lair_limits(4U).hard_cap);  /* <= 6 */
        assert(la_med->total_units <= adnd::enemy_lair_limits(27U).hard_cap); /* <= 8 */
        assert(la_gob->total_units <= adnd::enemy_lair_limits(22U).hard_cap); /* <= 28 */
    }
    assert(la_rd->total_units > 0U && la_med->total_units > 0U && la_gob->total_units > 0U);

    /* Raiding lair (home_units == 0 && total_units >= hard_cap) must NOT spawn past hard_cap */
    world.clear_units();
    for (int k = 0; k < 6; k++) {
        assert(engine.units().spawn(60, 40, 60, 40, 4U, 1U, 1U) != nullptr); /* away from (20,12) */
    }
    recount_region_units(world);
    assert(la_rd->home_units == 0U && la_rd->total_units == 6U);
    la_med->is_active = 0U;
    la_gob->is_active = 0U;
    for (int k = 0; k < 20; k++) {
        engine.economy().season_tick();
        recount_region_units(world);
    }
    assert(la_rd->total_units == 6U);

    /* Wiped lair (total_units == 0) DOES rebuild */
    world.clear_units();
    recount_region_units(world);
    assert(la_rd->total_units == 0U);
    engine.economy().season_tick();
    recount_region_units(world);
    assert(la_rd->total_units == 1U);

    /* 5. Classic mode (enhanced_combat == 0U) preserves caps, rating, season growth & sum_view_power */
    engine.config_mut().enhanced_combat = 0U;
    world.monster_threat = 18U;
    world.clear_units();
    Region *cl_reg1 = setup_enemy_reg(1U, 4U, 20, 12);
    engine.economy().init_region_ai(1U);
    assert(cl_reg1->unit_size_cap == 10U); /* min(10, 18/2 + 1) */
    Region *cl_reg2 = setup_enemy_reg(2U, 27U, 50, 12);
    engine.economy().init_region_ai(2U);
    assert(cl_reg2->unit_size_cap == 10U);
    world.regions[2]->is_active = 0U;
    world.regions[3]->is_active = 0U;

    Unit *cl_rd = engine.units().spawn(20, 12, 20, 12, 4U, 2U, 1U);
    assert(cl_rd != nullptr);
    cl_rd->dest_x = cl_rd->dest_y = 0;
    world.econ_unit_cursor = 0U;
    engine.economy().tick();
    assert(cl_rd->count == 3U);

    /* Classic season_tick expands Red Dragon lair past enhanced hard_cap when unit_count < 540 */
    world.clear_units();
    for (int k = 0; k < 6; k++) {
        assert(engine.units().spawn(20, 12, 20, 12, 4U, 1U, 1U) != nullptr);
    }
    recount_region_units(world);
    engine.economy().season_tick();
    recount_region_units(world);
    assert(world.regions[1]->total_units == 7U);

    /* 6. Off-screen rating monotonicity & sum_view_power parity */
    engine.config_mut().enhanced_combat = 1U;
    world.clear_units();
    world.regions[0]->abilities[3] = 12U;
    Unit *f_lv1  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f_lv4  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f_lv9  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f_lv10 = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f_ac   = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *f_wpn  = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    assert(f_lv1 && f_lv4 && f_lv9 && f_lv10 && f_ac && f_wpn);
    f_lv1->level  = 1U;  f_lv1->max_hp  = 10U;
    f_lv4->level  = 4U;  f_lv4->max_hp  = 10U;
    f_lv9->level  = 9U;  f_lv9->max_hp  = 10U;
    f_lv10->level = 10U; f_lv10->max_hp = 10U; /* T3 ability + better THAC0 at equal HP */
    f_ac->level   = 1U;  f_ac->max_hp   = 10U; f_ac->equip_packed  = static_cast<u8>(0 + 6 * 2); /* arm +2 */
    f_wpn->level  = 1U;  f_wpn->max_hp  = 10U; f_wpn->equip_packed = static_cast<u8>(2 + 6 * 0); /* wpn +2 */

    const i8 r_lv1  = engine.battle_sim().unit_combat_rating(0);
    const i8 r_lv4  = engine.battle_sim().unit_combat_rating(1);
    const i8 r_lv9  = engine.battle_sim().unit_combat_rating(2);
    const i8 r_lv10 = engine.battle_sim().unit_combat_rating(3);
    const i8 r_ac   = engine.battle_sim().unit_combat_rating(4);
    const i8 r_wpn  = engine.battle_sim().unit_combat_rating(5);
    assert(r_lv1 < r_lv4);
    assert(r_lv4 < r_lv9);
    assert(r_lv9 < r_lv10);
    assert(r_lv1 < r_ac);
    assert(r_lv1 < r_wpn);

    /* Power bar ratio matches adnd::offscreen_unit_power() ratio (enhanced) and rating^2*count (classic) */
    world.clear_units();
    engine.battle_mut().reset();
    engine.set_camera_tile(40, 20);
    Unit *pw_f = engine.units().spawn(40, 20, 40, 20, 0U, 4U, 0U);
    Unit *pw_g = engine.units().spawn(40, 20, 40, 20, 22U, 7U, 1U);
    assert(pw_f && pw_g);
    pw_f->level = 6U;
    pw_f->max_hp = 35U;
    pw_g->level = 1U;
    pw_g->max_hp = 4U;

    const u8 rf_enh = static_cast<u8>(engine.battle_sim().unit_combat_rating(0));
    const u8 rg_enh = static_cast<u8>(engine.battle_sim().unit_combat_rating(1));
    u64 fr_pwr = 0ULL, en_pwr = 0ULL;
    engine.orders().sum_view_power(&fr_pwr, &en_pwr);
    assert(fr_pwr == static_cast<u64>(adnd::offscreen_unit_power(rf_enh, 4U)) * 256ULL);
    assert(en_pwr == static_cast<u64>(adnd::offscreen_unit_power(rg_enh, 7U)) * 256ULL);

    engine.config_mut().enhanced_combat = 0U;
    const i8 rf_cl = engine.battle_sim().unit_combat_rating(0);
    const i8 rg_cl = engine.battle_sim().unit_combat_rating(1);
    const i8 rf_expected_cl = static_cast<i8>(
        static_cast<i8>(pw_f->level) + BattleSim::get_unit_weapon_bonus(pw_f) +
        static_cast<i8>(kUnitDefs[0].undead_hd) + static_cast<i8>(kUnitDefs[0].power_bonus) +
        9 - engine.units().calc_ac(pw_f));
    assert(rf_cl == rf_expected_cl);
    engine.orders().sum_view_power(&fr_pwr, &en_pwr);
    assert(fr_pwr == static_cast<u64>(rf_cl) * static_cast<u64>(rf_cl) * 4ULL * 256ULL);
    assert(en_pwr == static_cast<u64>(rg_cl) * static_cast<u64>(rg_cl) * 7ULL * 256ULL);
    engine.config_mut().enhanced_combat = 1U;

    std::printf("PASS: test_enemy_caps_seasonal_growth_and_offscreen_parity\n");
}

class BattleViewQuery final : public HeadlessViewQuery {
public:
    u16  terrain_y_at(i16) const override { return 116U; }
    bool terrain_land_at(i16) const override { return true; }
    i8   terrain_slope_at(i16) const override { return 0; }
    i8   anim_frame_dx(u8, u8, u8, u8, i8 fallback_dx) const override { return fallback_dx; }
};

struct RosterSpec {
    u8 unit_type;
    u8 level;
    u8 count;
    i8 wpn_bonus;
    i8 arm_bonus;
};

struct BattleResult {
    i8  winner;           /* 0 = player, 1 = enemy, -1 = draw/timeout */
    u32 ticks;
    u32 side0_alive;
    u32 side1_alive;
    u32 side0_hp_sum;
    u32 side1_hp_sum;
    u32 cues_emitted;
    bool timed_out;
};

void init_mc_engine(GameEngine &engine, u32 seed, u8 enhanced,
                    u8 side0_dex = 12U, u8 side1_dex = 12U)
{
    std::srand(seed);
    engine.config_mut().enhanced_combat = enhanced;
    engine.new_game(seed);
    WorldState &world = engine.world_mut();
    world.reset_session();
    world.clear_units();

    world.regions[0] = std::make_unique<Region>();
    std::memset(world.regions[0].get(), 0, sizeof(Region));
    world.regions[0]->is_active  = 1U;
    world.regions[0]->side       = 0U;
    world.regions[0]->char_class = 0;
    world.regions[0]->self_idx   = 0U;
    world.regions[0]->morale     = 50U;
    for (u8 a = 0U; a < 6U; a++) {
        world.regions[0]->abilities[a] = 12U;
    }
    world.regions[0]->abilities[3] = side0_dex;

    world.regions[1] = std::make_unique<Region>();
    std::memset(world.regions[1].get(), 0, sizeof(Region));
    world.regions[1]->is_active  = 1U;
    world.regions[1]->side       = 1U;
    world.regions[1]->char_class = -1;
    world.regions[1]->self_idx   = 1U;
    world.regions[1]->morale     = 50U;
    for (u8 a = 0U; a < 6U; a++) {
        world.regions[1]->abilities[a] = 12U;
    }
    world.regions[1]->abilities[3] = side1_dex;
    world.region_count = 2U;

    engine.set_camera_tile(40, 20);
    for (i16 dx = -2; dx <= 2; dx++) {
        world.map.set_obj(static_cast<i16>(40 + dx), 20, 0U);
    }
    engine.battle_mut().reset();
    engine.rng().seed(seed);
}

Unit *spawn_roster_unit(GameEngine &engine, const RosterSpec &spec, i16 x_tile, u8 reg_idx)
{
    Unit *u = engine.units().spawn(x_tile, 20, x_tile, 20, spec.unit_type, spec.count, reg_idx);
    assert(u != nullptr);
    u->dest_x = u->dest_y = 0;

    const UnitDef *ud = &kUnitDefs[spec.unit_type];
    u->level = std::max<u8>(1U, ud->base_level);
    if (ud->char_class != -1) {
        u->cur_hp = ud->base_hp;
        u->max_hp = ud->base_hp;
        while (u->level < spec.level) {
            const u8 hp_gain = engine.units().roll_level_hp(u);
            u->cur_hp = static_cast<u8>(std::min<u16>(255U, static_cast<u16>(u->cur_hp) + hp_gain));
            u->max_hp = static_cast<u8>(std::min<u16>(255U, static_cast<u16>(u->max_hp) + hp_gain));
            u->level++;
        }
        const u8 cls = static_cast<u8>(ud->char_class);
        const u32 xp = kXpTables[cls][std::min<u8>(u->level - 1U, 35U)];
        u->xp = (xp != 0UL) ? (xp + 1UL) : 100UL;
    } else {
        u->level = spec.level;
    }

    const u8 w = static_cast<u8>((spec.wpn_bonus + 6) % 6);
    const u8 a = static_cast<u8>((spec.arm_bonus + 6) % 6);
    u->equip_packed = static_cast<u8>(w + 6U * a);
    return u;
}

BattleResult run_onscreen_battle(u32 seed,
                                 const std::vector<RosterSpec> &side0,
                                 const std::vector<RosterSpec> &side1,
                                 u8 enhanced = 1U,
                                 u8 side0_dex = 12U,
                                 u8 side1_dex = 12U,
                                 u32 max_ticks = 1200U)
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BattleViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_mc_engine(engine, seed, enhanced, side0_dex, side1_dex);

    BattleScene &battle = engine.battle_mut();
    battle.view_ents_synced = 0U;
    for (const auto &s : side0) {
        (void)spawn_roster_unit(engine, s, 39, 0U);
    }
    for (const auto &s : side1) {
        (void)spawn_roster_unit(engine, s, 40, 1U);
    }
    engine.units().sync_view_entities();
    assert(battle.entity_count == side0.size() + side1.size());

    /* Face opposing sides toward each other across the open field */
    for (u8 i = 0U; i < battle.entity_count; i++) {
        DisplayEntity *e = &battle.entities[i];
        e->facing = (e->side == 0U) ? 0U : 1U;
        e->dx     = (e->side == 0U) ? 1 : -1;
        e->dy     = 0;
    }

    BattleResult res{};
    res.winner = -1;
    for (u32 t = 1U; t <= max_ticks; t++) {
        view.tick = t;
        engine.battle_sim().step_entities();
        res.ticks = t;

        const BattleFrameSnapshot &snap = engine.last_battle_snapshot();
        for (u8 i = 0U; i < snap.count; i++) {
            if (snap.cmds[i].combat_cue != 0U) {
                res.cues_emitted++;
            }
        }
        for (u8 i = 0U; i < battle.entity_count; i++) {
            if (battle.entities[i].combat_cue != 0U) {
                res.cues_emitted++;
            }
        }

        u32 active0 = 0U, active1 = 0U;
        u32 hp0 = 0U, hp1 = 0U;
        for (u8 i = 0U; i < battle.entity_count; i++) {
            const DisplayEntity *e = &battle.entities[i];
            if (e->state != 2U && e->flee_state == 0U &&
                (e->status_flags & to_raw(EntStatus::Incapacitated)) == 0U &&
                e->unit != nullptr && e->unit->count > 0U) {
                if (e->side == 0U) {
                    active0 += e->unit->count;
                    hp0 += e->cur_hp;
                } else {
                    active1 += e->unit->count;
                    hp1 += e->cur_hp;
                }
            }
        }
        res.side0_alive  = active0;
        res.side1_alive  = active1;
        res.side0_hp_sum = hp0;
        res.side1_hp_sum = hp1;

        if (active0 == 0U || active1 == 0U) {
            if (active0 > 0U) {
                res.winner = 0;
            } else if (active1 > 0U) {
                res.winner = 1;
            } else {
                res.winner = -1;
            }
            return res;
        }
    }
    res.timed_out = true;
    return res;
}

BattleResult run_offscreen_battle(u32 seed,
                                  const std::vector<RosterSpec> &side0,
                                  const std::vector<RosterSpec> &side1,
                                  u8 enhanced = 1U,
                                  u8 side0_dex = 12U,
                                  u8 side1_dex = 12U,
                                  u32 max_rounds = 400U)
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BattleViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_mc_engine(engine, seed, enhanced, side0_dex, side1_dex);

    WorldState &world = engine.world_mut();
    for (const auto &s : side0) {
        (void)spawn_roster_unit(engine, s, 40, 0U);
    }
    for (const auto &s : side1) {
        (void)spawn_roster_unit(engine, s, 40, 1U);
    }

    BattleResult res{};
    res.winner = -1;
    for (u32 r = 1U; r <= max_rounds; r++) {
        engine.battle_sim().resolve_offscreen_tile(0U);
        res.ticks = r;

        for (i16 j = static_cast<i16>(world.unit_count) - 1; j >= 0; j--) {
            if (world.units[static_cast<u16>(j)].count == 0U) {
                engine.units().remove(static_cast<u16>(j));
            }
        }

        u32 alive0 = 0U, alive1 = 0U;
        for (u16 i = 0U; i < world.unit_count; i++) {
            const Unit &u = world.units[i];
            if (kUnitDefs[u.unit_type].side == 0U) {
                alive0 += u.count;
            } else {
                alive1 += u.count;
            }
        }
        res.side0_alive = alive0;
        res.side1_alive = alive1;
        if (alive0 == 0U || alive1 == 0U) {
            if (alive0 > 0U) {
                res.winner = 0;
            } else if (alive1 > 0U) {
                res.winner = 1;
            } else {
                res.winner = -1;
            }
            return res;
        }
    }
    res.timed_out = true;
    return res;
}

struct McStats {
    u32 wins0 = 0U;
    u32 wins1 = 0U;
    u32 draws = 0U;
    u32 timeouts = 0U;
    u64 tick_sum = 0ULL;
    double win0_pct(u32 n) const { return (100.0 * static_cast<double>(wins0)) / static_cast<double>(n); }
    double avg_ticks(u32 n) const { return static_cast<double>(tick_sum) / static_cast<double>(n); }
};

McStats run_mc_onscreen(u32 base_seed, u32 trials,
                        const std::vector<RosterSpec> &side0,
                        const std::vector<RosterSpec> &side1,
                        u8 side0_dex = 12U, u8 side1_dex = 12U)
{
    McStats st{};
    for (u32 i = 0U; i < trials; i++) {
        const BattleResult r = run_onscreen_battle(base_seed + i * 7919U, side0, side1,
                                                   1U, side0_dex, side1_dex);
        if (r.winner == 0) st.wins0++;
        else if (r.winner == 1) st.wins1++;
        else st.draws++;
        if (r.timed_out) st.timeouts++;
        st.tick_sum += r.ticks;
    }
    return st;
}

McStats run_mc_offscreen(u32 base_seed, u32 trials,
                         const std::vector<RosterSpec> &side0,
                         const std::vector<RosterSpec> &side1,
                         u8 side0_dex = 12U, u8 side1_dex = 12U)
{
    McStats st{};
    for (u32 i = 0U; i < trials; i++) {
        const BattleResult r = run_offscreen_battle(base_seed + i * 7919U, side0, side1,
                                                    1U, side0_dex, side1_dex);
        if (r.winner == 0) st.wins0++;
        else if (r.winner == 1) st.wins1++;
        else st.draws++;
        if (r.timed_out) st.timeouts++;
        st.tick_sum += r.ticks;
    }
    return st;
}

void test_monte_carlo_fairness_and_parity()
{
    constexpr u32 kTrials = 50U;
    std::printf("\n=== AD&D Monte Carlo Fairness Matrix (N=%u trials/scenario) ===\n", kTrials);
    std::printf("%-38s %8s %9s %9s %6s %6s\n",
                "Scenario", "P_Win%", "AvgTicks", "Off_Win%", "Draws", "TmOut");
    std::printf("---------------------------------------------------------------------------------\n");

    auto print_row = [&](const char *name, const McStats &on, const McStats *off) {
        if (off != nullptr) {
            std::printf("%-38s %7.1f%% %9.1f %8.1f%% %6u %6u\n",
                        name, on.win0_pct(kTrials), on.avg_ticks(kTrials),
                        off->win0_pct(kTrials), on.draws, on.timeouts);
        } else {
            std::printf("%-38s %7.1f%% %9.1f %9s %6u %6u\n",
                        name, on.win0_pct(kTrials), on.avg_ticks(kTrials),
                        "-", on.draws, on.timeouts);
        }
    };

    /* 1. Level advantage */
    const McStats s1a = run_mc_onscreen(10001U, kTrials,
                                        { { 0U, 5U, 1U, 0, 0 } },
                                        { { 7U, 1U, 1U, 0, 0 } });
    print_row("1a. Lv5 Fighter vs Lv1 Orc", s1a, nullptr);
    assert(s1a.win0_pct(kTrials) >= 80.0);

    const McStats s1b = run_mc_onscreen(20001U, kTrials,
                                        { { 0U, 10U, 1U, 2, 2 } },
                                        { { 9U, 5U, 1U, 1, 1 } });
    print_row("1b. Lv10 Fighter+2/+2 vs Lv5 EvilF+1", s1b, nullptr);
    assert(s1b.win0_pct(kTrials) >= 75.0);

    std::vector<RosterSpec> goblins12;
    goblins12.push_back({ 22U, 1U, 6U, 0, 0 });
    goblins12.push_back({ 22U, 1U, 6U, 0, 0 });
    const McStats s1c = run_mc_onscreen(30001U, kTrials,
                                        { { 0U, 10U, 1U, 2, 2 } },
                                        goblins12);
    print_row("1c. Lv10 Fighter+2/+2 vs 12 Goblins", s1c, nullptr);
    assert(s1c.win0_pct(kTrials) >= 75.0);

    /* 2. AC / Armor value (AC 0 via DEX 18 +2 armor vs AC 8 via DEX 3 +0 armor) */
    const McStats s2 = run_mc_onscreen(40001U, kTrials,
                                       { { 0U, 5U, 1U, 0, 2 } },
                                       { { 9U, 5U, 1U, 0, 0 } },
                                       18U, 3U);
    print_row("2. Lv5 Fighter AC0 vs EvilF AC8", s2, nullptr);
    assert(s2.win0_pct(kTrials) >= 75.0);

    /* 3. Squad count advantage */
    const McStats s3 = run_mc_onscreen(50001U, kTrials,
                                       { { 0U, 3U, 10U, 0, 0 } },
                                       { { 9U, 3U, 5U, 0, 0 } });
    print_row("3. 10 Lv3 Fighters vs 5 Lv3 EvilF", s3, nullptr);
    assert(s3.win0_pct(kTrials) >= 80.0);

    /* 4. Balanced Save-or-Die packs */
    const std::vector<RosterSpec> party_lv8 = {
        { 0U, 8U, 1U, 1, 1 }, { 0U, 8U, 1U, 1, 1 },
        { 0U, 8U, 1U, 1, 1 }, { 0U, 8U, 1U, 1, 1 },
        { 2U, 8U, 1U, 1, 1 }, { 2U, 8U, 1U, 1, 1 }
    };
    const McStats s4a = run_mc_onscreen(60001U, kTrials, party_lv8,
                                        { { 24U, 4U, 1U, 0, 0 }, { 24U, 4U, 1U, 0, 0 }, { 24U, 4U, 1U, 0, 0 } });
    print_row("4a. Lv8 Party(4F+2C) vs 3 Scorpions", s4a, nullptr);
    assert(s4a.win0_pct(kTrials) >= 55.0);

    const McStats s4b = run_mc_onscreen(70001U, kTrials, party_lv8,
                                        { { 27U, 4U, 1U, 0, 0 }, { 27U, 4U, 1U, 0, 0 }, { 27U, 4U, 1U, 0, 0 } });
    print_row("4b. Lv8 Party(4F+2C) vs 3 Medusas", s4b, nullptr);
    assert(s4b.win0_pct(kTrials) >= 55.0);

    const McStats s4c = run_mc_onscreen(80001U, kTrials, party_lv8,
                                        { { 30U, 3U, 1U, 0, 0 }, { 30U, 3U, 1U, 0, 0 }, { 30U, 3U, 1U, 0, 0 } });
    print_row("4c. Lv8 Party(4F+2C) vs 3 Wights", s4c, nullptr);
    assert(s4c.win0_pct(kTrials) >= 55.0);

    /* 5. Apex Boss fight */
    const std::vector<RosterSpec> party_lv10 = {
        { 0U, 10U, 1U, 2, 2 }, { 0U, 10U, 1U, 2, 2 },
        { 0U, 10U, 1U, 2, 2 }, { 0U, 10U, 1U, 2, 2 },
        { 5U, 10U, 1U, 2, 2 }, { 5U, 10U, 1U, 2, 2 },
        { 2U, 10U, 1U, 2, 2 }, { 2U, 10U, 1U, 2, 2 }
    };
    const McStats s5 = run_mc_onscreen(90001U, kTrials, party_lv10,
                                       { { 4U, 10U, 1U, 0, 0 } });
    print_row("5. Lv10 Party(4F+2A+2C) vs Red Dragon", s5, nullptr);
    assert(s5.win0_pct(kTrials) >= 50.0);
    assert(s5.avg_ticks(kTrials) >= 15.0);

    /* 6. On-screen vs. off-screen parity */
    const std::vector<RosterSpec> p6a_0 = { { 0U, 4U, 5U, 0, 0 } };
    const std::vector<RosterSpec> p6a_1 = { { 9U, 4U, 5U, 0, 0 } };
    const McStats s6a_on  = run_mc_onscreen(100001U, kTrials, p6a_0, p6a_1);
    const McStats s6a_off = run_mc_offscreen(100001U, kTrials, p6a_0, p6a_1);
    print_row("6a. Parity: 5 Lv4 F vs 5 Lv4 EvilF", s6a_on, &s6a_off);
    assert(std::fabs(s6a_on.win0_pct(kTrials) - s6a_off.win0_pct(kTrials)) <= 20.0);

    const std::vector<RosterSpec> p6b_0 = { { 0U, 6U, 6U, 0, 0 } };
    const std::vector<RosterSpec> p6b_1 = { { 7U, 1U, 6U, 0, 0 } };
    const McStats s6b_on  = run_mc_onscreen(110001U, kTrials, p6b_0, p6b_1);
    const McStats s6b_off = run_mc_offscreen(110001U, kTrials, p6b_0, p6b_1);
    print_row("6b. Parity: 6 Lv6 F vs 6 Lv1 Orcs", s6b_on, &s6b_off);
    assert(std::fabs(s6b_on.win0_pct(kTrials) - s6b_off.win0_pct(kTrials)) <= 20.0);

    const std::vector<RosterSpec> p6c_0 = { { 0U, 2U, 3U, 0, 0 } };
    const std::vector<RosterSpec> p6c_1 = { { 15U, 4U, 6U, 0, 0 } };
    const McStats s6c_on  = run_mc_onscreen(120001U, kTrials, p6c_0, p6c_1);
    const McStats s6c_off = run_mc_offscreen(120001U, kTrials, p6c_0, p6c_1);
    print_row("6c. Parity: 3 Lv2 F vs 6 Dire Wolves", s6c_on, &s6c_off);
    assert(std::fabs(s6c_on.win0_pct(kTrials) - s6c_off.win0_pct(kTrials)) <= 20.0);

    /* Enhanced off-screen tie-break symmetry (equal rating 12 vs 12) */
    const std::vector<RosterSpec> eq_0 = { { 0U, 4U, 5U, 0, 0 } };
    const std::vector<RosterSpec> eq_1 = { { 9U, 4U, 5U, 0, 3 } };
    u32 eq_enh_w0 = 0U;
    u32 eq_cl_w0  = 0U;
    constexpr u32 kSymTrials = 100U;
    for (u32 i = 0U; i < kSymTrials; i++) {
        if (run_offscreen_battle(140001U + i * 7919U, eq_0, eq_1, 1U).winner == 0) {
            eq_enh_w0++;
        }
        if (run_offscreen_battle(140001U + i * 7919U, eq_0, eq_1, 0U).winner == 0) {
            eq_cl_w0++;
        }
    }
    const double eq_enh_pct = (100.0 * static_cast<double>(eq_enh_w0)) / static_cast<double>(kSymTrials);
    const double eq_cl_pct  = (100.0 * static_cast<double>(eq_cl_w0)) / static_cast<double>(kSymTrials);
    assert(eq_enh_pct >= 35.0 && eq_enh_pct <= 65.0);
    assert(eq_cl_pct >= 60.0); /* classic keeps original asymmetric dmg1 > dmg0 behavior */
    std::printf("Off-screen equal-rating (12v12): enh=%.1f%% classic=%.1f%%\n",
                eq_enh_pct, eq_cl_pct);

    /* 7. Classic isolation check */
    const std::vector<RosterSpec> cl0 = { { 0U, 4U, 3U, 1, 1 } };
    const std::vector<RosterSpec> cl1 = { { 7U, 1U, 3U, 0, 0 } };
    const BattleResult cl_run_a = run_onscreen_battle(130001U, cl0, cl1, 0U);
    const BattleResult cl_run_b = run_onscreen_battle(130001U, cl0, cl1, 0U);
    assert(cl_run_a.cues_emitted == 0U);
    assert(cl_run_b.cues_emitted == 0U);
    assert(cl_run_a.winner == cl_run_b.winner);
    assert(cl_run_a.ticks == cl_run_b.ticks);
    assert(cl_run_a.side0_alive == cl_run_b.side0_alive);
    assert(cl_run_a.side1_alive == cl_run_b.side1_alive);
    assert(cl_run_a.side0_hp_sum == cl_run_b.side0_hp_sum);
    assert(cl_run_a.side1_hp_sum == cl_run_b.side1_hp_sum);
    std::printf("---------------------------------------------------------------------------------\n");
    std::printf("Classic isolation: cues=%u ticks=%u winner=%d (100%% deterministic)\n\n",
                cl_run_a.cues_emitted, cl_run_a.ticks, static_cast<int>(cl_run_a.winner));

    std::printf("PASS: test_monte_carlo_fairness_and_parity\n");
}

void test_orphaned_region_unit_combat_and_xp()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 7000U);
    BattleScene &b = engine.battle_mut();
    engine.config_mut().enhanced_combat = 1U;

    /* Orphaned unit whose stronghold was destroyed gets region_idx == 0xFFU.
     * Evil Fighter (9) carries UDEF3_STR_DMG_BONUS and triggers get_stat_mod(0xFFU, 0U)
     * in BattleSim::resolve_single_weapon_attack() and apply_prime_req_xp() on kill. */
    Unit *orphan_atk = engine.units().spawn(40, 20, 40, 20, 9U, 1U, 1U);
    Unit *target_def = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    assert(orphan_atk != nullptr && target_def != nullptr);
    orphan_atk->region_idx = 0xFFU;
    orphan_atk->level      = 5U;

    /* Direct stat/AC/HP/XP helpers must all handle region_idx == 0xFFU safely. */
    assert(engine.battle_sim().get_stat_mod(0xFFU, 0U) == 0);
    assert(engine.battle_sim().get_stat_mod(80U, 0U) == 0);
    assert(engine.battle_sim().get_stat_mod(0U, 6U) == 0);
    assert(engine.units().apply_prime_req_xp(orphan_atk, 100UL) == 100UL);
    assert(engine.units().calc_ac(orphan_atk) == kUnitDefs[9U].base_ac);
    assert(engine.units().roll_level_hp(orphan_atk) >= 1U);

    b.entities[0] = make_ent(orphan_atk, 1U, 112, 10, 1U);
    b.entities[0].unit_idx = 0;
    b.entities[0].atk_mode = 0U;
    b.entities[1] = make_ent(target_def, 0U, 100, 10, 0U);
    b.entities[1].unit_idx = 1;
    b.entities[1].cur_hp   = 1U;
    b.entity_count = 2U;

    /* Exact crash path: resolve_attack -> resolve_single_weapon_attack -> get_stat_mod(0xFFU, 0U)
     * plus kill -> award_kill_xp -> apply_prime_req_xp with region_idx == 0xFFU. */
    for (u32 i = 0U; i < 32U; i++) {
        b.entities[1].cur_hp = 1U;
        b.entities[1].state  = 0U;
        target_def->count    = 1U;
        engine.rng().seed(7000U + i);
        engine.battle_sim().resolve_attack(&b.entities[0], 1);
    }

    /* Saving throw & cast stat roll with region_idx == 0xFFU */
    (void)engine.spells().roll_cast_stat(&b.entities[0], 1U);
    (void)engine.spells().saving_throw(&b.entities[0], 3U);
    (void)engine.spells().unit_saving_throw(orphan_atk, 3U);

    std::printf("PASS: test_orphaned_region_unit_combat_and_xp\n");
}

} // namespace

int main()
{
    test_adnd_thac0_ac_flanking_and_roll_outcomes();
    test_adnd_morale_ability_scaling_and_enemy_tiers();
    test_onscreen_adnd_combat_morale_saves_and_levelup();
    test_enemy_caps_seasonal_growth_and_offscreen_parity();
    test_monte_carlo_fairness_and_parity();
    test_orphaned_region_unit_combat_and_xp();
    std::printf("ALL test_battle_balance tests passed.\n");
    return 0;
}
