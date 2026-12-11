/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Hazards.h"

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"
#include "XT002Common.h"

namespace UldXT002
{
bool InsideXT002Hazard(PlayerbotAI* botAI, Player* bot)
{
    GuidVector const& npcs = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get();
    for (ObjectGuid const& guid : npcs)
    {
        if (guid.GetEntry() != PB_NPC_XT002_VOID_ZONE && guid.GetEntry() != PB_NPC_XT002_BOOMBOT)
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        if (unit->GetEntry() == PB_NPC_XT002_VOID_ZONE &&
            unit->GetExactDist2d(bot) < ULDUAR_XT002_VOID_ZONE_RADIUS)
            return true;

        if (unit->GetEntry() == PB_NPC_XT002_BOOMBOT && PlayerbotAI::IsMelee(bot) &&
            unit->GetExactDist2d(bot) < ULDUAR_XT002_BOOMBOT_AVOID_RADIUS)
            return true;
    }

    return false;
}

bool IsXT002DebuffCarrierDue(PlayerbotAI* botAI, Player* bot)
{
    if (!bot->HasAura(GetXT002GravityBombSpellId(bot)) && !bot->HasAura(GetXT002SearingLightSpellId(bot)))
        return false;

    return GetXT002(botAI) != nullptr;
}

bool IsXT002HazardDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    bool hazardNear = false;

    if (PlayerbotAI::IsMelee(bot) && bot->FindNearestCreature(PB_NPC_XT002_BOOMBOT, ULDUAR_XT002_BOOMBOT_AVOID_RADIUS))
        hazardNear = true;
    else if (!bot->HasAura(GetXT002SearingLightSpellId(bot)) && !bot->HasAura(GetXT002GravityBombSpellId(bot)) &&
             bot->FindNearestCreature(PB_NPC_XT002_VOID_ZONE, ULDUAR_XT002_VOID_ZONE_RADIUS))
        hazardNear = true;

    return hazardNear && GetXT002(botAI) != nullptr;
}
}
