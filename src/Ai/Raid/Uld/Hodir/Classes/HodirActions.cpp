/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirActions.h"
#include "UldSharedActions.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "AiObjectContext.h"
#include "DBCEnums.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Position.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "HodirCommon.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include "HodirStands.h"
#include "HodirState.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"
#include "HodirThreat.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "EncounterHelpers.h"
#include "ScriptedCreature.h"
#include "Unit.h"

using namespace EncounterHelpers;
using namespace UldHodir;

namespace
{
bool IsClearOfHazards(Position const& position, std::vector<HazardCircle> const& hazards)
{
    for (HazardCircle const& hazard : hazards)
        if (hazard.first.GetExactDist2d(&position) < hazard.second)
            return false;

    return true;
}

void BreakCastPinningTheFeet(PlayerbotAI* botAI, Player* bot)
{
    if (bot->IsMovementPreventedByCasting())
        botAI->RequestSpellInterrupt();
}

void ReleaseStalledWalk(PlayerbotAI* botAI, Player* bot)
{
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!bot->isMoving() && last.msTime && getMSTimeDiff(last.msTime, getMSTime()) > ULDUAR_HODIR_STALL_MS)
        last.clear();
}

void ReleaseWalkElsewhere(PlayerbotAI* botAI, Position const& dest)
{
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (last.msTime && last.priority <= MovementPriority::MOVEMENT_COMBAT &&
        std::hypot(last.lastMoveShort.GetPositionX() - dest.GetPositionX(), last.lastMoveShort.GetPositionY() - dest.GetPositionY()) >
            ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK)
        last.clear();
}

void CutShedHop(PlayerbotAI* botAI, Player* bot)
{
    if (!IsHodirShedHopInFlight(bot))
        return;

    // Clear(false) on purpose, a reset stops the bot mid-air if nothing moves it next.
    bot->GetMotionMaster()->Clear(false);
    botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().clear();
}

}

bool HodirMoveSnowpackedIcicleAction::Execute(Event /*event*/)
{
    BreakCastPinningTheFeet(botAI, bot);
    CutShedHop(botAI, bot);

    Creature* shelter = GetHodirShelter(botAI, bot);
    if (!shelter)
        return false;

    ReleaseStalledWalk(botAI, bot);
    return MoveInside(bot->GetMapId(), shelter->GetPositionX(), shelter->GetPositionY(),
                      shelter->GetPositionZ(), GetHodirShelterPark(shelter),
                      MovementPriority::MOVEMENT_COMBAT);
}

bool HodirFrostResistanceAction::Execute(Event /*event*/)
{
    return botAI->DoSpecificAction("frost resistance aura", Event(), true);
}

bool HodirIcicleDodgeAction::Execute(Event /*event*/)
{
    BreakCastPinningTheFeet(botAI, bot);
    CutShedHop(botAI, bot);

    std::vector<HazardCircle> const hazards = CollectHodirIcicleHazards(
        bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS, ULDUAR_HODIR_ICE_SHARDS_CLEAR, ULDUAR_HODIR_BIG_SHARDS_CLEAR);
    if (hazards.empty())
    {
        _dest = Position();
        return false;
    }

    if (!IsEmptyPosition(_dest) && IsClearOfHazards(_dest, hazards))
    {
        float const remaining = bot->GetExactDist2d(&_dest);
        if (remaining <= ULDUAR_HODIR_DODGE_ARRIVE)
            return false;

        if (remaining <= _destDist + ULDUAR_HODIR_DODGE_SLIP)
        {
            _destDist = std::min(_destDist, remaining);
            ReleaseStalledWalk(botAI, bot);
            return MoveTo(bot->GetMapId(), _dest.GetPositionX(), _dest.GetPositionY(), _dest.GetPositionZ(),
                          false, false, false, false, MovementPriority::MOVEMENT_FORCED);
        }
    }

    Position dest = FindHodirDodgeSpot(botAI, bot, hazards);

    if (IsEmptyPosition(dest))
    {
        _dest = Position();
        return false;
    }

    _dest = dest;
    _destDist = bot->GetExactDist2d(&_dest);

    return MoveTo(bot->GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false,
                  false, false, false, MovementPriority::MOVEMENT_FORCED);
}

