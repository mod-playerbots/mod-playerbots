/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EoEEncounter_Malygos.h"
#include "CellImpl.h"
#include "EncounterHelpers.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidInstanceState.h"
#include "SpellAuraEffects.h"
#include "Timer.h"
#include "Vehicle.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <unordered_map>

namespace
{
constexpr uint32 EOE_PHASE_CACHE_MS = 500;
constexpr uint32 EOE_CREATURE_CACHE_MS = 300;

constexpr float EOE_CACHE_SWEEP_RADIUS = 120.0f;
constexpr float EOE_BOSS_FALLBACK_SWEEP = 250.0f;
constexpr float MALYGOS_BEARING_DEADZONE = 1.0f;

struct PhaseCacheEntry
{
    uint32 at;
    MalygosPhase phase;
};

struct CreatureCacheEntry
{
    uint32 at = 0;
    std::vector<ObjectGuid> guids;
};

struct LayoutCacheEntry
{
    uint32 at = 0;
    bool latched = false;
    MalygosP1Layout layout;
};

struct MalygosInstanceState
{
    PhaseCacheEntry phase{0, MalygosPhase::None};
    ObjectGuid boss;
    LayoutCacheEntry layout;
    std::unordered_map<uint32 /*entry*/, CreatureCacheEntry> creatures;
    GuidUnorderedSet threatBrake;
};

RaidInstanceState<MalygosInstanceState> malygosStates;

MalygosInstanceState& MalygosStateFor(Player* bot) { return malygosStates.For(bot->GetInstanceId()); }

struct CreaturesOfEntryNearPoint
{
    CreaturesOfEntryNearPoint(uint32 entry, float x, float y, float range)
        : _entry(entry), _x(x), _y(y), _range(range)
    {
    }

    bool operator()(Creature* creature) const
    {
        return creature->GetEntry() == _entry && creature->GetExactDist2d(_x, _y) <= _range;
    }

    uint32 _entry;
    float _x;
    float _y;
    float _range;
};

std::vector<ObjectGuid> const& GetEoECreatureGuids(Player* bot, uint32 entry)
{
    static std::vector<ObjectGuid> const none;
    if (bot->GetMapId() != EOE_MAP_ID)
        return none;

    uint32 const now = getMSTime();
    CreatureCacheEntry& cached = MalygosStateFor(bot).creatures[entry];
    if (!cached.at || getMSTimeDiff(cached.at, now) >= EOE_CREATURE_CACHE_MS)
    {
        cached.at = now;
        cached.guids.clear();

        float const centreX = MALYGOS_CENTER_POSITION.first;
        float const centreY = MALYGOS_CENTER_POSITION.second;

        std::list<Creature*> found;
        CreaturesOfEntryNearPoint check(entry, centreX, centreY, EOE_CACHE_SWEEP_RADIUS);
        Acore::CreatureListSearcher<CreaturesOfEntryNearPoint> searcher(bot, found, check);
        Cell::VisitObjects(centreX, centreY, bot->GetMap(), searcher, EOE_CACHE_SWEEP_RADIUS);

        for (Creature* creature : found)
        {
            if (creature->IsAlive())
                cached.guids.push_back(creature->GetGUID());
        }
    }

    return cached.guids;
}

std::pair<float, float> MalygosP1Spot(float angle, float offset, float lateral = 0.0f)
{
    return {MALYGOS_CENTER_POSITION.first + std::cos(angle) * offset - std::sin(angle) * lateral,
            MALYGOS_CENTER_POSITION.second + std::sin(angle) * offset + std::cos(angle) * lateral};
}

bool IsLivePowerSpark(Unit* spark)
{
    return spark->IsAlive() && !spark->HasUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE));
}

float Distance(float x, float y, std::pair<float, float> const& spot)
{
    return std::hypot(x - spot.first, y - spot.second);
}

