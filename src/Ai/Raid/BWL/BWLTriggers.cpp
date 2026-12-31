/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLTriggers.h"
#include "BWLHelpers.h"
#include "Playerbots.h"

using namespace BlackwingLairHelpers;

// General

bool BwlSuppressionDeviceTrigger::IsActive()
{
    // Until MoP, only rogues could disarm suppression devices.
    // If raid cheats are enabled, any bot can disarm the devices.
    if (botAI->HasCheat(BotCheatMask::raid) || bot->IsClass(CLASS_ROGUE))
    {
        GuidVector gos = AI_VALUE(GuidVector, "nearest game objects");
        for (auto i = gos.begin(); i != gos.end(); ++i)
        {
            GameObject const* go = botAI->GetGameObject(*i);
            if (IsActiveSuppressionDeviceInRange(go, bot))
                return true;
        }
    }
    return false;
}

// Razorgore the Untamed

bool BwlRazorgoreNotMindControlledTrigger::IsActive()
{
    if (Unit* boss = AI_VALUE2(Unit*, "find target", "razorgore the untamed"))
        return !boss->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_MINDCONTROL));
    return false;
}

// Vaelastrasz the Corrupt

bool BwlVaelastraszPositioningTrigger::IsActive()
{
    // Prevent non-tanks from rotating the boss while the tanks gain threat.
    if (Unit* boss = AI_VALUE2(Unit*, "find target", "vaelastrasz the corrupt"))
        return boss->GetVictim() != bot;
    return false;
}

bool BwlVaelastraszBurningAdrenalineTrigger::IsActive()
{
    // No check for Vaelastrasz, because bots may still have burning adrenaline even after Vaelastrasz died.
    return bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_BURNING_ADRENALINE));
}

// Broodlord Lashlayer

bool BwlBroodlordRangedTooCloseTrigger::IsActive()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    if (Unit* boss = AI_VALUE2(Unit*, "find target", "broodlord lashlayer"))
    {
        // In case the bot pulled aggro, prevent it from kiting the boss through the room.
        if (boss->GetVictim() != bot)
            return bot->GetDistance2d(boss) < BROODLORD_SAFE_DISTANCE;
    }
    return false;
}

// Firemaw / Ebonroc / Flamegor

bool BwlBlackDrakeNotVictimTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", bossName);
    if (!boss)
        return false;

    // The tank holding the boss stays where it is to avoid rotating the boss.
    return boss->GetVictim() != bot;
}

bool BwlEbonrocShadowTankSwapTrigger::IsActive()
{
    if (!PlayerbotAI::IsTank(bot) || bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_SHADOW_OF_EBONROC)))
        return false;

    Unit* ebonroc = AI_VALUE2(Unit*, "find target", "ebonroc");
    if (!ebonroc || !ebonroc->IsAlive() || AI_VALUE(Unit*, "current target") != ebonroc)
        return false;

    Unit* victim = ebonroc->GetVictim();
    return victim && victim != bot &&
           victim->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_SHADOW_OF_EBONROC));
}

// Chromaggus

bool BwlAfflictionBronzeTrigger::IsActive()
{
    return bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_BROOD_AFFLICTION_BRONZE));
}

// Nefarian

bool BwlNefarianPositioningTrigger::IsActive()
{
    // A DPS or tank on a Bone Construct has to reach it, wherever it stands around him.
    if (!PlayerbotAI::IsHeal(bot) && IsBoneConstruct(AI_VALUE(Unit*, "current target")))
        return false;

    // Prevent non-tanks from rotating the boss while the tanks gain threat.
    if (Unit* boss = AI_VALUE2(Unit*, "find target", "nefarian"))
        return boss->GetVictim() != bot;
    return false;
}

bool BwlNefarianWildMagicTrigger::IsActive()
{
    return bot->getClass() == CLASS_MAGE &&
        bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_WILD_MAGIC));
}

