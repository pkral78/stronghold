/*
 * test_abilities.cpp: Tier-1 headless unit tests for Wave-1 AbilityDefs,
 * EngineConfig::enhanced_combat, grid-safe BattleSim::move_entity_clamped(),
 * damage modifiers & instant-kill bypass, Skeleton BoneReassemble, and
 * off-screen unit_combat_rating() parity.
 *
 * Compiled strictly with HOST_CORE_CXXFLAGS (-Iinclude/core -Isrc/plat/fs) + -Isrc/plat/host
 * and linked ONLY against libstronghold_core.a + plat_fs_host.o.
 */
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>

#include "ability_defs.hpp"
#include "ability_system.hpp"
#include "adnd_rules.hpp"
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
        if ((def.flags & ABILITY_FLAG_ON_DEATH) != 0U) {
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

    /* Validate progressive unlock cutoffs: T1 >= 1, T2 >= 2, T3 >= 10, monsters >= 1 */
    Unit u{};
    u.unit_type = 0U; /* Fighter */
    u.level = 1U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 2U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 9U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));
    u.level = 10U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::ShieldCharge));
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::WhirlwindCleave));

    /* Thief has T1 (1), T2 (2), T3 (10) */
    u.unit_type = 3U;
    u.level = 1U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::NimbleEvade));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::SmokeStepBackstab));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 2U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::NimbleEvade));
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::SmokeStepBackstab));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 9U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));
    u.level = 10U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::VenomBlade));

    /* Halfling T1 TumbleDodge (Lv 1) & T2 DazzlingStone (locked at Lv 1, unlocked at Lv 2) */
    u.unit_type = 11U;
    u.level = 1U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::TumbleDodge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::DazzlingStone));
    u.level = 2U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::DazzlingStone));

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

    /* 5. Flying entities (is_flying == 1U) use ent_grid_air, fly over ground walls & water,
     *    respect other airborne units, and support wide monsters via kMaxSearchRadius == 24. */
    b.reset();
    engine.units().block_ent_col(100U); /* ground wall at col 50 only */
    Unit *udrag = engine.units().spawn(40, 20, 40, 20, 4U, 1U, 0U);  /* Red Dragon (half_width=26) */
    Unit *ubat  = engine.units().spawn(40, 20, 40, 20, 16U, 1U, 1U); /* Giant Bat (half_width=5) */
    assert(udrag != nullptr && ubat != nullptr);
    b.entity_count = 2U;

    DisplayEntity &air0 = b.entities[0];
    air0 = DisplayEntity{};
    air0.unit = udrag;
    air0.unit_idx = 0;
    air0.unit_def = &kUnitDefs[4];
    air0.side = 0U;
    air0.is_flying = 1U;
    air0.frame_idx = 4U;
    air0.x = 18;
    air0.y = 6;
    air0.cur_hp = 80U;
    air0.max_hp = 80U;
    air0.proj_frame = 0xFFU;
    air0.target_idx = 0xFFU;

    DisplayEntity &air1 = b.entities[1];
    air1 = DisplayEntity{};
    air1.unit = ubat;
    air1.unit_idx = 1;
    air1.unit_def = &kUnitDefs[16];
    air1.side = 1U;
    air1.is_flying = 1U;
    air1.frame_idx = 4U;
    air1.x = 80;
    air1.y = 6;
    air1.cur_hp = 20U;
    air1.max_hp = 20U;
    air1.proj_frame = 0xFFU;
    air1.target_idx = 0xFFU;

    engine.battle_sim().mark_ent_grid(1U, &air0);
    engine.battle_sim().mark_ent_grid(2U, &air1);

    /* Crosses water (x=40) with can_pass_units = false, stops before airborne air1 (x=80) */
    assert(engine.battle_sim().move_entity_clamped(&air0, 0U, 130, false));
    assert(air0.x > 40 && air0.x < 80);

    /* Crosses ground wall (x=100) and resolves wide-monster overlap near air1 (target x=95, d=17 > 14) */
    assert(engine.battle_sim().move_entity_clamped(&air0, 0U, 95, true));
    assert(air0.x > 95);
    assert(air0.screen_x == static_cast<i16>(air0.x + 12));
    assert(air0.screen_y == static_cast<i16>(view.terrain_y_at(air0.x) + air0.y +
                                               static_cast<i16>(air0.unit_def->fly_y_offset) - 22));
    assert(engine.battle_sim().move_entity_clamped(&air0, 0U, 120, true));
    assert(air0.x == 120);

    /* Ground grid remains completely clear of flying marks while wall col 50 is untouched */
    for (i16 r = 0; r < 10; r++) {
        for (i16 c = 0; c < 105; c++) {
            assert(b.ent_grid_gnd.at(c, r) == ((c == 50) ? 0xFFU : 0U));
        }
    }
    const i16 air0_c1 = static_cast<i16>((air0.x - air0.anim_spec()->half_width) >> 1);
    const i16 air0_c2 = static_cast<i16>((air0.x + air0.anim_spec()->half_width) >> 1);
    for (i16 c = air0_c1; c <= air0_c2; c++) {
        assert(b.ent_grid_air.at(c, 3) == 1U);
        assert(b.ent_grid_air.at(c, 4) == 1U);
        assert(b.ent_grid_air.at(c, 5) == 1U);
    }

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

    /* 3. Orc BerserkRush increases incoming damage by +20% (10 -> 12) and suppresses chip-damage flinch */
    orc->max_hp = 50U;
    orc->cur_hp = 50U;
    orc->state  = 0U;
    orc->action_timer = 0U;
    orc->buff_flags = 0U;
    orc->ability_id = static_cast<u8>(AbilityId::BerserkRush);
    assert(engine.battle_sim().apply_damage(dwarf, orc, 10, false) == 0U);
    assert(orc->cur_hp == 38U);
    assert(orc->state == 0U);
    assert(orc->action_timer == 0U);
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

    /* Find a deterministic seed where 1d10 >= 1, THAC0 check hits, Reassemble procs (<45), and poison save would fail */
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
        const u16 d20      = static_cast<u16>(probe.rand_range(20) + 1U);
        const u16 roll_re  = probe.rand_range(100);
        const u8  save_ok  = probe.spells().saving_throw(&pe, 0);
        /* Scorpion HD 4 -> THAC0 16 vs Skeleton AC 7 needs >= 9 (or nat 20) */
        if (roll_dmg >= 1U && d20 >= 9U && roll_re < 45U && save_ok == 0U) {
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

    auto check_classic_and_enhanced = [&](u8 uid, u8 level, u8 reg_idx) -> std::pair<i8, i8> {
        engine.world_mut().clear_units();
        Unit *u = engine.units().spawn(40, 20, 40, 20, uid, 1U, reg_idx);
        assert(u != nullptr);
        u->level = level;

        i8 expected_classic = static_cast<i8>(static_cast<i8>(u->level) +
                                              BattleSim::get_unit_weapon_bonus(u) +
                                              static_cast<i8>(kUnitDefs[u->unit_type].undead_hd) +
                                              static_cast<i8>(kUnitDefs[u->unit_type].power_bonus) +
                                              9 -
                                              engine.units().calc_ac(u));
        if (expected_classic < 0) {
            expected_classic = 0;
        }
        engine.config_mut().enhanced_combat = 0U;
        const i8 classic_r = engine.battle_sim().unit_combat_rating(0);
        assert(classic_r == expected_classic);
        engine.config_mut().enhanced_combat = 1U;
        const i8 enhanced_r = engine.battle_sim().unit_combat_rating(0);
        assert(enhanced_r == adnd::unit_combat_rating(engine, u));
        return { AbilitySystem::offscreen_rating_bonus(u), enhanced_r };
    };

    /* Fighter: AbilitySystem::offscreen_rating_bonus() Lv1 = +0, Lv4 = +1, Lv9 = +1, Lv10 = +2 */
    {
        auto [b1, e1] = check_classic_and_enhanced(0U, 1U, 0U);
        assert(b1 == 0);
        auto [b4, e4] = check_classic_and_enhanced(0U, 4U, 0U);
        assert(b4 == 1);
        auto [b9, e9] = check_classic_and_enhanced(0U, 9U, 0U);
        assert(b9 == 1);
        auto [b10, e10] = check_classic_and_enhanced(0U, 10U, 0U);
        assert(b10 == 2);
        assert(e1 < e4 && e4 < e9 && e9 < e10);
    }

    /* Thief & Halfling: AbilitySystem::offscreen_rating_bonus() Lv1 = +1, Lv4 = +1, Lv10 = +2 */
    for (u8 uid : { 3U, 11U }) {
        auto [b1, e1] = check_classic_and_enhanced(uid, 1U, 0U);
        assert(b1 == 1);
        auto [b4, e4] = check_classic_and_enhanced(uid, 4U, 0U);
        assert(b4 == 1);
        auto [b10, e10] = check_classic_and_enhanced(uid, 10U, 0U);
        assert(b10 == 2);
        assert(e1 <= e4 && e4 < e10);
    }

    /* Wave-1 & Wave-2 monsters: AbilitySystem::offscreen_rating_bonus() stays flat +1; enhanced uses AD&D rating */
    {
        auto [bg, eg] = check_classic_and_enhanced(22U, 1U, 1U);  /* Goblin */
        assert(bg == 1);
        auto [bd, ed] = check_classic_and_enhanced(4U, 10U, 1U);  /* Red Dragon */
        assert(bd == 1);
        auto [bm, em] = check_classic_and_enhanced(41U, 36U, 1U); /* Mindark */
        assert(bm == 1);
        auto [bk, ek] = check_classic_and_enhanced(18U, 5U, 1U);  /* Kobold (Wave 2) */
        assert(bk == 1);
        assert(eg >= 1 && ek >= 1 && ed > eg && em > eg);
    }

    std::printf("  PASS test_offscreen_rating_bonus_and_classic_isolation\n");
}

DisplayEntity *setup_battle_entity(GameEngine &engine, u8 unit_type, u8 level, u8 side,
                                   i16 x, i16 y, u8 facing, u8 hp, u8 equip_packed = 0U,
                                   u8 is_flying = 0U)
{
    WorldState &world = engine.world_mut();
    BattleScene &b = engine.battle_mut();
    const u8 reg_idx = (side == 0U) ? 0U : 1U;
    Unit *u = engine.units().spawn(40, 20, 40, 20, unit_type, 1U, reg_idx);
    assert(u != nullptr);
    u->level = level;
    u->equip_packed = equip_packed;
    u->max_hp = hp;
    u->cur_hp = hp;

    const u8 idx = b.entity_count++;
    assert(idx < BattleScene::kMaxEntities);
    DisplayEntity &e = b.entities[idx];
    e = DisplayEntity{};
    e.unit = u;
    e.unit_idx = static_cast<i16>(u - world.units.data());
    e.unit_def = &kUnitDefs[unit_type];
    e.side = side;
    e.is_flying = is_flying;
    e.x = x;
    e.y = y;
    e.facing = facing;
    e.cur_hp = hp;
    e.max_hp = hp;
    e.proj_frame = 0xFFU;
    e.target_idx = 0xFFU;
    e.sync_mark = 1U;
    e.screen_x = static_cast<i16>(e.x + 12);
    const i16 terr_y = static_cast<i16>(engine.view().terrain_y_at(BattleSim::clamp_x(e.x)));
    e.screen_y = (e.is_flying == 0U)
                     ? static_cast<i16>(terr_y + e.y + 3)
                     : static_cast<i16>(terr_y + e.y + static_cast<i16>(e.unit_def->fly_y_offset) - 22);
    engine.battle_sim().update_ent_screen(&e);
    engine.battle_sim().mark_ent_grid(static_cast<u8>(idx + 1U), &e);
    return &b.entities[idx];
}

DisplayEntity *find_entity_for_unit(GameEngine &engine, const Unit *u)
{
    BattleScene &b = engine.battle_mut();
    for (u8 i = 0U; i < b.entity_count; i++) {
        if (b.entities[i].unit == u) {
            return &b.entities[i];
        }
    }
    return nullptr;
}

void reset_battle_for_test(GameEngine &engine)
{
    engine.world_mut().clear_units();
    engine.battle_mut().reset();
}

void test_concurrent_buff_debuff_timers()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x55667788U);

    /* 1. Concurrent Braced (18) + Chilled (5) + Sanctuary (20) + Rooted (4): stepping 6 ticks */
    reset_battle_for_test(engine);
    DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 10U, 0U, 60, 6, 0U, 60U);
    dwarf->buff_flags = to_raw(BuffFlag::Braced) | to_raw(BuffFlag::Chilled) |
                        to_raw(BuffFlag::Sanctuary) | to_raw(BuffFlag::Rooted);
    dwarf->brace_timer = 18U;
    dwarf->chill_timer = 5U;
    dwarf->sanctuary_timer = 20U;
    dwarf->root_timer = 4U;

    for (int t = 0; t < 6; t++) {
        engine.abilities().tick_entity_timers(0U);
    }
    assert((dwarf->buff_flags & to_raw(BuffFlag::Chilled)) == 0U);
    assert(dwarf->chill_timer == 0U);
    assert((dwarf->buff_flags & to_raw(BuffFlag::Rooted)) == 0U);
    assert(dwarf->root_timer == 0U);
    assert((dwarf->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
    assert(dwarf->brace_timer == 12U);
    assert((dwarf->buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U);
    assert(dwarf->sanctuary_timer == 14U);

    /* 2. Rooted blocks walking and Chilled throttles movement on odd ticks via step_entities() */
    reset_battle_for_test(engine);
    DisplayEntity *rooted_f = setup_battle_entity(engine, 0U, 1U, 0U, 40, 6, 0U, 40U);
    DisplayEntity *chilled_f = setup_battle_entity(engine, 0U, 1U, 0U, 40, 10, 0U, 40U);
    DisplayEntity *normal_f = setup_battle_entity(engine, 0U, 1U, 0U, 40, 14, 0U, 40U);
    (void)setup_battle_entity(engine, 7U, 1U, 1U, 180, 10, 1U, 40U);

    rooted_f->buff_flags = to_raw(BuffFlag::Rooted);
    rooted_f->root_timer = 10U;
    rooted_f->dx = 1;
    chilled_f->buff_flags = to_raw(BuffFlag::Chilled);
    chilled_f->chill_timer = 10U;
    chilled_f->dx = 1;
    normal_f->dx = 1;

    for (int t = 0; t < 6; t++) {
        engine.battle_sim().step_entities();
    }
    assert(rooted_f->x == 40); /* Rooted never moved */
    assert(chilled_f->x > 40 && chilled_f->x < normal_f->x); /* Chilled moved half as fast */

    /* 3. Poisoned deals 1 dmg every 10 ticks (2 ticks = 2 dmg over 20 ticks) and skips Undead/Construct */
    reset_battle_for_test(engine);
    DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 80, 6, 1U, 30U);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 1U, 100, 6, 1U, 30U);
    DisplayEntity *golem = setup_battle_entity(engine, 25U, 1U, 1U, 120, 6, 1U, 30U);

    for (DisplayEntity *ent : { orc, skel, golem }) {
        ent->buff_flags = to_raw(BuffFlag::Poisoned);
        ent->poison_ticks = 2U;
        ent->poison_subtick = 10U;
    }

    for (int t = 0; t < 20; t++) {
        engine.abilities().tick_entity_timers(0U);
        engine.abilities().tick_entity_timers(1U);
        engine.abilities().tick_entity_timers(2U);
    }
    assert(orc->cur_hp == 28U);
    assert((orc->buff_flags & to_raw(BuffFlag::Poisoned)) == 0U);
    assert(orc->poison_ticks == 0U);
    assert(skel->cur_hp == 30U);
    assert((skel->buff_flags & to_raw(BuffFlag::Poisoned)) == 0U);
    assert(golem->cur_hp == 30U);
    assert((golem->buff_flags & to_raw(BuffFlag::Poisoned)) == 0U);

    std::printf("  PASS test_concurrent_buff_debuff_timers\n");
}