bool OutsideBreathCone(float x, float y, Unit* boss, std::pair<float, float> const& tank)
{
    float const bossX = boss->GetPositionX();
    float const bossY = boss->GetPositionY();
    float const toBoss = std::hypot(x - bossX, y - bossY);
    if (toBoss > MALYGOS_BREATH_RANGE + POWER_SPARK_POOL_TOLERANCE)
        return true;
    if (toBoss <= POWER_SPARK_POOL_TOLERANCE)
        return false;

    float const off = std::fabs(std::remainder(
        std::atan2(y - bossY, x - bossX) - std::atan2(tank.second - bossY, tank.first - bossX), EOE_TWO_PI));
    float const spread = std::asin(POWER_SPARK_POOL_TOLERANCE / toBoss) + POWER_SPARK_POOL_CONE_MARGIN;
    return off > MALYGOS_BREATH_HALF_ANGLE + spread;
}

bool PoolSpotUsable(float x, float y, Unit* boss, MalygosP1Layout const& layout)
{
    return Distance(x, y, MALYGOS_CENTER_POSITION) <= MALYGOS_PLATFORM_SPOT_RADIUS &&
           Distance(x, y, layout.tank) >= POWER_SPARK_POOL_CLEARANCE &&
           Distance(x, y, layout.flank) >= POWER_SPARK_POOL_CLEARANCE && OutsideBreathCone(x, y, boss, layout.tank);
}

bool FindPowerSparkPool(Player* bot, Unit* boss, MalygosP1Layout const& layout, std::pair<float, float> const& stack,
                        std::pair<float, float>& out)
{
    bool const melee = !PlayerbotAI::IsRanged(bot);
    float const bossX = boss->GetPositionX();
    float const bossY = boss->GetPositionY();
    float const meleeLimit = bot->GetMeleeRange(boss) - POWER_SPARK_POOL_TOLERANCE - POWER_SPARK_POOL_MELEE_MARGIN;

    bool found = false;
    float best = POWER_SPARK_POOL_STACK_REACH;
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, NPC_POWER_SPARK))
    {
        Unit* corpse = ObjectAccessor::GetUnit(*bot, guid);
        if (!corpse || IsLivePowerSpark(corpse))
            continue;

        Aura const* pool = corpse->GetAura(SPELL_POWER_SPARK_GROUND_BUFF);
        if (!pool || pool->GetDuration() < static_cast<int32>(POWER_SPARK_POOL_MIN_MS))
            continue;

        float const corpseX = corpse->GetPositionX();
        float const corpseY = corpse->GetPositionY();
        float const toBoss = std::hypot(bossX - corpseX, bossY - corpseY);

        float shift = 0.0f;
        if (melee)
        {
            shift = std::max(0.0f, toBoss - meleeLimit);
            if (shift > POWER_SPARK_POOL_SHIFT)
                continue;
        }

        float x = corpseX;
        float y = corpseY;
        if (shift > 0.0f && toBoss > EOE_DIRECTION_EPSILON)
        {
            x += (bossX - corpseX) / toBoss * shift;
            y += (bossY - corpseY) / toBoss * shift;
        }

        float const fromStack = Distance(x, y, stack);
        if (fromStack > best || !PoolSpotUsable(x, y, boss, layout))
            continue;

        best = fromStack;
        out = {x, y};
        found = true;
    }
    return found;
}
}

void GetEoECreatures(Player* bot, uint32 entry, std::vector<Unit*>& out)
{
    out.clear();
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, entry))
    {
        Unit* unit = ObjectAccessor::GetUnit(*bot, guid);
        if (unit && unit->IsAlive())
            out.push_back(unit);
    }
}

Unit* GetNearestEoECreature(Player* bot, uint32 entry, float maxDist)
{
    Unit* closest = nullptr;
    float closestDist = maxDist;
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, entry))
    {
        Unit* unit = ObjectAccessor::GetUnit(*bot, guid);
        if (!unit || !unit->IsAlive())
            continue;

        float dist = bot->GetExactDist2d(unit);
        if (dist <= closestDist)
        {
            closestDist = dist;
            closest = unit;
        }
    }
    return closest;
}

