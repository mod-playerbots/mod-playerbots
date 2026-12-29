/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "EoEEncounter_Malygos.h"
#include "EncounterHelpers.h"
#include "EoEEncounter_SpeedKill.h"
#include "InstanceScript.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RogueActions.h"
#include "ServerFacade.h"
#include "SpellAuras.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

using namespace EncounterHelpers;

namespace EyeOfEternity
{
namespace
{
constexpr uint32 EOE_PHASE_CACHE_MS = 500;
constexpr uint32 EOE_CREATURE_CACHE_MS = 300;
constexpr float EOE_CACHE_SWEEP_RADIUS = 120.0f;
constexpr float MALYGOS_BEARING_DEADZONE = 1.0f;

struct MainTankLook
{
    uint32 tick = 0;
    Group* group = nullptr;
    ObjectGuid guid;
    Player* living = nullptr;
};

struct MalygosInstanceState
{
    uint32 phaseAt = 0;
    MalygosPhase phase = MalygosPhase::None;
    ObjectGuid boss;
    uint32 layoutAt = 0;
    bool layoutLatched = false;
    MalygosP1Layout layout;
    InstanceObjectList creatures;
    MainTankLook mainTank;
    GuidSet threatBrake;
    std::unordered_map<ObjectGuid, MalygosMemory> memory;
};

RaidInstanceState<MalygosInstanceState> malygosStates;
RaidTickViews<MalygosView> tickViews;

struct LastLook
{
    Player* bot = nullptr;
    uint32 instanceId = 0;
    uint32 tick = 0;
    MalygosView* view = nullptr;
};

thread_local LastLook lastLook;

MalygosInstanceState& StateFor(Player* bot) { return malygosStates.For(bot->GetInstanceId()); }

GuidVector SearchCreatures(Player* bot)
{
    return FindCreatureGuidsAround(bot, {MALYGOS_CENTER_POSITION.x, MALYGOS_CENTER_POSITION.y, 0.0f},
                                   EOE_CACHE_SWEEP_RADIUS,
                                   {NPC_POWER_SPARK, NPC_NEXUS_LORD, NPC_SCION_OF_ETERNITY, NPC_ARCANE_OVERLOAD,
                                    NPC_SURGE_OF_POWER, NPC_STATIC_FIELD, NPC_HOVER_DISK});
}

bool AnyDrakeFlies(Player* bot)
{
    return std::ranges::any_of(LivingRaiders(bot), [](Player* member)
                               { return MountOf(member, NPC_WYRMREST_SKYTALON) != nullptr; });
}

MainTankLook const& LookAtMainTank(Player* bot)
{
    MainTankLook& known = StateFor(bot).mainTank;
    Group* group = bot->GetGroup();
    if (known.tick != WorldTick() || known.group != group || (known.living && !known.living->IsAlive()))
        known = {WorldTick(), group, PlayerbotAI::GetMainTankGuid(group), GetGroupMainTank(bot)};
    return known;
}

MalygosView Look(Player* bot)
{
    MalygosView view;
    view.phase = GetMalygosPhase(bot);
    view.speedKill = RunningSpeedKill(bot);
    view.burned = BurnedSpeedKill(bot);
    view.braked = StateFor(bot).threatBrake.count(bot->GetGUID()) != 0;
    return view;
}

Point Toward(Point from, Point to, float yards)
{
    float const apart = Distance(from, to);
    return {from.x + (to.x - from.x) / apart * yards, from.y + (to.y - from.y) / apart * yards};
}

float LandingAngle(Unit* boss)
{
    Point const at = At(boss);
    Point const& center = MALYGOS_CENTER_POSITION;
    if (std::fabs(at.x - center.x) <= MALYGOS_BEARING_DEADZONE &&
        std::fabs(at.y - center.y) <= MALYGOS_BEARING_DEADZONE)
        return MALYGOS_LANDING_ANGLES[0];

    return *std::ranges::min_element(
        MALYGOS_LANDING_ANGLES, {},
        [bearing = Bearing(center, at)](float angle)
        { return std::fabs(std::remainder(bearing - angle, EOE_TWO_PI)); });
}

bool OutsideBreathCone(Point spot, Point boss, Point tank)
{
    float const toBoss = Distance(spot, boss);
    if (toBoss > MALYGOS_BREATH_RANGE + POWER_SPARK_POOL_TOLERANCE)
        return true;
    if (toBoss <= POWER_SPARK_POOL_TOLERANCE)
        return false;

    float const off = std::fabs(std::remainder(Bearing(boss, spot) - Bearing(boss, tank), EOE_TWO_PI));
    float const spread = std::asin(POWER_SPARK_POOL_TOLERANCE / toBoss) + POWER_SPARK_POOL_CONE_MARGIN;
    return off > MALYGOS_BREATH_HALF_ANGLE + spread;
}

Point StackSpot(Point boss, MalygosP1Layout const& layout)
{
    return Distance(boss, layout.stack) > MALYGOS_MELEE_HOLD_DISTANCE
               ? Toward(boss, layout.stack, MALYGOS_MELEE_HOLD_DISTANCE)
               : layout.stack;
}

std::optional<Point> PoolSpot(Point corpse, Point boss, MalygosP1Layout const& layout, float reach, float furthestShift)
{
    float const shift = std::max(0.0f, Distance(corpse, boss) - reach);
    if (shift > furthestShift)
        return std::nullopt;

    Point const spot = shift > 0.0f ? Toward(corpse, boss, shift) : corpse;
    bool const usable = Distance(spot, StackSpot(boss, layout)) <= POWER_SPARK_POOL_STACK_REACH &&
                        Distance(spot, MALYGOS_CENTER_POSITION) <= MALYGOS_PLATFORM_SPOT_RADIUS &&
                        Distance(spot, layout.tank) >= POWER_SPARK_POOL_CLEARANCE &&
                        Distance(spot, layout.flank) >= POWER_SPARK_POOL_CLEARANCE &&
                        OutsideBreathCone(spot, boss, layout.tank);
    return usable ? std::optional<Point>(spot) : std::nullopt;
}

std::optional<Point> NextStand(Player* bot, Unit* boss, MalygosP1Layout const& layout)
{
    bool const flies = boss->HasUnitFlag(UNIT_FLAG_PACIFIED);
    if (flies && boss->GetHealthPct() >= MALYGOS_PHASE_2_HEALTH_PCT)
        return std::nullopt;

    Point const here = At(boss);
    if (!boss->isMoving())
        return here;

    Player* tank = MainTankOf(bot);
    if (flies || !tank || HeldBy(boss) != tank)
        return std::nullopt;

    return Distance(here, layout.tank) > MALYGOS_NEAREST_STAND ? Toward(layout.tank, here, MALYGOS_NEAREST_STAND)
                                                               : here;
}

std::optional<Point> FindPool(Player* bot, Unit* boss, MalygosP1Layout const& layout)
{
    float const reach = PlayerbotAI::IsRanged(bot) ? std::numeric_limits<float>::max()
                                                   : bot->GetMeleeRange(boss) - POWER_SPARK_POOL_TOLERANCE -
                                                         POWER_SPARK_POOL_MELEE_MARGIN;
    auto const spotFrom = [&](Unit* corpse, Point at, float furthestShift)
    { return PoolSpot(At(corpse), at, layout, reach, furthestShift); };

    std::vector<Unit*> corpses = CreaturesOf(bot, NPC_POWER_SPARK);
    std::erase_if(corpses,
                  [](Unit* corpse)
                  {
                      Aura const* aura =
                          IsLivePowerSpark(corpse) ? nullptr : corpse->GetAura(SPELL_POWER_SPARK_GROUND_BUFF);
                      return !aura || aura->GetDuration() < static_cast<int32>(POWER_SPARK_POOL_MIN_MS);
                  });
    if (corpses.empty())
        return std::nullopt;

    Point const here = At(boss);
    ObjectGuid& held = MemoryOf(bot).pool;
    auto const kept = std::ranges::find(corpses, held, [](Unit* corpse) { return corpse->GetGUID(); });
    if (kept != corpses.end())
        if (std::optional<Point> const spot = spotFrom(*kept, here, POWER_SPARK_POOL_SHIFT))
            return spot;

    held.Clear();
    std::optional<Point> const next = NextStand(bot, boss, layout);
    if (!next)
        return std::nullopt;

    float const furthestShift = POWER_SPARK_POOL_SHIFT - POWER_SPARK_POOL_TAKE_MARGIN;
    Unit* taken = Lowest(
        corpses,
        [&](Unit* corpse) { return spotFrom(corpse, here, furthestShift) && spotFrom(corpse, *next, furthestShift); },
        [&](Unit* corpse) { return Distance(*spotFrom(corpse, here, furthestShift), StackSpot(here, layout)); });
    if (!taken)
        return std::nullopt;

    held = taken->GetGUID();
    return spotFrom(taken, here, furthestShift);
}

std::vector<Unit*> const& LiveSparks(Player* bot)
{
    return Once(ViewOf(bot).sparks,
                [bot]
                {
                    std::vector<Unit*> sparks = CreaturesOf(bot, NPC_POWER_SPARK);
                    std::erase_if(sparks,
                                  [](Unit* spark) { return !IsLivePowerSpark(spark) || IsLeftBanished(spark); });
                    return sparks;
                });
}

Unit* SparkNearestTo(Player* bot, Point at)
{
    return Lowest(
        LiveSparks(bot), [](Unit*) { return true; }, [at](Unit* spark) { return spark->GetExactDist2d(at.x, at.y); });
}

bool SpellReady(Player* bot, uint32 spellId)
{
    return spellId && bot->HasSpell(spellId) && !bot->GetSpellHistory()->HasCooldown(spellId);
}

bool IsGripKnight(Player* bot)
{
    return bot->IsClass(CLASS_DEATH_KNIGHT) && !bot->GetVehicle() && !ViewOf(bot).speedKill;
}

Unit* SparkToGrip(Player* bot)
{
    if (!IsGripKnight(bot))
        return nullptr;

    return Once(ViewOf(bot).sparkToGrip,
                [bot]() -> Unit*
                {
                    Unit* boss = BossOf(bot);
                    if (!boss || PlayerbotAI::IsTank(bot) || !SpellReady(bot, SPELL_DEATH_GRIP))
                        return nullptr;

                    Point const grip = P1LayoutOf(bot).grip;
                    if (boss->GetExactDist2d(grip.x, grip.y) < POWER_SPARK_GRIP_SAFE_BOSS_DISTANCE)
                        return nullptr;

                    Unit* spark = SparkNearestTo(bot, grip);
                    bool const close =
                        spark && spark->GetExactDist2d(grip.x, grip.y) <= POWER_SPARK_GRIP_ENGAGE_RADIUS;
                    return close ? spark : nullptr;
                });
}

Unit* SparkToSnare(Player* bot)
{
    if (!IsGripKnight(bot))
        return nullptr;

    return Once(ViewOf(bot).sparkToSnare,
                [bot]() -> Unit*
                {
                    if (!SpellReady(bot, SPELL_CHAINS_OF_ICE))
                        return nullptr;

                    auto const apart = [bot](Unit* spark) { return bot->GetExactDist2d(spark); };
                    return Lowest(
                        LiveSparks(bot),
                        [&](Unit* spark)
                        { return !spark->HasAura(SPELL_CHAINS_OF_ICE) && apart(spark) < POWER_SPARK_SNARE_RADIUS; },
                        apart);
                });
}

Unit* SparkToKill(Player* bot)
{
    return Once(ViewOf(bot).sparkToKill,
                [bot]() -> Unit*
                {
                    if (!PlayerbotAI::IsDps(bot) || AggroOf(bot).mainTank || AggroOf(bot).victim)
                        return nullptr;

                    Unit* current = CurrentTargetOf(bot);
                    if (SpeedKill* speedKill = ViewOf(bot).speedKill)
                        return SpeedKillSpark(bot, *speedKill, current);

                    Unit* boss = BossOf(bot);
                    return Lowest(
                        LiveSparks(bot), [&](Unit* spark) { return SparkInReach(bot, spark, current); },
                        [&](Unit* spark)
                        { return boss ? boss->GetExactDist2d(spark) : bot->GetExactDist2d(spark); });
                });
}

MalygosP1Hold NormalHold(Player* bot, bool intro)
{
    MalygosP1Layout const& layout = P1LayoutOf(bot);
    MalygosAggro const& aggro = AggroOf(bot);
    if (aggro.mainTank)
        return {layout.tank, MALYGOS_P1_POSITION_TOLERANCE, MalygosP1Job::Tank};
    if (!intro && IsBreathCarrier(bot))
        return {layout.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Breath};
    if (!intro && aggro.victim)
        return {layout.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Aggro};
    if (PlayerbotAI::IsTank(bot))
        return {layout.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Flank};
    if (SparkToGrip(bot))
        return {layout.grip, POWER_SPARK_GRIP_TOLERANCE, MalygosP1Job::Grip};
    if (PlayerbotAI::IsRangedDps(bot) && bot->IsClass(CLASS_HUNTER))
        return {layout.hunter, MALYGOS_P1_POSITION_TOLERANCE, MalygosP1Job::Hunter};

    Unit* boss = BossOf(bot);
    if (intro || !boss)
        return {layout.stack, MALYGOS_P1_POSITION_TOLERANCE, MalygosP1Job::Stack};

    if (std::optional<Point> const pool = IsRaidDpsBot(bot) ? FindPool(bot, boss, layout) : std::nullopt)
        return {*pool, POWER_SPARK_POOL_TOLERANCE, MalygosP1Job::Pool};
    return {StackSpot(At(boss), layout), MALYGOS_P1_POSITION_TOLERANCE, MalygosP1Job::Stack};
}

bool TakeAddsHold(RaidWalkAction& act, Player* bot, AddsHold const& hold)
{
    std::optional<Point>& follow = MemoryOf(bot).follow;
    if (hold.step == AddsStep::Follow)
    {
        if (!follow || Distance(hold.at, *follow) > SPEED_KILL_ADDS_REAIM)
            follow = hold.at;
        return GoTo(act, bot, *follow);
    }

    if (hold.step == AddsStep::Stand && follow)
    {
        bot->StopMoving();
        act.Booked().clear();
    }
    follow.reset();
    return hold.step == AddsStep::Hold && bot->GetExactDist2d(hold.at.x, hold.at.y) > SPEED_KILL_ADDS_TOLERANCE &&
           GoTo(act, bot, hold.at);
}
}

MalygosView& ViewOf(Player* bot)
{
    uint32 const instanceId = bot->GetInstanceId();
    uint32 const tick = WorldTick();
    if (!instanceId || lastLook.bot != bot || lastLook.instanceId != instanceId || lastLook.tick != tick)
        lastLook = {bot, instanceId, tick, &tickViews.Of(bot, &Look)};
    return *lastLook.view;
}

void ForgetView(Player* bot)
{
    lastLook = LastLook();
    tickViews.Forget(bot);
}

MalygosMemory& MemoryOf(Player* bot) { return StateFor(bot).memory[bot->GetGUID()]; }

Unit* GetMalygos(Player* bot)
{
    ObjectGuid& cached = StateFor(bot).boss;
    if (!cached.IsEmpty())
    {
        Unit* boss = ObjectAccessor::GetUnit(*bot, cached);
        if (boss && boss->IsAlive())
            return boss;

        cached.Clear();
    }

    InstanceScript* instance = bot->GetInstanceScript();
    Unit* boss = instance ? instance->GetCreature(EOE_DATA_MALYGOS) : nullptr;
    if (!boss || !boss->IsAlive())
        return nullptr;

    cached = boss->GetGUID();
    return boss;
}

Unit* BossOf(Player* bot)
{
    return Once(ViewOf(bot).boss, [bot] { return GetMalygos(bot); });
}

MalygosPhase GetMalygosPhase(Player* bot)
{
    if (bot->GetMapId() != EOE_MAP_ID)
        return MalygosPhase::None;
    if (MountOf(bot, NPC_WYRMREST_SKYTALON))
        return MalygosPhase::P3;

    uint32 const now = getMSTime();
    MalygosInstanceState& state = StateFor(bot);
    Unit* boss = GetMalygos(bot);
    bool const untouchable = boss && boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
    MalygosPhase const over = untouchable ? MalygosPhase::P1 : MalygosPhase::Transition;
    if (boss && state.phase == over)
        ResetInstanceObjectList(state.creatures);
    else if (state.phaseAt && getMSTimeDiff(state.phaseAt, now) < EOE_PHASE_CACHE_MS)
        return state.phase;

    state.phaseAt = now;
    if (!boss || !boss->IsInCombat())
        state.phase = MalygosPhase::None;
    else if (!FindCreatures(bot, NPC_NEXUS_LORD).empty() || !FindCreatures(bot, NPC_SCION_OF_ETERNITY).empty())
        state.phase = MalygosPhase::P2;
    else if (untouchable)
        state.phase = MalygosPhase::Transition;
    else if (state.phase != MalygosPhase::P3)
        state.phase = AnyDrakeFlies(bot) ? MalygosPhase::P3 : MalygosPhase::P1;
    return state.phase;
}

Unit* MountOf(Player* bot, uint32 entry)
{
    Unit* mount = bot->GetVehicleBase();
    return mount && mount->GetEntry() == entry ? mount : nullptr;
}

Player* MainTankOf(Player* bot) { return LookAtMainTank(bot).living; }

MalygosAggro const& AggroOf(Player* bot)
{
    return Once(ViewOf(bot).aggro,
                [bot]
                {
                    Unit* boss = BossOf(bot);
                    Player* holder = boss ? HeldBy(boss) : nullptr;
                    bool const mainTank = bot->GetGroup() ? LookAtMainTank(bot).guid == bot->GetGUID()
                                                          : PlayerbotAI::IsTank(bot);
                    return MalygosAggro{mainTank, holder == bot, holder && PlayerbotAI::IsTank(holder),
                                        boss && !boss->GetVictim()};
                });
}

uint32 SpellIdOf(Player* bot, char const* spell)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
}