void test_all_17_player_abilities()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x66778899U);

    /* 1. Fighter T2 ShieldCharge: dash + 1.35x dmg + knockback + stun 6 */
    reset_battle_for_test(engine);
    DisplayEntity *ftr = setup_battle_entity(engine, 0U, 4U, 0U, 50, 6, 0U, 50U, 1U);
    DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 82, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(ftr->ability_id == static_cast<u8>(AbilityId::ShieldCharge));
    assert(ftr->ability_cd[0] > 0U);
    bool saw_stun = false;
    bool saw_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (orc->state == 1U && orc->action_timer > 0U) {
            saw_stun = true;
        }
        if (ftr->ability_vfx == static_cast<u8>(AbilityVfxKind::ShieldBashArc)) {
            saw_vfx = true;
        }
    }
    assert(ftr->ability_id == 0U);
    assert(ftr->x > 50);
    assert(orc->cur_hp < 50U);
    assert(orc->x > 82);
    assert(saw_stun);
    assert(saw_vfx);

    /* 2. Fighter T3 WhirlwindCleave: >= 2 enemies within 24 px -> multi-hit up to 3 */
    bool whirlwind_all_hit = false;
    bool saw_whirlwind_vfx = false;
    for (u32 s = 1U; s <= 64U && !whirlwind_all_hit; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x7000U + s);
        ftr = setup_battle_entity(engine, 0U, 10U, 0U, 60, 6, 0U, 60U, 1U);
        DisplayEntity *o1 = setup_battle_entity(engine, 7U, 1U, 1U, 46, 6, 0U, 40U);
        DisplayEntity *o2 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 40U);
        DisplayEntity *o3 = setup_battle_entity(engine, 7U, 1U, 1U, 76, 8, 1U, 40U);
        engine.battle_sim().step_entities();
        assert(ftr->ability_id == static_cast<u8>(AbilityId::WhirlwindCleave));
        bool vfx_this_run = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (ftr->ability_vfx == static_cast<u8>(AbilityVfxKind::WhirlwindArc) &&
                ftr->ability_vfx_count == 3U) {
                vfx_this_run = true;
            }
        }
        if (o1->cur_hp < 40U && o2->cur_hp < 40U && o3->cur_hp < 40U) {
            whirlwind_all_hit = true;
            saw_whirlwind_vfx = vfx_this_run;
        }
    }
    assert(whirlwind_all_hit);
    assert(saw_whirlwind_vfx);
    DisplayEntity *o1 = nullptr;
    DisplayEntity *o2 = nullptr;

    /* 3. Mage T2 FrostNova: enemy <= 24 px -> AoE dmg + Chilled */
    reset_battle_for_test(engine);
    DisplayEntity *mage = setup_battle_entity(engine, 1U, 4U, 0U, 60, 6, 0U, 30U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 76, 6, 1U, 40U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 40, 6, 0U, 40U);
    engine.battle_sim().step_entities();
    assert(mage->ability_id == static_cast<u8>(AbilityId::FrostNova));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(o1->cur_hp < 40U && o2->cur_hp < 40U);
    assert((o1->buff_flags & to_raw(BuffFlag::Chilled)) != 0U);
    assert((o2->buff_flags & to_raw(BuffFlag::Chilled)) != 0U);
    assert(o1->chill_timer > 0U);

    /* 4. Mage T3 ArcaneBlink + ChainLightning fork */
    reset_battle_for_test(engine);
    mage = setup_battle_entity(engine, 1U, 10U, 0U, 90, 6, 0U, 40U);
    mage->cur_hp = 15U; /* < 75% */
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 104, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(mage->ability_id == static_cast<u8>(AbilityId::ArcaneBlink));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(mage->x <= 55);

    reset_battle_for_test(engine);
    mage = setup_battle_entity(engine, 1U, 10U, 0U, 40, 6, 0U, 40U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 100, 6, 1U, 80U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 130, 6, 1U, 80U);
    mage->spell_id = 1U;
    engine.spells().resolve_hit(mage, 1);
    assert(o1->cur_hp < 80U);
    assert(o2->cur_hp < 80U);
    assert(o1->ability_vfx == static_cast<u8>(AbilityVfxKind::ChainFork));
    assert(o1->ability_vfx_count == 1U);
    assert(o1->ability_vfx_x[0] == o2->screen_x && o1->ability_vfx_y[0] == o2->screen_y);

    /* 5. Cleric T2 RadiantSmite (2x vs Undead) */
    reset_battle_for_test(engine);
    DisplayEntity *cleric = setup_battle_entity(engine, 2U, 6U, 0U, 60, 6, 0U, 40U);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 1U, 100, 6, 1U, 80U);
    engine.battle_sim().step_entities();
    assert(cleric->ability_id == static_cast<u8>(AbilityId::RadiantSmite));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(skel->cur_hp < 80U);
    assert(static_cast<u8>(80U - skel->cur_hp) >= 8U); /* 2 * (2d6 + 3) >= 10, min 5 after any save */

    /* 6. Cleric T3 SanctuaryWard */
    reset_battle_for_test(engine);
    cleric = setup_battle_entity(engine, 2U, 10U, 0U, 60, 6, 0U, 40U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 78, 6, 0U, 40U);
    ftr->cur_hp = 12U; /* < 70% */
    cleric->ability_cd[0] = 20U; /* force SanctuaryWard evaluation */
    engine.battle_sim().step_entities();
    assert(cleric->ability_id == static_cast<u8>(AbilityId::SanctuaryWard));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert((cleric->buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U);
    assert((ftr->buff_flags & to_raw(BuffFlag::Sanctuary)) != 0U);
    assert(ftr->sanctuary_timer > 0U);

    /* 7. Thief T1 NimbleEvade (single-target only, 0 dmg + 12 px sidestep) */
    reset_battle_for_test(engine);
    DisplayEntity *thief = setup_battle_entity(engine, 3U, 1U, 0U, 80, 6, 0U, 30U);
    assert(!engine.abilities().try_evade_hit(thief, 0U, true)); /* Never evades AoE */
    bool evaded = false;
    for (u32 s = 1U; s < 100U && !evaded; s++) {
        engine.rng().seed(s);
        thief->ability_cd[0] = 0U;
        thief->ability_id = 0U;
        thief->x = 80;
        engine.battle_mut().clear_grids();
        engine.battle_sim().mark_ent_grid(1U, thief);
        if (engine.abilities().try_evade_hit(thief, 0U, false)) {
            evaded = true;
            assert(thief->x != 80);
            assert(std::abs(thief->x - 80) == 12);
            assert(thief->ability_id == static_cast<u8>(AbilityId::NimbleEvade));
            assert(thief->ability_cd[0] == 18U);
        }
    }
    assert(evaded);

    /* 8. Thief T2 SmokeStepBackstab: teleport behind target + 1.8x crit */
    reset_battle_for_test(engine);
    thief = setup_battle_entity(engine, 3U, 4U, 0U, 50, 6, 0U, 30U, 1U);
    DisplayEntity *emage = setup_battle_entity(engine, 26U, 1U, 1U, 102, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(thief->ability_id == static_cast<u8>(AbilityId::SmokeStepBackstab));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(thief->x > emage->x); /* Appeared behind left-facing enemy mage */
    assert(emage->cur_hp < 40U);

    /* 9. Thief T3 VenomBlade: melee strike + Poisoned */
    reset_battle_for_test(engine);
    thief = setup_battle_entity(engine, 3U, 10U, 0U, 60, 6, 0U, 40U, 1U);
    orc = setup_battle_entity(engine, 7U, 1U, 1U, 72, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(thief->ability_id == static_cast<u8>(AbilityId::VenomBlade));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(orc->cur_hp < 50U);
    assert((orc->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U);
    assert(orc->poison_ticks == 2U);

    /* 10. Archer T2 SplitVolley: 2-target arrows + VFX */
    bool split_both_hit = false;
    bool saw_split_vfx = false;
    for (u32 s = 1U; s <= 64U && !split_both_hit; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x8000U + s);
        DisplayEntity *archer = setup_battle_entity(engine, 5U, 4U, 0U, 30, 6, 0U, 40U, 1U);
        DisplayEntity *s1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 40U);
        DisplayEntity *s2 = setup_battle_entity(engine, 7U, 1U, 1U, 110, 6, 1U, 40U);
        engine.battle_sim().step_entities();
        assert(archer->ability_id == static_cast<u8>(AbilityId::SplitVolley));
        bool vfx_this_run = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (archer->ability_vfx == static_cast<u8>(AbilityVfxKind::MultiArrows) &&
                archer->ability_vfx_count == 2U) {
                vfx_this_run = true;
            }
        }
        if (s1->cur_hp < 40U && s2->cur_hp < 40U) {
            split_both_hit = true;
            saw_split_vfx = vfx_this_run;
        }
    }
    assert(split_both_hit);
    assert(saw_split_vfx);
    DisplayEntity *archer = nullptr;

    /* 10b. Archer T2 SplitVolley: single target (shot 2 skipped once shot 1 sets state=1 flinch;
     *      strict hit-only VFX records only the 1 arrow that actually struck) */
    reset_battle_for_test(engine);
    archer = setup_battle_entity(engine, 5U, 4U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 95, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(archer->ability_id == static_cast<u8>(AbilityId::SplitVolley));
    bool saw_single_split = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (archer->ability_vfx == static_cast<u8>(AbilityVfxKind::MultiArrows) &&
            archer->ability_vfx_count == 1U) {
            saw_single_split = true;
        }
    }
    assert(o1->cur_hp < 40U);
    assert(saw_single_split);

    /* 11. Archer T3 PinningShot: 1.25x dmg + Rooted */
    reset_battle_for_test(engine);
    archer = setup_battle_entity(engine, 5U, 10U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 80, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(archer->ability_id == static_cast<u8>(AbilityId::PinningShot));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(o1->cur_hp < 50U);
    assert((o1->buff_flags & to_raw(BuffFlag::Rooted)) != 0U);
    assert(o1->root_timer > 0U);

    /* 12. Elf T2 AcrobaticVault: leap back 34 px + counter-arrow */
    reset_battle_for_test(engine);
    DisplayEntity *elf = setup_battle_entity(engine, 8U, 4U, 0U, 80, 6, 0U, 30U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 94, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(elf->ability_id == static_cast<u8>(AbilityId::AcrobaticVault));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(elf->x <= 55);
    assert(o1->cur_hp < 40U);

    /* 13. Elf T3 StarfallBarrage: +2 magical hit bypasses UDEF3_REQ_PLUS2_WPN */
    bool starfall_ok = false;
    bool saw_starfall_vfx = false;
    for (u32 s = 1U; s <= 128U && !starfall_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x9000U + s);
        elf = setup_battle_entity(engine, 8U, 10U, 0U, 30, 6, 0U, 40U, 0U); /* equip = 0 (+0) */
        DisplayEntity *phoenix = setup_battle_entity(engine, 37U, 9U, 1U, 100, 6, 1U, 80U, 0U, 1U);
        assert((phoenix->unit_def->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U);
        engine.battle_sim().step_entities();
        assert(elf->ability_id == static_cast<u8>(AbilityId::StarfallBarrage));
        bool vfx_this_run = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (elf->ability_vfx == static_cast<u8>(AbilityVfxKind::StarfallArrows) &&
                elf->ability_vfx_count == 3U) {
                vfx_this_run = true;
            }
        }
        if (phoenix->cur_hp < 80U && vfx_this_run) {
            starfall_ok = true;
            saw_starfall_vfx = true;
        }
    }
    assert(starfall_ok);
    assert(saw_starfall_vfx);

    /* 14. Dwarf T2 ShieldWallBrace */
    reset_battle_for_test(engine);
    DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 60, 6, 0U, 40U);
    dwarf->cur_hp = 15U;
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 40U);
    const Unit *u_dwarf_14 = dwarf->unit;
    engine.battle_sim().step_entities();
    dwarf = find_entity_for_unit(engine, u_dwarf_14);
    assert(dwarf != nullptr && dwarf->ability_id == static_cast<u8>(AbilityId::ShieldWallBrace));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    dwarf = find_entity_for_unit(engine, u_dwarf_14);
    assert(dwarf != nullptr);
    assert((dwarf->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
    assert(dwarf->brace_timer > 0U);

    /* 15. Dwarf T3 HammerShockwave */
    bool shock_ok = false;
    bool saw_shock_stun = false;
    for (u32 s = 1U; s <= 64U && !shock_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x9100U + s);
        dwarf = setup_battle_entity(engine, 10U, 10U, 0U, 60, 6, 0U, 60U, 1U);
        dwarf->ability_cd[0] = 20U;
        o1 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 50U);
        o2 = setup_battle_entity(engine, 7U, 1U, 1U, 88, 6, 1U, 50U);
        engine.battle_sim().step_entities();
        assert(dwarf->ability_id == static_cast<u8>(AbilityId::HammerShockwave));
        bool stun_this_run = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (o1->state == 1U && o2->state == 1U) {
                stun_this_run = true;
            }
        }
        if (o1->cur_hp < 50U && o2->cur_hp < 50U && stun_this_run) {
            shock_ok = true;
            saw_shock_stun = true;
        }
    }
    assert(shock_ok);
    assert(saw_shock_stun);

    /* 16. Halfling T1 TumbleDodge */
    reset_battle_for_test(engine);
    DisplayEntity *half = setup_battle_entity(engine, 11U, 1U, 0U, 80, 6, 0U, 30U);
    assert(!engine.abilities().try_evade_hit(half, 0U, true));
    bool tumbled = false;
    for (u32 s = 1U; s < 100U && !tumbled; s++) {
        engine.rng().seed(s);
        half->ability_cd[0] = 0U;
        half->ability_id = 0U;
        half->x = 80;
        engine.battle_mut().clear_grids();
        engine.battle_sim().mark_ent_grid(1U, half);
        if (engine.abilities().try_evade_hit(half, 0U, false)) {
            tumbled = true;
            assert(std::abs(half->x - 80) == 14);
            assert(half->ability_id == static_cast<u8>(AbilityId::TumbleDodge));
            assert(half->ability_cd[0] == 18U);
        }
    }
    assert(tumbled);

    /* 17. Halfling T2 DazzlingStone (no ricochet at Lv 4) & T3 LuckyRicochet (at Lv 10) */
    bool stone_lv4_ok = false;
    for (u32 s = 1U; s <= 64U && !stone_lv4_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x9180U + s);
        half = setup_battle_entity(engine, 11U, 4U, 0U, 30, 6, 0U, 40U, 1U);
        o1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 50U);
        o2 = setup_battle_entity(engine, 7U, 1U, 1U, 115, 6, 1U, 50U);
        const Unit *u_o1 = o1->unit;
        const Unit *u_o2 = o2->unit;
        engine.battle_sim().step_entities();
        assert(half->ability_id == static_cast<u8>(AbilityId::DazzlingStone));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        o1 = find_entity_for_unit(engine, u_o1);
        o2 = find_entity_for_unit(engine, u_o2);
        assert(o2->cur_hp == 50U); /* No ricochet below Lv 10 */
        if (o1->cur_hp < 50U) {
            stone_lv4_ok = true;
        }
    }
    assert(stone_lv4_ok);

    bool ricochet_ok = false;
    bool saw_ricochet_vfx = false;
    bool saw_stone_stun = false;
    for (u32 s = 1U; s <= 64U && !ricochet_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0x9200U + s);
        half = setup_battle_entity(engine, 11U, 10U, 0U, 30, 6, 0U, 40U, 1U);
        o1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 50U);
        o2 = setup_battle_entity(engine, 7U, 1U, 1U, 115, 6, 1U, 50U);
        engine.battle_sim().step_entities();
        assert(half->ability_id == static_cast<u8>(AbilityId::DazzlingStone));
        bool vfx_this_run = false;
        bool stun_this_run = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (o1->state == 1U) {
                stun_this_run = true;
            }
            if (half->ability_vfx == static_cast<u8>(AbilityVfxKind::RicochetArc) &&
                half->ability_vfx_count == 2U) {
                vfx_this_run = true;
            }
        }
        if (o1->cur_hp < 50U && o2->cur_hp < 50U && stun_this_run && vfx_this_run) {
            ricochet_ok = true;
            saw_ricochet_vfx = true;
            saw_stone_stun = true;
        }
    }
    assert(ricochet_ok);
    assert(saw_stone_stun);
    assert(saw_ricochet_vfx);

    std::printf("  PASS test_all_17_player_abilities\n");
}