bool AnyEoECreature(Player* bot, uint32 entry)
{
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, entry))
    {
        Unit* unit = ObjectAccessor::GetUnit(*bot, guid);
        if (unit && unit->IsAlive())
            return true;
    }
    return false;
}

Unit* GetMalygos(Player* bot)
{
    ObjectGuid& cached = MalygosStateFor(bot).boss;
    if (!cached.IsEmpty())
    {
        if (Unit* boss = ObjectAccessor::GetUnit(*bot, cached))
        {
            if (boss->IsAlive())
                return boss;
        }

        cached.Clear();
    }

    if (InstanceScript* instance = bot->GetInstanceScript())
    {
        if (Creature* boss = instance->GetCreature(EOE_DATA_MALYGOS))
        {
            if (!boss->IsAlive())
                return nullptr;

            cached = boss->GetGUID();
            return boss;
        }
    }

    Unit* boss = bot->FindNearestCreature(NPC_MALYGOS, EOE_BOSS_FALLBACK_SWEEP, true);
    if (boss)
        cached = boss->GetGUID();
    return boss;
}

MalygosPhase GetMalygosPhase(Player* bot)
{
    if (bot->GetMapId() != EOE_MAP_ID)
        return MalygosPhase::None;

    Unit* drake = bot->GetVehicleBase();
    if (drake && drake->GetEntry() == NPC_WYRMREST_SKYTALON)
        return MalygosPhase::P3;

    uint32 const now = getMSTime();
    PhaseCacheEntry& cached = MalygosStateFor(bot).phase;
    if (cached.at && getMSTimeDiff(cached.at, now) < EOE_PHASE_CACHE_MS)
        return cached.phase;
    cached.at = now;
    cached.phase = MalygosPhase::None;

    Unit* boss = GetMalygos(bot);
    if (!boss || !boss->IsInCombat())
        return MalygosPhase::None;

    if (AnyEoECreature(bot, NPC_NEXUS_LORD) || AnyEoECreature(bot, NPC_SCION_OF_ETERNITY))
    {
        cached.phase = MalygosPhase::P2;
        return cached.phase;
    }

    if (!boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
    {
        cached.phase = MalygosPhase::P1;
        return cached.phase;
    }

    cached.phase = MalygosPhase::Transition;
    return cached.phase;
}

MalygosAggro const& GetMalygosAggro(PlayerbotAI* botAI)
{
    thread_local PlayerbotAI* cachedFor = nullptr;
    thread_local uint32 cachedAtMs = 0;
    thread_local MalygosAggro cached;

    uint32 const now = getMSTime();
    if (cachedFor != botAI || cachedAtMs != now || !cachedAtMs)
    {
        cachedFor = botAI;
        cachedAtMs = now;

        Player* bot = botAI->GetBot();
        Unit* boss = GetMalygos(bot);
        Unit* victim = boss ? boss->GetVictim() : nullptr;
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;

        cached.mainTank = PlayerbotAI::IsMainTank(bot);
        cached.victim = victim == bot;
        cached.victimIsTank = victimPlayer && PlayerbotAI::IsTank(victimPlayer);
    }

    return cached;
}

MalygosP1Layout const& GetMalygosP1Layout(Player* bot)
{
    LayoutCacheEntry& cached = MalygosStateFor(bot).layout;
    uint32 const now = getMSTime();
    if (cached.at && getMSTimeDiff(cached.at, now) >= EOE_LATCH_STALE_MS)
        cached.latched = false;
    cached.at = now;

    MalygosPhase const phase = GetMalygosPhase(bot);
    if (phase == MalygosPhase::None)
        cached.latched = false;
    else if (cached.latched)
        return cached.layout;

    float angle = MALYGOS_LANDING_ANGLES[0];
    if (Unit* boss = GetMalygos(bot))
    {
        float const dx = boss->GetPositionX() - MALYGOS_CENTER_POSITION.first;
        float const dy = boss->GetPositionY() - MALYGOS_CENTER_POSITION.second;
        if (std::fabs(dx) > MALYGOS_BEARING_DEADZONE || std::fabs(dy) > MALYGOS_BEARING_DEADZONE)
        {
            float const bearing = std::atan2(dy, dx);
            float closest = std::numeric_limits<float>::max();
            for (uint8 i = 0; i < MALYGOS_LANDING_ANGLE_COUNT; ++i)
            {
                float diff = std::fabs(std::remainder(bearing - MALYGOS_LANDING_ANGLES[i], EOE_TWO_PI));
                if (diff < closest)
                {
                    closest = diff;
                    angle = MALYGOS_LANDING_ANGLES[i];
                }
            }
        }

        cached.latched = phase != MalygosPhase::None;
    }

    cached.layout.tank = MalygosP1Spot(angle, MALYGOS_MAINTANK_OFFSET);
    cached.layout.stack = MalygosP1Spot(angle, MALYGOS_STACK_OFFSET);
    cached.layout.hunter = MalygosP1Spot(angle, MALYGOS_HUNTER_OFFSET);
    cached.layout.grip = MalygosP1Spot(angle, POWER_SPARK_GRIP_OFFSET);
    cached.layout.flank = MalygosP1Spot(angle, MALYGOS_STACK_OFFSET, MALYGOS_FLANK_LATERAL);
    return cached.layout;
}

bool IsMalygosBreathCarrier(Player* bot)
{
    return bot->HasAura(SPELL_ARCANE_BREATH_25) || bot->HasAura(SPELL_ARCANE_BREATH_10);
}

bool MalygosOwesFlank(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetVehicle() || GetMalygosPhase(bot) != MalygosPhase::P1)
        return false;

    MalygosAggro const& aggro = GetMalygosAggro(botAI);
    if (aggro.mainTank || (!aggro.victim && !IsMalygosBreathCarrier(bot)))
        return false;

    MalygosP1Hold const hold = ResolveMalygosP1Hold(botAI, false);
    return bot->GetDistance2d(hold.x, hold.y) > hold.tolerance;
}

