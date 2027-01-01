/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirOpening.h"
#include "Creature.h"
#include "HodirCommon.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include <algorithm>
#include <tuple>

namespace UldHodir
{
namespace
{
constexpr float SOUTH = -RAID_PI / 2.0f;
constexpr float FIRST_ROW = 29.5f;
constexpr float ROW_YARDS = 5.0f;
constexpr float SEAT_YARDS = 5.5f;
constexpr std::ptrdiff_t SEATS_PER_ROW = 4;
constexpr float WEST_TURN_DEGREES = 38.0f;
constexpr float EAST_TURN_DEGREES = 33.0f;
}

std::optional<Position> HodirWaitingSpot(PlayerbotAI* botAI, Creature* hodir)
{
    std::vector<Player*> casters = LivingRaiders(botAI->GetBot());
    std::erase_if(casters,
                  [](Player* member)
                  {
                      return PlayerbotAI::IsTank(member) ||
                             (!PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsHeal(member));
                  });
    std::ranges::sort(casters, {},
                      [](Player* member) { return std::tuple(!PlayerbotAI::IsHeal(member), member->GetGUID()); });

    auto const found = std::ranges::find(casters, botAI->GetBot());
    if (found == casters.end())
        return std::nullopt;

    std::ptrdiff_t const index = found - casters.begin();
    std::ptrdiff_t const seat = index / 2;
    float const radius = FIRST_ROW + ROW_YARDS * static_cast<float>(seat / SEATS_PER_ROW);
    float const along = SEAT_YARDS * static_cast<float>(seat % SEATS_PER_ROW) / radius;
    float const bearing = index % 2 ? SOUTH + Radians(EAST_TURN_DEGREES) + along
                                    : SOUTH - Radians(WEST_TURN_DEGREES) - along;
    Point const place = Ahead(At(hodir), bearing, radius);
    return Position(place.x, place.y, hodir->GetPositionZ());
}
}
