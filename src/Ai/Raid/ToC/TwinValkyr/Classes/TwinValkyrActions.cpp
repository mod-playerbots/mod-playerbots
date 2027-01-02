/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrActions.h"
#include "ToCData.h"
#include "RaidDefensive.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrCover.h"
#include "TwinValkyrEssence.h"
#include "TwinValkyrInterrupts.h"
#include "TwinValkyrSoak.h"
#include "TwinValkyrTanks.h"
#include "TwinValkyrTargets.h"
#include "TwinValkyrVortex.h"
#include "Playerbots.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "LastMovementValue.h"
#include "MoveSpline.h"
#include "Spell.h"
#include "Timer.h"
#include "Unit.h"

#include <cmath>
#include <cstring>

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCTwinValkyr;
using namespace EncounterHelpers;

namespace
{
constexpr uint32 STALLED_WALK_MS = 500;
constexpr float SAME_WALK_DESTINATION = 1.0f;
constexpr uint32 DODGE_SPOT_LATCH_MS = 1000;
constexpr float TWIN_FETCH_STOP = 25.0f;
constexpr float CAMP_FLOOR_TOLERANCE = 3.0f;
constexpr int32 CAMP_WALK_CHANNEL_WAIT_MS = 1500;
constexpr float TWIN_LEAD_TRIGGER = 7.5f;
constexpr uint32 TWIN_PARK_SETTLE_MS = 3000;
constexpr float ORB_CAST_CLIP_MARGIN = 0.5f;

bool LongChannel(Player* bot)
{
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->getState() == SPELL_STATE_CASTING &&
           channel->GetCastTimeRemaining() > CAMP_WALK_CHANNEL_WAIT_MS;
}

Position CampFloor(Player* bot, Position const& spot)
{
    float const ground = bot->GetMapWaterOrGroundLevel(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ());
    if (std::fabs(ground - spot.GetPositionZ()) > CAMP_FLOOR_TOLERANCE)
        return spot;

    return Position(spot.GetPositionX(), spot.GetPositionY(), ground);
}

void ReleaseWalk(PlayerbotAI* botAI, Player* bot, Position const& destination, bool releaseElsewhere)
{
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!last.msTime)
        return;

    bool const stalled = !bot->isMoving() && getMSTimeDiff(last.msTime, getMSTime()) > STALLED_WALK_MS;
    bool const elsewhere = last.lastMoveShort.GetExactDist2d(destination.GetPositionX(),
                                                             destination.GetPositionY()) > SAME_WALK_DESTINATION;
    if (stalled || (releaseElsewhere && elsewhere))
        last.clear();
}

bool StandForWait(PlayerbotAI* botAI, Player* bot, TwinWalkWait wait)
{
    if (bot->isMoving())
        bot->StopMoving();

    botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().clear();
    return wait != TwinWalkWait::Heal && !PlayerbotAI::IsHeal(bot) &&
           !TwinOrbThreatens(botAI, TWIN_ORB_DODGE_CLEARANCE);
}
}

bool TwinValkyrInterruptPactAction::Execute(Event /*event*/)
{
    Unit* twin = GetTwinCastingPact(botAI);
    if (!twin)
        return false;

    char const* interrupt = TwinReadyInterrupt(bot, twin);
    return interrupt && botAI->CastSpell(interrupt, twin);
}

bool TwinValkyrEssenceActionBase::Execute(Event /*event*/)
{
    TwinEssenceWant const want = GetWantedEssence(botAI);
    if ((want.reason == TwinEssenceReason::Vortex) != _vortex || want.colour == TwinColour::None)
        return false;

    return AcquireEssence(want.colour, want.reason);
}

bool TwinValkyrEssenceActionBase::AcquireEssence(TwinColour colour, TwinEssenceReason reason)
{
    bool const urgent = reason == TwinEssenceReason::Vortex;
    Creature* portal = GetEssencePortal(bot, colour, urgent);
    if (!portal)
        return false;

    if (bot->GetDistance(portal) > INTERACTION_DISTANCE)
    {
        TwinWalkWait const wait = TwinValkyrWalkWait(botAI, portal->GetPosition(), reason, TwinColour::None, _orbWait);
        if (wait != TwinWalkWait::None)
            return StandForWait(botAI, bot, wait);

        if (bot->IsMovementPreventedByCasting() && (urgent || LongChannel(bot)))
            bot->InterruptNonMeleeSpells(true);

        TwinValkyrBoostEssenceWalk(botAI, reason, portal);
        ReleaseWalk(botAI, bot, portal->GetPosition(), urgent);

        if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, portal->GetPositionX(), portal->GetPositionY(),
                   portal->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED, true, false))
            return true;

        return bot->isMoving();
    }

    TwinWalkWait const wait = TwinValkyrWalkWait(botAI, portal->GetPosition(), reason, colour, _orbWait);
    if (wait != TwinWalkWait::None)
        return StandForWait(botAI, bot, wait);

    bot->CastStop();
    bot->SetFacingToObject(portal);
    portal->HandleSpellClick(bot);

    if (EssenceOf(bot) != colour)
        return false;

    if (bot->isMoving())
    {
        bot->StopMoving();
        AI_VALUE(LastMovement&, "last movement").clear();
    }

    return true;
}

