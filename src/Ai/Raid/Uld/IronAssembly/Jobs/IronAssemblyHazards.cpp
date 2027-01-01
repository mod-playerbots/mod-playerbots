/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyHazards.h"
#include "EncounterHelpers.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyTanks.h"
#include "LastMovementValue.h"
#include <algorithm>

namespace UldIronAssembly
{
namespace
{
std::optional<Position> StationOf(Player* bot)
{
    if (std::optional<CouncilSpot> const& spot = RaidSpotOf(bot))
        return spot->at;

    if (std::optional<CouncilSpot> const& spot = TankSpotOf(bot))
        return spot->at;

    Unit* focus = FocusOf(bot);
    return focus ? std::optional(focus->GetPosition()) : std::nullopt;
}

using Hazards = std::vector<EncounterHelpers::HazardCircle>;

constexpr float CLEAR_ENOUGH = 0.5f;

Hazards HazardsOf(Player* bot, float brundirClearance, std::vector<Position> const& runes)
{
    Hazards hazards;
    if (brundirClearance > 0.0f)
        hazards.emplace_back(ViewOf(bot).members.brundir->GetPosition(), brundirClearance);

    for (Position const& rune : runes)
        hazards.emplace_back(rune, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE);

    return hazards;
}

bool Clear(Position const& spot, Hazards const& hazards)
{
    return std::ranges::all_of(hazards, [&](EncounterHelpers::HazardCircle const& hazard)
                               { return hazard.first.GetExactDist2d(spot) >= hazard.second - CLEAR_ENOUGH; });
}

bool Escape(RaidWalkAction& walker, Player* bot, Hazards const& hazards)
{
    LastMovement const& booked = walker.Booked();
    if (booked.priority == MovementPriority::MOVEMENT_FORCED && bot->isMoving() &&
        Clear(booked.lastMoveShort, hazards))
        return MoveExactly(walker, bot, booked.lastMoveShort, MovementPriority::MOVEMENT_FORCED);

    std::optional<Position> const station = StationOf(bot);
    Position const clear = EncounterHelpers::FindNearestPositionClearOfHazards(
        bot, hazards, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS, ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_STEP,
        ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_ANGLE_STEP, station ? &*station : nullptr);
    return clear != Position() && MoveExactly(walker, bot, clear, MovementPriority::MOVEMENT_FORCED);
}

bool TendrilsReach(CouncilView const& view, Player* member)
{
    return view.tendrils && member->GetDistance2d(view.members.brundir) < ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE;
}

bool OverloadReaches(CouncilView const& view, Player* member)
{
    return view.overload && !PlayerbotAI::IsTank(member) &&
           member->GetDistance2d(view.members.brundir) < ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE;
}

bool RuneNear(Player* member, std::vector<Position> const& runes)
{
    return !ClearOf(*member, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_DANGER_RADIUS);
}
}

bool MustMove(Player* bot, Player* member)
{
    CouncilView const& view = ViewOf(bot);
    return MeltdownRunner(member, view.members.steelbreaker) || TendrilsReach(view, member) ||
           OverloadReaches(view, member) ||
           RuneNear(member, member == bot ? RunesOfDeath(bot) : FindRunesOfDeath(member));
}

bool InTendrils(Player* bot) { return TendrilsReach(ViewOf(bot), bot); }

bool InOverload(Player* bot) { return OverloadReaches(ViewOf(bot), bot); }

bool NearRuneOfDeath(Player* bot) { return ViewOf(bot).members.AliveCount() && RuneNear(bot, RunesOfDeath(bot)); }

bool EscapeTendrils(RaidWalkAction& walker, Player* bot)
{
    return ViewOf(bot).members.brundir &&
           Escape(walker, bot, HazardsOf(bot, ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE, {}));
}

bool EscapeOverload(RaidWalkAction& walker, Player* bot)
{
    if (!ViewOf(bot).members.brundir)
        return walker.LetGo();

    Hazards const hazards = HazardsOf(bot, ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE, RunesOfDeath(bot));
    return Clear(*bot, hazards) ? walker.LetGo() : Escape(walker, bot, hazards);
}

bool EscapeRunes(RaidWalkAction& walker, Player* bot)
{
    std::vector<Position> const& runes = RunesOfDeath(bot);
    return !runes.empty() && Escape(walker, bot, HazardsOf(bot, 0.0f, runes));
}
}
