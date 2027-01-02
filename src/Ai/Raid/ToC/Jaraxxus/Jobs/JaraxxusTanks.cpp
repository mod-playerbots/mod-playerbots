/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusTanks.h"

#include <algorithm>

#include "Creature.h"
#include "Playerbots.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
Creature* SecondAlive(Player* bot, std::vector<ObjectGuid> const& guids)
{
    bool skipped = false;
    for (ObjectGuid guid : guids)
    {
        Creature* creature = ResolveAlive(bot, guid);
        if (!creature)
            continue;

        if (skipped)
            return creature;

        skipped = true;
    }

    return nullptr;
}

Unit* PickInfernal(Player* bot, JaraxxusScan const& scan)
{
    Unit* lowest = nullptr;
    Unit* onBot = nullptr;
    for (ObjectGuid guid : scan.infernals)
    {
        Creature* infernal = ResolveAlive(bot, guid);
        if (!infernal)
            continue;

        if (!lowest)
            lowest = infernal;

        Unit* victim = infernal->GetVictim();
        if (victim && victim != bot && victim->ToPlayer())
            return infernal;

        if (!onBot && victim == bot)
            onBot = infernal;
    }

    return onBot ? onBot : lowest;
}

bool AnyLivingAssistTankOne(Player* bot)
{
    thread_local ToCGroupMemo<bool> assistTankOne;
    return assistTankOne.Get(bot, [bot](bool& any)
    {
        std::vector<Player*> const members = AliveMembersOnMap(bot);
        any = std::any_of(members.begin(), members.end(),
                          [](Player* member) { return PlayerbotAI::IsAssistTankOfIndex(member, 1, true); });
    });
}
}

Unit* GetJaraxxusAssistTankAdd(PlayerbotAI* botAI, uint8 index)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return nullptr;

    Unit* add = nullptr;
    if (index == 0)
    {
        add = FirstAlive(bot, scan->mistresses);
        if (!add && !AnyLivingAssistTankOne(bot))
            add = PickInfernal(bot, *scan);
    }
    else if (index == 1)
    {
        add = PickInfernal(bot, *scan);
        if (!add)
            add = SecondAlive(bot, scan->mistresses);
    }

    return add;
}

bool JaraxxusMainTankHolds(PlayerbotAI* botAI)
{
    if (!botAI || !PlayerbotAI::IsMainTank(botAI->GetBot()))
        return false;

    Unit* jaraxxus = GetJaraxxus(botAI);
    return jaraxxus && jaraxxus->IsInCombat();
}

bool JaraxxusAssistTankHolds(PlayerbotAI* botAI, uint8 index)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && PlayerbotAI::IsAssistTankOfIndex(bot, index, true) && GetJaraxxusAssistTankAdd(botAI, index);
}
}