bool HodirBitingColdShedAction::Execute(Event /*event*/)
{
    std::optional<UldTargetReadScope> share(std::in_place, botAI);
    Aura* cold = bot->GetAura(SPELL_BITING_COLD_PLAYER_AURA);
    if (!cold)
    {
        StopShedding();
        return false;
    }

    if (!_shedding && !IsHodirBitingColdShedArmed(botAI, bot))
        return false;

    if (_shedding && cold->GetStackAmount() <= ULDUAR_HODIR_BITING_COLD_SHED_FLOOR)
    {
        StopShedding();
        return false;
    }

    _shedding = true;

    if (IsHodirShedHopInFlight(bot))
        return false;

    if (bot->IsMovementPreventedByCasting())
    {
        if (!bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            return false;

        botAI->RequestSpellInterrupt();
    }

    Position hop;
    uint32 flightMs = 0;
    if (GetHodirShedHop(botAI, bot, hop, flightMs))
    {
        share.reset();
        _leg = Position();
        ReleaseStalledWalk(botAI, bot);

        if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
            return false;

        float const speedXY = bot->GetExactDist(&hop) * IN_MILLISECONDS / flightMs;
        if (!JumpTo(bot->GetMapId(), hop.GetPositionX(), hop.GetPositionY(), hop.GetPositionZ(),
                    MovementPriority::MOVEMENT_COMBAT, speedXY, ULDUAR_HODIR_SHED_HOP_SPEED_Z))
            return false;

        NoteHodirShedHop(bot, hop);
        return true;
    }

    if (!IsEmptyPosition(_leg))
    {
        float const remaining = bot->GetExactDist2d(&_leg);
        bool const clear = IsClearOfHazards(
            _leg, CollectHodirIcicleHazards(bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS, ULDUAR_HODIR_ICE_SHARDS_CLEAR,
                                            ULDUAR_HODIR_BIG_SHARDS_CLEAR));

        if (clear && remaining > ULDUAR_HODIR_DODGE_ARRIVE && remaining <= _legDist + ULDUAR_HODIR_DODGE_SLIP)
        {
            share.reset();
            _legDist = std::min(_legDist, remaining);

            ReleaseStalledWalk(botAI, bot);
            return MoveTo(bot->GetMapId(), _leg.GetPositionX(), _leg.GetPositionY(), _leg.GetPositionZ(),
                          false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
        }
    }

    Position leg;
    if (!GetHodirShuttleLeg(botAI, bot, leg))
    {
        _leg = Position();
        return false;
    }

    share.reset();
    _leg = leg;
    _legDist = bot->GetExactDist2d(&_leg);

    return MoveTo(bot->GetMapId(), leg.GetPositionX(), leg.GetPositionY(), leg.GetPositionZ(), false,
                  false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

void HodirBitingColdShedAction::StopShedding()
{
    _shedding = false;
    _leg = Position();
    ReleaseHodirShedHop(bot);
}

bool HodirRaidPositionAction::Execute(Event /*event*/)
{
    std::optional<UldTargetReadScope> share(std::in_place, botAI);
    Position anchor;
    float tolerance = 0.0f;
    if (GetHodirAnchor(botAI, bot, anchor, tolerance))
    {
        share.reset();
        if (bot->GetExactDist2d(&anchor) <= tolerance)
            return false;

        return MoveTo(bot->GetMapId(), anchor.GetPositionX(), anchor.GetPositionY(), anchor.GetPositionZ(),
                      false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }

    Position const dest = FindHodirRangedSpot(botAI, bot);
    share.reset();
    if (IsEmptyPosition(dest))
        return false;

    ReleaseStalledWalk(botAI, bot);
    return MoveTo(bot->GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool HodirSetDpsPriorityAction::Execute(Event /*event*/)
{
    std::optional<UldTargetReadScope> share(std::in_place, botAI);
    Unit* currentTarget = context->GetValue<Unit*>("current target")->Get();
    Unit* target = GetHodirDpsTarget(botAI, bot);
    if (!target)
        return false;

    if (target == GetHodir(botAI))
        context->GetValue<bool>("neglect threat")->Set(true);

    share.reset();
    bool needsAttack = currentTarget != target;
    if (!needsAttack && PlayerbotAI::IsMelee(bot))
        needsAttack = !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);

    if (needsAttack)
        return Attack(target);

    return false;
}

bool HodirFrozenBlowsSwapAction::Execute(Event /*event*/)
{
    return CastClassTaunt(botAI, GetHodir(botAI));
}

bool HodirTankDefensiveAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetHodirTankDefensive(botAI, bot);
    if (!spellId || !botAI->CastSpell(spellId, bot))
        return false;

    NoteHodirTankDefensive(botAI, bot);
    return true;
}

bool HodirThreatStepOutAction::Execute(Event /*event*/)
{
    if (bot->IsMovementPreventedByCasting())
    {
        if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            botAI->RequestSpellInterrupt();

        return false;
    }

    CutShedHop(botAI, bot);

    std::optional<UldTargetReadScope> share(std::in_place, botAI);
    float const remaining = IsEmptyPosition(_dest) ? 0.0f : bot->GetExactDist2d(&_dest);
    if (IsEmptyPosition(_dest) || remaining > _destDist + ULDUAR_HODIR_DODGE_SLIP ||
        !IsHodirThreatStepOutClear(botAI, bot, _dest))
    {
        _dest = FindHodirThreatStepOut(botAI, bot);
        if (IsEmptyPosition(_dest))
            return false;

        _destDist = bot->GetExactDist2d(&_dest);
    }
    else
        _destDist = std::min(_destDist, remaining);

    share.reset();
    ReleaseStalledWalk(botAI, bot);
    ReleaseWalkElsewhere(botAI, _dest);
    return MoveTo(bot->GetMapId(), _dest.GetPositionX(), _dest.GetPositionY(), _dest.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

Player* HodirRedirectThreatAction::GetRedirectTank()
{
    if (Player* holding = GetTankHolding(GetHodir(botAI)))
        return holding;

    return GetGroupMainTank(bot);
}

Unit* HodirRedirectThreatAction::GetThreatDumpTarget() { return GetHodir(botAI); }

bool HodirSpreadStormCloudAction::Execute(Event /*event*/)
{
    Position rally;
    if (!GetHodirStormCloudRally(bot, bot, rally))
        return false;

    float const dist = bot->GetExactDist2d(&rally);
    if (dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK)
        return false;

    UseHodirStormNitroBoosts(bot, dist);
    return MoveTo(bot->GetMapId(), rally.GetPositionX(), rally.GetPositionY(), rally.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool HodirCollectStormPowerAction::Execute(Event /*event*/)
{
    HodirStormGather gather;
    if (!GetHodirStormGather(botAI, bot, gather))
        return false;

    if (gather.dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK)
        return false;

    BreakCastPinningTheFeet(botAI, bot);
    ReleaseWalkElsewhere(botAI, gather.rally);
    UseHodirStormNitroBoosts(bot, gather.dist);

    Position const& rally = gather.rally;
    return MoveTo(bot->GetMapId(), rally.GetPositionX(), rally.GetPositionY(), rally.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}