Unit* AimOf(Player* bot, Action* action)
{
    Unit* target = action->GetTarget();
    return target ? target : CurrentTargetOf(bot);
}

bool InAreaThreatReach(Player* bot, Unit* boss, Unit* aimed)
{
    return bot->GetExactDist2d(boss) <= MALYGOS_AREA_THREAT_REACH ||
           (aimed && aimed->GetExactDist2d(boss) <= MALYGOS_AREA_THREAT_REACH);
}

bool GoTo(RaidWalkAction& act, Player* bot, Point at, MovementPriority priority)
{
    return act.WalkTo({at.x, at.y, bot->GetPositionZ()}, priority);
}

std::vector<Unit*> FindCreatures(Player* bot, uint32 entry)
{
    std::vector<Unit*> found;
    if (bot->GetMapId() != EOE_MAP_ID)
        return found;

    for (ObjectGuid const& guid :
         GetInstanceObjectList(StateFor(bot).creatures, EOE_CREATURE_CACHE_MS, bot, &SearchCreatures))
    {
        Unit* unit = guid.GetEntry() == entry ? ObjectAccessor::GetUnit(*bot, guid) : nullptr;
        if (unit && unit->IsAlive())
            found.push_back(unit);
    }
    return found;
}

std::vector<Unit*> const& CreaturesOf(Player* bot, uint32 entry)
{
    auto const [known, missing] = ViewOf(bot).creatures.try_emplace(entry);
    if (missing)
        known->second = FindCreatures(bot, entry);

    return known->second;
}

