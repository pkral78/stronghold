/*
 * test_abilities.cpp: Tier-1 headless unit tests for Wave-1 AbilityDefs,
 * EngineConfig::enhanced_combat, grid-safe BattleSim::move_entity_clamped(),
 * damage modifiers & instant-kill bypass, Skeleton BoneReassemble, and
 * off-screen unit_combat_rating() parity.
 *
 * Compiled strictly with HOST_CORE_CXXFLAGS (-Iinclude/core -Isrc/plat/fs) + -Isrc/plat/host
 * and linked ONLY against libstronghold_core.a + plat_fs_host.o.
 */
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>

#include "ability_defs.hpp"
#include "ability_system.hpp"
#include "engine_config.hpp"
#include "game_engine.hpp"
#include "data_tables.hpp"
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

class BarrierViewQuery final : public HeadlessViewQuery {
public:
    i16 water_col = -1;

    bool terrain_land_at(i16 col) const override
    {
        if (water_col >= 0 && col == water_col) {
            return false;
        }
        return true;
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

void test_ability_defs_and_unlock_tiers()
{
    static_assert(std::is_trivially_copyable_v<DisplayEntity>,
                  "DisplayEntity must remain trivially copyable");
    static_assert(std::is_trivially_copyable_v<BattleEntityDrawCmd>,
                  "BattleEntityDrawCmd must remain trivially copyable");

    /* Default config enables enhanced_combat, and BattleEntityDrawCmd defaults new fields to 0 */
    EngineConfig cfg;
    assert(cfg.sota_terrain_3d == 1U);
    assert(cfg.enhanced_combat == 1U);

    DisplayEntity zero_ent{};
    assert(zero_ent.ability_id == 0U);
    assert(zero_ent.ability_frame == 0U);
    assert(zero_ent.ability_subtick == 0U);
    assert(zero_ent.ability_cd[0] == 0U && zero_ent.ability_cd[1] == 0U && zero_ent.ability_cd[2] == 0U);
    assert(zero_ent.buff_flags == 0U);
    assert(zero_ent.brace_timer == 0U);
    assert(zero_ent.sanctuary_timer == 0U);
    assert(zero_ent.chill_timer == 0U);
    assert(zero_ent.root_timer == 0U);
    assert(zero_ent.poison_ticks == 0U);
    assert(zero_ent.poison_subtick == 0U);
    assert(zero_ent.ability_vfx == 0U);
    assert(zero_ent.ability_vfx_timer == 0U);
    assert(zero_ent.ability_vfx_count == 0U);
    assert(zero_ent.ability_vfx_x[0] == 0 && zero_ent.ability_vfx_y[0] == 0);

    BattleEntityDrawCmd cmd;
    assert(cmd.ability_id == 0U);
    assert(cmd.ability_frame == 0U);
    assert(cmd.buff_flags == 0U);
    assert(cmd.ability_vfx == 0U);
    assert(cmd.ability_vfx_timer == 0U);
    assert(cmd.ability_vfx_count == 0U);
    assert(cmd.ability_vfx_x[0] == 0 && cmd.ability_vfx_x[1] == 0 && cmd.ability_vfx_x[2] == 0);
    assert(cmd.ability_vfx_y[0] == 0 && cmd.ability_vfx_y[1] == 0 && cmd.ability_vfx_y[2] == 0);

    /* Validate kAbilityDefs[0..27] */
    assert(kAbilityDefs[0].id == AbilityId::None);
    assert(ability_def(AbilityId::None) == nullptr);
    assert(ability_def(AbilityId::Count) == nullptr);

    for (u8 i = 1U; i < static_cast<u8>(AbilityId::Count); i++) {
        const AbilityDef &def = kAbilityDefs[i];
        assert(static_cast<u8>(def.id) == i);
        assert(def.unit_type < 42U);
        assert(def.duration_frames == 4U);
        assert(def.impact_frame < 4U);
        if (def.id == AbilityId::BoneReassemble) {
            assert(def.cooldown_ticks == 0U);
        } else {
            assert(def.cooldown_ticks > 0U);
        }
        assert(ability_def(def.id) == &kAbilityDefs[i]);
    }

    /* Validate kUnitAbilities[42] matches kAbilityDefs */
    for (u8 uid = 0U; uid < 42U; uid++) {
        const UnitAbilitySlots &slots = kUnitAbilities[uid];
        assert(slots.count <= 3U);
        for (u8 s = 0U; s < slots.count; s++) {
            const AbilityDef *def = ability_def(slots.slots[s]);
            assert(def != nullptr);
            assert(def->unit_type == uid);
        }
        for (u8 s = slots.count; s < 3U; s++) {
            assert(slots.slots[s] == AbilityId::None);
        }
    }

    /* Validate progressive unlock cutoffs: T1 >= 1, T2 >= 4, T3 >= 10, monsters >= 1 */
    Unit u{};
    u.unit_type = 0U; /* Fighter */
    u.level = 1U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 3U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 4U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 9U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 10U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));

