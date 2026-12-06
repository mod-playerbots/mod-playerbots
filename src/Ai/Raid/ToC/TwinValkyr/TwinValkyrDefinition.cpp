/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCDefinitions.h"

#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "Strategy.h"
#include "TwinValkyrActions.h"
#include "ToCEncounterGate.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrCover.h"
#include "TwinValkyrLust.h"
#include "TwinValkyrMultipliers.h"
#include "TwinValkyrState.h"
#include "TwinValkyrTanks.h"
#include "TwinValkyrTargets.h"
#include "TwinValkyrTriggers.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCTwinValkyr;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool TwinValkyrDpsTargetOwned(PlayerbotAI* botAI)
{
    return IsRaidDpsBot(botAI->GetBot()) && ToCEncounterIsLive(botAI, ToCEncounter::TwinValkyr) &&
           GetTwinDpsTarget(botAI);
}

bool TwinValkyrTankTargetOwned(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* fjola = GetFjola(botAI);
    if (IsTwinAttackable(fjola) && IsTwinTank(bot, fjola))
        return true;

    Unit* eydis = GetEydis(botAI);
    return IsTwinAttackable(eydis) && IsTwinTank(bot, eydis);
}

void DefineTwinValkyr(EncounterBuilder& e)
{
    e.Node<TwinValkyrPactInterruptDutyTrigger, TwinValkyrInterruptPactAction>(ACTION_EMERGENCY + 8);
    e.Node<TwinValkyrVortexRequiresEssenceTrigger, TwinValkyrSwapEssenceForVortexAction>(ACTION_EMERGENCY + 7);
    e.Node<TwinValkyrOrbCoverDueTrigger, TwinValkyrCastOrbCoverAction>(ACTION_EMERGENCY + 5);
    e.Node<TwinValkyrVortexDefensiveTrigger, TwinValkyrCastVortexDefensiveAction>(ACTION_EMERGENCY + 4);
    e.Node<TwinValkyrOrbIncomingTrigger, TwinValkyrDodgeOrbAction>(ACTION_EMERGENCY + 3);
    e.Node<TwinValkyrSoakOrbDueTrigger, TwinValkyrSoakOrbAction>(ACTION_EMERGENCY + 2);
    e.Node<TwinValkyrNextPortalDueTrigger, TwinValkyrWalkToNextPortalAction>(ACTION_EMERGENCY + 1);
    e.Node<TwinValkyrNeedsCampEssenceTrigger, TwinValkyrTakeCampEssenceAction>(ACTION_RAID + 5);
    e.Node<TwinValkyrEngagedByMainTankTrigger, TwinValkyrMainTankHoldLightTwinAction>(ACTION_RAID + 4);
    e.Node<TwinValkyrDarkbaneNeedsAssistTankTrigger, TwinValkyrAssistTankHoldDarkTwinAction>(ACTION_RAID + 3);
    e.Node<TwinValkyrRedirectThreatTrigger, TwinValkyrRedirectThreatAction>(ACTION_RAID + 2);
    e.Node<TwinValkyrCampStandTrigger, TwinValkyrMoveToCampStandAction>(ACTION_RAID + 1);
    e.Node<TwinValkyrDpsTargetTrigger, TwinValkyrFocusTwinAction>(ACTION_RAID);

    e.LiveMultiplier<TwinValkyrControlTankMovementMultiplier>(Family::AnyMovement);
    e.LiveMultiplier<TwinValkyrTauntGuardMultiplier>(Family::Spell);
    e.LiveMultiplier<TwinValkyrInterruptHoldMultiplier>(Family::AnyAction);
    e.LiveMultiplier<TwinValkyrRedirectGuardMultiplier>(Family::AnyMovement | Family::Spell);

    e.OwnTargeting("twin valkyr dps target guard", Role::Any, TwinValkyrDpsTargetOwned, Family::DpsAssist);
    e.OwnTargeting("twin valkyr tank target guard", Role::Any, TwinValkyrTankTargetOwned, Family::TankAssist);

    e.Block("twin valkyr camp hold", Role::Any, TwinValkyrCampHold,
            Family::Reach | Family::ReachHeal | Family::SetBehind | Family::RearFlank | Family::CombatFormationMove |
                Family::Follow | Family::Flee | Family::RunAway | Family::MoveRandom | Family::Charge | Family::Blink |
                Family::Disengage);

    e.Block("twin valkyr power infusion hold", Role::Heal, TwinValkyrBurstHeld, 0,
            {"power infusion", "power infusion on party"});

    e.Block("twin valkyr orb cover hold", Role::Any, TwinValkyrOrbCoverHeld, 0, {"divine sacrifice"});

    e.Tick(&TickTwinValkyr);
}
}

EncounterDefinition const& ToCTwinValkyrDefinition()
{
    static EncounterDefinition const definition(static_cast<uint32>(ToCEncounter::TwinValkyr), ToCGate,
                                                &DefineTwinValkyr);
    return definition;
}