void test_all_10_enemy_abilities()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x778899AAU);

    /* 18. Goblin ScamperLeap + pack bonus (+25% dmg when ally Goblin <= 32 px) */
    auto run_goblin_scamper = [&](bool with_pack, u32 seed) -> u8 {
        engine.rng().seed(seed);
        engine.world_mut().regions[1]->abilities[0] = 12U;
        reset_battle_for_test(engine);
        DisplayEntity *g1 = setup_battle_entity(engine, 22U, 1U, 1U, 50, 6, 0U, 20U);
        DisplayEntity *g2 = setup_battle_entity(engine, 22U, 1U, 1U, with_pack ? 38 : 180, 6, 0U, 20U);
        g2->ability_cd[0] = 20U;
        g2->buff_flags = to_raw(BuffFlag::Rooted);
        g2->root_timer = 20U;
        DisplayEntity *f = setup_battle_entity(engine, 0U, 4U, 0U, 84, 6, 1U, 60U);
        f->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(g1->ability_id == static_cast<u8>(AbilityId::ScamperLeap));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        assert(g1->x > 50);
        assert(f->cur_hp < 60U);
        return static_cast<u8>(60U - f->cur_hp);
    };
    u32 goblin_seed = 1U;
    u8 solo_dmg = 0U;
    for (; goblin_seed < 200U; goblin_seed++) {
        solo_dmg = run_goblin_scamper(false, goblin_seed);
        if (solo_dmg >= 4U) {
            break;
        }
    }
    assert(solo_dmg >= 4U);
    const u8 pack_dmg = run_goblin_scamper(true, goblin_seed);
    assert(pack_dmg > solo_dmg);
    engine.world_mut().regions[1]->abilities[0] = 0U;
    DisplayEntity *ftr = nullptr;

    /* 19. Orc BerserkRush */
    bool berserk_ok = false;
    for (u32 s = 1U; s <= 64U && !berserk_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xA000U + s);
        DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 50, 6, 0U, 40U);
        ftr = setup_battle_entity(engine, 0U, 1U, 0U, 88, 6, 1U, 60U);
        const Unit *u_orc = orc->unit;
        const Unit *u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        orc = find_entity_for_unit(engine, u_orc);
        assert(orc != nullptr && orc->ability_id == static_cast<u8>(AbilityId::BerserkRush));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        orc = find_entity_for_unit(engine, u_orc);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(orc != nullptr && ftr != nullptr && orc->x > 50);
        if (ftr->cur_hp < 60U) {
            berserk_ok = true;
        }
    }
    assert(berserk_ok);

    /* 20. Skeleton BoneReassemble 8-tick rise */
    reset_battle_for_test(engine);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 1U, 80, 6, 1U, 10U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 60, 6, 0U, 60U);
    bool reassembled = false;
    for (u32 s = 1U; s < 200U && !reassembled; s++) {
        engine.rng().seed(s);
        skel->unit->count = 1U;
        skel->cur_hp = 5U;
        skel->buff_flags = 0U;
        skel->ability_id = 0U;
        skel->state = 0U;
        if (engine.battle_sim().apply_damage(ftr, skel, 20, false) == 0U &&
            (skel->buff_flags & to_raw(BuffFlag::Reviving)) != 0U) {
            reassembled = true;
        }
    }
    assert(reassembled);
    static constexpr std::array<u8, 8> kExpectedFrames = { 0U, 0U, 1U, 1U, 2U, 2U, 3U, 3U };
    for (int t = 0; t < 7; t++) {
        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap = engine.last_battle_snapshot();
        const i8 skel_snap = (snap.cmds[0].unit_type == 6U) ? 0 : 1;
        assert(snap.cmds[skel_snap].ability_id == static_cast<u8>(AbilityId::BoneReassemble));
        assert(snap.cmds[skel_snap].ability_frame == kExpectedFrames[static_cast<size_t>(t)]);
        assert((skel->buff_flags & to_raw(BuffFlag::Reviving)) != 0U);
    }
    engine.battle_sim().step_entities();
    {
        const BattleFrameSnapshot &snap = engine.last_battle_snapshot();
        const i8 skel_snap = (snap.cmds[0].unit_type == 6U) ? 0 : 1;
        assert(snap.cmds[skel_snap].ability_id == static_cast<u8>(AbilityId::BoneReassemble));
        assert(snap.cmds[skel_snap].ability_frame == kExpectedFrames[7]);
    }
    assert((skel->buff_flags & to_raw(BuffFlag::Reviving)) == 0U);
    assert((skel->buff_flags & to_raw(BuffFlag::Reassembled)) != 0U);
    assert(skel->ability_id == 0U);
    /* Once Reviving completes, Skeleton becomes targetable again */
    i16 rdx = 0, rdy = 0;
    u16 rdist = 0U;
    assert(engine.battle_sim().find_nearest_enemy(ftr, &rdx, &rdy, &rdist) != 0U);

    /* 21. Minotaur BullCharge: ram + 1.6x dmg + knockback 18 + stun 8 */
    bool mino_ok = false;
    for (u32 s = 1U; s <= 64U && !mino_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xA100U + s);
        DisplayEntity *mino = setup_battle_entity(engine, 38U, 6U, 1U, 50, 6, 0U, 60U);
        ftr = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 80U);
        const Unit *u_mino = mino->unit;
        const Unit *u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        mino = find_entity_for_unit(engine, u_mino);
        assert(mino != nullptr && mino->ability_id == static_cast<u8>(AbilityId::BullCharge));
        bool mino_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            ftr = find_entity_for_unit(engine, u_ftr);
            if (ftr->state == 1U && ftr->action_timer > 0U) {
                mino_stun = true;
            }
        }
        mino = find_entity_for_unit(engine, u_mino);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(mino != nullptr && ftr != nullptr && mino->x > 50);
        if (ftr->cur_hp < 80U && ftr->x > 100 && mino_stun) {
            mino_ok = true;
        }
    }
    assert(mino_ok);

    /* 22. Troll BoulderSlam + RegenPulse */
    bool troll_ok = false;
    for (u32 s = 1U; s <= 64U && !troll_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xA200U + s);
        DisplayEntity *troll = setup_battle_entity(engine, 35U, 6U, 1U, 60, 6, 0U, 50U);
        ftr = setup_battle_entity(engine, 0U, 4U, 0U, 76, 6, 1U, 80U);
        const Unit *u_troll = troll->unit;
        const Unit *u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        troll = find_entity_for_unit(engine, u_troll);
        assert(troll != nullptr && troll->ability_id == static_cast<u8>(AbilityId::BoulderSlam));
        bool troll_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            ftr = find_entity_for_unit(engine, u_ftr);
            if (ftr->state == 1U) {
                troll_stun = true;
            }
        }
        ftr = find_entity_for_unit(engine, u_ftr);
        if (ftr->cur_hp < 80U && troll_stun) {
            troll_ok = true;
        }
    }
    assert(troll_ok);
    DisplayEntity *troll = nullptr;

    reset_battle_for_test(engine);
    troll = setup_battle_entity(engine, 35U, 6U, 1U, 60, 6, 0U, 50U);
    troll->cur_hp = 20U;
    troll->ability_cd[0] = 20U;
    bool regen_vfx = false;
    for (u32 s = 1U; s < 500U && !regen_vfx; s++) {
        engine.rng().seed(s);
        troll->cur_hp = 20U;
        troll->ability_vfx = 0U;
        troll->ability_vfx_timer = 0U;
        engine.battle_sim().step_entities();
        if (troll->cur_hp == 23U &&
            engine.last_battle_snapshot().cmds[0].ability_vfx == static_cast<u8>(AbilityVfxKind::RegenPulse)) {
            regen_vfx = true;
        }
    }
    assert(regen_vfx);

    /* 23. Vampire BatSwarmBlink: blink behind target + bite + heal 3 */
    bool vamp_ok = false;
    for (u32 s = 1U; s <= 64U && !vamp_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xA300U + s);
        DisplayEntity *vamp = setup_battle_entity(engine, 40U, 7U, 1U, 150, 6, 1U, 50U);
        vamp->cur_hp = 30U; /* < 80% */
        ftr = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 0U, 80U); /* facing right */
        const Unit *u_vamp = vamp->unit;
        const Unit *u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        vamp = find_entity_for_unit(engine, u_vamp);
        assert(vamp != nullptr && vamp->ability_id == static_cast<u8>(AbilityId::BatSwarmBlink));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        vamp = find_entity_for_unit(engine, u_vamp);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(vamp != nullptr && ftr != nullptr && vamp->x < ftr->x); /* Appeared behind right-facing fighter */
        if (ftr->cur_hp < 80U && vamp->cur_hp >= 32U) {
            vamp_ok = true;
        }
    }
    assert(vamp_ok);

    /* 24. Red Dragon WingGust: >= 2 ground enemies within 60 px -> pushback + 1d6 */
    reset_battle_for_test(engine);
    DisplayEntity *dragon = setup_battle_entity(engine, 4U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
    DisplayEntity *f1 = setup_battle_entity(engine, 0U, 4U, 0U, 95, 6, 1U, 60U);
    DisplayEntity *f2 = setup_battle_entity(engine, 0U, 4U, 0U, 110, 8, 1U, 60U);
    const Unit *u_dragon = dragon->unit;
    const Unit *u_f1 = f1->unit;
    const Unit *u_f2 = f2->unit;
    engine.battle_sim().step_entities();
    dragon = find_entity_for_unit(engine, u_dragon);
    assert(dragon != nullptr && dragon->ability_id == static_cast<u8>(AbilityId::WingGust));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    assert(f1 != nullptr && f2 != nullptr);
    assert(f1->x > 95 && f2->x > 110);
    assert(f1->cur_hp < 60U && f2->cur_hp < 60U);

    /* 25. Red Dragon SwoopInferno: 2d8 fire cone respecting UDEF3_FIRE_IMMUNE */
    reset_battle_for_test(engine);
    dragon = setup_battle_entity(engine, 4U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
    dragon->ability_cd[0] = 20U; /* WingGust on CD */
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 105, 6, 1U, 60U);
    DisplayEntity *fgiant = setup_battle_entity(engine, 36U, 11U, 0U, 118, 6, 1U, 80U);
    assert((fgiant->unit_def->flags3 & UDEF3_FIRE_IMMUNE) != 0U);
    engine.battle_sim().step_entities();
    assert(dragon->ability_id == static_cast<u8>(AbilityId::SwoopInferno));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(f1->cur_hp < 60U);
    assert(fgiant->cur_hp == 80U);

    /* 26. Mindark DarkRiftTeleport: <= 26 px -> blink 56 px away */
    reset_battle_for_test(engine);
    DisplayEntity *mindark = setup_battle_entity(engine, 41U, 36U, 1U, 90, 6, 0U, 150U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 108, 6, 1U, 80U);
    engine.battle_sim().step_entities();
    assert(mindark->ability_id == static_cast<u8>(AbilityId::DarkRiftTeleport));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(mindark->x <= 45);

    /* 27. Mindark VoidNova: <= 44 px -> 3d6 magic + 16 px knockback */
    reset_battle_for_test(engine);
    mindark = setup_battle_entity(engine, 41U, 36U, 1U, 60, 6, 0U, 150U);
    mindark->ability_cd[0] = 20U;
    ftr = setup_battle_entity(engine, 0U, 1U, 0U, 96, 6, 1U, 80U);
    engine.battle_sim().step_entities();
    assert(mindark->ability_id == static_cast<u8>(AbilityId::VoidNova));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(ftr->cur_hp < 80U);
    assert(ftr->x > 96);

    std::printf("  PASS test_all_10_enemy_abilities\n");
}

void test_dnd_immunities_and_classic_rng_parity()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x8899AABB);

    /* 1. Physical abilities respect UDEF2_REQ_MAGIC_WPN / UDEF2_MISSILE_IMMUNE / UDEF3_REQ_PLUS2_WPN */
    reset_battle_for_test(engine);
    DisplayEntity *ftr = setup_battle_entity(engine, 0U, 4U, 0U, 50, 6, 0U, 50U, 0U); /* non-magic */
    DisplayEntity *wight = setup_battle_entity(engine, 30U, 3U, 1U, 80, 6, 1U, 40U); /* UDEF2_REQ_MAGIC_WPN */
    engine.battle_sim().step_entities();
    assert(ftr->ability_id == static_cast<u8>(AbilityId::ShieldCharge));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(wight->cur_hp == 40U);

    reset_battle_for_test(engine);
    DisplayEntity *archer = setup_battle_entity(engine, 5U, 4U, 0U, 30, 6, 0U, 40U, 2U); /* +2 bow */
    DisplayEntity *wgolem = setup_battle_entity(engine, 25U, 2U, 1U, 90, 6, 1U, 40U); /* UDEF2_MISSILE_IMMUNE */
    engine.battle_sim().step_entities();
    assert(archer->ability_id == static_cast<u8>(AbilityId::SplitVolley));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(wgolem->cur_hp == 40U);

    /* 2. Braced immune to stun & knockback */
    bool braced_bull_hit = false;
    for (u32 s = 1U; s <= 64U && !braced_bull_hit; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xA400U + s);
        DisplayEntity *mino = setup_battle_entity(engine, 38U, 6U, 1U, 50, 6, 0U, 60U);
        DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 100, 6, 1U, 80U);
        dwarf->buff_flags = to_raw(BuffFlag::Braced);
        dwarf->brace_timer = 20U;
        const Unit *u_mino = mino->unit;
        const Unit *u_dwarf = dwarf->unit;
        engine.battle_sim().step_entities();
        mino = find_entity_for_unit(engine, u_mino);
        assert(mino != nullptr && mino->ability_id == static_cast<u8>(AbilityId::BullCharge));
        dwarf = find_entity_for_unit(engine, u_dwarf);
        i16 pre_impact_dwarf_x = dwarf->x;
        for (int t = 0; t < 8; t++) {
            mino = find_entity_for_unit(engine, u_mino);
            dwarf = find_entity_for_unit(engine, u_dwarf);
            if (mino->ability_id == static_cast<u8>(AbilityId::BullCharge) &&
                mino->ability_frame == 2U && mino->ability_subtick == 0U) {
                pre_impact_dwarf_x = dwarf->x;
            }
            engine.battle_sim().step_entities();
            dwarf = find_entity_for_unit(engine, u_dwarf);
            assert(dwarf->state == 0U);
            if (t == 3) {
                /* Impact resolved on t == 3 (Call 5); dwarf must not be knocked back (+x) */
                assert(dwarf->x <= pre_impact_dwarf_x);
            }
        }
        dwarf = find_entity_for_unit(engine, u_dwarf);
        if (dwarf->cur_hp < 80U) {
            braced_bull_hit = true;
        }
    }
    assert(braced_bull_hit);

    /* 3. Reviving Skeleton cannot be targeted by attacks, spells, or abilities */
    reset_battle_for_test(engine);
    ftr = setup_battle_entity(engine, 0U, 10U, 0U, 68, 6, 0U, 60U, 2U);
    DisplayEntity *mage = setup_battle_entity(engine, 1U, 10U, 0U, 30, 6, 0U, 40U);
    DisplayEntity *cleric = setup_battle_entity(engine, 2U, 10U, 0U, 50, 6, 0U, 40U);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 1U, 82, 6, 1U, 3U);
    const Unit *u_ftr = ftr->unit;
    const Unit *u_mage = mage->unit;
    const Unit *u_cleric = cleric->unit;
    const Unit *u_skel = skel->unit;
    skel->buff_flags = to_raw(BuffFlag::Reassembled) | to_raw(BuffFlag::Reviving);
    skel->ability_id = static_cast<u8>(AbilityId::BoneReassemble);

    u8 out_id = 0U;
    assert(engine.battle_sim().find_attack_target(mage, &out_id) == 0U);
    assert(engine.battle_sim().find_turn_target(cleric, &out_id) == 0U);
    i16 dx_s = 0, dy_s = 0;
    u16 dist = 0U;
    assert(engine.battle_sim().find_nearest_enemy(ftr, &dx_s, &dy_s, &dist) == 0U);
    assert(engine.spells().is_valid(mage, &kSpells[0], 3) == 0U);

    engine.battle_sim().step_entities();
    ftr = find_entity_for_unit(engine, u_ftr);
    mage = find_entity_for_unit(engine, u_mage);
    cleric = find_entity_for_unit(engine, u_cleric);
    skel = find_entity_for_unit(engine, u_skel);
    assert(ftr != nullptr && mage != nullptr && cleric != nullptr && skel != nullptr);
    assert(ftr->ability_id == 0U);
    assert(cleric->ability_id == 0U);
    assert(mage->ability_id == 0U);
    assert(skel->cur_hp == 3U);

    /* 3b. Cached target_idx re-checks side before impact (charmed ally is never struck) */
    reset_battle_for_test(engine);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 50, 6, 0U, 50U, 1U);
    DisplayEntity *orc_c = setup_battle_entity(engine, 7U, 1U, 1U, 80, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(ftr->ability_id == static_cast<u8>(AbilityId::ShieldCharge));
    assert(ftr->target_idx == 1U);
    orc_c->side = 0U;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(orc_c->cur_hp == 50U);

    /* 4. Classic parity (enhanced_combat == 0U): zero ability triggers, zero RNG calls from AbilitySystem */
    GameEngine eng_a(fs, fatal, events, view);
    GameEngine eng_b(fs, fatal, events, view);
    init_test_engine(eng_a, 0xCAFEBABEU);
    init_test_engine(eng_b, 0xCAFEBABEU);
    eng_a.config_mut().enhanced_combat = 0U;
    eng_b.config_mut().enhanced_combat = 0U;

    auto spawn_mixed = [](GameEngine &eng) {
        reset_battle_for_test(eng);
        (void)setup_battle_entity(eng, 0U, 10U, 0U, 50, 6, 0U, 60U, 1U);
        (void)setup_battle_entity(eng, 1U, 10U, 0U, 30, 6, 0U, 40U, 0U);
        (void)setup_battle_entity(eng, 3U, 10U, 0U, 65, 6, 0U, 40U, 1U);
        (void)setup_battle_entity(eng, 7U, 1U, 1U, 95, 6, 1U, 50U, 0U);
        (void)setup_battle_entity(eng, 38U, 6U, 1U, 120, 6, 1U, 60U, 0U);
        (void)setup_battle_entity(eng, 41U, 36U, 1U, 150, 6, 1U, 100U, 0U);
    };
    spawn_mixed(eng_a);
    spawn_mixed(eng_b);

    /* Directly verify AbilitySystem entrypoints consume 0 RNG when enhanced_combat == 0U */
    for (u8 i = 0U; i < eng_b.battle().entity_count; i++) {
        assert(!eng_b.abilities().try_trigger_ability(i));
        eng_b.abilities().step_active_ability(i);
        assert(!eng_b.abilities().try_evade_hit(&eng_b.battle_mut().entities[i], i, false));
        eng_b.abilities().tick_entity_timers(i);
    }
    eng_b.abilities().on_lightning_bolt_hit(&eng_b.battle_mut().entities[1], &eng_b.battle_mut().entities[3]);
    assert(eng_a.rand_range(10000) == eng_b.rand_range(10000));

    for (int t = 0; t < 20; t++) {
        eng_a.battle_sim().step_entities();
        eng_b.battle_sim().step_entities();
        for (u8 i = 0U; i < eng_a.battle().entity_count; i++) {
            const DisplayEntity &ent = eng_a.battle().entities[i];
            assert(ent.ability_id == 0U);
            assert(ent.buff_flags == 0U);
            assert(ent.ability_vfx == 0U);
        }
    }
    assert(eng_a.rand_range(10000) == eng_b.rand_range(10000));

    std::printf("  PASS test_dnd_immunities_and_classic_rng_parity\n");
}

