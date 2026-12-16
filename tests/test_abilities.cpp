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

    /* Halfling T1 TumbleDodge (Lv 1) & T2 DazzlingStone (locked at Lv 3, unlocked at Lv 4) */
    u.unit_type = 11U;
    u.level = 1U;
    assert(AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::TumbleDodge));
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::DazzlingStone));
    u.level = 3U;
    assert(!AbilitySystem::unit_has_ability_unlocked(&u, AbilityId::DazzlingStone));
    u.level = 4U;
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

    /* 3. Poisoned deals 2 dmg every 6 ticks (3 ticks = 6 dmg over 18 ticks) and skips Undead/Construct */
    reset_battle_for_test(engine);
    DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 80, 6, 1U, 30U);
    DisplayEntity *skel = setup_battle_entity(engine, 6U, 1U, 1U, 100, 6, 1U, 30U);
    DisplayEntity *golem = setup_battle_entity(engine, 25U, 1U, 1U, 120, 6, 1U, 30U);

    for (DisplayEntity *ent : { orc, skel, golem }) {
        ent->buff_flags = to_raw(BuffFlag::Poisoned);
        ent->poison_ticks = 3U;
        ent->poison_subtick = 6U;
    }

    for (int t = 0; t < 18; t++) {
        engine.abilities().tick_entity_timers(0U);
        engine.abilities().tick_entity_timers(1U);
        engine.abilities().tick_entity_timers(2U);
    }
    assert(orc->cur_hp == 24U);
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
    reset_battle_for_test(engine);
    ftr = setup_battle_entity(engine, 0U, 10U, 0U, 60, 6, 0U, 60U, 1U);
    DisplayEntity *o1 = setup_battle_entity(engine, 7U, 1U, 1U, 46, 6, 0U, 40U);
    DisplayEntity *o2 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 40U);
    DisplayEntity *o3 = setup_battle_entity(engine, 7U, 1U, 1U, 76, 8, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(ftr->ability_id == static_cast<u8>(AbilityId::WhirlwindCleave));
    bool saw_whirlwind_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (ftr->ability_vfx == static_cast<u8>(AbilityVfxKind::WhirlwindArc) &&
            ftr->ability_vfx_count == 3U) {
            saw_whirlwind_vfx = true;
        }
    }
    assert(o1->cur_hp < 40U && o2->cur_hp < 40U && o3->cur_hp < 40U);
    assert(saw_whirlwind_vfx);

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
    assert(orc->poison_ticks == 3U);

    /* 10. Archer T2 SplitVolley: 2-target arrows + VFX */
    reset_battle_for_test(engine);
    DisplayEntity *archer = setup_battle_entity(engine, 5U, 4U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 40U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 110, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(archer->ability_id == static_cast<u8>(AbilityId::SplitVolley));
    bool saw_split_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (archer->ability_vfx == static_cast<u8>(AbilityVfxKind::MultiArrows) &&
            archer->ability_vfx_count == 2U) {
            saw_split_vfx = true;
        }
    }
    assert(o1->cur_hp < 40U && o2->cur_hp < 40U);
    assert(saw_split_vfx);

    /* 10b. Archer T2 SplitVolley: single target double hit at 0.75x each */
    reset_battle_for_test(engine);
    archer = setup_battle_entity(engine, 5U, 4U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 95, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(archer->ability_id == static_cast<u8>(AbilityId::SplitVolley));
    bool saw_single_split = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (archer->ability_vfx == static_cast<u8>(AbilityVfxKind::MultiArrows) &&
            archer->ability_vfx_count == 2U) {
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
    reset_battle_for_test(engine);
    elf = setup_battle_entity(engine, 8U, 10U, 0U, 30, 6, 0U, 40U, 0U); /* equip = 0 (+0) */
    DisplayEntity *phoenix = setup_battle_entity(engine, 37U, 9U, 1U, 100, 6, 1U, 80U, 0U, 1U);
    assert((phoenix->unit_def->flags3 & UDEF3_REQ_PLUS2_WPN) != 0U);
    engine.battle_sim().step_entities();
    assert(elf->ability_id == static_cast<u8>(AbilityId::StarfallBarrage));
    bool saw_starfall_vfx = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (elf->ability_vfx == static_cast<u8>(AbilityVfxKind::StarfallArrows) &&
            elf->ability_vfx_count == 3U) {
            saw_starfall_vfx = true;
        }
    }
    assert(phoenix->cur_hp < 80U);
    assert(saw_starfall_vfx);

    /* 14. Dwarf T2 ShieldWallBrace */
    reset_battle_for_test(engine);
    DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 60, 6, 0U, 40U);
    dwarf->cur_hp = 15U;
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 40U);
    engine.battle_sim().step_entities();
    assert(dwarf->ability_id == static_cast<u8>(AbilityId::ShieldWallBrace));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert((dwarf->buff_flags & to_raw(BuffFlag::Braced)) != 0U);
    assert(dwarf->brace_timer > 0U);

    /* 15. Dwarf T3 HammerShockwave */
    reset_battle_for_test(engine);
    dwarf = setup_battle_entity(engine, 10U, 10U, 0U, 60, 6, 0U, 60U, 1U);
    dwarf->ability_cd[0] = 20U;
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 74, 6, 1U, 50U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 88, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(dwarf->ability_id == static_cast<u8>(AbilityId::HammerShockwave));
    bool saw_shock_stun = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (o1->state == 1U && o2->state == 1U) {
            saw_shock_stun = true;
        }
    }
    assert(o1->cur_hp < 50U && o2->cur_hp < 50U);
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
    reset_battle_for_test(engine);
    half = setup_battle_entity(engine, 11U, 4U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 50U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 115, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(half->ability_id == static_cast<u8>(AbilityId::DazzlingStone));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(o1->cur_hp < 50U);
    assert(o2->cur_hp == 50U); /* No ricochet below Lv 10 */

    reset_battle_for_test(engine);
    half = setup_battle_entity(engine, 11U, 10U, 0U, 30, 6, 0U, 40U, 1U);
    o1 = setup_battle_entity(engine, 7U, 1U, 1U, 90, 6, 1U, 50U);
    o2 = setup_battle_entity(engine, 7U, 1U, 1U, 115, 6, 1U, 50U);
    engine.battle_sim().step_entities();
    assert(half->ability_id == static_cast<u8>(AbilityId::DazzlingStone));
    bool saw_ricochet_vfx = false;
    bool saw_stone_stun = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (o1->state == 1U) {
            saw_stone_stun = true;
        }
        if (half->ability_vfx == static_cast<u8>(AbilityVfxKind::RicochetArc) &&
            half->ability_vfx_count == 2U) {
            saw_ricochet_vfx = true;
        }
    }
    assert(o1->cur_hp < 50U);
    assert(o2->cur_hp < 50U);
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
    reset_battle_for_test(engine);
    DisplayEntity *orc = setup_battle_entity(engine, 7U, 1U, 1U, 50, 6, 0U, 40U);
    ftr = setup_battle_entity(engine, 0U, 1U, 0U, 88, 6, 1U, 60U);
    engine.battle_sim().step_entities();
    assert(orc->ability_id == static_cast<u8>(AbilityId::BerserkRush));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(orc->x > 50);
    assert(ftr->cur_hp < 60U);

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
    reset_battle_for_test(engine);
    DisplayEntity *mino = setup_battle_entity(engine, 38U, 6U, 1U, 50, 6, 0U, 60U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 1U, 80U);
    engine.battle_sim().step_entities();
    assert(mino->ability_id == static_cast<u8>(AbilityId::BullCharge));
    bool mino_stun = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (ftr->state == 1U && ftr->action_timer > 0U) {
            mino_stun = true;
        }
    }
    assert(mino->x > 50);
    assert(ftr->cur_hp < 80U);
    assert(ftr->x > 100);
    assert(mino_stun);

    /* 22. Troll BoulderSlam + RegenPulse */
    reset_battle_for_test(engine);
    DisplayEntity *troll = setup_battle_entity(engine, 35U, 6U, 1U, 60, 6, 0U, 50U);
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 76, 6, 1U, 80U);
    engine.battle_sim().step_entities();
    assert(troll->ability_id == static_cast<u8>(AbilityId::BoulderSlam));
    bool troll_stun = false;
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
        if (ftr->state == 1U) {
            troll_stun = true;
        }
    }
    assert(ftr->cur_hp < 80U);
    assert(troll_stun);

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
    reset_battle_for_test(engine);
    DisplayEntity *vamp = setup_battle_entity(engine, 40U, 7U, 1U, 150, 6, 1U, 50U);
    vamp->cur_hp = 30U; /* < 80% */
    ftr = setup_battle_entity(engine, 0U, 4U, 0U, 100, 6, 0U, 80U); /* facing right */
    engine.battle_sim().step_entities();
    assert(vamp->ability_id == static_cast<u8>(AbilityId::BatSwarmBlink));
    for (int t = 0; t < 8; t++) {
        engine.battle_sim().step_entities();
    }
    assert(vamp->x < ftr->x); /* Appeared behind right-facing fighter */
    assert(ftr->cur_hp < 80U);
    assert(vamp->cur_hp >= 33U);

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
    reset_battle_for_test(engine);
    DisplayEntity *mino = setup_battle_entity(engine, 38U, 6U, 1U, 50, 6, 0U, 60U);
    DisplayEntity *dwarf = setup_battle_entity(engine, 10U, 4U, 0U, 100, 6, 1U, 80U);
    dwarf->buff_flags = to_raw(BuffFlag::Braced);
    dwarf->brace_timer = 20U;
    engine.battle_sim().step_entities();
    assert(mino->ability_id == static_cast<u8>(AbilityId::BullCharge));
    i16 pre_impact_dwarf_x = dwarf->x;
    for (int t = 0; t < 8; t++) {
        if (mino->ability_id == static_cast<u8>(AbilityId::BullCharge) &&
            mino->ability_frame == 2U && mino->ability_subtick == 0U) {
            pre_impact_dwarf_x = dwarf->x;
        }
        engine.battle_sim().step_entities();
        assert(dwarf->state == 0U);
        if (t == 3) {
            /* Impact resolved on t == 3 (Call 5); dwarf must not be knocked back (+x) */
            assert(dwarf->x <= pre_impact_dwarf_x);
        }
    }
    assert(dwarf->cur_hp < 80U);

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
    std::printf("PASS\n");
    return 0;
}