Unit* NearestCreature(Player* bot, uint32 entry, float reach)
{
    auto const apart = [bot](Unit* unit) { return bot->GetExactDist2d(unit); };
    return Lowest(CreaturesOf(bot, entry), [&](Unit* unit) { return apart(unit) <= reach; }, apart);
}

Point MalygosP1Spot(float angle, float offset, float lateral)
{
    return {MALYGOS_CENTER_POSITION.x + std::cos(angle) * offset - std::sin(angle) * lateral,
            MALYGOS_CENTER_POSITION.y + std::sin(angle) * offset + std::cos(angle) * lateral};
}

MalygosP1Layout const& P1LayoutOf(Player* bot)
{
    MalygosInstanceState& state = StateFor(bot);
    uint32 const now = getMSTime();
    if (state.layoutAt && getMSTimeDiff(state.layoutAt, now) >= EOE_LATCH_STALE_MS)
        state.layoutLatched = false;
    state.layoutAt = now;

    MalygosPhase const phase = GetMalygosPhase(bot);
    if (state.layoutLatched && phase != MalygosPhase::None)
        return state.layout;

    Unit* boss = GetMalygos(bot);
    state.layoutLatched = boss && phase != MalygosPhase::None;

    float const angle = boss ? LandingAngle(boss) : MALYGOS_LANDING_ANGLES[0];
    state.layout.tank = MalygosP1Spot(angle, MALYGOS_MAINTANK_OFFSET);
    state.layout.stack = MalygosP1Spot(angle, MALYGOS_STACK_OFFSET);
    state.layout.hunter = MalygosP1Spot(angle, MALYGOS_HUNTER_OFFSET);
    state.layout.grip = MalygosP1Spot(angle, POWER_SPARK_GRIP_OFFSET);
    state.layout.flank = MalygosP1Spot(angle, MALYGOS_STACK_OFFSET, MALYGOS_FLANK_LATERAL);
    return state.layout;
}

