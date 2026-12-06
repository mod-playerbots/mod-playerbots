/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleTargets.h"

#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RazorscaleCommon.h"
#include "RtiTargetValue.h"

using namespace EncounterHelpers;

namespace UldRazorscale
{
Unit* GetRazorscaleAddKillTarget(PlayerbotAI* botAI)
{
    Unit* sentinel = nullptr;
    Unit* watcher = nullptr;
    Unit* guardian = nullptr;

    for (ObjectGuid const& guid : GetRazorscaleScan(botAI).PossibleTargets())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL:
                if (!sentinel || unit->GetHealth() < sentinel->GetHealth())
                    sentinel = unit;
                break;
            case RazorscaleBossHelper::UNIT_DARK_RUNE_WATCHER:
                if (!watcher)
                    watcher = unit;
                break;
            case RazorscaleBossHelper::UNIT_DARK_RUNE_GUARDIAN:
                if (!guardian)
                    guardian = unit;
                break;
            default:
                break;
        }
    }

    if (sentinel)
        return sentinel;

    return watcher ? watcher : guardian;
}

Unit* GetRazorscaleKillTarget(PlayerbotAI* botAI)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return nullptr;

    if (boss->GetPositionZ() <= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
        return boss;

    return GetRazorscaleAddKillTarget(botAI);
}

bool IsRazorscaleKillTargetDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMechanicTrackerBot(bot, ULDUAR_MAP_ID))
        return false;

    Unit* target = GetRazorscaleKillTarget(botAI);
    if (!target)
        return false;

    Group* group = bot->GetGroup();
    if (group && group->GetTargetIcon(RtiTargetValue::skullIndex) == target->GetGUID())
        return false;

    return true;
}

bool IsRazorscalePetControlDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    return bot->GetGuardianPet() != nullptr;
}
}