    /* Thief has T1 (1), T2 (4), T3 (10) */
    u.unit_type = 3U;
    u.level = 1U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::NimbleEvade));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::SmokeStepBackstab));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 4U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::NimbleEvade));
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::SmokeStepBackstab));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 9U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 10U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));

    /* All other T3 abilities unlock strictly at level >= 10 */
    const std::array<std::pair<u8, AbilityId>, 6> t3_checks = {{
        {  1U, AbilityId::ArcaneBlink },
        {  2U, AbilityId::SanctuaryWard },
        {  5U, AbilityId::PinningShot },
        {  8U, AbilityId::StarfallBarrage },
        { 10U, AbilityId::HammerShockwave },
        {  0U, AbilityId::WhirlwindCleave }
    }};
    for (const auto &[uid, aid] : t3_checks) {
        u.unit_type = uid;
        u.level = 9U;
        assert(!AbilitySystem::unit_has_ability_unlocked(&u, aid));
        u.level = 10U;
        assert(AbilitySystem::unit_has_ability_unlocked(&u, aid));
    }

    /* Monsters unlock at level 1 */
    const std::array<std::pair<u8, AbilityId>, 10> monster_checks = {{
        { 22U, AbilityId::ScamperLeap },
        {  7U, AbilityId::BerserkRush },
        {  6U, AbilityId::BoneReassemble },
        { 38U, AbilityId::BullCharge },
        { 35U, AbilityId::BoulderSlam },
        { 40U, AbilityId::BatSwarmBlink },
        {  4U, AbilityId::WingGust },
        {  4U, AbilityId::SwoopInferno },
        { 41U, AbilityId::DarkRiftTeleport },
        { 41U, AbilityId::VoidNova }
    }};
    for (const auto &[uid, aid] : monster_checks) {
        u.unit_type = uid;
        u.level = 1U;
        assert(AbilitySystem::unit_has_ability_unlocked(&u, aid));
    }

    std::printf("  PASS test_ability_defs_and_unlock_tiers\n");
}

void assert_exact_ground_grid(const BattleScene &b, const DisplayEntity &e0, const DisplayEntity &e1, i16 wall_col2)
{
    const i16 wall_c = static_cast<i16>(wall_col2 >> 1);
    auto in_footprint = [](const DisplayEntity &e, i16 c, i16 r) -> bool {
        const AnimSpec *sp = e.anim_spec();
        i16 er = static_cast<i16>(e.y >> 1);
        if (er < 0) er = 0;
        if (er > 7) er = 7;
        i16 x1 = static_cast<i16>((e.x - sp->half_width) >> 1);
        i16 x2 = static_cast<i16>((e.x + sp->half_width) >> 1);
        if (x1 < 0) x1 = 0;
        if (x2 < 0) x2 = 0;
        if (x1 > 0x68) x1 = 0x68;
        if (x2 > 0x68) x2 = 0x68;
        return (r == er || r == er + 1) && (c >= x1 && c <= x2);
    };

    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            const u8 got = b.ent_grid_gnd.at(c, r);
            if (c == wall_c) {
                assert(got == 0xFFU);
            } else if (in_footprint(e0, c, r)) {
                assert(got == 1U);
            } else if (in_footprint(e1, c, r)) {
                assert(got == 2U);
            } else {
                assert(got == 0U);
            }
        }
    }
}

