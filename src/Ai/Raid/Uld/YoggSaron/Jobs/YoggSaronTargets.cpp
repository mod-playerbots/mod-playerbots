/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTargets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronPile.h"
#include "YoggSaronSara.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronBrain.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronTanks.h"
#include "YoggSaronPhase3.h"

namespace UldYoggSaron
{
namespace
{
struct AnyUnitOfEntriesInRangeCheck
{
    Acore::AnyUnitInObjectRangeCheck inRange;
    uint32 const* entries;
    size_t count;

    bool operator()(Unit* unit)
    {
        return std::find(entries, entries + count, unit->GetEntry()) != entries + count && inRange(unit);
    }
};

bool IsYoggSaronFocusedGuardian(Unit* unit)
{
    uint32 const entry = unit->GetEntry();

    return entry == NPC_GUARDIAN_OF_YS || entry == NPC_IMMORTAL_GUARDIAN || entry == NPC_MARKED_IMMORTAL_GUARDIAN;
}
}

size_t TierOf(Unit* unit, bool brainLevel, bool phaseThreeRanged, bool beaconHealFirst)
{
    constexpr size_t none = std::numeric_limits<size_t>::max();

    if (!unit)
        return none;

    uint32 const entry = unit->GetEntry();

    if (brainLevel)
    {
        if (entry == NPC_INFLUENCE_TENTACLE)
            return 0;

        if (std::find(ULDUAR_YOGG_SARON_ILLUSION_MOBS.begin(), ULDUAR_YOGG_SARON_ILLUSION_MOBS.end(), entry) !=
            ULDUAR_YOGG_SARON_ILLUSION_MOBS.end())
            return 1;

        return entry == NPC_BRAIN ? 2 : none;
    }

    switch (entry)
    {
        case NPC_GUARDIAN_OF_YS:
            return 0;
        case NPC_MARKED_IMMORTAL_GUARDIAN:
            return 1;
        case NPC_IMMORTAL_GUARDIAN:
            return 2;
        case NPC_CRUSHER_TENTACLE:
            return phaseThreeRanged ? 0 : 4;
        case NPC_CONSTRICTOR_TENTACLE:
        case NPC_CORRUPTOR_TENTACLE:
            if (beaconHealFirst && YoggSaronBeaconHealReaches(unit))
                return 0;

            if (entry == NPC_CORRUPTOR_TENTACLE)
                return 6;

            return YoggSaronConstrictorHolding(unit) ? 3 : 5;
        case NPC_YOGG_SARON:
            return 7;
        default:
            return none;
    }
}

bool IsAllowedTarget(PlayerbotAI* botAI, Player* bot, Unit* candidate, BrainApproach& brain)
{
    if (!candidate || !candidate->IsAlive())
        return false;

    if (brain.brainLevel && TierOf(candidate, true) <= 1 && !YoggSaronIllusionTentacleAllowed(botAI, candidate))
        return false;

    auto const phaseThreeMelee = [botAI, bot, &brain]()
    {
        if (!brain.phaseThreeMelee)
            brain.phaseThreeMelee = !brain.brainLevel && PlayerbotAI::IsMelee(bot) && YoggSaronInPhase3(botAI);

        return *brain.phaseThreeMelee;
    };

    bool allowed = true;
    switch (candidate->GetEntry())
    {
        case NPC_GUARDIAN_OF_YS:
            allowed = YoggSaronLeftoverGuardianKillable(botAI, candidate);
            break;
        case NPC_BRAIN:
            if (!brain.approachable)
                brain.approachable = brain.brainLevel && YoggSaronBrainRoomApproachable(botAI);

            allowed = *brain.approachable && !YoggSaronBrainHeld(botAI);
            break;
        case NPC_CRUSHER_TENTACLE:
            allowed = !PlayerbotAI::IsMelee(bot) || YoggSaronCrusherStunHolds(botAI, candidate);
            break;
        case NPC_CONSTRICTOR_TENTACLE:
        case NPC_CORRUPTOR_TENTACLE:
            allowed = !phaseThreeMelee() &&
                      (!brain.phaseThreeRanged || YoggSaronConstrictorHolding(candidate) ||
                       YoggSaronPhaseThreeStationReaches(bot, candidate)) &&
                      (candidate->GetEntry() != NPC_CONSTRICTOR_TENTACLE || !PlayerbotAI::IsMelee(bot) ||
                       bot->GetDistance(candidate) <= ULDUAR_YOGG_SARON_CONSTRICTOR_MELEE_WALK);
            break;
        case NPC_MARKED_IMMORTAL_GUARDIAN:
            if (!YoggThorimKeeperActive(botAI))
            {
                allowed = false;
                break;
            }
            [[fallthrough]];
        case NPC_IMMORTAL_GUARDIAN:
        {
            float const health = candidate->GetHealthPct();
            if (!brain.thorim)
                brain.thorim = YoggThorimKeeperActive(botAI);

            auto const gazing = [botAI, &brain]()
            {
                if (!brain.gaze)
                    brain.gaze = YoggSaronGazeActive(botAI);

                return *brain.gaze;
            };

            auto const gazeTarget = [&]()
            {
                return gazing() && health > ULDUAR_YOGG_SARON_GUARDIAN_WEAKENED_PCT &&
                       YoggSaronOutsideGaze(bot, YoggSaronNearestCreature(botAI, NPC_YOGG_SARON), candidate);
            };

            auto const staysOnYogg = [botAI, &brain, &gazing]()
            {
                if (!brain.underBurnLine)
                    brain.underBurnLine = YoggSaronPhase3UnderBurnLine(botAI);

                return *brain.underBurnLine && !gazing();
            };

            if (brain.burn)
                allowed = gazeTarget();
            else if (*brain.thorim)
                allowed = health > ULDUAR_YOGG_SARON_GUARDIAN_WEAKENED_PCT;
            else if (phaseThreeMelee())
            {
                Unit* victim = candidate->GetVictim();
                bool const healed = candidate->HasAura(SPELL_EMPOWERING_SHADOWS_25) ||
                                    candidate->HasAura(SPELL_EMPOWERING_SHADOWS_10);
                allowed = (healed && health > ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT && victim &&
                           victim->IsPlayer() && PlayerbotAI::IsTank(victim->ToPlayer()) && !staysOnYogg()) ||
                          gazeTarget();
            }
            else
                allowed = health > ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT || gazeTarget();

            allowed = allowed &&
                      (!phaseThreeMelee() ||
                       candidate->GetExactDist2d(ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT) <=
                           ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE) &&
                      YoggSaronGuardianThreatAllows(bot, candidate, candidate->GetGUID() == bot->GetTarget());
            break;
        }
        case NPC_YOGG_SARON:
            allowed = !candidate->HasAura(SPELL_SHADOW_BARRIER);
            break;
        default:
            break;
    }

    return allowed && bot->IsWithinLOSInMap(candidate);
}

namespace
{
bool IsAllowedTargetOnce(PlayerbotAI* botAI, Player* bot, Unit* candidate, BrainApproach& brain)
{
    // keyed on the ms too: the nova gap and brain hold windows read the clock
    uint32 const now = getMSTime();
    if (brain.allowedMs != now)
    {
        brain.allowed.clear();
        brain.allowedMs = now;
    }

    for (auto const& [unit, allowed] : brain.allowed)
        if (unit == candidate)
            return allowed;

    bool const allowed = IsAllowedTarget(botAI, bot, candidate, brain);
    brain.allowed.emplace_back(candidate, allowed);

    return allowed;
}
}

Unit* ResolveTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    constexpr size_t none = std::numeric_limits<size_t>::max();
    constexpr float targetSwitchDistance = 10.0f;

