/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnRubble.h"

#include <algorithm>

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Unit.h"

namespace UldKologarn
{
Unit* GetKologarnLooseRubble(PlayerbotAI* botAI, Player* bot)
{
    if (!bot)
        return nullptr;

    Unit* nearest = nullptr;
    Unit* nearestLoose = nullptr;
    float nearestDistance = ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS;
    float nearestLooseDistance = ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS;

    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_RUBBLE)
            continue;

        float const distance = bot->GetExactDist2d(unit);
        if (distance < nearestDistance)
        {
            nearest = unit;
            nearestDistance = distance;
        }

        if (unit->GetVictim() != bot && distance < nearestLooseDistance)
        {
            nearestLoose = unit;
            nearestLooseDistance = distance;
        }
    }

    return nearestLoose ? nearestLoose : nearest;
}

Position GetKologarnRubbleHoldSpot(PlayerbotAI* botAI, Unit* rubble)
{
    Player* bot = botAI->GetBot();
    Unit* kologarn = GetKologarn(botAI);

    float const raidY = kologarn ? kologarn->GetPositionY() : bot->GetPositionY();
    float const side = rubble && rubble->GetPositionY() >= raidY ? 1.0f : -1.0f;

    float const y = std::clamp(raidY + side * ULDUAR_KOLOGARN_RUBBLE_HOLD_OFFSET,
                               ULDUAR_KOLOGARN_WALKWAY_Y_MIN, ULDUAR_KOLOGARN_WALKWAY_Y_MAX);
    float const x = std::clamp(bot->GetPositionX(), ULDUAR_KOLOGARN_WALKWAY_X_MIN, ULDUAR_KOLOGARN_WALKWAY_X_MAX);

    return Position(x, y, ULDUAR_KOLOGARN_WALKWAY_Z, bot->GetOrientation());
}

bool IsKologarnRubbleTankDue(PlayerbotAI* botAI, Player* bot)
{
    if (!KologarnEncounterActive(botAI) || !IsKologarnOffTank(botAI, bot))
        return false;

    return GetKologarnNearestRubble(botAI, bot) != nullptr;
}

bool IsKologarnRubbleSlowdownDue(PlayerbotAI* botAI, Player* bot)
{
    if (!KologarnEncounterActive(botAI))
        return false;

    if (bot->getClass() != CLASS_HUNTER)
        return false;

    if (bot->GetSpellHistory()->HasCooldown(SPELL_FROST_TRAP))
        return false;

    return GetKologarnNearestRubble(botAI, bot) != nullptr;
}
}