void test_move_entity_clamped_wall_water_grid()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BarrierViewQuery view;
    view.water_col = 40;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x11223344U);

    Unit *uf = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);
    Unit *uo = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);
    assert(uf != nullptr && uo != nullptr);

    BattleScene &b = engine.battle_mut();
    b.reset();
    b.entity_count = 2U;

    DisplayEntity &e0 = b.entities[0];
    e0.unit = uf;
    e0.unit_idx = 0;
    e0.unit_def = &kUnitDefs[0];
    e0.side = 0U;
    e0.is_flying = 0U;
    e0.x = 58;
    e0.y = 6;
    e0.cur_hp = 10U;
    e0.max_hp = 10U;
    e0.proj_frame = 0xFFU;
    e0.target_idx = 0xFFU;

    DisplayEntity &e1 = b.entities[1];
    e1.unit = uo;
    e1.unit_idx = 1;
    e1.unit_def = &kUnitDefs[7];
    e1.side = 1U;
    e1.is_flying = 0U;
    e1.x = 70;
    e1.y = 6;
    e1.cur_hp = 10U;
    e1.max_hp = 10U;
    e1.proj_frame = 0xFFU;
    e1.target_idx = 0xFFU;

    /* Wall column 0xFFU at x = 100 (col = 50 in ent_grid_gnd) */
    engine.units().block_ent_col(100U);
    engine.battle_sim().mark_ent_grid(1U, &e0);
    engine.battle_sim().mark_ent_grid(2U, &e1);
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 1. can_pass_units = false from x=50 toward x=130 stops cleanly before e1 at x=70 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 50;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    assert(engine.battle_sim().move_entity_clamped(&e0, 0U, 130, false));
    assert(e0.x > 50 && e0.x < 70);
    assert(e0.x < 100);
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 2. can_pass_units = true from x=60 toward x=130 passes e1 (x=70) but NEVER crosses wall x=100 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 60;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    engine.battle_sim().mark_ent_grid(2U, &e1);
    assert(engine.battle_sim().move_entity_clamped(&e0, 0U, 130, true));
    assert(e0.x > 70 && e0.x < 100);
    assert(((e0.x + e0.anim_spec()->half_width) >> 1) < 50);
    assert(e0.screen_x == static_cast<i16>(e0.x + 12));
    assert(e0.screen_y == static_cast<i16>(view.terrain_y_at(e0.x) + e0.y + 3));
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 2b. can_pass_units = false from x=58 toward x=130 stops before e1 at x=70 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 58;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    assert(!engine.battle_sim().move_entity_clamped(&e0, 0U, 130, false));
    assert(e0.x == 58);
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 2c. can_pass_units = false from x=60 (touching col 32) separates cleanly to x=58 without overwriting e1 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 60;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    engine.battle_sim().mark_ent_grid(2U, &e1);
    assert(engine.battle_sim().move_entity_clamped(&e0, 0U, 130, false));
    assert(e0.x == 58);
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 3. Targeting directly onto e1 at x=70 with can_pass_units=true finds a non-overlapping free column around x=70 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 58;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    assert(engine.battle_sim().move_entity_clamped(&e0, 0U, 70, true));
    assert(e0.x != 70);
    assert(e0.x < 100);
    assert_exact_ground_grid(b, e0, e1, 100);

    /* 4. Moving toward x=10 across water at x=40 NEVER lands on or crosses x=40 */
    engine.battle_sim().mark_ent_grid(0U, &e0);
    e0.x = 58;
    engine.battle_sim().mark_ent_grid(1U, &e0);
    assert(engine.battle_sim().move_entity_clamped(&e0, 0U, 10, true));
    assert(e0.x > 40);
    assert(engine.battle_sim().col_blocked(e0.x) == 0U);
    assert_exact_ground_grid(b, e0, e1, 100);

    std::printf("  PASS test_move_entity_clamped_wall_water_grid\n");
}