void test_all_42_units_covered_and_55_defs_valid()
{
    static_assert(static_cast<u8>(AbilityId::Count) == 56U, "Expected 56 AbilityId entries (0..55)");
    static_assert(static_cast<u8>(AbilityVfxKind::Count) == 26U, "Expected 26 AbilityVfxKind entries (0..25)");

    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x10203040U);

    for (u8 uid = 0U; uid < 42U; uid++) {
        assert(kUnitAbilities[uid].count >= 1U);
        assert(kUnitAbilities[uid].count <= 3U);
        for (u8 s = 0U; s < kUnitAbilities[uid].count; s++) {
            const AbilityDef *def = ability_def(kUnitAbilities[uid].slots[s]);
            assert(def != nullptr);
            assert(def->unit_type == uid);
        }
    }

    for (u8 i = 1U; i <= 55U; i++) {
        const AbilityDef &def = kAbilityDefs[i];
        assert(static_cast<u8>(def.id) == i);
        assert(def.unit_type < 42U);
        assert(def.duration_frames == 4U);
        assert(def.impact_frame < 4U);
        assert(def.vfx_kind < static_cast<u8>(AbilityVfxKind::Count));
        if ((def.flags & ABILITY_FLAG_ON_DEATH) != 0U) {
            assert(def.cooldown_ticks == 0U);
        } else {
            assert(def.cooldown_ticks > 0U);
        }
    }

    const std::array<AbilityVfxKind, 8> w2_vfx = {{
        AbilityVfxKind::AcidSplash,
        AbilityVfxKind::SonicRing,
        AbilityVfxKind::TongueWhip,
        AbilityVfxKind::RootTendrils,
        AbilityVfxKind::SoulChillSlash,
        AbilityVfxKind::LightningCone,
        AbilityVfxKind::SolarNova,
        AbilityVfxKind::ShadowLance
    }};
    for (size_t i = 0U; i < w2_vfx.size(); i++) {
        assert(static_cast<u8>(w2_vfx[i]) == static_cast<u8>(18U + i));
    }

    /* Every monster (side == 1) unlocks at level 1 and gains flat +1 offscreen rating bonus */
    for (u8 uid = 0U; uid < 42U; uid++) {
        if (kUnitDefs[uid].side != 1U) {
            continue;
        }
        engine.world_mut().clear_units();
        Unit *u = engine.units().spawn(40, 20, 40, 20, uid, 1U, 1U);
        assert(u != nullptr);
        u->level = 1U;
        assert(AbilitySystem::offscreen_rating_bonus(u) == 1);
        u->level = 15U;
        assert(AbilitySystem::offscreen_rating_bonus(u) == 1);

        i8 expected_classic = static_cast<i8>(static_cast<i8>(u->level) +
                                              BattleSim::get_unit_weapon_bonus(u) +
                                              static_cast<i8>(kUnitDefs[u->unit_type].undead_hd) +
                                              static_cast<i8>(kUnitDefs[u->unit_type].power_bonus) +
                                              9 -
                                              engine.units().calc_ac(u));
        if (expected_classic < 0) {
            expected_classic = 0;
        }
        engine.config_mut().enhanced_combat = 0U;
        const i8 classic_r = engine.battle_sim().unit_combat_rating(0);
        assert(classic_r == expected_classic);
        engine.config_mut().enhanced_combat = 1U;
        const i8 enhanced_r = engine.battle_sim().unit_combat_rating(0);
        assert(enhanced_r == adnd::unit_combat_rating(engine, u));
        assert(enhanced_r >= 1);
    }

    std::printf("  PASS test_all_42_units_covered_and_55_defs_valid\n");
}

void test_wave2_evil_humanoids_28_to_33()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BarrierViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x28330001U);

    /* 28. PikeImpale: Evil Fighter lunge + 1.4x dmg + 10 px knockback (respects Braced) */
    bool pike_ok = false;
    for (u32 s = 1U; s <= 64U && !pike_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xB000U + s);
        DisplayEntity *ef = setup_battle_entity(engine, 9U, 1U, 1U, 50, 6, 0U, 40U);
        DisplayEntity *ftr = setup_battle_entity(engine, 0U, 1U, 0U, 78, 6, 1U, 60U);
        const Unit *u_ef = ef->unit;
        const Unit *u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        ef = find_entity_for_unit(engine, u_ef);
        assert(ef->ability_id == static_cast<u8>(AbilityId::PikeImpale));
        bool saw_pike_vfx = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            ef = find_entity_for_unit(engine, u_ef);
            if (ef->ability_vfx == static_cast<u8>(AbilityVfxKind::ShieldBashArc)) {
                saw_pike_vfx = true;
            }
        }
        ef = find_entity_for_unit(engine, u_ef);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(ef->x > 50);
        if (ftr->cur_hp < 60U && ftr->x > 78 && saw_pike_vfx) {
            pike_ok = true;
        }
    }
    assert(pike_ok);
    DisplayEntity *ef = nullptr;
    DisplayEntity *ftr = nullptr;
    const Unit *u_ef = nullptr;
    const Unit *u_ftr = nullptr;

    reset_battle_for_test(engine);
    ef = setup_battle_entity(engine, 9U, 1U, 1U, 50, 6, 0U, 40U);
    ftr = setup_battle_entity(engine, 0U, 1U, 0U, 78, 6, 1U, 60U);
    u_ef = ef->unit;
    u_ftr = ftr->unit;
    ftr->buff_flags = to_raw(BuffFlag::Braced);
    ftr->brace_timer = 20U;
    engine.battle_sim().step_entities();
    ef = find_entity_for_unit(engine, u_ef);
    assert(ef->ability_id == static_cast<u8>(AbilityId::PikeImpale));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    ftr = find_entity_for_unit(engine, u_ftr);
    assert(ftr->x <= 78);

    /* 29. CaltropToss: Kobold 1d4+1 + Rooted 10, respects MISSILE_IMMUNE */
    bool caltrop_ok = false;
    for (u32 s = 1U; s <= 64U && !caltrop_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xB100U + s);
        DisplayEntity *kob = setup_battle_entity(engine, 18U, 1U, 1U, 40, 6, 0U, 20U);
        ftr = setup_battle_entity(engine, 0U, 1U, 0U, 80, 6, 1U, 50U);
        const Unit *u_kob = kob->unit;
        u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        kob = find_entity_for_unit(engine, u_kob);
        assert(kob->ability_id == static_cast<u8>(AbilityId::CaltropToss));
        bool saw_caltrop_vfx = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            kob = find_entity_for_unit(engine, u_kob);
            if (kob->ability_vfx == static_cast<u8>(AbilityVfxKind::Shockwave)) {
                saw_caltrop_vfx = true;
            }
        }
        ftr = find_entity_for_unit(engine, u_ftr);
        if (ftr->cur_hp < 50U && (ftr->buff_flags & to_raw(BuffFlag::Rooted)) != 0U &&
            ftr->root_timer > 0U && saw_caltrop_vfx) {
            caltrop_ok = true;
        }
    }
    assert(caltrop_ok);
    DisplayEntity *kob = nullptr;
    const Unit *u_kob = nullptr;

    reset_battle_for_test(engine);
    kob = setup_battle_entity(engine, 18U, 1U, 1U, 40, 6, 0U, 20U);
    DisplayEntity *wgolem = setup_battle_entity(engine, 25U, 2U, 0U, 80, 6, 1U, 50U);
    u_kob = kob->unit;
    const Unit *u_wgolem = wgolem->unit;
    engine.battle_sim().step_entities();
    kob = find_entity_for_unit(engine, u_kob);
    assert(kob->ability_id == static_cast<u8>(AbilityId::CaltropToss));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    wgolem = find_entity_for_unit(engine, u_wgolem);
    assert(wgolem->cur_hp == 50U);
    assert((wgolem->buff_flags & to_raw(BuffFlag::Rooted)) == 0U);

    /* 30. PhalanxMarch: Hobgoblin dash + Braced 12 immediately on trigger (F0) + 1.3x strike */
    bool phalanx_ok = false;
    for (u32 s = 1U; s <= 64U && !phalanx_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xB200U + s);
        DisplayEntity *hob = setup_battle_entity(engine, 21U, 1U, 1U, 50, 6, 0U, 40U);
        ftr = setup_battle_entity(engine, 0U, 1U, 0U, 82, 6, 1U, 60U);
        const Unit *u_hob = hob->unit;
        u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        hob = find_entity_for_unit(engine, u_hob);
        assert(hob->ability_id == static_cast<u8>(AbilityId::PhalanxMarch));
        assert((hob->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
        assert(hob->brace_timer == 11U); /* set to 12 on F0 trigger, decremented once at end of tick */
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        hob = find_entity_for_unit(engine, u_hob);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(hob->x > 50);
        if (ftr->cur_hp < 60U) {
            phalanx_ok = true;
        }
    }
    assert(phalanx_ok);

    /* 31. ShadowBolt: Evil Mage 2d6+lvl/2 + Chilled 12 + save_vs_spell_half */
    auto run_shadow_bolt = [&](u8 target_uid, u8 target_lvl, u32 seed) -> u8 {
        engine.rng().seed(seed);
        reset_battle_for_test(engine);
        DisplayEntity *em = setup_battle_entity(engine, 26U, 6U, 1U, 30, 6, 0U, 40U);
        DisplayEntity *tgt = setup_battle_entity(engine, target_uid, target_lvl, 0U, 100, 6, 1U, 60U);
        const Unit *u_em = em->unit;
        const Unit *u_tgt = tgt->unit;
        engine.battle_sim().step_entities();
        em = find_entity_for_unit(engine, u_em);
        assert(em->ability_id == static_cast<u8>(AbilityId::ShadowBolt));
        bool saw_vfx = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            em = find_entity_for_unit(engine, u_em);
            if (em->ability_vfx == static_cast<u8>(AbilityVfxKind::ShadowLance)) {
                saw_vfx = true;
            }
        }
        tgt = find_entity_for_unit(engine, u_tgt);
        assert(saw_vfx);
        assert((tgt->buff_flags & to_raw(BuffFlag::Chilled)) != 0U);
        assert(tgt->chill_timer > 0U);
        return static_cast<u8>(60U - tgt->cur_hp);
    };
    u8 sb_full = 0U, sb_half = 0U;
    for (u32 s = 1U; s < 200U; s++) {
        sb_full = run_shadow_bolt(0U, 1U, s);
        sb_half = run_shadow_bolt(11U, 9U, s); /* Halfling Lv9 save_vs_spell_half */
        if (sb_full >= 3U && sb_half < sb_full) {
            break;
        }
    }
    assert(sb_full >= 3U);
    assert(sb_half < sb_full);

    /* 32. UnholyBlight: Evil Cleric skips Undead/Constructs, hits single living foe + Poisoned */
    reset_battle_for_test(engine);
    DisplayEntity *ec = setup_battle_entity(engine, 28U, 4U, 1U, 40, 6, 0U, 40U);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 0U, 72, 6, 1U, 40U);
    DisplayEntity *golem = setup_battle_entity(engine, 19U, 1U, 0U, 88, 6, 1U, 40U);
    const Unit *u_ec = ec->unit;
    engine.battle_sim().step_entities();
    ec = find_entity_for_unit(engine, u_ec);
    assert(ec->ability_id == 0U); /* Must NOT trigger on Undead/Construct only */

    reset_battle_for_test(engine);
    ec = setup_battle_entity(engine, 28U, 4U, 1U, 40, 6, 0U, 40U);
    skel = setup_battle_entity(engine, 6U, 1U, 0U, 72, 6, 1U, 40U);
    golem = setup_battle_entity(engine, 19U, 1U, 0U, 88, 6, 1U, 40U);
    DisplayEntity *live_f = setup_battle_entity(engine, 0U, 1U, 0U, 96, 8, 1U, 60U);
    u_ec = ec->unit;
    const Unit *u_skel = skel->unit;
    const Unit *u_golem = golem->unit;
    const Unit *u_live_f = live_f->unit;
    engine.battle_sim().step_entities();
    ec = find_entity_for_unit(engine, u_ec);
    assert(ec->ability_id == static_cast<u8>(AbilityId::UnholyBlight));
    bool saw_ub_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        ec = find_entity_for_unit(engine, u_ec);
        if (ec->ability_vfx == static_cast<u8>(AbilityVfxKind::VoidNova)) {
            saw_ub_vfx = true;
        }
    }
    live_f = find_entity_for_unit(engine, u_live_f);
    skel = find_entity_for_unit(engine, u_skel);
    golem = find_entity_for_unit(engine, u_golem);
    assert(live_f->cur_hp < 60U);
    assert((live_f->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U);
    assert(live_f->poison_ticks == 2U);
    assert(skel->cur_hp == 40U);
    assert(golem->cur_hp == 40U);
    assert(saw_ub_vfx);

    /* 33. ShadowAmbush: Evil Thief blinks behind target via move_entity_clamped + crit + Poisoned */
    bool shadow_ok = false;
    for (u32 s = 1U; s <= 64U && !shadow_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xB300U + s);
        DisplayEntity *et = setup_battle_entity(engine, 29U, 1U, 1U, 50, 6, 0U, 40U, 1U);
        ftr = setup_battle_entity(engine, 0U, 4U, 0U, 96, 6, 1U, 60U); /* facing left -> behind is x > 96 */
        const Unit *u_et = et->unit;
        u_ftr = ftr->unit;
        engine.battle_sim().step_entities();
        et = find_entity_for_unit(engine, u_et);
        assert(et->ability_id == static_cast<u8>(AbilityId::ShadowAmbush));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        et = find_entity_for_unit(engine, u_et);
        ftr = find_entity_for_unit(engine, u_ftr);
        assert(et->x > ftr->x);
        if (ftr->cur_hp < 60U && (ftr->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U) {
            shadow_ok = true;
        }
    }
    assert(shadow_ok);
    DisplayEntity *et = nullptr;
    const Unit *u_et = nullptr;

    /* Wall 0xFFU blocks ShadowAmbush from crossing castle wall */
    reset_battle_for_test(engine);
    et = setup_battle_entity(engine, 29U, 1U, 1U, 40, 6, 0U, 40U, 1U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 90, 6, 1U, 60U);
    u_et = et->unit;
    u_ftr = ftr->unit;
    engine.units().block_ent_col(70U); /* wall at x = 70 (col 35) */
    engine.battle_sim().step_entities();
    et = find_entity_for_unit(engine, u_et);
    assert(et->ability_id == static_cast<u8>(AbilityId::ShadowAmbush));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    et = find_entity_for_unit(engine, u_et);
    ftr = find_entity_for_unit(engine, u_ftr);
    assert(et->x < 70);
    assert(ftr->cur_hp == 60U);

    std::printf("  PASS test_wave2_evil_humanoids_28_to_33\n");
}

