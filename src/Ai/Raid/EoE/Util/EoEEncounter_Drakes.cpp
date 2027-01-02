/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "EoEEncounter_Drakes.h"
#include "CreatureAI.h"
#include "EoEEncounter_SpeedKill.h"
#include "MotionMaster.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace EyeOfEternity
{
namespace
{
constexpr uint32 EOE_HEALER_ROSTER_CACHE_MS = 2000;

struct DrakeFixate
{
    uint32 at = 0;
    uint32 seen = 0;
};

struct Flyer
{
    ObjectGuid rider;
    Unit* drake = nullptr;
    bool heals = false;
};

struct DrakeInstanceState
{
    uint32 stackAt = 0;
    float stackAngle = DRAKE_STACK_ANGLE;
    uint32 healersAt = 0;
    std::vector<ObjectGuid> healers;
    uint32 flightTick = 0;
    Group* flightGroup = nullptr;
    std::vector<Flyer> flight;
    std::unordered_map<ObjectGuid, DrakeFixate> fixates;
};

RaidInstanceState<DrakeInstanceState> drakeStates;

DrakeInstanceState& StateFor(Player* bot) { return drakeStates.For(bot->GetInstanceId()); }

std::optional<Point> FindDrakeStack(Player* bot, Unit* drake)
{
    Unit* boss = BossOf(bot);
    if (!boss)
        return std::nullopt;

    DrakeInstanceState& state = StateFor(bot);
    uint32 const now = getMSTime();
    if (state.stackAt && getMSTimeDiff(state.stackAt, now) >= EOE_LATCH_STALE_MS)
    {
        state.stackAt = 0;
        state.stackAngle = DRAKE_STACK_ANGLE;
    }
    if (!state.stackAt && ViewOf(bot).burned)
        state.stackAngle = Bearing(At(boss), At(drake));
    state.stackAt = now;

    std::vector<Unit*> const& fields = CreaturesOf(bot, NPC_STATIC_FIELD);
    float widest = 0.0f;
    float best = state.stackAngle;
    for (uint8 i = 0; i <= DRAKE_RING_HEADINGS; ++i)
    {
        float const angle = state.stackAngle + static_cast<float>(i) * (EOE_TWO_PI / DRAKE_RING_HEADINGS);
        Point const spot = Ahead(At(boss), angle, DRAKE_STACK_RADIUS);
        float clearance = std::numeric_limits<float>::max();
        for (Unit* field : fields)
            clearance = std::min(clearance, field->GetExactDist2d(spot.x, spot.y));

        if (clearance > widest)
        {
            widest = clearance;
            best = angle;
        }
        if (clearance >= STATIC_FIELD_CLEARANCE)
            break;
    }

    state.stackAngle = std::remainder(best, EOE_TWO_PI);
    return Ahead(At(boss), best, DRAKE_STACK_RADIUS);
}

Point NextLeg(Unit* drake, Unit* boss, Point to)
{
    if (!boss)
        return to;

    Point const center = At(boss);
    float const from = Bearing(center, At(drake));
    float turn = std::remainder(Bearing(center, to) - from, EOE_TWO_PI);
    bool const onRing = std::fabs(Distance(At(drake), center) - DRAKE_STACK_RADIUS) <= DRAKE_STACK_TOLERANCE;
    if (onRing && turn < -DRAKE_APPROACH_ARC)
        turn += EOE_TWO_PI;

    return std::fabs(turn) <= DRAKE_APPROACH_ARC
               ? to
               : Ahead(center, from + std::copysign(DRAKE_APPROACH_ARC, turn), DRAKE_STACK_RADIUS);
}

bool FormUpOnMaster(Player* bot, Unit* drake)
{
    Player* master = AiOf(bot)->GetMaster();
    Unit* lead = master && master->IsInMap(bot) ? master->GetVehicleBase() : nullptr;
    if (!lead || drake->GetExactDist(lead) <= DRAKE_FORMUP_RADIUS)
        return false;

    uint8 const raiders = IsRaid25Man(bot) ? EOE_RAID_SIZE_25MAN : EOE_RAID_SIZE_10MAN;
    float const quarter = static_cast<float>(M_PI_2);
    float const angle = static_cast<float>(AiOf(bot)->GetGroupSlotIndex(bot)) * (EOE_TWO_PI - quarter) /
                            static_cast<float>(raiders) + quarter;
    drake->SetCanFly(true);
    drake->GetMotionMaster()->MoveFollow(lead, DRAKE_FORMUP_SPREAD, angle);
    drake->SendMovementFlagUpdate();
    return true;
}

int32 PowerCost(Unit* drake, SpellInfo const* info)
{
    return info && info->PowerType < static_cast<uint32>(MAX_POWERS)
               ? std::max(0, info->CalcPowerCost(drake, info->GetSchoolMask()))
               : 0;
}

bool Affords(Unit* drake, uint32 spellId, bool keepsShield)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    int32 const cost = PowerCost(drake, info);
    int32 const kept = keepsShield ? PowerCost(drake, sSpellMgr->GetSpellInfo(SPELL_FLAME_SHIELD)) : 0;
    return info && (!cost || static_cast<int32>(drake->GetPower(Powers(info->PowerType))) >= cost + kept);
}

uint32 LifeBurstLeftMs(Unit* drake)
{
    Aura* burst = drake->GetAura(SPELL_LIFE_BURST);
    return burst ? static_cast<uint32>(std::max(0, burst->GetDuration())) : 0;
}

std::optional<uint32> SurgeElapsedMs(Player* bot)
{
    if (!IsSurgeTarget(bot))
        return std::nullopt;

    DrakeFixate& fixate = StateFor(bot).fixates[bot->GetGUID()];
    uint32 const now = getMSTime();
    if (!fixate.at || getMSTimeDiff(fixate.seen, now) > DRAKE_FIXATE_GAP_MS ||
        getMSTimeDiff(fixate.at, now) >= SURGE_CYCLE_MS)
        fixate.at = now;
    fixate.seen = now;
    return getMSTimeDiff(fixate.at, now);
}

bool IsFixated(Player* bot)
{
    std::optional<uint32> const elapsed = SurgeElapsedMs(bot);
    return elapsed && *elapsed < SURGE_BEAM_END_MS;
}

std::vector<ObjectGuid> const& DrakeHealers(Player* bot)
{
    DrakeInstanceState& state = StateFor(bot);
    uint32 const now = getMSTime();
    if (state.healersAt && getMSTimeDiff(state.healersAt, now) < EOE_HEALER_ROSTER_CACHE_MS)
        return state.healers;

    std::vector<ObjectGuid> healers;
    std::vector<ObjectGuid> others;
    for (Player* member : Raiders(bot))
        (PlayerbotAI::IsHeal(member) ? healers : others).push_back(member->GetGUID());

    std::sort(healers.begin(), healers.end());
    std::sort(others.begin(), others.end());
    healers.insert(healers.end(), others.begin(), others.end());
    std::size_t const wanted = IsRaid25Man(bot) ? DRAKE_HEALERS_25MAN : DRAKE_HEALERS_10MAN;
    healers.resize(std::min(wanted, healers.size()));

    state.healersAt = now;
    state.healers = healers;
    return state.healers;
}

bool HealsDrakes(Player* bot, Player* member)
{
    if (!bot->GetGroup())
        return PlayerbotAI::IsHeal(member);

    std::vector<ObjectGuid> const& healers = DrakeHealers(bot);
    return std::find(healers.begin(), healers.end(), member->GetGUID()) != healers.end();
}

std::vector<Flyer> const& FlightOf(Player* bot)
{
    DrakeInstanceState& state = StateFor(bot);
    Group* group = bot->GetGroup();
    if (group && state.flightGroup == group && state.flightTick == WorldTick())
        return state.flight;

    state.flightTick = WorldTick();
    state.flightGroup = group;
    state.flight.clear();
    for (Player* rider : group ? Raiders(bot) : std::vector<Player*>{bot})
        if (Unit* drake = MountOf(rider, NPC_WYRMREST_SKYTALON))
            state.flight.push_back({rider->GetGUID(), drake, HealsDrakes(bot, rider)});
    return state.flight;
}

struct FlightNeeds
{
    uint8 worstPct = 100;
    uint32 worstMissing = 0;
    bool freshBurst = false;
    uint32 healersAhead = 0;
};

FlightNeeds LookOverFlight(Player* bot, Unit* own)
{
    FlightNeeds needs;
    for (auto const& [rider, drake, heals] : FlightOf(bot))
    {
        if (!drake->IsAlive())
            continue;

        uint32 const max = drake->GetMaxHealth();
        uint8 const pct = max ? static_cast<uint8>(drake->GetHealth() * 100 / max) : 100;
        if (pct < needs.worstPct)
        {
            needs.worstPct = pct;
            needs.worstMissing = max - drake->GetHealth();
        }
        if (drake == own)
            continue;

        if (LifeBurstLeftMs(drake) > DRAKE_LIFE_BURST_BUFF_MS - DRAKE_BURST_STAGGER_MS)
            needs.freshBurst = true;

        uint32 const energy = drake->GetPower(POWER_ENERGY);
        uint32 const ownEnergy = own->GetPower(POWER_ENERGY);
        if (heals && (energy > ownEnergy || (energy == ownEnergy && rider < bot->GetGUID())))
            ++needs.healersAhead;
    }
    return needs;
}

bool BurstsNow(Player* bot, Unit* drake)
{
    if (!Affords(drake, SPELL_LIFE_BURST, false))
        return false;

    FlightNeeds const needs = LookOverFlight(bot, drake);
    if (needs.worstPct <= DRAKE_BURST_EMERGENCY_PCT)
        return true;
    if (needs.freshBurst)
        return false;
    if (LifeBurstLeftMs(drake) < DRAKE_LIFE_BURST_REFRESH_MS)
        return true;

    uint32 const wanted = (needs.worstMissing + DRAKE_LIFE_BURST_HEAL - 1) / DRAKE_LIFE_BURST_HEAL;
    return needs.worstPct <= DRAKE_BURST_HEALTH_PCT && needs.healersAhead < wanted;
}

bool HealFlight(Player* bot, Unit* drake)
{
    PlayerbotAI* botAI = AiOf(bot);
    bool const fixated = IsFixated(bot);
    uint8 const combo = drake->GetComboPoints();
    if (fixated && !drake->HasAura(SPELL_FLAME_SHIELD))
    {
        if (combo >= DRAKE_LIFE_BURST_COMBO && Affords(drake, SPELL_LIFE_BURST, true))
            return botAI->CastVehicleSpell(SPELL_LIFE_BURST, drake);

        return combo < DRAKE_SHIELD_RESERVE_COMBO && botAI->CastVehicleSpell(SPELL_REVIVIFY, drake);
    }

    if (combo < DRAKE_LIFE_BURST_COMBO)
        return Affords(drake, SPELL_REVIVIFY, fixated) && botAI->CastVehicleSpell(SPELL_REVIVIFY, drake);
    if (BurstsNow(bot, drake))
        return botAI->CastVehicleSpell(SPELL_LIFE_BURST, drake);

    return drake->GetPower(POWER_ENERGY) >= DRAKE_HOLD_ENERGY_FLOOR &&
           botAI->CastVehicleSpell(SPELL_REVIVIFY, drake);
}

bool BurnMalygos(Player* bot, Unit* drake, Unit* boss)
{
    if (drake->GetExactDist(boss) > DRAKE_ATTACK_RANGE)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    auto const cast = [&](uint32 spellId)
    {
        return Affords(drake, spellId, false) && botAI->CanCastVehicleSpell(spellId, boss) &&
               botAI->CastVehicleSpell(spellId, boss);
    };

    bool const fixated = IsFixated(bot);
    if (SpeedKillFinishes(bot))
        return (!fixated || !drake->GetComboPoints() || Affords(drake, SPELL_FLAME_SPIKE, true)) &&
               cast(SPELL_FLAME_SPIKE);

    uint8 const combo = drake->GetComboPoints(boss);
    if (!fixated)
        return cast(combo >= DRAKE_ENGULF_COMBO ? SPELL_ENGULF_IN_FLAMES : SPELL_FLAME_SPIKE);
    if (drake->HasAura(SPELL_FLAME_SHIELD))
        return Affords(drake, SPELL_FLAME_SPIKE, true) && cast(SPELL_FLAME_SPIKE);
    if (combo >= DRAKE_ENGULF_SURGE_COMBO && Affords(drake, SPELL_ENGULF_IN_FLAMES, true))
        return cast(SPELL_ENGULF_IN_FLAMES);

    return combo < DRAKE_SHIELD_RESERVE_COMBO && cast(SPELL_FLAME_SPIKE);
}
}