void test_damage_modifiers_and_instant_kill_bypass()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x22334455U);

    Unit *uf = engine.units().spawn(40, 20, 40, 20, 10U, 1U, 0U); /* Dwarf */
    Unit *uo = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U);  /* Orc */
    assert(uf != nullptr && uo != nullptr);
    engine.units().sync_view_entities();

    BattleScene &b = engine.battle_mut();
    assert(b.entity_count == 2U);
    const i16 dwarf_idx = (b.entities[0].side == 0U) ? 0 : 1;
    const i16 orc_idx   = static_cast<i16>(1 - dwarf_idx);
    DisplayEntity *dwarf = &b.entities[dwarf_idx];
    DisplayEntity *orc   = &b.entities[orc_idx];

    /* 1. Braced halves non-instant damage (10 -> 5) and suppresses state=1 flinch */
    dwarf->max_hp = 50U;
    dwarf->cur_hp = 50U;
    dwarf->state  = 0U;
    dwarf->action_timer = 0U;
    dwarf->buff_flags = to_raw(BuffFlag::Braced);
    assert(engine.battle_sim().apply_damage(orc, dwarf, 10, false) == 0U);
    assert(dwarf->cur_hp == 45U);
    assert(dwarf->state == 0U);
    assert(dwarf->action_timer == 0U);

    /* Minimum 1 dmg floor under DR */
    assert(engine.battle_sim().apply_damage(orc, dwarf, 1, false) == 0U);
    assert(dwarf->cur_hp == 44U);

    /* 2. Sanctuary halves non-instant damage (10 -> 5), does not suppress flinch alone */
    dwarf->cur_hp = 50U;
    dwarf->state  = 0U;
    dwarf->buff_flags = to_raw(BuffFlag::Sanctuary);
    assert(engine.battle_sim().apply_damage(orc, dwarf, 10, false) == 0U);
    assert(dwarf->cur_hp == 45U);
    assert(dwarf->state == 1U);

    /* 3. Orc BerserkRush increases incoming damage by +20% (10 -> 12) */
    orc->max_hp = 50U;
    orc->cur_hp = 50U;
    orc->state  = 0U;
    orc->buff_flags = 0U;
    orc->ability_id = static_cast<u8>(AbilityId::BerserkRush);
    assert(engine.battle_sim().apply_damage(dwarf, orc, 10, false) == 0U);
    assert(orc->cur_hp == 38U);
    orc->ability_id = 0U;

    /* 4. Classic isolation (enhanced_combat == 0U): Braced/Sanctuary do not reduce damage or suppress flinch */
    engine.config_mut().enhanced_combat = 0U;
    dwarf->cur_hp = 50U;
    dwarf->state  = 0U;
    dwarf->buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary);
    assert(engine.battle_sim().apply_damage(orc, dwarf, 10, false) == 0U);
    assert(dwarf->cur_hp == 40U);
    assert(dwarf->state == 1U);
    engine.config_mut().enhanced_combat = 1U;

    /* 5. is_instant_kill = true kills Braced + Sanctuary unit cleanly without DR */
    dwarf->cur_hp = 10U;
    dwarf->state  = 0U;
    dwarf->buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary);
    assert(engine.battle_sim().apply_damage(orc, dwarf, 10, true) == 1U);
    assert(dwarf->state == 2U);
    assert(dwarf->cur_hp == 0U);
    assert(uf->count == 0U);

    /* 5b. EntStatus::Asleep coup-de-grace still kills cleanly despite Braced + Sanctuary */
    uf->count = 1U;
    dwarf->state = 0U;
    dwarf->flee_state = 0U;
    dwarf->status_flags = 0U;
    dwarf->max_hp = 20U;
    dwarf->cur_hp = 20U;
    engine.battle_sim().dec_if_active(dwarf);
    dwarf->status_flags = to_raw(EntStatus::Asleep);
    dwarf->buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary);
    assert(engine.battle_sim().apply_damage(orc, dwarf, 1, false) == 1U);
    assert(dwarf->state == 2U);
    assert(dwarf->cur_hp == 0U);
    assert(uf->count == 0U);
    dwarf->status_flags = 0U;

    /* 6. SpellSystem Finger of Death (11) / Death (12) / Disintegrate (13) bypass DR */
    Unit mage_unit = *uf;
    mage_unit.unit_type = 1U;
    mage_unit.level = 12U;
    DisplayEntity mage_ent{};
    mage_ent.unit = &mage_unit;
    mage_ent.unit_def = &kUnitDefs[1];
    mage_ent.side = 0U;
    for (u8 sp_id : { 11U, 12U, 13U }) {
        orc->state = 0U;
        orc->flee_state = 0U;
        orc->max_hp = 20U;
        orc->cur_hp = 20U;
        uo->count = 1U;
        uo->level = 1U;
        orc->buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Sanctuary);
        /* Seed until target fails saving throw so resolve_hit executes instant-kill apply_damage */
        for (u32 s = 1U; s <= 128U && orc->state != 2U; s++) {
            engine.rng().seed(s);
            mage_ent.spell_id = sp_id;
            engine.spells().resolve_hit(&mage_ent, orc_idx);
        }
        assert(orc->state == 2U);
        assert(orc->cur_hp == 0U);
    }

    std::printf("  PASS test_damage_modifiers_and_instant_kill_bypass\n");
}

