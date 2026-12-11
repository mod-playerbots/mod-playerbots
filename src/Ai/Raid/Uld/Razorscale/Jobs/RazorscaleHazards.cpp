/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleHazards.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RazorscaleCommon.h"
#include "Unit.h"

#include <limits>
#include <list>
#include <vector>

using namespace EncounterHelpers;

namespace UldRazorscale
{
Unit* RazorscaleBossHelper::FindDevouringFlameNear(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();

    Unit* nearest = nullptr;
    float best = std::numeric_limits<float>::max();

    for (ObjectGuid const& guid : GetRazorscaleScan(botAI).Hostiles())
    {
        if (guid.GetEntry() != UNIT_DEVOURING_FLAME)
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != UNIT_DEVOURING_FLAME)
            continue;

        float const distance = bot->GetDistance2d(unit);
        if (distance > radius)
            continue;

        if (!nearest || distance < best)
        {
            nearest = unit;
            best = distance;
        }
    }

    return nearest;
}

void RazorscaleBossHelper::CollectDevouringFlames(Player* bot, float radius, std::vector<Position>& out)
{
    out.clear();
    if (!bot)
        return;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, UNIT_DEVOURING_FLAME, radius);

    out.reserve(found.size());
    for (Creature* flame : found)
    {
        if (!flame || !flame->IsAlive())
            continue;

        out.push_back(flame->GetPosition());
    }
}

bool RazorscaleBossHelper::DevouringFlameBlocks(std::vector<Position> const& flames, float x, float y)
{
    for (Position const& flame : flames)
    {
        if (flame.GetExactDist2d(x, y) < DEVOURING_FLAME_CLEAR_RADIUS)
            return true;
    }

    return false;
}

bool RazorscaleBossHelper::DevouringFlameBlocks(Player* bot, float x, float y)
{
    if (!bot)
        return false;

    std::vector<Position> flames;
    CollectDevouringFlames(bot, DEVOURING_FLAME_CLEAR_RADIUS + bot->GetExactDist2d(x, y), flames);

    return DevouringFlameBlocks(flames, x, y);
}

bool IsRazorscaleDevouringFlameUp(PlayerbotAI* botAI)
{
    RazorscaleScan& scan = GetRazorscaleScan(botAI);
    Unit* boss = scan.Boss();
    if (!boss)
        return false;

    for (ObjectGuid const& npc : scan.Hostiles())
    {
        if (npc.GetEntry() != RazorscaleBossHelper::UNIT_DEVOURING_FLAME)
            continue;

        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DEVOURING_FLAME)
            return true;
    }

    return false;
}

bool IsRazorscaleSentinelUp(PlayerbotAI* botAI)
{
    RazorscaleScan& scan = GetRazorscaleScan(botAI);
    Unit* boss = scan.Boss();
    if (!boss)
        return false;

    for (ObjectGuid const& npc : scan.Hostiles())
    {
        if (npc.GetEntry() != RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            continue;

        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            return true;
    }

    return false;
}

bool IsRazorscaleSentinelWhirling(PlayerbotAI* botAI)
{
    RazorscaleScan& scan = GetRazorscaleScan(botAI);
    Unit* boss = scan.Boss();
    if (!boss)
        return false;

    for (ObjectGuid const& npc : scan.Hostiles())
    {
        if (npc.GetEntry() != RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            continue;

        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL &&
            (unit->HasAura(RazorscaleBossHelper::SPELL_SENTINEL_WHIRLWIND) ||
             unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL)))
            return true;
    }

    return false;
}

bool IsRazorscaleInFlameBreath(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (boss->GetPositionZ() >= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
        return false;

    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        return false;

    return IsBotInFrontalCone(bot, boss, RazorscaleBossHelper::FLAME_BREATH_CONE,
                              RazorscaleBossHelper::FLAME_BREATH_RANGE);
}

bool IsRazorscaleSentinelTooClose(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    for (ObjectGuid const& npc : GetRazorscaleScan(botAI).Hostiles())
    {
        if (npc.GetEntry() != RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            continue;

        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL &&
            bot->GetDistance2d(unit) < RazorscaleBossHelper::SENTINEL_AVOID_RADIUS)
            return true;
    }

    return false;
}

bool IsRazorscaleWhirlwindTooClose(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    for (ObjectGuid const& npc : GetRazorscaleScan(botAI).Hostiles())
    {
        if (npc.GetEntry() != RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            continue;

        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL &&
            (unit->HasAura(RazorscaleBossHelper::SPELL_SENTINEL_WHIRLWIND) ||
             unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL)) &&
            bot->GetDistance2d(unit) < RazorscaleBossHelper::SENTINEL_AVOID_RADIUS)
            return true;
    }

    return false;
}
}