MalygosP1Hold const& P1HoldOf(Player* bot, bool intro)
{
    return Once(ViewOf(bot).holds[intro ? 1 : 0],
                [bot, intro]
                {
                    SpeedKill* speedKill = ViewOf(bot).speedKill;
                    return speedKill ? SpeedKillHold(bot, *speedKill, intro) : NormalHold(bot, intro);
                });
}

bool IsBreathCarrier(Player* bot)
{
    return bot->HasAura(SPELL_ARCANE_BREATH_25) || bot->HasAura(SPELL_ARCANE_BREATH_10);
}

bool OwesFlank(Player* bot)
{
    if (bot->GetVehicle() || !InPhase<MalygosPhase::P1>(bot))
        return false;

    MalygosAggro const& aggro = AggroOf(bot);
    if (aggro.mainTank || (!aggro.victim && !IsBreathCarrier(bot)))
        return false;

    MalygosP1Hold const& hold = P1HoldOf(bot, false);
    return bot->GetDistance2d(hold.at.x, hold.at.y) > hold.tolerance;
}

bool HoldMalygosSpot(RaidWalkAction& act, Player* bot)
{
    MalygosView const& view = ViewOf(bot);
    if (bot->GetVehicle() || view.phase == MalygosPhase::None || view.phase == MalygosPhase::P3)
        return false;

    std::optional<Point>& follow = MemoryOf(bot).follow;
    if (std::optional<AddsHold> const adds = SpeedKillAddsHold(bot, follow.has_value()))
        return TakeAddsHold(act, bot, *adds);
    follow.reset();

    bool const intro = view.phase == MalygosPhase::Transition && BossOf(bot) && BossOf(bot)->IsFullHealth();
    if (view.phase != MalygosPhase::P1 && !intro)
    {
        Point const& center = MALYGOS_CENTER_POSITION;
        float const out = bot->GetDistance2d(center.x, center.y);
        float const inner = MALYGOS_ANTIFALL_RADIUS - MALYGOS_ANTIFALL_INSET;
        return out > MALYGOS_ANTIFALL_RADIUS &&
               GoTo(act, bot, {center.x + (bot->GetPositionX() - center.x) / out * inner,
                               center.y + (bot->GetPositionY() - center.y) / out * inner});
    }

    if (SpeedKillStandsStill(bot))
        return false;

    MalygosP1Hold const& hold = P1HoldOf(bot, intro);
    if (bot->GetDistance2d(hold.at.x, hold.at.y) > hold.tolerance)
    {
        bool const urgent = hold.job == MalygosP1Job::Breath || hold.job == MalygosP1Job::Aggro;
        return GoTo(act, bot, hold.at,
                    urgent ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT);
    }

    bool const faces = hold.job == MalygosP1Job::Tank || hold.job == MalygosP1Job::Flank ||
                       hold.job == MalygosP1Job::Aggro;
    if (faces && BossOf(bot))
        ServerFacade::instance().SetFacingTo(bot, BossOf(bot));
    return false;
}

