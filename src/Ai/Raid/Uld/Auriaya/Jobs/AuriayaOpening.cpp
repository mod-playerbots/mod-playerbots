/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaOpening.h"
#include "AuriayaCommon.h"
#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include <algorithm>
#include <tuple>
#include <vector>

namespace UldAuriaya
{
namespace
{
std::vector<Point> const TANK_PLACES = {{1925.92f, 78.58f}, {1922.73f, 77.13f}, {1919.55f, 75.68f}};
std::vector<Point> const MELEE_PLACES = {{1925.17f, 82.64f}, {1922.44f, 81.4f},  {1919.71f, 80.15f},
                                         {1916.98f, 78.91f}, {1923.51f, 86.28f}, {1920.78f, 85.04f},
                                         {1918.05f, 83.79f}, {1915.32f, 82.55f}};
std::vector<Point> const HEALER_PLACES = {{1922.7f, 89.75f},
                                          {1920.33f, 88.68f},
                                          {1917.97f, 87.6f},
                                          {1915.6f, 86.52f},
                                          {1913.23f, 85.44f}};
std::vector<Point> const RANGED_PLACES = {{1920.88f, 92.77f}, {1918.7f, 91.78f},  {1916.51f, 90.78f},
                                          {1914.33f, 89.79f}, {1912.15f, 88.79f}, {1917.25f, 94.96f},
                                          {1915.06f, 93.97f}, {1912.88f, 92.97f}, {1910.69f, 91.98f}};

std::vector<Point> const& PlacesOf(Player* player)
{
    return PlayerbotAI::IsTank(player)     ? TANK_PLACES
           : PlayerbotAI::IsHeal(player)   ? HEALER_PLACES
           : PlayerbotAI::IsRanged(player) ? RANGED_PLACES
                                           : MELEE_PLACES;
}
}

std::optional<Position> AuriayaWaitingSpot(PlayerbotAI* botAI, Creature* auriaya)
{
    Player* bot = botAI->GetBot();
    std::vector<Point> const& places = PlacesOf(bot);
    std::vector<Player*> peers = LivingRaiders(bot);
    std::erase_if(peers, [&](Player* member) { return &PlacesOf(member) != &places; });
    std::ranges::sort(peers, {},
                      [](Player* member) { return std::tuple(!PlayerbotAI::IsMainTank(member), member->GetGUID()); });

    std::size_t const rank = std::ranges::find(peers, bot) - peers.begin();
    if (rank >= std::min(peers.size(), places.size()))
        return std::nullopt;

    return Position(places[rank].x, places[rank].y, auriaya->GetPositionZ());
}
}