bool TwinValkyrWalkToNextPortalAction::Execute(Event /*event*/)
{
    Position spot;
    Creature* portal = nullptr;
    TwinEssenceReason reason = TwinEssenceReason::None;
    if (!TwinValkyrNextPortalDue(botAI, spot, portal, reason))
        return false;

    TwinWalkWait const wait = TwinValkyrWalkWait(botAI, spot, reason, TwinColour::None, _orbWait);
    if (wait != TwinWalkWait::None)
        return StandForWait(botAI, bot, wait);

    if (bot->IsMovementPreventedByCasting() && LongChannel(bot))
        bot->InterruptNonMeleeSpells(true);

    ReleaseWalk(botAI, bot, spot, false);

    if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false,
               false, false, false, MovementPriority::MOVEMENT_FORCED, true, false))
        return true;

    return bot->isMoving();
}

bool TwinValkyrDodgeOrbAction::Execute(Event /*event*/)
{
    if (bot->IsMovementPreventedByCasting() && TwinOrbThreatens(botAI, TWIN_ORB_TRIGGER_RADIUS + ORB_CAST_CLIP_MARGIN))
        bot->InterruptNonMeleeSpells(true);

    uint32 const now = getMSTime();
    bool const kept = _dodgeSpotMs && getMSTimeDiff(_dodgeSpotMs, now) < DODGE_SPOT_LATCH_MS &&
                      TwinOrbSpotClear(botAI, _dodgeSpot, TWIN_ORB_DODGE_CLEARANCE);
    if (!kept && !FindTwinOrbDodgeSpot(botAI, _dodgeSpot))
    {
        _dodgeSpotMs = 0;
        return false;
    }

    _dodgeSpotMs = now;

    if (bot->GetExactDist2d(_dodgeSpot.GetPositionX(), _dodgeSpot.GetPositionY()) <= CONTACT_DISTANCE)
        return false;

    ReleaseWalk(botAI, bot, _dodgeSpot, true);

    if (MoveTo(bot->GetMapId(), _dodgeSpot.GetPositionX(), _dodgeSpot.GetPositionY(), _dodgeSpot.GetPositionZ(),
               false, false, false, true, MovementPriority::MOVEMENT_FORCED, true, false))
        return true;

    return bot->isMoving();
}

bool TwinValkyrSoakOrbAction::Execute(Event /*event*/)
{
    Position target;
    if (!TwinValkyrSoakWalkDue(botAI, target))
        return false;

    Position const spot = CampFloor(bot, target);
    if (bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    ReleaseWalk(botAI, bot, spot, true);

    if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false,
               false, false, true, MovementPriority::MOVEMENT_FORCED, true, false))
        return true;

    return bot->isMoving();
}

bool TwinValkyrCastOrbCoverAction::Execute(Event /*event*/)
{
    char const* spell = TwinOrbCoverSpell(botAI);
    if (!spell)
        return false;

    if (bot->IsNonMeleeSpellCast(false))
        bot->InterruptNonMeleeSpells(false);

    if (!botAI->CastSpell(spell, bot))
        return false;

    if (std::strcmp(spell, "divine sacrifice") == 0)
        FinishRaidCover(botAI, RaidCover::DivineSacrifice);

    return true;
}

bool TwinValkyrCastVortexDefensiveAction::Execute(Event /*event*/)
{
    RaidPredictedHit hit;
    RaidPersonalPick const pick =
        GetRaidPersonalDefensive(botAI, TOC_DEFENSIVE_SCOPE, GetTwinVortexHit(botAI, hit) ? &hit : nullptr);
    if (!pick)
        return false;

    if (bot->IsNonMeleeSpellCast(false))
        bot->InterruptNonMeleeSpells(false);

    return pick.consumable ? botAI->DoSpecificAction(pick.consumable, Event(), true)
                           : botAI->CastSpell(pick.spellId, bot);
}

bool TwinValkyrMoveToCampStandAction::Execute(Event /*event*/)
{
    TwinStand const stand = GetTwinCampStand(bot);
    if (stand.role == TwinStandRole::None)
        return false;

    Position const spot = CampFloor(bot, stand.spot);
    if (bot->GetExactDist2d(spot) <= TWIN_STAND_PARK)
        return false;

    TwinWalkWait const wait = TwinValkyrWalkWait(botAI, spot, TwinEssenceReason::None, TwinColour::None, _orbWait);
    if (wait != TwinWalkWait::None)
        return StandForWait(botAI, bot, wait);

    ReleaseWalk(botAI, bot, spot, false);

    if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false,
               false, false, true, MovementPriority::MOVEMENT_COMBAT, true, false))
        return true;

    return bot->isMoving();
}