void test_wave2_beasts_flyers_34_to_43()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BarrierViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x34430002U);

    /* 34. TentacleLash: suppresses classic PARALYZE_TOUCH early-return, deals HP dmg + Chilled + stun to <= 2 foes */
    bool lash_ok = false;
    for (u32 s = 1U; s <= 64U && !lash_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC000U + s);
        DisplayEntity *crawler = setup_battle_entity(engine, 12U, 3U, 1U, 60, 6, 0U, 40U);
        DisplayEntity *f1 = setup_battle_entity(engine, 0U, 1U, 0U, 76, 6, 1U, 50U);
        DisplayEntity *f2 = setup_battle_entity(engine, 0U, 1U, 0U, 82, 8, 1U, 50U);
        const Unit *u_cr = crawler->unit;
        const Unit *u_f1 = f1->unit;
        const Unit *u_f2 = f2->unit;
        engine.battle_sim().step_entities();
        crawler = find_entity_for_unit(engine, u_cr);
        assert(crawler->ability_id == static_cast<u8>(AbilityId::TentacleLash));
        bool saw_stun_34 = false;
        bool saw_vfx_34 = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            crawler = find_entity_for_unit(engine, u_cr);
            f1 = find_entity_for_unit(engine, u_f1);
            f2 = find_entity_for_unit(engine, u_f2);
            if (f1->state == 1U && f2->state == 1U) {
                saw_stun_34 = true;
            }
            if (crawler->ability_vfx == static_cast<u8>(AbilityVfxKind::AcidSplash)) {
                saw_vfx_34 = true;
            }
        }
        assert((f1->status_flags & to_raw(EntStatus::Paralyzed)) == 0U);
        assert((f2->status_flags & to_raw(EntStatus::Paralyzed)) == 0U);
        if (f1->cur_hp < 50U && f2->cur_hp < 50U &&
            (f1->buff_flags & to_raw(BuffFlag::Chilled)) != 0U &&
            (f2->buff_flags & to_raw(BuffFlag::Chilled)) != 0U &&
            saw_stun_34 && saw_vfx_34) {
            lash_ok = true;
        }
    }
    assert(lash_ok);
    DisplayEntity *crawler = nullptr;
    DisplayEntity *f1 = nullptr;
    DisplayEntity *f2 = nullptr;
    const Unit *u_cr = nullptr;
    const Unit *u_f1 = nullptr;
    const Unit *u_f2 = nullptr;

    /* TentacleLash respects Braced (skips stun, still deals HP dmg & Chilled) */
    bool lash_braced_ok = false;
    for (u32 s = 1U; s <= 64U && !lash_braced_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC080U + s);
        crawler = setup_battle_entity(engine, 12U, 3U, 1U, 60, 6, 0U, 40U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 76, 6, 1U, 50U);
        u_cr = crawler->unit;
        u_f1 = f1->unit;
        f1->buff_flags = to_raw(BuffFlag::Braced);
        f1->brace_timer = 20U;
        engine.battle_sim().step_entities();
        crawler = find_entity_for_unit(engine, u_cr);
        assert(crawler->ability_id == static_cast<u8>(AbilityId::TentacleLash));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            assert(f1->state == 0U);
        }
        if (f1->cur_hp < 50U && (f1->buff_flags & to_raw(BuffFlag::Chilled)) != 0U) {
            lash_braced_ok = true;
        }
    }
    assert(lash_braced_ok);

    /* 35. AcidSpit: Giant Ant 2d4+2 (save_vs_breath halves) + Poisoned */
    auto run_acid_spit = [&](u8 tgt_uid, u8 tgt_lvl, u32 seed) -> u8 {
        engine.rng().seed(seed);
        reset_battle_for_test(engine);
        DisplayEntity *ant = setup_battle_entity(engine, 13U, 4U, 1U, 40, 6, 0U, 40U);
        DisplayEntity *tgt = setup_battle_entity(engine, tgt_uid, tgt_lvl, 0U, 85, 6, 1U, 50U);
        const Unit *u_ant = ant->unit;
        const Unit *u_tgt = tgt->unit;
        engine.battle_sim().step_entities();
        ant = find_entity_for_unit(engine, u_ant);
        assert(ant->ability_id == static_cast<u8>(AbilityId::AcidSpit));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        tgt = find_entity_for_unit(engine, u_tgt);
        assert((tgt->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U);
        return static_cast<u8>(50U - tgt->cur_hp);
    };
    u8 acid_full = 0U, acid_half = 0U;
    for (u32 s = 1U; s < 200U; s++) {
        acid_full = run_acid_spit(0U, 1U, s);
        acid_half = run_acid_spit(8U, 14U, s); /* Elf Lv14 save_vs_breath */
        if (acid_full >= 2U && acid_half < acid_full) {
            break;
        }
    }
    assert(acid_full >= 2U);
    assert(acid_half < acid_full);

    /* 36. SirenScreech: Harpy 1d3 to <= 2 foes, skips stun on MIND_IMMUNE and Braced */
    reset_battle_for_test(engine);
    DisplayEntity *harpy = setup_battle_entity(engine, 14U, 3U, 1U, 60, 6, 0U, 40U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 80, 6, 1U, 40U);
    f1->ability_id = static_cast<u8>(AbilityId::NimbleEvade); /* suppress normal hit flinch to isolate stun */
    f1->ability_cd[0] = 20U;
    DisplayEntity *wg_mind = setup_battle_entity(engine, 25U, 2U, 0U, 92, 6, 1U, 40U); /* UDEF3_MIND_IMMUNE */
    wg_mind->ability_id = static_cast<u8>(AbilityId::NimbleEvade);
    wg_mind->ability_cd[0] = 20U;
    const Unit *u_harpy = harpy->unit;
    u_f1 = f1->unit;
    const Unit *u_wgm = wg_mind->unit;
    engine.battle_sim().step_entities();
    harpy = find_entity_for_unit(engine, u_harpy);
    assert(harpy->ability_id == static_cast<u8>(AbilityId::SirenScreech));
    bool saw_harpy_stun = false;
    bool saw_sonic_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        harpy = find_entity_for_unit(engine, u_harpy);
        f1 = find_entity_for_unit(engine, u_f1);
        wg_mind = find_entity_for_unit(engine, u_wgm);
        if (f1->state == 1U) {
            saw_harpy_stun = true;
        }
        assert(wg_mind->state == 0U);
        if (harpy->ability_vfx == static_cast<u8>(AbilityVfxKind::SonicRing)) {
            saw_sonic_vfx = true;
        }
    }
    assert(f1->cur_hp < 40U && wg_mind->cur_hp < 40U);
    assert(saw_harpy_stun && saw_sonic_vfx);

    /* SirenScreech also respects Braced (no stun) */
    reset_battle_for_test(engine);
    harpy = setup_battle_entity(engine, 14U, 3U, 1U, 60, 6, 0U, 40U, 0U, 1U);
    DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 46, 6, 0U, 40U);
    dwarf->buff_flags = to_raw(BuffFlag::Braced);
    dwarf->brace_timer = 20U;
    u_harpy = harpy->unit;
    const Unit *u_dwarf = dwarf->unit;
    engine.battle_sim().step_entities();
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        dwarf = find_entity_for_unit(engine, u_dwarf);
        assert(dwarf->state == 0U);
    }
    assert(dwarf->cur_hp < 40U);

    /* 37. PackPounce: Dire Wolf dash + pack +25% + Rooted 8 */
    auto run_wolf_pounce = [&](bool with_pack, u32 seed) -> u8 {
        engine.rng().seed(seed);
        reset_battle_for_test(engine);
        DisplayEntity *w1 = setup_battle_entity(engine, 15U, 4U, 1U, 50, 6, 0U, 50U);
        DisplayEntity *w2 = setup_battle_entity(engine, 15U, 4U, 1U, with_pack ? 46 : 180, 10, 0U, 50U);
        w2->ability_cd[0] = 20U;
        w2->buff_flags = to_raw(BuffFlag::Rooted);
        w2->root_timer = 20U;
        DisplayEntity *tgt = setup_battle_entity(engine, 0U, 1U, 0U, 86, 6, 1U, 80U);
        tgt->ability_cd[0] = 20U;
        const Unit *u_w1 = w1->unit;
        const Unit *u_tgt = tgt->unit;
        engine.battle_sim().step_entities();
        w1 = find_entity_for_unit(engine, u_w1);
        assert(w1->ability_id == static_cast<u8>(AbilityId::PackPounce));
        bool saw_rooted = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            tgt = find_entity_for_unit(engine, u_tgt);
            if ((tgt->buff_flags & to_raw(BuffFlag::Rooted)) != 0U && tgt->root_timer > 0U) {
                saw_rooted = true;
            }
        }
        w1 = find_entity_for_unit(engine, u_w1);
        tgt = find_entity_for_unit(engine, u_tgt);
        assert(w1->x > 50);
        if (!saw_rooted) {
            assert(!with_pack);
            return 0U;
        }
        return static_cast<u8>(80U - tgt->cur_hp);
    };
    u32 wolf_seed = 1U;
    u8 wolf_solo = 0U;
    for (; wolf_seed < 200U; wolf_seed++) {
        wolf_solo = run_wolf_pounce(false, wolf_seed);
        if (wolf_solo >= 5U) {
            break;
        }
    }
    assert(wolf_solo >= 5U);
    const u8 wolf_pack = run_wolf_pounce(true, wolf_seed);
    assert(wolf_pack > wolf_solo);

    /* 38. SonicDive: Giant Bat air-dash on ent_grid_air + self-heal 1 HP */
    bool bat_ok = false;
    for (u32 s = 1U; s <= 64U && !bat_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC100U + s);
        DisplayEntity *bat = setup_battle_entity(engine, 16U, 1U, 1U, 40, 6, 0U, 20U, 0U, 1U);
        bat->cur_hp = 10U;
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 86, 6, 1U, 50U);
        const Unit *u_bat = bat->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        bat = find_entity_for_unit(engine, u_bat);
        assert(bat->ability_id == static_cast<u8>(AbilityId::SonicDive));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        bat = find_entity_for_unit(engine, u_bat);
        f1 = find_entity_for_unit(engine, u_f1);
        assert(bat->x > 40);
        assert(engine.battle().ent_grid_gnd.at(static_cast<i16>(bat->x >> 1), static_cast<i16>(bat->y >> 1)) != 1U);
        assert(engine.battle().ent_grid_air.at(static_cast<i16>(bat->x >> 1), static_cast<i16>(bat->y >> 1)) != 0U);
        if (f1->cur_hp < 50U && bat->cur_hp == 11U) {
            bat_ok = true;
        }
    }
    assert(bat_ok);

    /* 39. TongueSnatch: Giant Toad pulls ground target 16 px closer, blocked by Braced and wall */
    bool toad_ok = false;
    for (u32 s = 1U; s <= 64U && !toad_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC200U + s);
        DisplayEntity *toad = setup_battle_entity(engine, 20U, 2U, 1U, 50, 6, 0U, 40U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 96, 6, 1U, 60U);
        const Unit *u_toad = toad->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        toad = find_entity_for_unit(engine, u_toad);
        assert(toad->ability_id == static_cast<u8>(AbilityId::TongueSnatch));
        bool saw_tongue_vfx = false;
        bool saw_toad_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            toad = find_entity_for_unit(engine, u_toad);
            f1 = find_entity_for_unit(engine, u_f1);
            if (toad->ability_vfx == static_cast<u8>(AbilityVfxKind::TongueWhip)) {
                saw_tongue_vfx = true;
            }
            if (f1->state == 1U) {
                saw_toad_stun = true;
            }
        }
        if (f1->cur_hp < 60U && f1->x <= 82 && saw_tongue_vfx && saw_toad_stun) {
            toad_ok = true;
        }
    }
    assert(toad_ok);
    DisplayEntity *toad = nullptr;
    const Unit *u_toad = nullptr;

    bool toad_braced_ok = false;
    for (u32 s = 1U; s <= 64U && !toad_braced_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC280U + s);
        toad = setup_battle_entity(engine, 20U, 2U, 1U, 50, 6, 0U, 40U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 96, 6, 1U, 60U);
        u_toad = toad->unit;
        u_f1 = f1->unit;
        f1->buff_flags = to_raw(BuffFlag::Braced);
        f1->brace_timer = 20U;
        engine.battle_sim().step_entities();
        toad = find_entity_for_unit(engine, u_toad);
        f1 = find_entity_for_unit(engine, u_f1);
        assert(toad->ability_id == static_cast<u8>(AbilityId::TongueSnatch));
        i16 pre_impact_f1_x = f1->x;
        for (int t = 0; t < 8; t++) {
            toad = find_entity_for_unit(engine, u_toad);
            f1 = find_entity_for_unit(engine, u_f1);
            if (toad->ability_id == static_cast<u8>(AbilityId::TongueSnatch) &&
                toad->ability_frame == 2U && toad->ability_subtick == 0U) {
                pre_impact_f1_x = f1->x;
            }
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            assert(f1->state == 0U);
            if (t == 3) {
                assert(f1->x >= pre_impact_f1_x - 1);
            }
        }
        if (f1->cur_hp < 60U) {
            toad_braced_ok = true;
        }
    }
    assert(toad_braced_ok);

    reset_battle_for_test(engine);
    toad = setup_battle_entity(engine, 20U, 2U, 1U, 40, 6, 0U, 40U);
    f1 = setup_battle_entity(engine, 0U, 1U, 0U, 88, 6, 1U, 60U);
    u_toad = toad->unit;
    u_f1 = f1->unit;
    engine.units().block_ent_col(70U); /* wall at x = 70 */
    engine.battle_sim().step_entities();
    toad = find_entity_for_unit(engine, u_toad);
    assert(toad->ability_id == static_cast<u8>(AbilityId::TongueSnatch));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    assert(f1->x > 70); /* Wall blocks pull from crossing x = 70 */

    /* 40. VenomVolley: Manscorpion 2-target poisoned fan + MISSILE_IMMUNE */
    bool vvolley_ok = false;
    for (u32 s = 1U; s <= 64U && !vvolley_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC300U + s);
        DisplayEntity *mcorp = setup_battle_entity(engine, 23U, 8U, 1U, 30, 6, 0U, 80U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 86, 6, 1U, 60U);
        f2 = setup_battle_entity(engine, 0U, 1U, 0U, 108, 6, 1U, 60U);
        const Unit *u_mcorp = mcorp->unit;
        u_f1 = f1->unit;
        u_f2 = f2->unit;
        engine.battle_sim().step_entities();
        mcorp = find_entity_for_unit(engine, u_mcorp);
        assert(mcorp->ability_id == static_cast<u8>(AbilityId::VenomVolley));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        f1 = find_entity_for_unit(engine, u_f1);
        f2 = find_entity_for_unit(engine, u_f2);
        if (f1->cur_hp < 60U && f2->cur_hp < 60U &&
            (f1->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U &&
            (f2->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U) {
            vvolley_ok = true;
        }
    }
    assert(vvolley_ok);
    DisplayEntity *mcorp = nullptr;
    const Unit *u_mcorp = nullptr;

    reset_battle_for_test(engine);
    mcorp = setup_battle_entity(engine, 23U, 8U, 1U, 30, 6, 0U, 80U);
    DisplayEntity *wg = setup_battle_entity(engine, 25U, 2U, 0U, 86, 6, 1U, 60U);
    u_mcorp = mcorp->unit;
    const Unit *u_wg = wg->unit;
    engine.battle_sim().step_entities();
    mcorp = find_entity_for_unit(engine, u_mcorp);
    assert(mcorp->ability_id == static_cast<u8>(AbilityId::VenomVolley));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    wg = find_entity_for_unit(engine, u_wg);
    assert(wg->cur_hp == 60U);

    /* 41. StingerImpale: Giant Scorpion 1.5x + Poisoned + stun */
    bool stinger_ok = false;
    for (u32 s = 1U; s <= 64U && !stinger_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC400U + s);
        DisplayEntity *gscorp = setup_battle_entity(engine, 24U, 4U, 1U, 60, 6, 0U, 60U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 78, 6, 1U, 60U);
        const Unit *u_gscorp = gscorp->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        gscorp = find_entity_for_unit(engine, u_gscorp);
        assert(gscorp->ability_id == static_cast<u8>(AbilityId::StingerImpale));
        bool saw_scorp_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            if (f1->state == 1U) {
                saw_scorp_stun = true;
            }
        }
        if (f1->cur_hp < 60U && (f1->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U && saw_scorp_stun) {
            stinger_ok = true;
        }
    }
    assert(stinger_ok);

    /* 42. TalonDive: Griffon air-dash + 1.55x + 14 px knockback + stun 6 */
    bool talon_ok = false;
    for (u32 s = 1U; s <= 64U && !talon_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xC500U + s);
        DisplayEntity *griff = setup_battle_entity(engine, 33U, 7U, 1U, 40, 6, 0U, 80U, 0U, 1U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 102, 6, 1U, 60U);
        const Unit *u_griff = griff->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        griff = find_entity_for_unit(engine, u_griff);
        assert(griff->ability_id == static_cast<u8>(AbilityId::TalonDive));
        bool saw_griff_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            if (f1->state == 1U) {
                saw_griff_stun = true;
            }
        }
        griff = find_entity_for_unit(engine, u_griff);
        assert(griff->x > 40);
        if (f1->cur_hp < 60U && f1->x > 102 && saw_griff_stun) {
            talon_ok = true;
        }
    }
    assert(talon_ok);

    /* 43. FeatherFlurry: Cockatrice air-dash, suppresses classic PETRIFY_TOUCH early-return,
     *     deals HP dmg + Chilled, 20% petrify on ground foes blocked by Mirror/CONSTRUCT/BURROWER/air. */
    auto run_feather_flurry = [&](u32 s, u8 tgt_uid, bool mirror, u8 fly,
                                  bool &out_hit, bool &out_chilled, bool &out_stoned, bool &out_self_stoned) {
        engine.rng().seed(s);
        reset_battle_for_test(engine);
        DisplayEntity *cock = setup_battle_entity(engine, 39U, 5U, 1U, 50, 6, 0U, 60U, 1U, 1U);
        DisplayEntity *tgt = setup_battle_entity(engine, tgt_uid, 5U, 0U, 92, 6, 1U, 60U, 0U, fly);
        tgt->ability_cd[0] = 20U;
        DisplayEntity *keep_alive = setup_battle_entity(engine, 0U, 1U, 0U, 190, 14, 1U, 60U);
        keep_alive->buff_flags = to_raw(BuffFlag::Rooted);
        keep_alive->root_timer = 20U;
        const Unit *u_cock = cock->unit;
        const Unit *u_tgt = tgt->unit;
        if (mirror) {
            tgt->unit->status_flags |= to_raw(UnitStatus::Mirror);
        }
        engine.battle_sim().step_entities();
        cock = find_entity_for_unit(engine, u_cock);
        assert(cock->ability_id == static_cast<u8>(AbilityId::FeatherFlurry));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        cock = find_entity_for_unit(engine, u_cock);
        tgt = find_entity_for_unit(engine, u_tgt);
        assert(cock->x > 50);
        out_hit         = (tgt->cur_hp < 60U);
        out_chilled     = (tgt->buff_flags & to_raw(BuffFlag::Chilled)) != 0U;
        out_stoned      = (tgt->status_flags & to_raw(EntStatus::Stoned)) != 0U;
        out_self_stoned = (cock->status_flags & to_raw(EntStatus::Stoned)) != 0U;
    };

    u32 stone_seed = 0U;
    for (u32 s = 1U; s < 500U && stone_seed == 0U; s++) {
        bool h = false, ch = false, st = false, ss = false;
        run_feather_flurry(s, 0U, false, 0U, h, ch, st, ss);
        if (!h || !ch || !st) {
            continue;
        }
        bool all_imm_hit = true;
        for (const auto &[uid, mir, fly] : std::array<std::tuple<u8, bool, u8>, 4>{{
                 { 0U, true, 0U }, { 19U, false, 0U }, { 32U, false, 0U }, { 16U, false, 1U } }}) {
            run_feather_flurry(s, uid, mir, fly, h, ch, st, ss);
            if (!h || !ch) {
                all_imm_hit = false;
                break;
            }
            assert(!st && !ss);
        }
        if (all_imm_hit) {
            stone_seed = s;
        }
    }
    assert(stone_seed != 0U);

    std::printf("  PASS test_wave2_beasts_flyers_34_to_43\n");
}