bool FightMalygos(RaidTankAction& act, Player* bot)
{
    Unit* boss = BossOf(bot);
    if (!boss || PlayerbotAI::IsHeal(bot))
        return false;

    Unit* spark = SparkToKill(bot);
    if (!spark && SpeedKillHoldsFire(bot))
    {
        StopAttackingTarget(bot, boss);
        return false;
    }

    Unit* target = spark ? spark : boss;
    if (CurrentTargetOf(bot) != target)
        return act.Attack(target);
    if (ViewOf(bot).speedKill && bot->GetVictim() != target)
        act.Attack(target);
    return false;
}

bool IsLivePowerSpark(Unit* spark)
{
    return spark->IsAlive() && !spark->HasUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
}

bool SparkInReach(Player* bot, Unit* spark, Unit* current)
{
    return PlayerbotAI::IsRanged(bot)
               ? bot->IsWithinCombatRange(spark, sPlayerbotAIConfig.SpellDistance)
               : bot->IsWithinMeleeRange(spark, current == spark ? POWER_SPARK_MELEE_STICKY : 0.0f);
}

bool AnyLiveSpark(Player* bot) { return InPhase<MalygosPhase::P1>(bot) && !LiveSparks(bot).empty(); }

bool OwesSparkPull(Player* bot) { return SparkToGrip(bot) || SparkToSnare(bot); }