MalygosP1Hold ResolveMalygosP1Hold(PlayerbotAI* botAI, bool intro)
{
    Player* bot = botAI->GetBot();
    MalygosP1Layout const& layout = GetMalygosP1Layout(bot);
    MalygosAggro const& aggro = GetMalygosAggro(botAI);
    Unit* boss = GetMalygos(bot);

    MalygosP1Hold hold;
    auto const place = [&hold](std::pair<float, float> const& spot, MalygosP1Job job, float tolerance)
    {
        hold.x = spot.first;
        hold.y = spot.second;
        hold.job = job;
        hold.tolerance = tolerance;
    };

    std::pair<float, float> stack = layout.stack;
    if (!intro && boss)
    {
        float const bossDist = boss->GetExactDist2d(stack.first, stack.second);
        if (bossDist > MALYGOS_MELEE_HOLD_DISTANCE)
        {
            float const bossX = boss->GetPositionX();
            float const bossY = boss->GetPositionY();
            stack = {bossX + (stack.first - bossX) / bossDist * MALYGOS_MELEE_HOLD_DISTANCE,
                     bossY + (stack.second - bossY) / bossDist * MALYGOS_MELEE_HOLD_DISTANCE};
        }
    }

    std::pair<float, float> pool;
    if (aggro.mainTank)
        place(layout.tank, MalygosP1Job::Tank, MALYGOS_P1_POSITION_TOLERANCE);
    else if (!intro && IsMalygosBreathCarrier(bot))
        place(layout.flank, MalygosP1Job::Breath, MALYGOS_FLANK_TOLERANCE);
    else if (!intro && aggro.victim)
        place(layout.flank, MalygosP1Job::Aggro, MALYGOS_FLANK_TOLERANCE);
    else if (PlayerbotAI::IsTank(bot))
        place(layout.flank, MalygosP1Job::Flank, MALYGOS_FLANK_TOLERANCE);
    else if (IsOnPowerSparkGripDuty(botAI))
        place(layout.grip, MalygosP1Job::Grip, POWER_SPARK_GRIP_TOLERANCE);
    else if (PlayerbotAI::IsRangedDps(bot) && bot->IsClass(CLASS_HUNTER))
        place(layout.hunter, MalygosP1Job::Hunter, MALYGOS_P1_POSITION_TOLERANCE);
    else if (!intro && boss && IsRaidDpsBot(bot) && FindPowerSparkPool(bot, boss, layout, stack, pool))
        place(pool, MalygosP1Job::Pool, POWER_SPARK_POOL_TOLERANCE);
    else
        place(stack, MalygosP1Job::Stack, MALYGOS_P1_POSITION_TOLERANCE);

    return hold;
}