void test_wave2_high_tier_44_to_55()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    BarrierViewQuery view;
    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0x44550003U);

    /* 44. SporeBurst: Blast Spore AoE Poisoned without self-destructing */
    reset_battle_for_test(engine);
    DisplayEntity *spore = setup_battle_entity(engine, 17U, 1U, 1U, 60, 6, 0U, 10U);
    DisplayEntity *f1 = setup_battle_entity(engine, 0U, 1U, 0U, 80, 6, 1U, 50U);
    DisplayEntity *f2 = setup_battle_entity(engine, 0U, 1U, 0U, 42, 6, 0U, 50U);
    const Unit *u_spore = spore->unit;
    const Unit *u_f1 = f1->unit;
    const Unit *u_f2 = f2->unit;
    engine.battle_sim().step_entities();
    spore = find_entity_for_unit(engine, u_spore);
    assert(spore->ability_id == static_cast<u8>(AbilityId::SporeBurst));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    spore = find_entity_for_unit(engine, u_spore);
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    assert(spore->state == 0U);
    assert(spore->cur_hp == 10U);
    assert(f1->cur_hp < 50U && f2->cur_hp < 50U);
    assert((f1->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U);
    assert((f2->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U);

    /* 45. ObsidianJuggernaut: Braced 20 + 1.45x + 12 px knockback */
    bool obs_ok = false;
    for (u32 s = 1U; s <= 64U && !obs_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD000U + s);
        DisplayEntity *statue = setup_battle_entity(engine, 19U, 6U, 1U, 60, 6, 0U, 80U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 82, 6, 1U, 60U);
        const Unit *u_statue = statue->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        statue = find_entity_for_unit(engine, u_statue);
        assert(statue->ability_id == static_cast<u8>(AbilityId::ObsidianJuggernaut));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        statue = find_entity_for_unit(engine, u_statue);
        f1 = find_entity_for_unit(engine, u_f1);
        assert((statue->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
        assert(statue->brace_timer > 0U);
        if (f1->cur_hp < 60U && f1->x > 82) {
            obs_ok = true;
        }
    }
    assert(obs_ok);

    /* 46. RootSnare: Wood Golem up to 2 foes Rooted 14 */
    bool root_ok = false;
    for (u32 s = 1U; s <= 64U && !root_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD100U + s);
        DisplayEntity *wg = setup_battle_entity(engine, 25U, 2U, 1U, 50, 6, 0U, 60U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 78, 6, 1U, 60U);
        f2 = setup_battle_entity(engine, 0U, 1U, 0U, 88, 6, 1U, 60U);
        const Unit *u_wg = wg->unit;
        u_f1 = f1->unit;
        u_f2 = f2->unit;
        engine.battle_sim().step_entities();
        wg = find_entity_for_unit(engine, u_wg);
        assert(wg->ability_id == static_cast<u8>(AbilityId::RootSnare));
        bool saw_root_vfx = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            wg = find_entity_for_unit(engine, u_wg);
            if (wg->ability_vfx == static_cast<u8>(AbilityVfxKind::RootTendrils)) {
                saw_root_vfx = true;
            }
        }
        f1 = find_entity_for_unit(engine, u_f1);
        f2 = find_entity_for_unit(engine, u_f2);
        if (f1->cur_hp < 60U && f2->cur_hp < 60U &&
            (f1->buff_flags & to_raw(BuffFlag::Rooted)) != 0U &&
            (f2->buff_flags & to_raw(BuffFlag::Rooted)) != 0U &&
            saw_root_vfx) {
            root_ok = true;
        }
    }
    assert(root_ok);

    /* 47. SerpentVolley: Medusa 2 poisoned snake-arrows */
    bool svolley_ok = false;
    for (u32 s = 1U; s <= 64U && !svolley_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD200U + s);
        DisplayEntity *med = setup_battle_entity(engine, 27U, 4U, 1U, 30, 6, 0U, 60U);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 80, 6, 1U, 60U);
        f2 = setup_battle_entity(engine, 0U, 1U, 0U, 100, 6, 1U, 60U);
        const Unit *u_med = med->unit;
        u_f1 = f1->unit;
        u_f2 = f2->unit;
        engine.battle_sim().step_entities();
        med = find_entity_for_unit(engine, u_med);
        assert(med->ability_id == static_cast<u8>(AbilityId::SerpentVolley));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
        }
        f1 = find_entity_for_unit(engine, u_f1);
        f2 = find_entity_for_unit(engine, u_f2);
        if (f1->cur_hp < 60U && f2->cur_hp < 60U &&
            (f1->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U &&
            (f2->buff_flags & to_raw(BuffFlag::Poisoned)) != 0U) {
            svolley_ok = true;
        }
    }
    assert(svolley_ok);

    /* 48. SoulChill: Wight Chilled 18 + heal 3 HP */
    bool chill_ok = false;
    for (u32 s = 1U; s <= 64U && !chill_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD300U + s);
        DisplayEntity *wight = setup_battle_entity(engine, 30U, 3U, 1U, 40, 6, 0U, 20U);
        wight->cur_hp = 10U;
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 78, 6, 1U, 50U);
        const Unit *u_wight = wight->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        wight = find_entity_for_unit(engine, u_wight);
        assert(wight->ability_id == static_cast<u8>(AbilityId::SoulChill));
        bool saw_chill_vfx = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            wight = find_entity_for_unit(engine, u_wight);
            if (wight->ability_vfx == static_cast<u8>(AbilityVfxKind::SoulChillSlash)) {
                saw_chill_vfx = true;
            }
        }
        f1 = find_entity_for_unit(engine, u_f1);
        assert(wight->x > 40);
        if (wight->cur_hp == 12U && f1->cur_hp < 50U &&
            (f1->buff_flags & to_raw(BuffFlag::Chilled)) != 0U &&
            f1->chill_timer > 0U && saw_chill_vfx) {
            chill_ok = true;
        }
    }
    assert(chill_ok);

    /* 49. StormBuffet: Blue Dragon pushback + 1d8 shock respecting Braced & LIGHTNING_BREATH half */
    reset_battle_for_test(engine);
    DisplayEntity *bd = setup_battle_entity(engine, 31U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 95, 6, 1U, 60U);
    f2 = setup_battle_entity(engine, 0U, 4U, 0U, 105, 8, 1U, 60U);
    UnitDef lit_ground_def = kUnitDefs[0];
    lit_ground_def.flags3 |= UDEF3_LIGHTNING_BREATH;
    bd->ability_cd[0] = 0U;
    const Unit *u_bd = bd->unit;
    u_f1 = f1->unit;
    u_f2 = f2->unit;
    engine.battle_sim().step_entities();
    bd = find_entity_for_unit(engine, u_bd);
    assert(bd->ability_id == static_cast<u8>(AbilityId::StormBuffet));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    assert(f1->x > 95 && f2->x > 105);
    assert(f1->cur_hp < 60U && f2->cur_hp < 60U);

    /* Identical seed verification: Braced and LIGHTNING_BREATH each halve 1d8 StormBuffet dmg */
    const u32 sb_seed = 0x49494951U;
    init_test_engine(engine, sb_seed);
    reset_battle_for_test(engine);
    bd = setup_battle_entity(engine, 31U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 95, 6, 1U, 60U);
    f2 = setup_battle_entity(engine, 0U, 4U, 0U, 105, 8, 1U, 60U);
    u_bd = bd->unit;
    u_f1 = f1->unit;
    u_f2 = f2->unit;
    for (int t = 0; t < 9; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    const u8 sb_norm_dmg1 = static_cast<u8>(60U - f1->cur_hp);
    const u8 sb_norm_dmg2 = static_cast<u8>(60U - f2->cur_hp);
    assert(sb_norm_dmg1 >= 2U && sb_norm_dmg2 >= 2U);

    init_test_engine(engine, sb_seed);
    reset_battle_for_test(engine);
    bd = setup_battle_entity(engine, 31U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 95, 6, 1U, 60U);
    f2 = setup_battle_entity(engine, 0U, 4U, 0U, 105, 8, 1U, 60U);
    f1->buff_flags |= to_raw(BuffFlag::Braced);
    f1->brace_timer = 15U;
    f2->unit_def = &lit_ground_def;
    u_bd = bd->unit;
    u_f1 = f1->unit;
    u_f2 = f2->unit;
    for (int t = 0; t < 9; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    const u8 sb_braced_dmg = static_cast<u8>(60U - f1->cur_hp);
    const u8 sb_breath_dmg = static_cast<u8>(60U - f2->cur_hp);
    assert(sb_braced_dmg == static_cast<u8>(sb_norm_dmg1 >> 1));
    assert(sb_breath_dmg == static_cast<u8>(sb_norm_dmg2 >> 1));
    assert(f1->x <= 95); /* Braced blocks StormBuffet knockback (f1 never pushed past 95) */
    assert(f2->x > 105); /* LIGHTNING_BREATH halves shock dmg, still knocked back */

    /* 50. ThunderSwoop: Blue Dragon cone_dx = 34 shock cone + stun 5 */
    reset_battle_for_test(engine);
    bd = setup_battle_entity(engine, 31U, 10U, 1U, 40, 6, 0U, 120U, 0U, 1U);
    bd->ability_cd[0] = 20U;
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 90, 6, 1U, 80U);
    f2 = setup_battle_entity(engine, 0U, 4U, 0U, 114, 8, 1U, 80U);
    u_bd = bd->unit;
    u_f1 = f1->unit;
    u_f2 = f2->unit;
    engine.battle_sim().step_entities();
    bd = find_entity_for_unit(engine, u_bd);
    assert(bd->ability_id == static_cast<u8>(AbilityId::ThunderSwoop));
    bool saw_lcone_vfx = false;
    bool saw_lcone_stun = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        bd = find_entity_for_unit(engine, u_bd);
        f1 = find_entity_for_unit(engine, u_f1);
        f2 = find_entity_for_unit(engine, u_f2);
        if (bd->ability_vfx == static_cast<u8>(AbilityVfxKind::LightningCone)) {
            saw_lcone_vfx = true;
        }
        if (f1->state == 1U && f2->state == 1U) {
            saw_lcone_stun = true;
        }
    }
    assert(f1->cur_hp < 80U && f2->cur_hp < 80U);
    assert(saw_lcone_vfx && saw_lcone_stun);

    /* 51. BurrowAmbush: Purple Worm erupts via move_entity_clamped, never crosses wall or water */
    bool worm_ok = false;
    for (u32 s = 1U; s <= 64U && !worm_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD400U + s);
        DisplayEntity *worm = setup_battle_entity(engine, 32U, 15U, 1U, 40, 6, 0U, 120U);
        f1 = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 100U);
        const Unit *u_worm = worm->unit;
        u_f1 = f1->unit;
        engine.battle_sim().step_entities();
        worm = find_entity_for_unit(engine, u_worm);
        assert(worm->ability_id == static_cast<u8>(AbilityId::BurrowAmbush));
        bool saw_worm_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            if (f1->state == 1U) {
                saw_worm_stun = true;
            }
        }
        worm = find_entity_for_unit(engine, u_worm);
        assert(worm->x > 70 && worm->x < 100);
        if (f1->cur_hp < 100U && f1->x > 100 && saw_worm_stun) {
            worm_ok = true;
        }
    }
    assert(worm_ok);
    DisplayEntity *worm = nullptr;
    const Unit *u_worm = nullptr;

    /* Wall 0xFFU at x=70 blocks BurrowAmbush */
    reset_battle_for_test(engine);
    worm = setup_battle_entity(engine, 32U, 15U, 1U, 40, 6, 0U, 120U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 100U);
    u_worm = worm->unit;
    u_f1 = f1->unit;
    engine.units().block_ent_col(70U);
    engine.battle_sim().step_entities();
    worm = find_entity_for_unit(engine, u_worm);
    assert(worm->ability_id == static_cast<u8>(AbilityId::BurrowAmbush));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    worm = find_entity_for_unit(engine, u_worm);
    f1 = find_entity_for_unit(engine, u_f1);
    assert(worm->x < 70);
    assert(f1->cur_hp == 100U);

    /* Water col_blocked at x=70 blocks BurrowAmbush */
    reset_battle_for_test(engine);
    view.water_col = 70;
    worm = setup_battle_entity(engine, 32U, 15U, 1U, 40, 6, 0U, 120U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 100U);
    u_worm = worm->unit;
    engine.battle_sim().step_entities();
    worm = find_entity_for_unit(engine, u_worm);
    assert(worm->ability_id == static_cast<u8>(AbilityId::BurrowAmbush));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    worm = find_entity_for_unit(engine, u_worm);
    assert(worm->x < 70);
    assert(engine.battle_sim().col_blocked(worm->x) == 0U);
    view.water_col = -1;

    /* 52. QuakeHurl: Stone Giant AoE stun within 28 px of target */
    bool quake_ok = false;
    for (u32 s = 1U; s <= 64U && !quake_ok; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xD500U + s);
        DisplayEntity *sgiant = setup_battle_entity(engine, 34U, 9U, 1U, 30, 6, 0U, 100U);
        f1 = setup_battle_entity(engine, 0U, 4U, 0U, 90, 6, 1U, 80U);
        f2 = setup_battle_entity(engine, 0U, 4U, 0U, 110, 6, 1U, 80U);
        const Unit *u_sgiant = sgiant->unit;
        u_f1 = f1->unit;
        u_f2 = f2->unit;
        engine.battle_sim().step_entities();
        sgiant = find_entity_for_unit(engine, u_sgiant);
        assert(sgiant->ability_id == static_cast<u8>(AbilityId::QuakeHurl));
        bool saw_quake_stun = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            f1 = find_entity_for_unit(engine, u_f1);
            f2 = find_entity_for_unit(engine, u_f2);
            if (f1->state == 1U && f2->state == 1U) {
                saw_quake_stun = true;
            }
        }
        if (f1->cur_hp < 80U && f2->cur_hp < 80U && saw_quake_stun) {
            quake_ok = true;
        }
    }
    assert(quake_ok);

    /* 53. MagmaCleave: Fire Giant fire cleave respecting FIRE_IMMUNE & FIRE_BREATH */
    reset_battle_for_test(engine);
    DisplayEntity *fgiant = setup_battle_entity(engine, 36U, 11U, 1U, 60, 6, 0U, 120U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 80, 6, 1U, 120U);
    DisplayEntity *rdrag = setup_battle_entity(engine, 4U, 10U, 0U, 86, 8, 1U, 120U, 0U, 1U); /* FIRE_BREATH (always flies) */
    DisplayEntity *phx_imm = setup_battle_entity(engine, 37U, 9U, 0U, 74, 8, 1U, 120U, 0U, 1U); /* FIRE_IMMUNE */
    const Unit *u_fg = fgiant->unit;
    u_f1 = f1->unit;
    const Unit *u_rdrag = rdrag->unit;
    const Unit *u_phx_imm = phx_imm->unit;
    engine.battle_sim().step_entities();
    fgiant = find_entity_for_unit(engine, u_fg);
    assert(fgiant->ability_id == static_cast<u8>(AbilityId::MagmaCleave));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    f1 = find_entity_for_unit(engine, u_f1);
    rdrag = find_entity_for_unit(engine, u_rdrag);
    phx_imm = find_entity_for_unit(engine, u_phx_imm);
    const u8 dmg_normal = static_cast<u8>(120U - f1->cur_hp);
    const u8 dmg_breath = static_cast<u8>(120U - rdrag->cur_hp);
    assert(dmg_normal >= 6U);
    assert(dmg_breath > 0U && dmg_breath < dmg_normal);
    assert(phx_imm->cur_hp == 120U);

    /* 54. SolarDive: Lesser Phoenix cone_dx = 34 fire swoop + knockback 12 */
    reset_battle_for_test(engine);
    DisplayEntity *phx = setup_battle_entity(engine, 37U, 9U, 1U, 40, 6, 0U, 100U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 90, 6, 1U, 100U);
    f2 = setup_battle_entity(engine, 36U, 11U, 0U, 110, 6, 1U, 100U); /* FIRE_IMMUNE */
    const Unit *u_phx = phx->unit;
    u_f1 = f1->unit;
    u_f2 = f2->unit;
    engine.battle_sim().step_entities();
    phx = find_entity_for_unit(engine, u_phx);
    assert(phx->ability_id == static_cast<u8>(AbilityId::SolarDive));
    bool saw_solar_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        phx = find_entity_for_unit(engine, u_phx);
        if (phx->ability_vfx == static_cast<u8>(AbilityVfxKind::SolarNova)) {
            saw_solar_vfx = true;
        }
    }
    f1 = find_entity_for_unit(engine, u_f1);
    f2 = find_entity_for_unit(engine, u_f2);
    assert(f1->cur_hp < 100U);
    assert(f1->x > 90);
    assert(f2->cur_hp == 100U);
    assert(saw_solar_vfx);

    /* 55. RebirthFlare: final-troop single-use 45% HP restore + Reviving, F2 2d6 SolarNova
     *     hitting ground & air foes respecting fire immunity/resist, bypassed by is_instant_kill */
    reset_battle_for_test(engine);
    phx = setup_battle_entity(engine, 37U, 9U, 1U, 60, 6, 0U, 40U, 0U, 1U);
    f1 = setup_battle_entity(engine, 0U, 4U, 0U, 88, 6, 1U, 80U);                    /* ground foe <= 42 px */
    DisplayEntity *bat_foe = setup_battle_entity(engine, 16U, 1U, 0U, 94, 6, 1U, 80U, 0U, 1U); /* air foe <= 42 px */
    DisplayEntity *fg_foe = setup_battle_entity(engine, 36U, 11U, 0U, 40, 6, 0U, 80U); /* FIRE_IMMUNE <= 42 px */
    u_phx = phx->unit;
    u_f1 = f1->unit;
    const Unit *u_bat_foe = bat_foe->unit;
    const Unit *u_fg_foe = fg_foe->unit;
    phx->unit->count = 2U;
    assert(engine.battle_sim().apply_damage(f1, phx, 50, false) == 1U); /* multi-troop -> normal decrement */
    assert(phx->unit->count == 1U);
    assert((phx->buff_flags & (to_raw(BuffFlag::Reassembled) | to_raw(BuffFlag::Reviving))) == 0U);

    phx->state = 0U;
    phx->cur_hp = 10U;
    phx->max_hp = 40U;
    assert(engine.battle_sim().apply_damage(f1, phx, 20, false) == 0U);
    assert(phx->unit->count == 1U);
    assert(phx->state == 0U);
    assert(phx->cur_hp == 18U); /* 45% of 40 */
    assert((phx->buff_flags & to_raw(BuffFlag::Reassembled)) != 0U);
    assert((phx->buff_flags & to_raw(BuffFlag::Reviving)) != 0U);
    assert(phx->ability_id == static_cast<u8>(AbilityId::RebirthFlare));

    /* Invulnerable while Reviving */
    assert(engine.battle_sim().apply_damage(f1, phx, 50, false) == 0U);
    assert(phx->cur_hp == 18U);

    /* Step all 8 ticks; SolarNova fires at F2 (non-reentrant) */
    bool saw_rebirth_nova = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        phx = find_entity_for_unit(engine, u_phx);
        if (phx->ability_vfx == static_cast<u8>(AbilityVfxKind::SolarNova)) {
            saw_rebirth_nova = true;
        }
    }
    phx = find_entity_for_unit(engine, u_phx);
    f1 = find_entity_for_unit(engine, u_f1);
    bat_foe = find_entity_for_unit(engine, u_bat_foe);
    fg_foe = find_entity_for_unit(engine, u_fg_foe);
    assert(saw_rebirth_nova);
    assert(f1->cur_hp < 80U);
    assert(bat_foe->cur_hp < 80U);
    assert(fg_foe->cur_hp == 80U);
    assert((phx->buff_flags & to_raw(BuffFlag::Reviving)) == 0U);
    assert(phx->ability_id == 0U);

    /* Second lethal hit kills Phoenix permanently (single-use per Phoenix) */
    assert(engine.battle_sim().apply_damage(f1, phx, 50, false) == 1U);
    assert(phx->state == 2U);
    assert(phx->unit->count == 0U);

    /* is_instant_kill = true bypasses RebirthFlare even on fresh count=1 Phoenix */
    phx->unit->count = 1U;
    phx->state = 0U;
    phx->flee_state = 0U;
    phx->cur_hp = 40U;
    phx->buff_flags = 0U;
    phx->ability_id = 0U;
    assert(engine.battle_sim().apply_damage(f1, phx, 40, true) == 1U);
    assert(phx->state == 2U);
    assert((phx->buff_flags & to_raw(BuffFlag::Reassembled)) == 0U);

    /* Classic isolation (enhanced_combat == 0U) never triggers RebirthFlare */
    engine.config_mut().enhanced_combat = 0U;
    phx->unit->count = 1U;
    phx->state = 0U;
    phx->flee_state = 0U;
    phx->cur_hp = 40U;
    phx->buff_flags = 0U;
    phx->ability_id = 0U;
    assert(engine.battle_sim().apply_damage(f1, phx, 40, false) == 1U);
    assert(phx->state == 2U);
    assert((phx->buff_flags & to_raw(BuffFlag::Reassembled)) == 0U);
    engine.config_mut().enhanced_combat = 1U;

    std::printf("  PASS test_wave2_high_tier_44_to_55\n");
}

