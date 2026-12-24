/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesDefensives.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"

namespace OsDrakes
{
namespace
{
bool HoldsTheDrake(Player* tank, SoloDrake drake)
{
    Creature* unit = GetSoloDrake(tank, drake);
    return unit && unit->GetVictim() == tank;
}
}

bool DrakeTankCooldownWindowOpen(Player* bot, SoloDrake drake)
{
    return bot && !HasTwilightShift(bot) && bot->GetHealthPct() < DRAKE_TANK_COOLDOWN_PCT && HoldsTheDrake(bot, drake);
}

void CallHumanDrakeTanks(Player* sender, SoloDrake drake)
{
    for (Player* tank : {EncounterHelpers::GetGroupMainTank(sender), EncounterHelpers::GetGroupAssistTank(sender, 0)})
    {
        if (!tank || !tank->IsAlive() || IsOsDutyBot(tank) || !DrakeTankCooldownWindowOpen(tank, drake))
            continue;

        if (uint32 const spellId = ReadyTankDefensiveSpell(tank, false, 0, 0))
            CallHumanTankDefensive(sender, tank, spellId, 0, "you are low");
    }
}
}