    bool const brainLevel = YoggSaronOnBrainLevel(bot);
    bool const phaseThreeRanged =
        !brainLevel && PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot) && YoggSaronInPhase3(botAI);
    bool const rangedWithoutThorim = phaseThreeRanged && !YoggThorimKeeperActive(botAI);

    std::vector<uint32> entries;
    size_t tierCount = 0;
    if (brainLevel)
    {
        entries = ULDUAR_YOGG_SARON_ILLUSION_MOBS;
        entries.push_back(NPC_BRAIN);
        tierCount = 3;
    }
    else
    {
        entries = {NPC_GUARDIAN_OF_YS,     NPC_CRUSHER_TENTACLE,  NPC_CONSTRICTOR_TENTACLE,
                   NPC_CORRUPTOR_TENTACLE, NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN,
                   NPC_YOGG_SARON};
        tierCount = 8;
    }

    float const range = brainLevel ? ULDUAR_YOGG_SARON_SEARCH_RANGE : sPlayerbotAIConfig.SightDistance;

    BrainApproach brain;
    brain.brainLevel = brainLevel;
    brain.phaseThreeRanged = phaseThreeRanged;
    brain.burn = phaseThreeRanged && YoggSaronPhase3Burn(botAI);

    std::vector<Unit*> candidates;
    AnyUnitOfEntriesInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(bot, range), entries.data(), entries.size()};
    Acore::UnitListSearcher<AnyUnitOfEntriesInRangeCheck> searcher(bot, candidates, check);
    Cell::VisitObjects(bot, searcher, range);

    Position roomMiddle;
    if (brainLevel && YoggSaronRoomMiddle(bot, roomMiddle))
        if (Unit* spread = SpreadTarget(botAI, bot, candidates, currentTarget, brain))
            return spread;

    std::vector<size_t> tiers;
    tiers.reserve(candidates.size());
    for (Unit* unit : candidates)
        tiers.push_back(TierOf(unit, brainLevel, phaseThreeRanged, rangedWithoutThorim));

    std::vector<std::pair<Player*, uint32>> pileWeights;
    auto const pileWeightOf = [&pileWeights](Unit* guardian) -> uint32
    {
        Player* tank = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
        if (!tank || !PlayerbotAI::IsTank(tank))
            return 0;

        auto const known = std::find_if(pileWeights.begin(), pileWeights.end(),
                                        [tank](auto const& entry) { return entry.first == tank; });
        if (known != pileWeights.end())
            return known->second;

        uint32 const weight = YoggSaronPileWeight(tank);
        pileWeights.emplace_back(tank, weight);
        return weight;
    };

    Unit* target = nullptr;
    Unit* lowest = nullptr;
    size_t desiredTier = none;
    for (size_t tier = 0; tier < tierCount && !target; ++tier)
    {
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            Unit* unit = candidates[i];
            if (tiers[i] != tier || !IsAllowedTargetOnce(botAI, bot, unit, brain))
                continue;

            if (!target)
            {
                target = lowest = unit;
                continue;
            }

            bool better;
            if (rangedWithoutThorim && unit->GetEntry() == NPC_IMMORTAL_GUARDIAN)
            {
                if (unit->GetHealth() < lowest->GetHealth())
                    lowest = unit;

                better = YoggSaronPile::HitsFirst(pileWeightOf(unit), unit->GetHealth(), pileWeightOf(target),
                                                  target->GetHealth());
            }
            else if (IsYoggSaronFocusedGuardian(unit))
                better = unit->GetHealth() < target->GetHealth();
            else
                better = unit->GetExactDist2d(bot) < target->GetExactDist2d(bot);

            if (better)
                target = unit;
        }

        if (target)
            desiredTier = tier;
    }

    size_t currentTier = none;
    if (currentTarget && IsAllowedTargetOnce(botAI, bot, currentTarget, brain))
        currentTier = TierOf(currentTarget, brainLevel, phaseThreeRanged, rangedWithoutThorim);

    if (currentTier != none && currentTier <= desiredTier)
    {
        bool const comeBack = currentTier == desiredTier && target &&
                              target->GetEntry() == NPC_GUARDIAN_OF_YS &&
                              currentTarget->GetEntry() == NPC_GUARDIAN_OF_YS &&
                              YoggSaronLowGuardianTakesOver(target, currentTarget);
        if (!comeBack && (currentTier < desiredTier || !target || IsYoggSaronFocusedGuardian(currentTarget) ||
                          target->GetExactDist2d(bot) + targetSwitchDistance >= currentTarget->GetExactDist2d(bot)))
            target = currentTarget;
    }

    if (target)
        return target;

    Unit* fallback = AI_VALUE(Unit*, "dps target");
    if (fallback && brainLevel && TierOf(fallback, true) <= 1 && !YoggSaronIllusionTentacleAllowed(botAI, fallback))
        return nullptr;

    if (fallback &&
        (fallback->GetEntry() == NPC_CRUSHER_TENTACLE || fallback->GetEntry() == NPC_CONSTRICTOR_TENTACLE ||
         fallback->GetEntry() == NPC_BRAIN || IsYoggSaronFocusedGuardian(fallback)) &&
        !IsAllowedTarget(botAI, bot, fallback, brain))
        return nullptr;

    return fallback;
}

