/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaActions.h"
#include "UldSharedActions.h"

#include <CombatStrategy.h>
#include <FollowMasterStrategy.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "DBCEnums.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Position.h"
#include "RaidCombatHelpers.h"
#include "AuriayaCommon.h"
#include "AuriayaPools.h"
#include "AuriayaPositions.h"
#include "AuriayaTanks.h"
#include "UldScripts.h"
#include "EncounterHelpers.h"
#include "ScriptedCreature.h"
#include "ServerFacade.h"
#include "Unit.h"
#include "Vehicle.h"
#include <TankAssistStrategy.h>

using namespace EncounterHelpers;
using namespace UldAuriaya;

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
}

bool AuriayaFallFromFloorAction::Execute(Event /*event*/)
{
    if (Unit* boss = GetAuriaya(botAI))
    {
        std::vector<Unit*> const pools = GetAuriayaRoomPools(botAI);

        Position spot;
        bool found = false;
        if (PlayerbotAI::IsMainTank(bot))
        {
            spot = ULDUAR_AURIAYA_MAINTANK_SPOTS[GetAuriayaStationIndex(pools)];
            found = true;
        }
        else if (PlayerbotAI::IsRanged(bot))
            found = PickAuriayaSoakSpotFromBoss(boss, pools, spot);

        if (found)
        {
            bot->NearTeleportTo(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), bot->GetOrientation());
            return true;
        }
    }

    Player* leader = GetRaidLeaderOnInstance(botAI);
    if (!leader || leader == bot)
        return false;

    bot->NearTeleportTo(leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(),
                        leader->GetOrientation());
    return true;
}

bool AuriayaFallFromFloorAction::isUseful()
{
    AuriayaFallFromFloorTrigger auriayaFallFromFloorTrigger(botAI);
    return auriayaFallFromFloorTrigger.IsActive();
}

bool AuriayaSeepingEssenceAction::isUseful()
{
    AuriayaSeepingEssenceTrigger auriayaSeepingEssenceTrigger(botAI);
    return auriayaSeepingEssenceTrigger.IsActive();
}

bool AuriayaSeepingEssenceAction::Execute(Event /*event*/)
{
    Unit* boss = GetAuriaya(botAI);
    if (!boss)
        return false;

    std::vector<Unit*> const pools = GetAuriayaRoomPools(botAI);
    if (pools.empty())
        return false;

    Position anchor;
    float tolerance = 0.0f;
    bool const anchored = GetAuriayaAnchor(botAI, bot, boss, pools, anchor, tolerance);
    if (!anchored)
        anchor = Position(boss->GetPositionX(), boss->GetPositionY(), boss->GetPositionZ());

    Position destination;
    if (anchored && GetAuriayaPoolClearance(pools, anchor.GetPositionX(), anchor.GetPositionY()) >=
                        ULDUAR_AURIAYA_ESSENCE_CLEARANCE)
        destination = anchor;
    else if (!FindAuriayaPoolEscape(bot, anchor, pools, destination))
        return false;

    if (bot->GetExactDist2d(&destination) < 1.0f)
        return false;

    if (bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                  destination.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED);
}

bool AuriayaSentryTauntAction::isUseful()
{
    AuriayaSentryTauntTrigger auriayaSentryTauntTrigger(botAI);
    return auriayaSentryTauntTrigger.IsActive();
}

bool AuriayaSentryTauntAction::Execute(Event /*event*/)
{
    Unit* sentry = GetAuriayaLooseSentry(botAI, bot);
    if (!sentry)
        return false;

    if (!InAuriayaSentryTauntReach(bot, sentry))
        return MoveTo(sentry, ULDUAR_AURIAYA_SENTRY_TAUNT_WALK, MovementPriority::MOVEMENT_COMBAT);

    // Read the victim before taunting, the taunt moves it.
    Unit* victim = sentry->GetVictim();
    Player* victimPlayer = victim && sentry->IsInCombat() ? victim->ToPlayer() : nullptr;
    bool const fromTank = victimPlayer && PlayerbotAI::IsTank(victimPlayer);

    if (!CastClassTaunt(botAI, sentry))
        return false;

    if (!fromTank)
        AttackDirect(sentry);

    return true;
}

bool AuriayaOffTankTargetAction::isUseful()
{
    AuriayaOffTankTargetTrigger auriayaOffTankTargetTrigger(botAI);
    return auriayaOffTankTargetTrigger.IsActive();
}

bool AuriayaOffTankTargetAction::Execute(Event /*event*/) { return AttackDirect(GetAuriayaOffTankHoldSentry(bot)); }

bool AuriayaMainTankSentryAction::isUseful()
{
    AuriayaMainTankSentryTrigger auriayaMainTankSentryTrigger(botAI);
    return auriayaMainTankSentryTrigger.IsActive();
}

