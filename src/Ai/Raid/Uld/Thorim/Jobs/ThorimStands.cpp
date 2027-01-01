/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimStands.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "ThorimBlizzard.h"
#include "ThorimCamp.h"
#include "ThorimFrostNova.h"
#include "ThorimLightning.h"
#include "ThorimOpening.h"
#include "ThorimRing.h"
#include "ThorimState.h"
#include "ThorimTanks.h"
#include "ThorimTargets.h"
#include "Timer.h"
#include <cmath>
#include <string>

namespace UldThorim
{
namespace
{
LastMovement& Booking(Player* bot)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
}

bool IsTankRole(ThorimPhase2Role role)
{
    return role == ThorimPhase2Role::MainTank || role == ThorimPhase2Role::OffTank;
}

Position CampSpotInReach(Player* bot, Unit* boss, Position const& spot)
{
    bool const heals = PartOf(bot).heals;
    if (ThorimLitOrb(bot) || ThorimFrostNovaPending(bot) ||
        (!heals &&
         boss->GetExactDist2d(ULDUAR_THORIM_PHASE2_TANK_SPOT) <= ULDUAR_THORIM_OPENING_SETTLED_RADIUS))
        return spot;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* target = heals ? AI_VALUE(Unit*, "party member to heal") : CurrentTargetOf(bot);
    if (!target || target == bot || !target->IsAlive() ||
        target->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return spot;

    float const range =
        AiOf(bot)->GetRange(heals ? "heal" : "spell") + bot->GetCombatReach() + target->GetCombatReach();
    float const out = spot.GetExactDist2d(target) - range;
    if (out <= 0.0f)
        return spot;

    if (bot->GetExactDist2d(target) <= range && bot->GetExactDist2d(spot) <= out + ULDUAR_THORIM_CAMP_REACH_SLACK)
        return bot->GetPosition();

    Position const nearer = SpotAt(spot, BearingTo(spot, *target), out + ULDUAR_THORIM_CAMP_REACH_INSET);
    return ThorimArenaFloorPoint(bot, nearer.GetPositionX(), nearer.GetPositionY()).value_or(spot);
}

Spot CampSpot(Player* bot, Unit* boss)
{
    uint8 const* slot = RangedSlotOf(bot);
    if (!slot)
        return std::nullopt;

    if (!boss)
        return RangedSpot(*slot);

    if (Spot opening = ThorimOpeningSpot(bot))
    {
        ThorimFrostNovaStep(bot, boss, *opening);
        return CampSpotInReach(bot, boss, *opening);
    }

    Position stand = ThorimRangedSpot(bot, boss, *slot);
    bool const novaStep = ThorimFrostNovaStep(bot, boss, stand);
    bool const stays = !bot->isMoving() && ThorimCampWalkEntersLitCone(bot, stand) &&
                       !(novaStep && ThorimWalkBeatsCone(bot, stand, getMSTime()));
    return stays || ThorimFrostNovaWalkHeld(bot, stand) ? bot->GetPosition() : CampSpotInReach(bot, boss, stand);
}

Spot TankSpot(Player* bot, Unit* boss, ThorimPhase2Role role)
{
    bool const main = role == ThorimPhase2Role::MainTank;
    Player* const holder = boss ? HeldBy(boss) : nullptr;
    bool const tankHolds = holder && PlayerbotAI::IsTank(holder);
    if (main && boss && holder != bot && !tankHolds && !bot->HasAura(SPELL_UNBALANCING_STRIKE) &&
        (!ClassTauntReady(AiOf(bot)) || !bot->IsWithinCombatRange(boss, ULDUAR_THORIM_TAUNT_RANGE)))
        return std::nullopt;

    return holder == bot || (main && !tankHolds) ? ULDUAR_THORIM_PHASE2_TANK_SPOT : ULDUAR_THORIM_PHASE2_OFFTANK_SPOT;
}

class ThorimSifBlizzardAction : public MoveAwayFromCreatureAction
{
public:
    ThorimSifBlizzardAction(PlayerbotAI* botAI, std::string const& name)
        : MoveAwayFromCreatureAction(botAI, name, NPC_SIF_BLIZZARD, ULDUAR_THORIM_SIF_BLIZZARD_RADIUS) {}

    bool Execute(Event event) override
    {
        ThorimPhase2Role const role = ThorimPhase2Active(bot) ? GetThorimPhase2Role(bot) : ThorimPhase2Role::None;
        if (role != ThorimPhase2Role::MeleeRing && role != ThorimPhase2Role::Ranged)
            return MoveAwayFromCreatureAction::Execute(event);

        bool const melee = role == ThorimPhase2Role::MeleeRing;
        Spot const escape = melee ? ThorimRingBlizzardStep(bot) : ThorimCampBlizzardEscape(bot);
        if (!escape || (melee && ThorimRingChainWait(bot, *escape)))
            return false;

        ThorimReleaseStalledWalk(bot);
        return MoveTo(bot->GetMapId(), escape->GetPositionX(), escape->GetPositionY(), escape->GetPositionZ(), false,
                      false, false, true, MovementPriority::MOVEMENT_FORCED, true);
    }
};
}

RowAction LeaveThorimBlizzard() { return MakeRow<ThorimSifBlizzardAction>(); }

ThorimPhase2Role GetThorimPhase2Role(Player* bot)
{
    ThorimPart const& part = PartOf(bot);
    ThorimPhase2Role role = part.OnRangedSpot() ? ThorimPhase2Role::Ranged : ThorimPhase2Role::MeleeRing;
    if (part.tank)
        role = IsThorimAnchorTank(bot) ? ThorimPhase2Role::MainTank : ThorimPhase2Role::OffTank;

    return role;
}

Spot ThorimPhase2Spot(Player* bot, ThorimPhase2Role role)
{
    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return std::nullopt;

    Unit* boss = GetThorim(bot);
    if (role == ThorimPhase2Role::Ranged)
        return CampSpot(bot, boss);

    if (IsTankRole(role))
        return TankSpot(bot, boss, role);

    return boss ? ThorimRingSpot(bot, boss) : std::nullopt;
}

void ThorimReleaseStalledWalk(Player* bot)
{
    LastMovement& last = Booking(bot);
    if (!bot->isMoving() && last.msTime && getMSTimeDiff(last.msTime, getMSTime()) > ULDUAR_THORIM_WALK_STALL_MS)
        last.clear();
}

void ThorimReleaseRetargetedWalk(Player* bot, Position const& target)
{
    LastMovement& last = Booking(bot);
    if (last.msTime && last.priority <= MovementPriority::MOVEMENT_COMBAT &&
        target.GetExactDist2d(last.lastMoveShort) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE)
        last.clear();
}

Spot ThorimPhase2Walk(Player* bot)
{
    if (!ThorimPhase2Active(bot))
        return std::nullopt;

    ThorimPhase2Role const role = GetThorimPhase2Role(bot);
    bool const melee = role == ThorimPhase2Role::MeleeRing;
    Spot const spot = melee || !IsThorimSifBlizzardDue(bot) ? ThorimPhase2Spot(bot, role) : std::nullopt;
    if (!spot)
        return std::nullopt;

    bool due = false;
    if (IsTankRole(role))
        due = ThorimTankSpotNeedsMove(bot, *spot);
    else if (!melee)
        due = (bot->GetDistance(*spot) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE || ThorimFrostNovaStepShort(bot, *spot)) &&
              (!ThorimWalkUnderBlizzard(bot, *bot, *spot) || ThorimCampSpotInLitCone(bot, *bot));
    else if (!ThorimRingBlizzardCovered(bot, *spot))
    {
        due = ThorimRingWantsMove(bot, *spot);
        if (!due)
            WriteThorimState(bot).ringArrived.insert(bot->GetGUID());

        due = due && !ThorimRingChainWait(bot, *spot);
    }

    return due ? spot : std::nullopt;
}

bool IsThorimSifBlizzardDue(Player* bot)
{
    Unit* boss = GetThorim(bot);
    if (boss && boss->GetVictim() == bot)
        return false;

    ThorimPhase2Role const role = ThorimPhase2Active(bot) ? GetThorimPhase2Role(bot) : ThorimPhase2Role::None;
    if (IsTankRole(role))
        return false;

    if (role == ThorimPhase2Role::MeleeRing)
    {
        Spot const step = ThorimRingBlizzardStep(bot);
        return step && !ThorimRingChainWait(bot, *step);
    }

    if (role == ThorimPhase2Role::Ranged)
        return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimSpotUnderBlizzard(bot, *bot) &&
               !ThorimCampSpotInLitCone(bot, *bot);

    return ThorimSifBlizzardNear(bot);
}

bool WalkToPhase2Spot(RaidWalkAction& self, Player* bot)
{
    Spot const spot = ThorimPhase2Walk(bot);
    if (!spot)
        return false;

    ThorimPhase2Role const role = GetThorimPhase2Role(bot);
    bool const ranged = role == ThorimPhase2Role::Ranged;
    if (role == ThorimPhase2Role::MeleeRing)
        WriteThorimState(bot).ringArrived.erase(bot->GetGUID());

    if (ranged && bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) &&
        (ThorimCampSpotInLitCone(bot, *bot) || ThorimFrostNovaStepping(bot)))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    Unit* const boss = GetThorim(bot);
    bool const backward = IsTankRole(role) && boss->GetVictim() == bot &&
                          std::cos(bot->GetAbsoluteAngle(*spot) - bot->GetAbsoluteAngle(boss)) < 0.0f;

    ThorimReleaseStalledWalk(bot);
    if (ranged && (ThorimLitOrb(bot) || ThorimFrostNovaPending(bot)))
        ThorimReleaseRetargetedWalk(bot, *spot);

    GoTo(self, *spot, MovementPriority::MOVEMENT_COMBAT, true, backward);

    if (role == ThorimPhase2Role::MeleeRing)
        return true;

    return ranged ? bot->GetDistance(*spot) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE
                  : !ThorimTankSpotNeedsMove(bot, *spot);
}
}