Unit* SpreadTarget(PlayerbotAI* botAI, Player* bot, std::vector<Unit*> const& candidates, Unit* currentTarget,
                   BrainApproach& brain)
{
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    std::vector<std::pair<ObjectGuid, ObjectGuid>> held;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || PlayerbotAI::IsHeal(member) ||
                YoggSaronRoomOf(member) != room || !member->GetTarget())
                continue;

            held.emplace_back(member->GetGUID(), member->GetTarget());
        }
    }

    auto const heldBy = [&held](Unit* unit)
    {
        auto const same = [unit](auto const& entry) { return entry.second == unit->GetGUID(); };
        return static_cast<size_t>(std::count_if(held.begin(), held.end(), same));
    };

    struct Ranked
    {
        size_t held;
        float distance;
        Unit* unit;
    };

    std::vector<Ranked> ranked;
    for (Unit* unit : candidates)
        if (TierOf(unit, true) <= 1)
            ranked.push_back({heldBy(unit), unit->GetExactDist2d(bot), unit});

    std::sort(ranked.begin(), ranked.end(), [](Ranked const& left, Ranked const& right)
              { return left.held != right.held ? left.held < right.held : left.distance < right.distance; });

    Unit* best = nullptr;
    size_t bestHeld = 0;
    for (Ranked const& entry : ranked)
    {
        if (IsAllowedTargetOnce(botAI, bot, entry.unit, brain))
        {
            best = entry.unit;
            bestHeld = entry.held;
            break;
        }
    }

    if (!best)
        return nullptr;

    if (currentTarget && TierOf(currentTarget, true) <= 1 && IsAllowedTargetOnce(botAI, bot, currentTarget, brain))
    {
        auto const lowerHolder = [bot, currentTarget](auto const& entry)
        { return entry.second == currentTarget->GetGUID() && entry.first < bot->GetGUID(); };
        bool const senior = std::none_of(held.begin(), held.end(), lowerHolder);

        if (currentTarget == best || heldBy(currentTarget) <= bestHeld || senior)
            best = currentTarget;
    }

    return best;
}
}