void UpdateMalygosThreatBrake(Player* bot)
{
    MalygosInstanceState& state = MalygosStateFor(bot);
    bool const held = state.threatBrake.count(bot->GetGUID()) != 0;

    bool braked = false;
    if (!bot->GetVehicle() && GetMalygosPhase(bot) == MalygosPhase::P1 && IsRaidDpsBot(bot))
    {
        Unit* boss = GetMalygos(bot);
        Player* tank = EncounterHelpers::GetGroupMainTank(bot);
        if (boss && tank && tank != bot)
        {
            float const top = boss->GetThreatMgr().GetThreat(tank);
            float const own = boss->GetThreatMgr().GetThreat(bot);
            float const share = held ? MALYGOS_THREAT_RELEASE : MALYGOS_THREAT_CAP;
            braked = top > 0.0f && own > 0.0f && own >= share * top;
        }
    }

    if (braked && !held)
        state.threatBrake.insert(bot->GetGUID());
    else if (!braked && held)
        state.threatBrake.erase(bot->GetGUID());
}

bool MalygosThreatBraked(Player* bot)
{
    MalygosInstanceState* state = malygosStates.Find(bot->GetInstanceId());
    return state && state->threatBrake.count(bot->GetGUID()) != 0;
}

void ReleaseMalygosThreatBrake(Player* bot)
{
    if (MalygosInstanceState* state = malygosStates.Find(bot->GetInstanceId()))
        state->threatBrake.clear();
}

void GetLivePowerSparks(Player* bot, std::vector<Unit*>& out)
{
    out.clear();
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, NPC_POWER_SPARK))
    {
        Unit* spark = ObjectAccessor::GetUnit(*bot, guid);
        if (spark && IsLivePowerSpark(spark))
            out.push_back(spark);
    }
}

bool AnyLivePowerSpark(Player* bot)
{
    for (ObjectGuid const& guid : GetEoECreatureGuids(bot, NPC_POWER_SPARK))
    {
        Unit* spark = ObjectAccessor::GetUnit(*bot, guid);
        if (spark && IsLivePowerSpark(spark))
            return true;
    }
    return false;
}

Unit* GetNearestPowerSparkTo(PlayerbotAI* botAI, float x, float y)
{
    std::vector<Unit*> sparks;
    GetLivePowerSparks(botAI->GetBot(), sparks);

    Unit* closest = nullptr;
    float closestDist = std::numeric_limits<float>::max();
    for (Unit* spark : sparks)
    {
        float const dist = spark->GetExactDist2d(x, y);
        if (dist < closestDist)
        {
            closestDist = dist;
            closest = spark;
        }
    }
    return closest;
}

Unit* GetPowerSparkToKill(PlayerbotAI* botAI, Unit* currentTarget)
{
    Player* bot = botAI->GetBot();

    std::vector<Unit*> sparks;
    GetLivePowerSparks(bot, sparks);
    if (sparks.empty())
        return nullptr;

    Unit* boss = GetMalygos(bot);
    bool const ranged = PlayerbotAI::IsRanged(bot);

    Unit* best = nullptr;
    float bestBossDist = std::numeric_limits<float>::max();
    for (Unit* spark : sparks)
    {
        bool inReach;
        if (ranged)
            inReach = bot->IsWithinCombatRange(spark, sPlayerbotAIConfig.SpellDistance);
        else
            inReach = bot->IsWithinMeleeRange(spark, currentTarget == spark ? POWER_SPARK_MELEE_STICKY : 0.0f);

        if (!inReach)
            continue;

        float const bossDist = boss ? boss->GetExactDist2d(spark) : bot->GetExactDist2d(spark);
        if (bossDist < bestBossDist)
        {
            bestBossDist = bossDist;
            best = spark;
        }
    }
    return best;
}

