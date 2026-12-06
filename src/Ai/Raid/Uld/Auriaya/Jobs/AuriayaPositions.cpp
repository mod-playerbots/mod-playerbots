/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaPositions.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

#include <string>
#include <vector>

namespace UldAuriaya
{
int GetAuriayaStationIndex(std::vector<Unit*> const& roomPools)
{
    int best = 0;
    float bestClearance = -1.0f;

    for (int i = 0; i < ULDUAR_AURIAYA_STATION_COUNT; ++i)
    {
        Position const& spot = ULDUAR_AURIAYA_MAINTANK_SPOTS[i];
        float const clearance = GetAuriayaPoolClearance(roomPools, spot.GetPositionX(), spot.GetPositionY());
        if (clearance >= ULDUAR_AURIAYA_STATION_FOUL_RADIUS)
            return i;

        if (clearance > bestClearance)
        {
            bestClearance = clearance;
            best = i;
        }
    }

    return best;
}

bool GetAuriayaAnchor(PlayerbotAI* botAI, Player* bot, Unit* boss, std::vector<Unit*> const& roomPools,
                      Position& out, float& tolerance)
{
    if (!boss)
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        int const station = GetAuriayaStationIndex(roomPools);

        out = ULDUAR_AURIAYA_MAINTANK_SPOTS[station];
        tolerance = ULDUAR_AURIAYA_MAINTANK_SPOT_TOLERANCE;
        return true;
    }

    if (!PlayerbotAI::IsRanged(bot))
        return false;

    tolerance = ULDUAR_AURIAYA_SOAK_SPOT_TOLERANCE;
    return GetAuriayaSoakSpot(botAI, bot, boss, roomPools, out);
}

bool IsAuriayaRaidPositionDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsMainTank(bot) && !PlayerbotAI::IsRanged(bot))
        return false;

    Unit* boss = GetAuriaya(botAI);
    if (!boss || !boss->IsInCombat())
        return false;

    if (IsInAuriayaPool(bot))
        return false;

    std::vector<Unit*> const roomPools = GetAuriayaRoomPools(botAI);

    Position anchor;
    float tolerance = 0.0f;
    if (!GetAuriayaAnchor(botAI, bot, boss, roomPools, anchor, tolerance))
        return false;

    if (GetAuriayaPoolClearance(roomPools, anchor.GetPositionX(), anchor.GetPositionY()) <
        ULDUAR_AURIAYA_SEEPING_ESSENCE_RADIUS)
        return false;

    return bot->GetExactDist2d(&anchor) > tolerance;
}
}
