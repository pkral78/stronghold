/*
 * test_battle_balance.cpp: Tier-1 headless unit tests for BECMI AD&D rules
 * module (adnd_rules.hpp/.cpp), runtime entity morale/cue tracking fields,
 * ability level scaling, enemy tier caps, and off-screen power helpers.
 *
 * Compiled strictly with HOST_CORE_CXXFLAGS (-Iinclude/core -Isrc/plat/fs) + -Isrc/plat/host
 * and linked ONLY against libstronghold_core.a + plat_fs_host.o.
 */
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>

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

} // namespace

int main()
{
    test_adnd_thac0_ac_flanking_and_roll_outcomes();
    test_adnd_morale_ability_scaling_and_enemy_tiers();
    std::printf("ALL test_battle_balance tests passed.\n");
    return 0;
}