Unit* GetPowerSparkToSnare(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsClass(CLASS_DEATH_KNIGHT) || bot->GetVehicle())
        return nullptr;

    uint32 const chainsId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "chains of ice")->Get();
    if (!chainsId || !bot->HasSpell(chainsId) || bot->GetSpellHistory()->HasCooldown(chainsId))
        return nullptr;

    std::vector<Unit*> sparks;
    GetLivePowerSparks(bot, sparks);

    Unit* best = nullptr;
    float bestDist = POWER_SPARK_SNARE_RADIUS;
    for (Unit* spark : sparks)
    {
        if (spark->HasAura(chainsId))
            continue;

        float const dist = bot->GetExactDist2d(spark);
        if (dist < bestDist)
        {
            bestDist = dist;
            best = spark;
        }
    }
    return best;
}

bool IsOnPowerSparkGripDuty(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsClass(CLASS_DEATH_KNIGHT) || bot->GetVehicle() || PlayerbotAI::IsTank(bot))
        return false;

    uint32 const gripId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "death grip")->Get();
    if (!gripId || !bot->HasSpell(gripId) || bot->GetSpellHistory()->HasCooldown(gripId))
        return false;

    Unit* boss = GetMalygos(bot);
    if (!boss)
        return false;

    std::pair<float, float> const& grip = GetMalygosP1Layout(bot).grip;
    if (boss->GetExactDist2d(grip.first, grip.second) < POWER_SPARK_GRIP_SAFE_BOSS_DISTANCE)
        return false;

    Unit* spark = GetNearestPowerSparkTo(botAI, grip.first, grip.second);
    return spark && spark->GetExactDist2d(grip.first, grip.second) <= POWER_SPARK_GRIP_ENGAGE_RADIUS;
}

float GetBubbleShrinkFactor(Unit* bubble)
{
    if (!bubble)
        return 0.0f;

    Aura* aura = bubble->GetAura(SPELL_ARCANE_OVERLOAD_AURA);
    if (!aura)
    {
        return 1.0f;
    }

    uint32 ticks = 0;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        if (AuraEffect const* effect = aura->GetEffect(i))
            ticks = std::max(ticks, effect->GetTickNumber());
    }

    float factor = 1.0f - BUBBLE_SHRINK_PER_TICK * static_cast<float>(ticks + 1);
    return std::max(0.0f, factor);
}

bool IsSafelySheltered(Player* bot)
{
    if (!bot->HasAura(SPELL_ARCANE_OVERLOAD_PROTECTION))
        return false;

    Unit* current = GetNearestEoECreature(bot, NPC_ARCANE_OVERLOAD, BUBBLE_SEARCH_RADIUS);
    return current && GetBubbleShrinkFactor(current) >= BUBBLE_MIN_USABLE_FACTOR;
}

Unit* FindFreeHoverDisk(Player* bot)
{
    std::vector<Unit*> disks;
    GetEoECreatures(bot, NPC_HOVER_DISK, disks);

    Unit* closest = nullptr;
    float closestDist = DISK_MAX_WALK_DISTANCE;
    for (Unit* disk : disks)
    {
        if (disk->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        Vehicle* kit = disk->GetVehicleKit();
        if (!kit || !kit->GetAvailableSeatCount())
            continue;

        float dist = bot->GetExactDist2d(disk);
        if (dist < closestDist)
        {
            closestDist = dist;
            closest = disk;
        }
    }
    return closest;
}

bool IsEligibleDiskRider(Player* bot)
{
    return !PlayerbotAI::IsTank(bot) && PlayerbotAI::IsDps(bot) && !PlayerbotAI::IsRanged(bot);
}

bool AnyScionAlive(Player* bot)
{
    return AnyEoECreature(bot, NPC_SCION_OF_ETERNITY);
}
