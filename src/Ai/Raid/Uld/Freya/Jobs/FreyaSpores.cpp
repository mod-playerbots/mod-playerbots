/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaSpores.h"
#include "Creature.h"
#include "FreyaBurn.h"
#include "FreyaWays.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_SPORE_SEARCH_RADIUS = 40.0f;
constexpr uint32 ULDUAR_FREYA_SPORE_CROWD = 6;
constexpr uint32 ULDUAR_FREYA_SPORE_CROWD_ON_THE_WAY = 8;
constexpr int ULDUAR_FREYA_SPORE_STANDS = 8;
constexpr float ULDUAR_FREYA_BURN_SPOT_DRIFT = 1.0f;
constexpr float ULDUAR_FREYA_NATURES_FURY_RADIUS = 8.0f;
constexpr float ULDUAR_FREYA_NATURES_FURY_CLEAR = 11.0f;

Position StandAt(Player* bot, Creature* spore) { return SporeStand(*bot, *spore, ULDUAR_FREYA_SPORE_STAND_RANGE); }

auto Unbombed(Player* bot)
{
    return [bot, bombs = Bombs(bot, ULDUAR_FREYA_SPORE_SEARCH_RADIUS + ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS,
                               ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS)](Creature* spore)
    { return !WalkBombed(bot, StandAt(bot, spore), bombs); };
}

Creature* ParkedSpore(Player* bot, Hazards const& pools)
{
    bool const parks = ViewOf(bot).melee && !TakesFreyaInBurn(bot);
    return parks ? ConservatorSpore(bot, WaveOf(bot).conservator, pools) : nullptr;
}

bool Crowded(Player* bot, Creature* spore, uint32 crowd)
{
    return OthersNear(bot, *spore, ULDUAR_FREYA_SPORE_RADIUS).size() >= crowd;
}

Stands CoverOf(Player* bot, Creature* spore, Hazards const& pools)
{
    Stands stands = RingRound(*spore, *bot, ULDUAR_FREYA_SPORE_STAND_RANGE, ULDUAR_FREYA_SPORE_STANDS);
    std::erase_if(stands, [&pools](Position const& stand) { return !Clear(stand, pools); });
    return stands;
}

std::vector<Stands> CoversToTake(Player* bot, Hazards const& pools)
{
    Creature* parked = ParkedSpore(bot, pools);
    Stands roomy;
    Stands crowded;
    for (Creature* spore : Spores(bot))
    {
        Stands const cover = CoverOf(bot, spore, pools);
        Stands& stands = Crowded(bot, spore, ULDUAR_FREYA_SPORE_CROWD) ? crowded : roomy;
        stands.insert(stands.end(), cover.begin(), cover.end());
    }
    return {parked ? CoverOf(bot, parked, pools) : Stands(), roomy.empty() ? crowded : roomy};
}

bool StillCovers(Player* bot, Position const& stand, Hazards const& pools)
{
    Creature* parked = ParkedSpore(bot, pools);
    return std::ranges::any_of(Spores(bot),
                               [&](Creature* spore)
                               {
                                   return spore->GetExactDist2d(stand) < ULDUAR_FREYA_SPORE_RADIUS - 1.0f &&
                                          (spore == parked ||
                                           !Crowded(bot, spore, ULDUAR_FREYA_SPORE_CROWD_ON_THE_WAY));
                               });
}

Creature* FuryShelter(Player* bot)
{
    auto const unbombed = Unbombed(bot);
    return Lowest(
        Spores(bot),
        [&](Creature* spore)
        { return OthersNear(bot, *spore, ULDUAR_FREYA_NATURES_FURY_RADIUS).empty() && unbombed(spore); },
        [bot](Creature* spore) { return bot->GetDistance2d(spore); });
}
}

Creature* ConservatorSpore(Player* bot, Unit* conservator, Hazards const& pools)
{
    if (!conservator)
        return nullptr;

    return Lowest(
        CreaturesAround(bot, conservator, ULDUAR_FREYA_SPORE_SEARCH_RADIUS, {NPC_HEALTHY_SPORE}),
        [&pools](Creature* spore) { return Clear(*spore, pools); },
        [conservator](Creature* spore) { return spore->GetExactDist2d(conservator); });
}

Position SporeStand(Position const& from, Position const& spore, float range)
{
    float const distance = from.GetExactDist2d(spore);
    float const ratio = distance <= range ? 1.0f : range / distance;
    return Position(spore.GetPositionX() + (from.GetPositionX() - spore.GetPositionX()) * ratio,
                    spore.GetPositionY() + (from.GetPositionY() - spore.GetPositionY()) * ratio, spore.GetPositionZ());
}

bool InCover(Player* bot, Position const& spot, float range)
{
    return std::ranges::any_of(Spores(bot),
                               [&](Creature* spore) { return spore->GetExactDist2d(spot) <= range; });
}

bool SporeWalkDue(Player* bot)
{
    if (!ViewOf(bot).freya || ViewOf(bot).tank)
        return false;

    if (std::optional<Position> const burnSpot = BurnMeleeSpot(bot))
        return OffBurnSpot(bot, *burnSpot);

    return WaveOf(bot).conservator && !bot->HasAura(SPELL_POTENT_PHEROMONES) && !Spores(bot).empty() &&
           !InCover(bot, *bot, ULDUAR_FREYA_SPORE_RADIUS - 1.0f);
}

bool WalkToSpore(RaidWalkAction& walk, Player* bot)
{
    if (!SporeWalkDue(bot))
        return walk.LetGo();

    FreyaHop& hop = MemoryOf(bot).spore;
    Hazards const pools = WayPools(bot, ULDUAR_FREYA_SPORE_WAY_RANGE);
    if (std::optional<Position> const burnSpot = BurnMeleeSpot(bot))
        return WalkRound(
            walk, bot, hop, pools,
            [&](Position const& end) { return end.GetExactDist2d(*burnSpot) <= ULDUAR_FREYA_BURN_SPOT_DRIFT; },
            [&] { return std::vector<Stands>{Stands{*burnSpot}}; });

    return WalkRound(
        walk, bot, hop, pools, [&](Position const& end) { return StillCovers(bot, end, pools); },
        [&] { return CoversToTake(bot, pools); });
}

bool FuryNearRaid(Player* bot)
{
    return ViewOf(bot).freya && !ViewOf(bot).tank &&
           (bot->HasAura(SPELL_NATURES_FURY_10) || bot->HasAura(SPELL_NATURES_FURY_25)) &&
           !OthersNear(bot, *bot, ULDUAR_FREYA_NATURES_FURY_RADIUS).empty();
}

bool CarryFuryAway(RaidWalkAction& walk, Player* bot)
{
    if (!FuryNearRaid(bot))
        return false;

    FreyaHop& hop = MemoryOf(bot).fury;
    if (CannotWalk(bot))
        return Drop(hop);

    if (Hopping(bot, hop) && OthersNear(bot, hop.spot, ULDUAR_FREYA_NATURES_FURY_RADIUS).empty())
        return true;

    Creature* shelter = FuryShelter(bot);
    if (shelter && bot->GetExactDist2d(shelter) > ULDUAR_FREYA_SPORE_STAND_RANGE)
        return HopTo(walk, bot, hop, StandAt(bot, shelter));

    Hazards hazards = Bombs(bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS);
    for (Player* ally : OthersNear(bot, *bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS))
        hazards.emplace_back(ally->GetPosition(), ULDUAR_FREYA_NATURES_FURY_CLEAR);

    FreyaSweep sweep(bot);
    sweep.Or(hazards);
    return HopTo(walk, bot, hop, sweep.spot);
}
}