bool BwlNefarianCorruptedTotemTrigger::IsActive()
{
    // Shaman call: the shamans drop totems that buff Nefarian and his adds or burn the raid. DPS kill them.
    if (!PlayerbotAI::IsDps(bot) || !AI_VALUE2(Unit*, "find target", "nefarian"))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && IsCorruptedTotem(target))
        return false;

    return FindCorruptedTotem(botAI) != nullptr;
}

// Trash

bool BwlDeathTalonWyrmguardTrackTrigger::IsActive()
{
    return IsWyrmguardTrackingDue(botAI);
}

bool BwlDeathTalonWyrmguardPullTaggedTrigger::IsActive()
{
    return IsWyrmguardPullTagged(botAI);
}

bool BwlDeathTalonWyrmguardResetTrigger::IsActive()
{
    return IsWyrmguardInstanceStale(botAI);
}

bool BwlDeathTalonWyrmguardMarkTrigger::IsActive()
{
    return IsNearWyrmguardPack(bot) || !GetWyrmguardAttackers(botAI).empty();
}

bool BwlDeathTalonWyrmguardHoldActiveTrigger::IsActive()
{
    return !PlayerbotAI::IsTank(bot) && IsWyrmguardHoldActive(botAI);
}

bool BwlDeathTalonWyrmguardTakeTrigger::IsActive()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    WyrmguardOwners const owners = GetWyrmguardOwners(botAI);
    Unit const* wyrmguard = GetAssignedWyrmguard(bot, owners);
    if (!wyrmguard || IsWyrmguardTankOrderedAway(botAI))
        return false;

    // An owner taunts its Wyrmguard as soon as it is in reach, whoever it attacks, and does not walk to it.
    if (wyrmguard->GetVictim() != bot)
        return bot->GetExactDist(wyrmguard) <= WYRMGUARD_TAKE_RANGE;

    Unit const* target = AI_VALUE(Unit*, "current target");
    return !target || !IsPackWyrmguard(target) || IsAssignedToOtherTank(bot, target, owners);
}

bool BwlDeathTalonWyrmguardTankSpreadTrigger::IsActive()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit const* wyrmguard = GetAssignedWyrmguard(botAI);
    return wyrmguard && wyrmguard->GetVictim() == bot && !IsWyrmguardTankOrderedAway(botAI) &&
           FindWyrmguardToSpreadFrom(botAI, wyrmguard);
}

bool BwlDeathTalonWyrmguardRangedTrigger::IsActive()
{
    return PlayerbotAI::IsRanged(bot) && FindWyrmguardToMoveAwayFrom(botAI);
}

bool BwlDeathTalonWyrmguardPullBackTrigger::IsActive()
{
    return PlayerbotAI::IsTank(bot) && FindWyrmguardToPullBack(botAI);
}

bool BwlDeathTalonWyrmguardTakePositionTrigger::IsActive()
{
    return IsWyrmguardStationActive(botAI);
}

bool BwlDeathTalonWyrmguardBearFormTrigger::IsActive()
{
    ShapeshiftForm const form = bot->GetShapeshiftForm();
    return bot->getClass() == CLASS_DRUID && form != FORM_BEAR && form != FORM_DIREBEAR &&
           IsWyrmguardTankHolding(botAI);
}

bool BwlDeathTalonWyrmguardDefensiveStanceTrigger::IsActive()
{
    return bot->getClass() == CLASS_WARRIOR && bot->GetShapeshiftForm() != FORM_DEFENSIVESTANCE &&
           IsWyrmguardTankHolding(botAI);
}

bool BwlDeathTalonWyrmguardEbonrocCallTrigger::IsActive()
{
    return GetDueWyrmguardEbonrocCall(botAI) != WyrmguardEbonrocCall::None;
}

bool BwlDeathTalonWyrmguardWaitFollowTrigger::IsActive()
{
    Position point;
    return !bot->IsInCombat() && GetWyrmguardWaitPoint(botAI, point) &&
           (bot->isMoving() || bot->GetExactDist2d(point) >= WYRMGUARD_STATION_RADIUS);
}