bool PullPowerSpark(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    if (Unit* gripped = SparkToGrip(bot))
    {
        Point const grip = P1LayoutOf(bot).grip;
        if (bot->GetDistance2d(grip.x, grip.y) <= POWER_SPARK_GRIP_TOLERANCE &&
            botAI->CanCastSpell(SPELL_DEATH_GRIP, gripped))
            return botAI->CastSpell(SPELL_DEATH_GRIP, gripped);
    }

    Unit* snared = SparkToSnare(bot);
    return snared && botAI->CanCastSpell(SPELL_CHAINS_OF_ICE, snared) &&
           botAI->CastSpell(SPELL_CHAINS_OF_ICE, snared);
}

bool OwesSparkKill(Player* bot)
{
    Unit* spark = SparkToKill(bot);
    return spark && CurrentTargetOf(bot) != spark;
}

bool KillPowerSpark(RaidTankAction& act, Player* bot) { return OwesSparkKill(bot) && act.Attack(SparkToKill(bot)); }

void UpdateThreatBrake(Player* bot)
{
    MalygosView& view = ViewOf(bot);
    bool const held = view.braked;
    view.braked = false;
    if (!bot->GetVehicle() && view.phase == MalygosPhase::P1)
    {
        Unit* boss = BossOf(bot);
        Player* tank = MainTankOf(bot);
        if (boss && tank && tank != bot && boss->GetHealthPct() >= MALYGOS_PHASE_2_HEALTH_PCT &&
            !SpeedKillReleased(bot) && IsRaidDpsBot(bot))
        {
            float const top = boss->GetThreatMgr().GetThreat(tank);
            float const own = boss->GetThreatMgr().GetThreat(bot);
            float const share = SpeedKillOpens(bot)
                                    ? (held ? SPEED_KILL_OPENING_THREAT_RELEASE : SPEED_KILL_OPENING_THREAT_CAP)
                                    : (held ? MALYGOS_THREAT_RELEASE : MALYGOS_THREAT_CAP);
            view.braked = top > 0.0f && own > 0.0f && own >= share * top;
        }
    }

    if (view.braked && !held)
        StateFor(bot).threatBrake.insert(bot->GetGUID());
    else if (!view.braked && held)
        StateFor(bot).threatBrake.erase(bot->GetGUID());
}

void ForgetPull(Player* bot)
{
    MalygosInstanceState& state = StateFor(bot);
    state.phaseAt = 0;
    state.phase = MalygosPhase::None;
    state.layoutLatched = false;
    state.threatBrake.clear();
}

bool BrakeVetoes(Player* bot, Action* action, RaidSplashCache& splash)
{
    if (!ViewOf(bot).braked || splash.Of(action).heal)
        return false;

    Unit* boss = BossOf(bot);
    if (!boss)
        return false;

    Unit* aimed = AimOf(bot, action);
    return aimed == boss ||
           (IsRaidAreaDamage(AiOf(bot), action, splash) && InAreaThreatReach(bot, boss, aimed));
}

bool TricksVetoes(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (!bot->IsClass(CLASS_ROGUE) ||
        (!InPhase<MalygosPhase::P1>(bot) && !InPhase<MalygosPhase::Transition>(bot)) ||
        !dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action))
        return false;

    Player* tank = MainTankOf(bot);
    return !tank || action->GetTarget() != tank;
}
}
