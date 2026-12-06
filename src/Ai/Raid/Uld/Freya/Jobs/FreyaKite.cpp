/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaKite.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

#include <cstdio>

using namespace EncounterHelpers;

namespace UldFreya
{
Unit* GetFreyaSnaplasherToKite(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsTank(bot))
        return nullptr;

    Unit* chaser = nullptr;
    for (ObjectGuid const& guid : GetFreyaScan(botAI).PossibleTargets())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && unit->GetEntry() == NPC_SNAPLASHER && unit->GetVictim() == bot)
        {
            chaser = unit;
            break;
        }
    }

    float const chaserSpeed = chaser ? chaser->GetSpeed(MOVE_RUN) : 0.0f;
    float const ownSpeed = bot->GetSpeed(MOVE_RUN);

    return chaser && chaserSpeed < ownSpeed ? chaser : nullptr;
}

float GetFreyaSnaplasherKiteReach(Unit* snaplasher, Player* bot, float margin)
{
    return snaplasher->GetMeleeRange(bot) + margin;
}

bool IsFreyaKiteDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    Unit* snaplasher = GetFreyaSnaplasherToKite(botAI);
    if (!snaplasher)
        return false;

    return bot->GetExactDist2d(snaplasher) <
           GetFreyaSnaplasherKiteReach(snaplasher, bot, ULDUAR_FREYA_SNAPLASHER_KITE_MARGIN);
}
}
