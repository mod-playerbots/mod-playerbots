/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaState.h"

#include "FreyaCommon.h"
#include "FreyaHealing.h"
#include "FreyaStateWrite.h"
#include "Group.h"
#include "PetDefines.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "Unit.h"

#include <algorithm>

namespace UldFreya
{
namespace
{
void TickFreyaArmy(FreyaArmyState& army, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint32 ghoulMark = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId() ||
            member->getClass() != CLASS_DEATH_KNIGHT)
            continue;

        for (Unit* minion : member->m_Controlled)
        {
            if (minion && minion->IsAlive() && minion->GetEntry() == NPC_ARMY_OF_THE_DEAD)
                ghoulMark = std::max(ghoulMark, minion->GetGUID().GetCounter());
        }
    }

    army.ghoulMark = std::max(army.ghoulMark, ghoulMark);
    army.scanMs = getMSTime();
}
}

void TickFreya(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->GetInstanceId())
        return;

    bool const armyScan = bot->getClass() == CLASS_DEATH_KNIGHT;
    bool const healScan = IsFreyaTankHealer(bot);
    if (!armyScan && !healScan)
        return;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    if (healScan)
        UpdateFreyaTankHeal(freyaTankHealStates.For(bot->GetInstanceId()), bot, state);

    if (armyScan && !state.detonatingLashers.empty())
        TickFreyaArmy(freyaArmyStates.For(bot->GetInstanceId()), bot);
}
}