bool FlyDrake(RaidWalkAction& /*act*/, Player* bot)
{
    Unit* drake = MountOf(bot, NPC_WYRMREST_SKYTALON);
    if (!drake)
        return false;

    MalygosMemory& memory = MemoryOf(bot);
    if (!memory.drakeStackAtMs || GetMSTimeDiffToNow(memory.drakeStackAtMs) >= DRAKE_STACK_RECALC_MS)
    {
        memory.drakeStack = FindDrakeStack(bot, drake);
        memory.drakeStackAtMs = getMSTime();
    }
    if (!memory.drakeStack)
        return FormUpOnMaster(bot, drake);

    Unit* boss = BossOf(bot);
    MotionMaster* mm = drake->GetMotionMaster();
    Point const stack = *memory.drakeStack;
    std::optional<Point>& sentTo = memory.drakeSentTo;
    if (drake->GetExactDist(stack.x, stack.y, MALYGOS_P3_BOSS_Z) > DRAKE_STACK_TOLERANCE)
    {
        bool const underWay = sentTo && std::fabs(stack.x - sentTo->x) < DRAKE_DESTINATION_EPSILON &&
                              std::fabs(stack.y - sentTo->y) < DRAKE_DESTINATION_EPSILON &&
                              mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE;
        if (!underWay)
        {
            Point const leg = NextLeg(drake, boss, stack);
            drake->SetCanFly(true);
            mm->Clear(false);
            mm->MovePoint(0, leg.x, leg.y, MALYGOS_P3_BOSS_Z, FORCED_MOVEMENT_NONE, 0.0f, 0.0f,
                          /*generatePath*/ false, /*forceDestination*/ true);
            drake->SendMovementFlagUpdate();
            sentTo = stack;
        }
        return true;
    }

    sentTo.reset();
    if (mm->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE)
    {
        mm->Clear(false);
        mm->MoveIdle();
        drake->SendMovementFlagUpdate();
    }
    if (boss && !drake->HasInArc(CAST_ANGLE_IN_FRONT, boss))
        drake->SetFacingToObject(boss);
    return false;
}