void test_skeleton_bone_reassemble_final_troop_only()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    /* Find a deterministic seed where rand_range(100) < 45 for Reassemble proc */
    u32 proc_seed = 0U;
    for (u32 s = 1U; s < 500U; s++) {
        GameEngine probe(fs, fatal, events, view);
        probe.rng().seed(s);
        if (probe.rand_range(100) < 45U) {
            proc_seed = s;
            break;
        }
    }
    assert(proc_seed != 0U);

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x33445566U);

    Unit *uf = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U); /* Fighter */
    Unit *us = engine.units().spawn(40, 20, 40, 20, 6U, 5U, 1U); /* Skeleton count=5 */
    assert(uf != nullptr && us != nullptr);
    engine.units().sync_view_entities();

    BattleScene &b = engine.battle_mut();
    assert(b.entity_count == 2U);
    const i16 fighter_idx = (b.entities[0].side == 0U) ? 0 : 1;
    const i16 skel_idx    = static_cast<i16>(1 - fighter_idx);
    DisplayEntity *fighter = &b.entities[fighter_idx];
    DisplayEntity *skel    = &b.entities[skel_idx];

    /* 1. Multi-troop Skeleton (count = 5) decrements normally without triggering Reassemble */
    engine.rng().seed(proc_seed);
    skel->max_hp = 8U;
    skel->cur_hp = 8U;
    assert(engine.battle_sim().apply_damage(fighter, skel, 20, false) == 1U);
    assert(us->count == 4U);
    assert(skel->state == 1U);
    assert((skel->buff_flags & (to_raw(BuffFlag::Reassembled) | to_raw(BuffFlag::Reviving))) == 0U);
    assert(skel->ability_id == 0U);

    /* 2. Final-troop Skeleton (count = 1) intercepts lethal hit once */
    us->count = 1U;
    skel->state = 0U;
    skel->max_hp = 10U;
    skel->cur_hp = 5U;
    engine.rng().seed(proc_seed);
    assert(engine.battle_sim().apply_damage(fighter, skel, 20, false) == 0U);
    assert(us->count == 1U);
    assert(skel->state == 0U);
    assert(skel->cur_hp == 3U); /* max(1, 10 * 35 / 100) = 3 */
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) != 0U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reviving)) != 0U);
    assert(skel->ability_id == static_cast<u8>(AbilityId::BoneReassemble));

    /* While Reviving is active, normal damage is ignored (invulnerable during strip) */
    assert(engine.battle_sim().apply_damage(fighter, skel, 50, false) == 0U);
    assert(skel->cur_hp == 3U);
    assert(skel->state == 0U);

    /* 3. After Reviving finishes, a second lethal hit MUST NOT trigger Reassemble again */
    skel->buff_flags &= static_cast<u8>(~to_raw(BuffFlag::Reviving));
    engine.rng().seed(proc_seed);
    assert(engine.battle_sim().apply_damage(fighter, skel, 20, false) == 1U);
    assert(skel->state == 2U);
    assert(skel->cur_hp == 0U);
    assert(us->count == 0U);

    /* 4. is_instant_kill = true bypasses BoneReassemble even on fresh count=1 Skeleton */
    us->count = 1U;
    skel->state = 0U;
    skel->max_hp = 10U;
    skel->cur_hp = 10U;
    skel->buff_flags = 0U;
    skel->ability_id = 0U;
    engine.rng().seed(proc_seed);
    assert(engine.battle_sim().apply_damage(fighter, skel, 10, true) == 1U);
    assert(skel->state == 2U);
    assert(skel->cur_hp == 0U);
    assert(us->count == 0U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) == 0U);

    /* 5. Turn Undead destruction (is_instant_kill = true) destroys fresh Skeleton without Reassemble */
    Unit cleric_unit = *uf;
    cleric_unit.unit_type = 2U;
    cleric_unit.level = 15U;
    DisplayEntity cleric_ent{};
    cleric_ent.unit = &cleric_unit;
    cleric_ent.unit_def = &kUnitDefs[2];
    cleric_ent.side = 0U;
    us->count = 1U;
    skel->state = 0U;
    skel->flee_state = 0U;
    skel->status_flags = 0U;
    skel->max_hp = 10U;
    skel->cur_hp = 10U;
    skel->buff_flags = 0U;
    skel->ability_id = 0U;
    cleric_ent.status_flags = to_raw(EntStatus::TurnPending);
    cleric_ent.target_idx = static_cast<u8>(skel_idx);
    engine.rng().seed(proc_seed);
    assert(engine.battle_sim().try_turn_undead(&cleric_ent) == 1U);
    assert(skel->state == 2U);
    assert(skel->cur_hp == 0U);
    assert(us->count == 0U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) == 0U);

    /* 6. Classic isolation (enhanced_combat == 0U) never triggers BoneReassemble */
    engine.config_mut().enhanced_combat = 0U;
    us->count = 1U;
    skel->state = 0U;
    skel->cur_hp = 10U;
    skel->buff_flags = 0U;
    skel->ability_id = 0U;
    engine.rng().seed(proc_seed);
    assert(engine.battle_sim().apply_damage(fighter, skel, 20, false) == 1U);
    assert(skel->state == 2U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) == 0U);

    /* 7. resolve_attack() must not apply hit_flash, Poison, Disease, or Energy Drain to Reviving Skeleton */
    engine.config_mut().enhanced_combat = 1U;

    Unit scorp_unit = *us;
    scorp_unit.unit_type = 24U; /* giant scorpion: UDEF2_POISON, 1d10 melee */
    scorp_unit.count = 1U;
    scorp_unit.equip_packed = 0U;
    DisplayEntity scorp_ent{};
    scorp_ent.unit = &scorp_unit;
    scorp_ent.unit_def = &kUnitDefs[24];
    scorp_ent.side = 0U;
    scorp_ent.atk_mode = 0U;

    /* Find a deterministic seed where 1d10 >= 1, Reassemble procs (<45), and poison save would fail */
    u32 poison_reassemble_seed = 0U;
    for (u32 s = 1U; s < 1000U; s++) {
        GameEngine probe(fs, fatal, events, view);
        init_test_engine(probe, s);
        Unit *ps = probe.units().spawn(40, 20, 40, 20, 6U, 1U, 1U);
        DisplayEntity pe{};
        pe.unit = ps;
        pe.unit_def = &kUnitDefs[6];
        pe.side = 1U;
        probe.rng().seed(s);
        const u16 roll_dmg = probe.kingdom().roll_dice(1, 10);
        const u16 roll_re  = probe.rand_range(100);
        const u8  save_ok  = probe.spells().saving_throw(&pe, 0);
        if (roll_dmg >= 1U && roll_re < 45U && save_ok == 0U) {
            poison_reassemble_seed = s;
            break;
        }
    }
    assert(poison_reassemble_seed != 0U);

    /* 7a. On-trigger lethal Poison melee hit: Reassemble fires and Poison + hit_flash are suppressed */
    us->count = 1U;
    us->level = 5U;
    us->status_flags = 0U;
    skel->state = 0U;
    skel->flee_state = 0U;
    skel->status_flags = 0U;
    skel->max_hp = 10U;
    skel->cur_hp = 1U;
    skel->buff_flags = 0U;
    skel->ability_id = 0U;
    skel->hit_flash = 0U;
    engine.rng().seed(poison_reassemble_seed);
    engine.battle_sim().resolve_attack(&scorp_ent, skel_idx);
    assert(skel->state == 0U);
    assert(skel->cur_hp == 3U);
    assert(us->count == 1U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reviving)) != 0U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) != 0U);
    assert(skel->hit_flash == 0U);

    /* 7b. Already-Reviving Skeleton resists hit_flash, Poison, Disease, and Drain across multiple seeds */
    Unit spore_unit = scorp_unit;
    spore_unit.unit_type = 17U; /* blast spore: UDEF2_DISEASE */
    DisplayEntity spore_ent{};
    spore_ent.unit = &spore_unit;
    spore_ent.unit_def = &kUnitDefs[17];
    spore_ent.side = 0U;
    spore_ent.atk_mode = 0U;

    Unit vamp_unit = scorp_unit;
    vamp_unit.unit_type = 40U; /* vampire: UDEF2_DRAIN_2_LVL */
    DisplayEntity vamp_ent{};
    vamp_ent.unit = &vamp_unit;
    vamp_ent.unit_def = &kUnitDefs[40];
    vamp_ent.side = 0U;
    vamp_ent.atk_mode = 0U;

    for (u32 s = 1U; s <= 32U; s++) {
        engine.rng().seed(s);
        engine.battle_sim().resolve_attack(&scorp_ent, skel_idx);
        assert(skel->state == 0U);
        assert(skel->cur_hp == 3U);
        assert(us->count == 1U);
        assert(skel->hit_flash == 0U);

        engine.rng().seed(s);
        engine.battle_sim().resolve_attack(&spore_ent, skel_idx);
        assert(skel->hit_flash == 0U);
        assert((us->status_flags & to_raw(UnitStatus::Diseased)) == 0U);

        engine.rng().seed(s);
        engine.battle_sim().resolve_attack(&vamp_ent, skel_idx);
        assert(skel->hit_flash == 0U);
        assert(us->level == 5U);
        assert(skel->state == 0U);
        assert(us->count == 1U);
    }

    std::printf("  PASS test_skeleton_bone_reassemble_final_troop_only\n");
}