bool AuriayaMainTankSentryAction::Execute(Event /*event*/)
{
    Unit* boss = GetAuriaya(botAI);
    if (!boss)
        return false;

    bool taunted = false;
    if (ClassTauntReady(botAI))
        if (Unit* sentry = GetAuriayaMainTankSentry(bot))
            taunted = CastClassTaunt(botAI, sentry);

    return AttackDirect(boss) || taunted;
}

bool AuriayaRaidPositionAction::isUseful()
{
    AuriayaRaidPositionTrigger auriayaRaidPositionTrigger(botAI);
    return auriayaRaidPositionTrigger.IsActive();
}

bool AuriayaRaidPositionAction::Execute(Event /*event*/)
{
    Unit* boss = GetAuriaya(botAI);
    if (!boss)
        return false;

    Position anchor;
    float tolerance = 0.0f;
    if (!GetAuriayaAnchor(botAI, bot, boss, GetAuriayaRoomPools(botAI), anchor, tolerance))
        return false;

    if (bot->GetExactDist2d(&anchor) <= tolerance)
        return false;

    return MoveTo(bot->GetMapId(), anchor.GetPositionX(), anchor.GetPositionY(), anchor.GetPositionZ(), false,
                  false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool AuriayaSetDpsPriorityAction::isUseful()
{
    AuriayaSetDpsPriorityTrigger auriayaSetDpsPriorityTrigger(botAI);
    return auriayaSetDpsPriorityTrigger.IsActive();
}

bool AuriayaSetDpsPriorityAction::IsAllowedPriorityTarget(Unit* boss, Unit* candidate)
{
    if (!candidate || !candidate->IsAlive())
        return false;

    if (candidate->GetEntry() == NPC_AURIAYA_FERAL_DEFENDER)
    {
        if (IsDownOrFeigning(candidate))
            return false;

        if (PlayerbotAI::IsMelee(bot) &&
            candidate->GetExactDist2d(boss) > ULDUAR_AURIAYA_MELEE_DEFENDER_RANGE)
            return false;
    }

    return true;
}

bool AuriayaSetDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* boss = GetAuriaya(botAI);
    if (!boss)
        return false;

    static uint32 const priorityOrder[] = {NPC_AURIAYA_SANCTUM_SENTRY, NPC_AURIAYA_FERAL_DEFENDER, NPC_AURIAYA};
    constexpr size_t priorityCount = sizeof(priorityOrder) / sizeof(priorityOrder[0]);
    constexpr float targetSwitchDistance = 10.0f;

    Unit* currentTarget = context->GetValue<Unit*>("current target")->Get();

    Unit* perEntry[priorityCount] = {nullptr};

    float const range = sPlayerbotAIConfig.SightDistance;
    std::vector<Unit*> candidates;
    AnyUnitOfEntriesInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(bot, range), priorityOrder, priorityCount};
    Acore::UnitListSearcher<AnyUnitOfEntriesInRangeCheck> searcher(bot, candidates, check);
    Cell::VisitObjects(bot, searcher, range);

    for (Unit* unit : candidates)
    {
        if (!IsAllowedPriorityTarget(boss, unit) || !bot->IsWithinLOSInMap(unit))
            continue;

        for (size_t index = 0; index < priorityCount; ++index)
        {
            if (unit->GetEntry() != priorityOrder[index])
                continue;

            Unit*& selected = perEntry[index];
            if (!selected || unit->GetExactDist2d(bot) < selected->GetExactDist2d(bot))
                selected = unit;

            break;
        }
    }

    Unit* target = nullptr;
    size_t desiredPriority = priorityCount;
    for (size_t index = 0; index < priorityCount; ++index)
    {
        if (perEntry[index])
        {
            target = perEntry[index];
            desiredPriority = index;
            break;
        }
    }

    bool const sentryWanted = desiredPriority == 0;
    Unit* offTankSentry = sentryWanted ? GetAuriayaOffTankSentry(bot) : nullptr;
    if (offTankSentry && (!IsAllowedPriorityTarget(boss, offTankSentry) || !bot->IsWithinLOSInMap(offTankSentry)))
        offTankSentry = nullptr;

    if (offTankSentry)
        target = offTankSentry;

    size_t currentPriority = priorityCount;
    if (currentTarget && IsAllowedPriorityTarget(boss, currentTarget))
    {
        for (size_t index = 0; index < priorityCount; ++index)
        {
            if (currentTarget->GetEntry() == priorityOrder[index])
            {
                currentPriority = index;
                break;
            }
        }
    }

    if (!offTankSentry && currentPriority < priorityCount)
    {
        if (currentPriority < desiredPriority)
            target = currentTarget;
        else if (currentPriority == desiredPriority && target &&
                 target->GetExactDist2d(bot) + targetSwitchDistance >= currentTarget->GetExactDist2d(bot))
            target = currentTarget;
    }

    if (!target)
        target = AI_VALUE(Unit*, "dps target");

    if (!target)
        return false;

    bool needsAttack = currentTarget != target;
    if (PlayerbotAI::IsMelee(bot))
        needsAttack = needsAttack || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);

    if (!needsAttack)
        return false;

    return Attack(target);
}