void test_enemy_pacing_stagger_and_dire_wolf_balance()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0xCAFE1234U);

    /* 1. Battle spawn staggers enemy initial cooldowns (50%-100% of CD) while leaving players at 0 */
    engine.world_mut().clear_units();
    engine.battle_mut().reset();
    Unit *uf = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U);   /* Fighter Lv 2 */
    Unit *uw1 = engine.units().spawn(40, 20, 40, 20, 15U, 1U, 1U); /* Dire Wolf 1 */
    Unit *uw2 = engine.units().spawn(40, 20, 40, 20, 15U, 1U, 1U); /* Dire Wolf 2 */
    Unit *uw3 = engine.units().spawn(40, 20, 40, 20, 15U, 1U, 1U); /* Dire Wolf 3 */
    assert(uf != nullptr && uw1 != nullptr && uw2 != nullptr && uw3 != nullptr);
    uf->level = 2U;
    engine.units().sync_view_entities();

    BattleScene &b = engine.battle_mut();
    assert(b.entity_count >= 4U);
    const u8 wolf_cd = ability_def(AbilityId::PackPounce)->cooldown_ticks;
    assert(wolf_cd >= 64U);
    u8 wolf_checked = 0U;
    for (u8 i = 0U; i < b.entity_count; i++) {
        const DisplayEntity &e = b.entities[i];
        if (e.side == 0U) {
            assert(e.ability_cd[0] == 0U);
            assert(e.ability_cd[1] == 0U);
        } else {
            assert(e.ability_cd[0] >= static_cast<u8>(wolf_cd / 2U));
            assert(e.ability_cd[0] <= wolf_cd);
            wolf_checked++;
        }
    }
    assert(wolf_checked >= 3U);

    /* 2. Battle-wide enemy pacing cooldown blocks simultaneous pack pounce volleys */
    reset_battle_for_test(engine);
    DisplayEntity *f1 = setup_battle_entity(engine, 0U, 1U, 0U, 100, 6, 0U, 60U);
    DisplayEntity *w1 = setup_battle_entity(engine, 15U, 1U, 1U, 66, 6, 1U, 30U);
    DisplayEntity *w2 = setup_battle_entity(engine, 15U, 1U, 1U, 54, 8, 1U, 30U);
    assert(f1 != nullptr && w1 != nullptr && w2 != nullptr);

    assert(engine.abilities().try_trigger_ability(1U));
    assert(w1->ability_id == static_cast<u8>(AbilityId::PackPounce));
    assert(b.enemy_ability_global_cd == AbilitySystem::kEnemyGlobalCooldownTicks);

    /* Second Dire Wolf CANNOT pile on while global pacing cooldown is active */
    assert(!engine.abilities().try_trigger_ability(2U));
    assert(w2->ability_id == 0U);

    /* After 24 battle timer ticks, global pacing cooldown expires and second wolf may act */
    for (u8 t = 0U; t < AbilitySystem::kEnemyGlobalCooldownTicks; t++) {
        engine.abilities().tick_battle_timers();
    }
    assert(b.enemy_ability_global_cd == 0U);
    assert(engine.abilities().try_trigger_ability(2U));
    assert(w2->ability_id == static_cast<u8>(AbilityId::PackPounce));

    /* 3. Dire Wolf PackPounce damage is capped <= 10 (max 2d4=8 * 120% = 10) and back-rank
     *    wolves blocked > 18 px away cannot strike through allies */
    bool saw_normal_wolf_hit = false;
    for (u32 s = 1U; s <= 64U && !saw_normal_wolf_hit; s++) {
        reset_battle_for_test(engine);
        engine.rng().seed(0xE000U + s);
        f1 = setup_battle_entity(engine, 0U, 1U, 0U, 100, 6, 0U, 80U);
        w1 = setup_battle_entity(engine, 15U, 1U, 1U, 80, 6, 1U, 30U); /* front wolf (20 px -> dashes into <= 18 px) */
        w2 = setup_battle_entity(engine, 15U, 1U, 1U, 62, 6, 1U, 30U); /* packmate nearby for +15% pack bonus */
        assert(engine.abilities().try_trigger_ability(1U));
        for (int t = 0; t < 8; t++) {
            engine.abilities().step_active_ability(1U);
        }
        const u8 dmg_taken = static_cast<u8>(80U - f1->cur_hp);
        if (f1->combat_cue == static_cast<u8>(adnd::CombatCue::Crit)) {
            assert(dmg_taken >= 4U && dmg_taken <= 20U);
        } else if (dmg_taken > 0U) {
            assert(dmg_taken >= 2U && dmg_taken <= 10U); /* Never old 15-dmg 181% spike */
            saw_normal_wolf_hit = true;
        }
    }
    assert(saw_normal_wolf_hit);

    /* Blocked back-rank wolf > 18 px away does NOT hit through the frontline */
    reset_battle_for_test(engine);
    f1 = setup_battle_entity(engine, 0U, 1U, 0U, 100, 6, 0U, 80U);
    (void)setup_battle_entity(engine, 7U, 1U, 1U, 84, 6, 1U, 40U);  /* front blocker */
    DisplayEntity *back_wolf = setup_battle_entity(engine, 15U, 1U, 1U, 60, 6, 1U, 30U); /* 40 px away, blocked */
    back_wolf->ability_id = static_cast<u8>(AbilityId::PackPounce);
    back_wolf->ability_frame = 2U;
    back_wolf->ability_subtick = 0U;
    back_wolf->target_idx = 0U;
    engine.abilities().step_active_ability(2U);
    assert(f1->cur_hp == 80U); /* Back-rank wolf cannot reach through front blocker */

    std::printf("  PASS test_enemy_pacing_stagger_and_dire_wolf_balance\n");
}