void test_offscreen_rating_bonus_and_classic_isolation()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x44556677U);

    auto classic_and_enhanced = [&](u8 uid, u8 level, u8 reg_idx) -> std::pair<i8, i8> {
        engine.world_mut().clear_units();
        Unit *u = engine.units().spawn(40, 20, 40, 20, uid, 1U, reg_idx);
        assert(u != nullptr);
        u->level = level;

        engine.config_mut().enhanced_combat = 0U;
        const i8 classic_r = engine.battle_sim().unit_combat_rating(0);
        engine.config_mut().enhanced_combat = 1U;
        const i8 enhanced_r = engine.battle_sim().unit_combat_rating(0);
        return { classic_r, enhanced_r };
    };

    /* Fighter: Lv1 = +0, Lv4 = +1, Lv9 = +1, Lv10 = +2 */
    {
        auto [c1, e1] = classic_and_enhanced(0U, 1U, 0U);
        assert(e1 == c1);
        auto [c4, e4] = classic_and_enhanced(0U, 4U, 0U);
        assert(e4 == c4 + 1);
        auto [c9, e9] = classic_and_enhanced(0U, 9U, 0U);
        assert(e9 == c9 + 1);
        auto [c10, e10] = classic_and_enhanced(0U, 10U, 0U);
        assert(e10 == c10 + 2);
    }

    /* Thief & Halfling: Lv1 = +1, Lv4 = +1, Lv10 = +2 */
    for (u8 uid : { 3U, 11U }) {
        auto [c1, e1] = classic_and_enhanced(uid, 1U, 0U);
        assert(e1 == c1 + 1);
        auto [c4, e4] = classic_and_enhanced(uid, 4U, 0U);
        assert(e4 == c4 + 1);
        auto [c10, e10] = classic_and_enhanced(uid, 10U, 0U);
        assert(e10 == c10 + 2);
    }

    /* Wave-1 monsters add flat +1 (never +2), non-Wave-1 monsters add +0 */
    {
        auto [cg, eg] = classic_and_enhanced(22U, 1U, 1U);  /* Goblin */
        assert(eg == cg + 1);
        auto [cd, ed] = classic_and_enhanced(4U, 10U, 1U);  /* Red Dragon */
        assert(ed == cd + 1);
        auto [cm, em] = classic_and_enhanced(41U, 36U, 1U); /* Mindark */
        assert(em == cm + 1);
        auto [ck, ek] = classic_and_enhanced(18U, 5U, 1U);  /* Kobold (not Wave 1) */
        assert(ek == ck);
    }

    std::printf("  PASS test_offscreen_rating_bonus_and_classic_isolation\n");
}

} // namespace

int main()
{
    test_ability_defs_and_unlock_tiers();
    test_move_entity_clamped_wall_water_grid();
    test_damage_modifiers_and_instant_kill_bypass();
    test_skeleton_bone_reassemble_final_troop_only();
    test_offscreen_rating_bonus_and_classic_isolation();
    std::printf("PASS\n");
    return 0;
}
