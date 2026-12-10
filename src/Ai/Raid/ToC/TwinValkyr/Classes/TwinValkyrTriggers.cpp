/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrTriggers.h"
#include "ToCData.h"
#include "ToCEncounterGate.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrCover.h"
#include "TwinValkyrEssence.h"
#include "TwinValkyrInterrupts.h"
#include "TwinValkyrOrbs.h"
#include "TwinValkyrSoak.h"
#include "TwinValkyrTanks.h"
#include "TwinValkyrTargets.h"
#include "TwinValkyrVortex.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidDefensive.h"
#include "RaidDirectTargeting.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCTwinValkyr;

namespace
{
constexpr uint32 SPELL_AUTO_SHOT = 75;

bool WantsEssenceFor(PlayerbotAI* botAI, Player* bot, bool vortex)
{
    TwinEssenceWant const want = GetWantedEssence(botAI);
    return (want.reason == TwinEssenceReason::Vortex) == vortex && TwinEssenceClickDue(bot, want);
}

bool InAutoShotRange(Player* bot, Unit* target)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_AUTO_SHOT);
    if (!info)
        return false;

    float range = bot->GetSpellMaxRangeForTarget(target, info);
    bot->ApplySpellMod(info->Id, SPELLMOD_RANGE, range);
    return bot->IsWithinCombatRange(target, range);
}
}

bool TwinValkyrPactInterruptDutyTrigger::IsActive()
{
    Unit* twin = GetTwinCastingPact(botAI);
    return twin && IsTwinPactInterrupter(botAI, twin);
}

bool TwinValkyrVortexRequiresEssenceTrigger::IsActive() { return WantsEssenceFor(botAI, bot, true); }

bool TwinValkyrOrbIncomingTrigger::IsActive()
{
    return !TwinValkyrDodgeYields(botAI) && TwinOrbThreatens(botAI, TWIN_ORB_DODGE_CLEARANCE);
}

bool TwinValkyrSoakOrbDueTrigger::IsActive()
{
    Position spot;
    return TwinValkyrSoakWalkDue(botAI, spot);
}

bool TwinValkyrOrbCoverDueTrigger::IsActive() { return TwinOrbCoverSpell(botAI) != nullptr; }

bool TwinValkyrVortexDefensiveTrigger::IsActive()
{
    RaidPredictedHit hit;
    return static_cast<bool>(
        GetRaidPersonalDefensive(botAI, TOC_DEFENSIVE_SCOPE, GetTwinVortexHit(botAI, hit) ? &hit : nullptr));
}

bool TwinValkyrNextPortalDueTrigger::IsActive()
{
    Position spot;
    Creature* portal = nullptr;
    TwinEssenceReason reason = TwinEssenceReason::None;
    return TwinValkyrNextPortalDue(botAI, spot, portal, reason);
}

bool TwinValkyrNeedsCampEssenceTrigger::IsActive() { return WantsEssenceFor(botAI, bot, false); }

bool TwinValkyrEngagedByMainTankTrigger::IsActive()
{
    Unit* fjola = GetFjola(botAI);
    return IsTwinAttackable(fjola) && IsTwinTank(bot, fjola);
}

bool TwinValkyrDarkbaneNeedsAssistTankTrigger::IsActive()
{
    Unit* eydis = GetEydis(botAI);
    if (!IsTwinAttackable(eydis) || !IsTwinTank(bot, eydis))
        return false;

    Unit* fjola = GetFjola(botAI);
    return !fjola || !IsTwinTank(bot, fjola);
}

bool TwinValkyrRedirectThreatTrigger::IsActive()
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    if (!ToCEncounterIsLive(botAI, ToCEncounter::TwinValkyr))
        return false;

    Unit* twin = GetTwinDpsTarget(botAI);
    if (!twin)
        return false;

    Player* tank = GetTwinTank(bot, twin);
    if (!tank || tank == bot || !tank->IsAlive())
        return false;

    return bot->getClass() != CLASS_HUNTER || InAutoShotRange(bot, twin);
}

bool TwinValkyrCampStandTrigger::IsActive() { return TwinValkyrStandWalkDue(botAI); }

bool TwinValkyrDpsTargetTrigger::IsActive()
{
    if (!IsRaidDpsBot(bot) || !ToCEncounterIsLive(botAI, ToCEncounter::TwinValkyr))
        return false;

    Unit* twin = GetTwinDpsTarget(botAI);
    return twin && (AI_VALUE(Unit*, "current target") != twin || RaidPetOffPick(botAI, twin));
}