bool FightFromDrake(Player* bot)
{
    Unit* boss = BossOf(bot);
    Unit* drake = MountOf(bot, NPC_WYRMREST_SKYTALON);
    if (!boss || !drake)
        return false;

    return !SpeedKillFinishes(bot) && HealsDrakes(bot, bot) ? HealFlight(bot, drake) : BurnMalygos(bot, drake, boss);
}

bool IsSurgeTarget(Player* bot)
{
    Unit* drake = MountOf(bot, NPC_WYRMREST_SKYTALON);
    Creature* boss = drake && BossOf(bot) ? BossOf(bot)->ToCreature() : nullptr;
    if (!boss || !boss->AI())
        return false;

    for (uint8 i = 0; i < EOE_NUM_MAX_SURGE_TARGETS; ++i)
        if (boss->AI()->GetGUID(EOE_DATA_FIRST_SURGE_TARGET_GUID + i) == drake->GetGUID())
            return true;

    return false;
}

bool ShieldFromSurge(Player* bot)
{
    Unit* drake = MountOf(bot, NPC_WYRMREST_SKYTALON);
    // keep above the shield check, it restamps the fixate clock or the next pick reads as this one
    std::optional<uint32> const elapsed = drake ? SurgeElapsedMs(bot) : std::nullopt;
    if (!elapsed || drake->HasAura(SPELL_FLAME_SHIELD))
        return false;

    uint8 const combo = drake->GetComboPoints();
    uint32 const cover = DRAKE_SHIELD_BASE_MS + combo * DRAKE_SHIELD_MS_PER_COMBO;
    uint32 const castAt = std::min(cover >= SURGE_BEAM_END_MS ? 0u : SURGE_BEAM_END_MS - cover, SURGE_BEAM_DELAY_MS);
    bool const waits = *elapsed < castAt || (combo > DRAKE_SHIELD_MAX_COMBO && *elapsed < SURGE_BEAM_DELAY_MS);
    if (combo && !waits && Affords(drake, SPELL_FLAME_SHIELD, false))
        AiOf(bot)->CastVehicleSpell(SPELL_FLAME_SHIELD, drake);
    return false;
}
}
