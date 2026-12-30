/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionOpening.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidWaitingGeometry.h"
#include "RaidWaitingPlaces.h"
#include "SartharionTanks.h"

namespace OsSartharion
{
std::optional<Position> SartharionWaitingSpot(PlayerbotAI* botAI, Creature* boss)
{
    Player* bot = botAI->GetBot();
    Player* mainTank = EncounterHelpers::GetGroupMainTank(bot);
    float const front = RaidWaitingPathClearance(boss, bot) + RaidWaitingGeometry::TANK_GAP;
    if (mainTank == bot)
    {
        Point const place = Ahead(At(boss), Bearing(At(boss), DRAG_CORNER), front);
        return Position(place.x, place.y, boss->GetPositionZ());
    }

    return RaidWaitingRowPlace(bot, boss, RAID_WAITING_BEARING, front,
                               [mainTank](Player* member) -> std::optional<uint8>
                               {
                                   if (member == mainTank)
                                       return std::nullopt;

                                   if (PlayerbotAI::IsTank(member))
                                       return 2;

                                   return PlayerbotAI::IsHeal(member) || PlayerbotAI::IsRanged(member) ? 0 : 1;
                               });
}
}