bool TwinValkyrTankHoldAction::HoldTwin(Unit* twin)
{
    bool const fetch = TwinValkyrFetchDue(botAI, twin);
    if (!twin->IsInCombat() && !fetch)
        return WalkToSpot(twin);

    if (AI_VALUE(Unit*, "current target") != twin && Attack(twin))
        return true;

    char const* form = TwinTankFormSpell(botAI);
    if (form && botAI->CastSpell(form, bot))
        return true;

    for (Unit* assigned : {GetFjola(botAI), GetEydis(botAI)})
        if (assigned && assigned->GetVictim() != bot && IsTwinTank(bot, assigned) &&
            CastClassTaunt(botAI, assigned))
            return true;

    return fetch ? FetchTwin(twin) : WalkToSpot(twin);
}

bool TwinValkyrTankHoldAction::FetchTwin(Unit* twin)
{
    _spotWalk = false;
    if (bot->GetExactDist2d(twin) <= TWIN_FETCH_STOP)
        return false;

    Position const spot = GetTwinTankSpot(bot, twin);
    float const span = twin->GetExactDist2d(spot);
    if (span <= 0.0f)
        return false;

    float const x = twin->GetPositionX() + (spot.GetPositionX() - twin->GetPositionX()) * TWIN_FETCH_STOP / span;
    float const y = twin->GetPositionY() + (spot.GetPositionY() - twin->GetPositionY()) * TWIN_FETCH_STOP / span;
    float const ground = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
    float const z = ground > INVALID_HEIGHT ? ground : bot->GetPositionZ();

    ReleaseWalk(botAI, bot, Position(x, y, z), false);
    if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
               true, false))
        return true;

    return bot->isMoving();
}

bool TwinValkyrTankHoldAction::WalkToSpot(Unit* twin)
{
    Position const spot = CampFloor(bot, GetTwinTankSpot(bot, twin));
    Position const lead = CampFloor(bot, GetTwinLeadPoint(bot, twin));
    float const off = bot->GetExactDist2d(spot);

    if (twin->GetVictim() != bot)
        _leading = false;
    else if (!_leading && off > TWIN_LEAD_TRIGGER && bot->GetExactDist2d(lead) > TWIN_STAND_UNPARK)
    {
        _leading = true;
        _leadReachedMs = 0;
    }

    if (_leading)
    {
        if (!_leadReachedMs && bot->GetExactDist2d(lead) > TWIN_STAND_PARK)
            return WalkFacingTwin(lead, twin);

        if (!_leadReachedMs)
            _leadReachedMs = getMSTime();

        if (!twin->movespline->Finalized() && getMSTimeDiff(_leadReachedMs, getMSTime()) < TWIN_PARK_SETTLE_MS)
            return false;

        _leading = false;
    }

    if (off <= TWIN_STAND_PARK || (!_spotWalk && off <= TWIN_STAND_UNPARK))
    {
        _spotWalk = false;
        return false;
    }

    _spotWalk = true;
    return WalkFacingTwin(spot, twin);
}

bool TwinValkyrTankHoldAction::WalkFacingTwin(Position const& to, Unit* twin)
{
    ReleaseWalk(botAI, bot, to, false);

    float const toSpotX = to.GetPositionX() - bot->GetPositionX();
    float const toSpotY = to.GetPositionY() - bot->GetPositionY();
    float const toTwinX = twin->GetPositionX() - bot->GetPositionX();
    float const toTwinY = twin->GetPositionY() - bot->GetPositionY();
    bool const backwards = twin->GetVictim() == bot && toSpotX * toTwinX + toSpotY * toTwinY < 0.0f;

    if (MoveTo(TRIAL_OF_THE_CRUSADER_MAP_ID, to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), false, false,
               false, true, MovementPriority::MOVEMENT_COMBAT, true, backwards))
        return true;

    return bot->isMoving();
}

bool TwinValkyrMainTankHoldLightTwinAction::Execute(Event /*event*/)
{
    Unit* fjola = GetFjola(botAI);
    if (!fjola)
        return false;

    return HoldTwin(fjola);
}

bool TwinValkyrAssistTankHoldDarkTwinAction::Execute(Event /*event*/)
{
    Unit* eydis = GetEydis(botAI);
    if (!eydis)
        return false;

    return HoldTwin(eydis);
}

Player* TwinValkyrRedirectThreatAction::GetRedirectTank()
{
    Unit* twin = GetTwinDpsTarget(botAI);
    if (!twin)
        return nullptr;

    Player* tank = GetTwinTank(bot, twin);
    return tank && tank->IsAlive() ? tank : nullptr;
}

Unit* TwinValkyrRedirectThreatAction::GetThreatDumpTarget() { return GetTwinDpsTarget(botAI); }

bool TwinValkyrFocusTwinAction::Execute(Event /*event*/) { return AttackDirect(GetTwinDpsTarget(botAI)); }
