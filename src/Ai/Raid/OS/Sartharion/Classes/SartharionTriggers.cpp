/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTriggers.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDirectTargeting.h"
#include "RaidTankDefensive.h"
#include "SartharionDefensives.h"
#include "SartharionDodges.h"
#include "SartharionDrakes.h"
#include "SartharionFlank.h"
#include "SartharionHealing.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionTsunami.h"
#include "SartharionWindows.h"
#include "SharedDefines.h"

#include <cmath>

using namespace OsSartharion;

bool SartharionTargetTrigger::IsActive()
{
    Unit* pick = GetSartharionTarget(botAI);
    if (!pick)
        return false;

    return AI_VALUE(Unit*, "current target") != pick || RaidPetOffPick(botAI, pick);
}

bool SartharionOffTankCooldownTrigger::IsActive()
{
    if (!IsOffTank(bot) || !OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    return OffTankCooldownWindowOpen(bot) && NextTankDefensive(botAI, bot) != 0;
}

bool SartharionMeleePositioningTrigger::IsActive()
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsMainTank(bot) || IsOffTank(bot) || OffTankAtPile(bot))
        return false;

    return SartharionEncounterActive(bot) && bot->IsInCombat();
}

bool SartharionTsunamiCorridorTrigger::IsActive() { return NeedsTsunamiDodge(bot); }

bool SartharionTwilightFissureTrigger::IsActive() { return NeedsFissureDodge(bot); }

bool SartharionMainTankHoldTrigger::IsActive()
{
    return PlayerbotAI::IsMainTank(bot) && OnThePlatform(bot) && SartharionEncounterActive(bot);
}

bool SartharionDrakeLandingTrigger::IsActive()
{
    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    if (!IsOffTank(bot) && !(PlayerbotAI::IsMelee(bot) && PlayerbotAI::IsDps(bot)))
        return false;

    if (!IsOffTank(bot) && LoneOffTankRaid(bot) && !LandedDrakes(bot).empty())
        return false;

    return LandingDrake(bot) != nullptr;
}

bool SartharionOffTankHoldTrigger::IsActive()
{
    return (IsOffTank(bot) || OffTankAtPile(bot)) && OnThePlatform(bot) && SartharionEncounterActive(bot) &&
           GetOffTank(bot);
}

bool SartharionRedirectThreatTrigger::IsActive()
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    Player* tank = RedirectTankFor(bot);
    return tank && tank != bot;
}

bool SartharionMainTankCooldownTrigger::IsActive()
{
    if (!PlayerbotAI::IsMainTank(bot) || !OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    return MainTankButtonDue(bot, MainTankCooldownWindow(bot)) && NextMainTankButton(botAI) != 0;
}

bool SartharionBeaconTrigger::IsActive() { return BeaconDueOn(botAI) != nullptr; }

bool SartharionGuardianSpiritTrigger::IsActive() { return GuardianSpiritDueOn(botAI) != nullptr; }

bool SartharionWaveHotTrigger::IsActive() { return WaveHotFor(botAI).spellId != 0; }

bool SartharionMainTankAuraTrigger::IsActive() { return MainTankFireAuraMissing(botAI); }

bool SartharionDemoralizeTrigger::IsActive() { return DemoralizeTargetFor(botAI) != nullptr; }

bool SartharionTranquilizeTrigger::IsActive()
{
    if (bot->getClass() != CLASS_HUNTER || !OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    return TranquilizeTargetFor(bot) != nullptr;
}

bool SartharionRaidHoldTrigger::IsActive()
{
    if (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot))
        return false;

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    if (std::abs(bot->GetPositionY() - SafeCorridorY(bot)) > CORRIDOR_ARRIVAL_TOLERANCE)
        return true;

    return std::abs(bot->GetPositionX() - RaidLineX(bot)) > RaidLineToleranceX(bot);
}

bool SartharionFlankTrigger::IsActive()
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsMainTank(bot) || IsOffTank(bot))
        return false;

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    return OffSartharionFlank(bot);
}

bool SartharionDrakeRearTrigger::IsActive()
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsMainTank(bot) || IsOffTank(bot))
        return false;

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    Unit* drake = bot->GetVictim();
    if (!drake || !IsDrakeEntry(drake->GetEntry()))
        return false;

    Position stand;
    switch (MeleeWaveStand(bot, stand))
    {
        case WaveStand::Held:
            return false;
        case WaveStand::Walk:
            return true;
        default:
            return !BehindDrake(drake, *bot) || InFlameBreath(GetSartharion(bot), *bot);
    }
}

bool SartharionTankShapeshiftTrigger::IsActive()
{
    if (bot->getClass() != CLASS_DRUID || !PlayerbotAI::IsTank(bot))
        return false;

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    if (!botAI->CanCastSpell("dire bear form", bot) && !botAI->CanCastSpell("bear form", bot))
        return false;

    return !botAI->HasAnyAuraOf(bot, "dire bear form", "bear form", nullptr);
}

bool SartharionOffPlatformTrigger::IsActive() { return NeedsPlatformReturn(bot); }

bool SartharionPortalEnterTrigger::IsActive() { return TwilightPortalFor(bot) != nullptr; }

bool SartharionRealmExitTrigger::IsActive()
{
    return HasTwilightShift(bot) && (RetreatsFromRealm(bot) || !TwilightAddsAlive(bot));
}

bool SartharionRealmReengageTrigger::IsActive()
{
    if (!LeftRealmRecently(bot) || !OnThePlatform(bot))
        return false;

    Unit* pick = GetSartharionTarget(botAI);
    if (!pick)
        return false;

    if (botAI->GetState() != BOT_STATE_COMBAT)
        return true;

    return AI_VALUE(Unit*, "current target") != pick && AI_VALUE2(bool, "invalid target", "current target");
}

bool SartharionRealmDefensiveTrigger::IsActive()
{
    return RealmDefensiveWindowOpen(botAI) && NextMagicDefensive(botAI, bot, 0) != 0;
}
