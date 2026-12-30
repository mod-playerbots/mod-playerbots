/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RampTriggers.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "RampBossHelper.h"
#include "RampShared.h"
#include "ThreatHelpers.h"

using namespace EncounterHelpers;
using namespace RampShared;

// Watchkeeper Gargolmar

bool GargolmarHellfireWatchersAreActiveTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_HELLFIRE_CITADEL_RAMPARTS) && FindThreatTarget(bot, "hellfire watcher");
}

// Omor the Unscarred

bool OmorTreacheryAuraTrigger::IsActive()
{
    if (!FindThreatTarget(bot, "omor the unscarred"))
        return false;

    if (!helper.HasTreacheryAura(bot))
        return false;

    return !PlayerbotAI::IsMainTank(bot);
}

bool OmorTankHasTreacheryAuraTrigger::IsActive()
{
    if (!FindThreatTarget(bot, "omor the unscarred"))
        return false;

    Player* tank = GetGroupMainTank(bot);

    if (!tank || tank == bot)
        return false;

    return helper.HasTreacheryAura(tank);
}

bool OmorRangedSpreadTrigger::IsActive()
{
    return PlayerbotAI::IsRanged(bot) &&
           GetNearestPlayerInRadius(bot, OMOR_TREACHERY_AURA_SAFE_DISTANCE) &&
           FindThreatTarget(bot, "omor the unscarred");
}

bool OmorFiendishHoundIsActiveTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_HELLFIRE_CITADEL_RAMPARTS) && FindThreatTarget(bot, "fiendish hound");
}

// Vazruden & Nazan

bool VazrudenTankPositionBossTrigger::IsActive()
{
    Unit* nazan = FindThreatTarget(bot, "nazan");
    if (nazan && !nazan->IsFlying())
        return false;

    return PlayerbotAI::IsMainTank(bot) && FindThreatTarget(bot, "vazruden");
}

bool VazrudenBossIsActiveTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_HELLFIRE_CITADEL_RAMPARTS) && FindThreatTarget(bot, "vazruden");
}

bool NazanBossTremorTotemTrigger::IsActive()
{
    if (bot->getClass() != CLASS_SHAMAN)
        return false;

    Unit* nazan = FindThreatTarget(bot, "nazan");
    if (!nazan || nazan->IsFlying())
        return false;

    Map* map = nazan->GetMap();
    if (!map || !map->IsHeroic())
        return false;

    return !AI_VALUE2(bool, "has totem", "tremor totem");
}

bool NazanBossFireResistanceTotemTrigger::IsActive()
{
    if (bot->getClass() != CLASS_SHAMAN)
        return false;

    Unit* nazan = FindThreatTarget(bot, "nazan");
    if (!nazan || nazan->IsFlying())
        return false;

    return !AI_VALUE2(bool, "has totem", "fire resistance totem");
}

bool NazanBossFireResistanceAuraTrigger::IsActive()
{
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    Unit* nazan = FindThreatTarget(bot, "nazan");
    if (!nazan || nazan->IsFlying())
        return false;

    return !botAI->HasAura("fire resistance aura", bot);
}