void test_hit_only_vfx_and_vfx_uid()
{
    HostFileSystem fs;
    TestFatalHandler fatal;
    NullGameEvents events;
    HeadlessViewQuery view;

    GameEngine engine(fs, fatal, events, view);
    init_test_engine(engine, 0xA1B2C3D4U);

    /* 1. sync_view_entities() assigns unique non-zero vfx_uid surviving sort_depth() and snapshot copy */
    {
        BattleScene &b = engine.battle_mut();
        assert(b.next_vfx_uid == 1U);
        b.next_vfx_uid = 65535U;
        assert(b.alloc_vfx_uid() == 65535U);
        assert(b.alloc_vfx_uid() == 1U);
        assert(b.alloc_vfx_uid() == 2U);

        reset_battle_for_test(engine);
        assert(b.next_vfx_uid == 1U);

        Unit *uf = engine.units().spawn(40, 20, 40, 20, 0U, 1U, 0U); /* Fighter */
        Unit *um = engine.units().spawn(40, 20, 40, 20, 1U, 1U, 0U); /* Mage */
        Unit *uo = engine.units().spawn(40, 20, 40, 20, 7U, 1U, 1U); /* Orc */
        assert(uf != nullptr && um != nullptr && uo != nullptr);
        engine.units().sync_view_entities();
        assert(b.entity_count == 3U);

        const DisplayEntity *ef = find_entity_for_unit(engine, uf);
        const DisplayEntity *em = find_entity_for_unit(engine, um);
        const DisplayEntity *eo = find_entity_for_unit(engine, uo);
        assert(ef != nullptr && em != nullptr && eo != nullptr);
        const u16 uid_f = ef->vfx_uid;
        const u16 uid_m = em->vfx_uid;
        const u16 uid_o = eo->vfx_uid;
        assert(uid_f != 0U && uid_m != 0U && uid_o != 0U);
        assert(uid_f != uid_m && uid_f != uid_o && uid_m != uid_o);

        /* Force known depth order then swap via sort_depth() */
        b.entities[0].y = 14;
        b.entities[1].y = 8;
        b.entities[2].y = 2;
        const u16 prev0 = b.entities[0].vfx_uid;
        const u16 prev2 = b.entities[2].vfx_uid;
        b.clear_grids();
        for (u8 i = 0U; i < b.entity_count; i++) {
            engine.battle_sim().mark_ent_grid(static_cast<u8>(i + 1U), &b.entities[i]);
        }
        assert(engine.battle_sim().sort_depth(0) != 0U);
        (void)engine.battle_sim().sort_depth(1);
        assert(b.entities[0].vfx_uid == prev2);
        assert(b.entities[2].vfx_uid == prev0);

        engine.battle_sim().step_entities();
        const BattleFrameSnapshot &snap = engine.last_battle_snapshot();
        assert(snap.count == 3U);
        for (u8 i = 0U; i < snap.count; i++) {
            assert(snap.cmds[i].vfx_uid == b.entities[i].vfx_uid);
            assert(snap.cmds[i].vfx_uid != 0U);
            if (snap.cmds[i].unit_type == 0U) assert(snap.cmds[i].vfx_uid == uid_f);
            if (snap.cmds[i].unit_type == 1U) assert(snap.cmds[i].vfx_uid == uid_m);
            if (snap.cmds[i].unit_type == 7U) assert(snap.cmds[i].vfx_uid == uid_o);
        }
    }

    /* 2. Weapon-immune target (Wight hit by +0 ShieldCharge) emits zero VFX */
    {
        reset_battle_for_test(engine);
        DisplayEntity *ftr = setup_battle_entity(engine, 0U, 4U, 0U, 50, 6, 0U, 50U, 0U);
        DisplayEntity *wight = setup_battle_entity(engine, 30U, 3U, 1U, 80, 6, 1U, 40U);
        wight->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(ftr->ability_id == static_cast<u8>(AbilityId::ShieldCharge));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            assert(ftr->ability_vfx == 0U && ftr->ability_vfx_count == 0U);
        }
        assert(wight->cur_hp == 40U);
    }

    /* 3. Fire-immune target (Lesser Phoenix) receives zero VFX on all 4 fire abilities */
    {
        /* SwoopInferno (ground_only=true -> grounded FIRE_IMMUNE Fire Giant) */
        reset_battle_for_test(engine);
        DisplayEntity *dragon = setup_battle_entity(engine, 4U, 10U, 1U, 60, 6, 0U, 120U, 0U, 1U);
        dragon->ability_cd[0] = 20U;
        DisplayEntity *fgiant = setup_battle_entity(engine, 36U, 11U, 0U, 105, 6, 1U, 80U, 0U, 0U);
        assert((fgiant->unit_def->flags3 & UDEF3_FIRE_IMMUNE) != 0U);
        fgiant->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(dragon->ability_id == static_cast<u8>(AbilityId::SwoopInferno));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            assert(dragon->ability_vfx == 0U && dragon->ability_vfx_count == 0U);
        }
        assert(fgiant->cur_hp == 80U);

        /* MagmaCleave */
        reset_battle_for_test(engine);
        DisplayEntity *fg = setup_battle_entity(engine, 36U, 11U, 1U, 60, 6, 0U, 120U);
        DisplayEntity *phx = setup_battle_entity(engine, 37U, 9U, 0U, 78, 6, 1U, 80U, 0U, 1U);
        phx->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(fg->ability_id == static_cast<u8>(AbilityId::MagmaCleave));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            assert(fg->ability_vfx == 0U && fg->ability_vfx_count == 0U);
        }
        assert(phx->cur_hp == 80U);

        /* SolarDive */
        reset_battle_for_test(engine);
        DisplayEntity *phx_atk = setup_battle_entity(engine, 37U, 9U, 1U, 40, 6, 0U, 100U, 0U, 1U);
        DisplayEntity *phx_def = setup_battle_entity(engine, 37U, 9U, 0U, 90, 6, 1U, 100U, 0U, 1U);
        phx_def->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(phx_atk->ability_id == static_cast<u8>(AbilityId::SolarDive));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            assert(phx_atk->ability_vfx == 0U && phx_atk->ability_vfx_count == 0U);
        }
        assert(phx_def->cur_hp == 100U);

        /* RebirthFlare vs only FIRE_IMMUNE foe */
        reset_battle_for_test(engine);
        phx_atk = setup_battle_entity(engine, 37U, 9U, 1U, 60, 6, 0U, 40U, 0U, 1U);
        phx_def = setup_battle_entity(engine, 37U, 9U, 0U, 88, 6, 1U, 80U, 0U, 1U);
        phx_def->ability_cd[0] = 20U;
        assert(engine.battle_sim().apply_damage(phx_def, phx_atk, 50, false) == 0U);
        assert(phx_atk->ability_id == static_cast<u8>(AbilityId::RebirthFlare));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            assert(phx_atk->ability_vfx == 0U && phx_atk->ability_vfx_count == 0U);
        }
        assert(phx_def->cur_hp == 80U);
    }

    /* 4. Evaded physical ability leaves ability_vfx == 0U and ability_vfx_count == 0U */
    {
        bool tested_evade = false;
        for (u32 s = 1U; s < 200U && !tested_evade; s++) {
            engine.rng().seed(s);
            reset_battle_for_test(engine);
            DisplayEntity *ftr = setup_battle_entity(engine, 0U, 4U, 0U, 50, 6, 0U, 50U, 1U);
            DisplayEntity *thief = setup_battle_entity(engine, 3U, 1U, 1U, 72, 6, 1U, 40U);
            ftr->ability_id = static_cast<u8>(AbilityId::ShieldCharge);
            ftr->ability_frame = ability_def(AbilityId::ShieldCharge)->impact_frame;
            ftr->ability_subtick = 0U;
            ftr->target_idx = 1U;
            engine.abilities().step_active_ability(0U);
            if (thief->ability_id == static_cast<u8>(AbilityId::NimbleEvade)) {
                tested_evade = true;
                assert(thief->cur_hp == 40U);
                assert(ftr->ability_vfx == 0U && ftr->ability_vfx_count == 0U);
            }
        }
        assert(tested_evade);
    }

    /* 5. Empty-range AoE (FrostNova, VoidNova, HammerShockwave, ObsidianJuggernaut, RebirthFlare) */
    {
        for (const auto &[uid, aid] : std::array<std::pair<u8, AbilityId>, 5>{{
                 { 1U, AbilityId::FrostNova },
                 { 41U, AbilityId::VoidNova },
                 { 10U, AbilityId::HammerShockwave },
                 { 19U, AbilityId::ObsidianJuggernaut },
                 { 37U, AbilityId::RebirthFlare }
             }}) {
            reset_battle_for_test(engine);
            const u8 flying = (uid == 37U) ? 1U : 0U;
            DisplayEntity *caster = setup_battle_entity(engine, uid, 10U, 0U, 40, 6, 0U, 60U, 0U, flying);
            (void)setup_battle_entity(engine, 7U, 1U, 1U, 190, 6, 1U, 40U);
            caster->ability_id = static_cast<u8>(aid);
            caster->ability_frame = ability_def(aid)->impact_frame;
            caster->ability_subtick = 0U;
            engine.abilities().step_active_ability(0U);
            assert(caster->ability_vfx == 0U && caster->ability_vfx_count == 0U);
        }
    }

    /* 6. Blocked BurrowAmbush leaves ability_vfx == 0U and ability_vfx_count == 0U */
    {
        reset_battle_for_test(engine);
        DisplayEntity *worm = setup_battle_entity(engine, 32U, 15U, 1U, 40, 6, 0U, 120U);
        DisplayEntity *f1 = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 100U);
        f1->ability_cd[0] = 20U;
        const Unit *u_worm = worm->unit;
        const Unit *u_f1 = f1->unit;
        engine.units().block_ent_col(70U);
        engine.battle_sim().step_entities();
        worm = find_entity_for_unit(engine, u_worm);
        assert(worm != nullptr && worm->ability_id == static_cast<u8>(AbilityId::BurrowAmbush));
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            worm = find_entity_for_unit(engine, u_worm);
            assert(worm->ability_vfx == 0U && worm->ability_vfx_count == 0U);
        }
        f1 = find_entity_for_unit(engine, u_f1);
        assert(worm->x < 70);
        assert(f1->cur_hp == 100U);
    }

    /* 7. Pure self-buff ShieldWallBrace leaves ability_vfx == 0U and uses Braced + heal_glow */
    {
        reset_battle_for_test(engine);
        DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 60, 6, 0U, 40U);
        dwarf->cur_hp = 15U;
        DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 40U);
        orc->ability_cd[0] = 20U;
        engine.battle_sim().step_entities();
        assert(dwarf->ability_id == static_cast<u8>(AbilityId::ShieldWallBrace));
        bool saw_glow = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            if (dwarf->heal_glow > 0U) {
                saw_glow = true;
            }
            assert(dwarf->ability_vfx == 0U && dwarf->ability_vfx_count == 0U);
        }
        assert((dwarf->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
        assert(saw_glow);
    }

    /* 8. Multi-target MagmaCleave (1 vulnerable Fighter + 1 FIRE_IMMUNE Phoenix) records count == 1 at Fighter only */
    {
        reset_battle_for_test(engine);
        DisplayEntity *fg = setup_battle_entity(engine, 36U, 11U, 1U, 60, 6, 0U, 120U);
        DisplayEntity *f1 = setup_battle_entity(engine, 0U, 4U, 0U, 82, 6, 1U, 120U);
        DisplayEntity *phx = setup_battle_entity(engine, 37U, 9U, 0U, 72, 8, 1U, 120U, 0U, 1U);
        f1->ability_cd[0] = 20U;
        f1->buff_flags = to_raw(BuffFlag::Rooted);
        f1->root_timer = 20U;
        phx->ability_cd[0] = 20U;
        const Unit *u_fg = fg->unit;
        const Unit *u_f1 = f1->unit;
        const Unit *u_phx = phx->unit;
        engine.battle_sim().step_entities();
        fg = find_entity_for_unit(engine, u_fg);
        assert(fg != nullptr && fg->ability_id == static_cast<u8>(AbilityId::MagmaCleave));
        bool saw_fire = false;
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            fg = find_entity_for_unit(engine, u_fg);
            f1 = find_entity_for_unit(engine, u_f1);
            phx = find_entity_for_unit(engine, u_phx);
            if (!saw_fire && fg->ability_vfx == static_cast<u8>(AbilityVfxKind::FireCone)) {
                saw_fire = true;
                assert(fg->ability_vfx_count == 1U);
                assert(fg->ability_vfx_x[0] == f1->screen_x && fg->ability_vfx_y[0] == f1->screen_y);
                assert(fg->ability_vfx_x[0] != phx->screen_x || fg->ability_vfx_y[0] != phx->screen_y);
            }
        }
        assert(saw_fire);
        assert(f1->cur_hp < 120U);
        assert(phx->cur_hp == 120U);
    }

    /* 9. Missile-immune Wood Golem receives zero VFX from SplitVolley, DazzlingStone, StarfallBarrage */
    {
        for (const auto &[uid, aid] : std::array<std::pair<u8, AbilityId>, 3>{{
                 { 5U, AbilityId::SplitVolley },
                 { 11U, AbilityId::DazzlingStone },
                 { 8U, AbilityId::StarfallBarrage }
             }}) {
            reset_battle_for_test(engine);
            DisplayEntity *atk = setup_battle_entity(engine, uid, 10U, 0U, 30, 6, 0U, 40U, 2U);
            DisplayEntity *wg = setup_battle_entity(engine, 25U, 2U, 1U, 90, 6, 1U, 50U);
            atk->ability_id = static_cast<u8>(aid);
            atk->ability_frame = ability_def(aid)->impact_frame;
            atk->ability_subtick = 0U;
            atk->target_idx = 1U;
            engine.abilities().step_active_ability(0U);
            assert(wg->cur_hp == 50U);
            assert(atk->ability_vfx == 0U && atk->ability_vfx_count == 0U);
        }
    }

    /* 10. Weapon-immune Wight hit by +0 BerserkRush leaves zero VFX across dash & impact frames */
    {
        reset_battle_for_test(engine);
        DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 50, 6, 0U, 40U, 0U);
        DisplayEntity *wight = setup_battle_entity(engine, 30U, 3U, 0U, 82, 6, 1U, 40U);
        wight->ability_cd[0] = 20U;
        const Unit *u_orc = orc->unit;
        const Unit *u_wight = wight->unit;
        engine.battle_sim().step_entities();
        orc = find_entity_for_unit(engine, u_orc);
        assert(orc != nullptr && orc->ability_id == static_cast<u8>(AbilityId::BerserkRush));
        assert(orc->ability_vfx == 0U && orc->ability_vfx_count == 0U);
        for (int t = 0; t < 8; t++) {
            engine.battle_sim().step_entities();
            orc = find_entity_for_unit(engine, u_orc);
            assert(orc->ability_vfx == 0U && orc->ability_vfx_count == 0U);
        }
        wight = find_entity_for_unit(engine, u_wight);
        assert(wight->cur_hp == 40U);
    }

    std::printf("  PASS test_hit_only_vfx_and_vfx_uid\n");
}

} // namespace

int main()
{
    test_ability_defs_and_unlock_tiers();
    test_move_entity_clamped_wall_water_grid();
    test_damage_modifiers_and_instant_kill_bypass();
    test_skeleton_bone_reassemble_final_troop_only();
    test_offscreen_rating_bonus_and_classic_isolation();
    test_concurrent_buff_debuff_timers();
    test_all_17_player_abilities();
    test_all_10_enemy_abilities();
    test_dnd_immunities_and_classic_rng_parity();
    test_all_42_units_covered_and_55_defs_valid();
    test_wave2_evil_humanoids_28_to_33();
    test_wave2_beasts_flyers_34_to_43();
    test_wave2_high_tier_44_to_55();
    test_enemy_pacing_stagger_and_dire_wolf_balance();
    test_hit_only_vfx_and_vfx_uid();
    std::printf("PASS\n");
    return 0;
}
