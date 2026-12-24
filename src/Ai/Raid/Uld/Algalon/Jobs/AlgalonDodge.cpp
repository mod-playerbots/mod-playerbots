/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonDodge.h"

#include <algorithm>
#include <functional>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonPositions.h"
#include "AlgalonState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
enum class AlgalonPathRule
{
    Clear,
    Field,
    Any,
};

Position FindAlgalonClearSpot(Player* bot, float markerClearance, AlgalonPathRule rule, Position const* prefer,
                              HazardSweepCache& sweep, std::function<bool(float, float)> const& also = {})
{
    auto const reachable = [bot, rule, &also](float x, float y)
    {
        if (!AlgalonSpotInRoom(x, y) || (also && !also(x, y)))
            return false;

        switch (rule)
        {
            case AlgalonPathRule::Clear:
                return !AlgalonPathCrossesHole(bot, x, y);
            case AlgalonPathRule::Field:
                return !AlgalonPathCrossesHole(bot, x, y, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE);
            default:
                return true;
        }
    };
    return FindNearestPositionClearOfHazards(bot, GetAlgalonDodgeHazards(bot, markerClearance),
                                             ULDUAR_ALGALON_DODGE_SEARCH_RADIUS, ULDUAR_ALGALON_SWEEP_STEP,
                                             ULDUAR_ALGALON_SWEEP_ANGLE_STEP, prefer, reachable, &sweep);
}

Unit* MeleeDodgeTarget(Player* bot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot) || IsAlgalonPhased(bot))
        return nullptr;

    Unit* boss = GetAlgalon(botAI);
    if (!boss || !boss->IsAlive() || botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != boss)
        return nullptr;

    return boss;
}
}

bool AlgalonCosmicSmashThreatens(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    return botAI && !IsAlgalonPhased(bot) &&
           AlgalonCosmicSmashMarkerNear(botAI, bot->GetPosition(), ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS);
}

bool AlgalonDyingStarThreatens(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && !IsAlgalonPhased(bot) &&
           DyingStarNear(*state, bot->GetPosition(), ULDUAR_ALGALON_STAR_DYING_RADIUS);
}

bool AlgalonCosmicSmashMarkerNear(PlayerbotAI* botAI, Position const& spot, float radius)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state)
        return false;

    for (AlgalonScanUnit const& marker : state->markers)
        if (spot.GetExactDist2d(marker.position.GetPositionX(), marker.position.GetPositionY()) <= radius)
            return true;

    return false;
}

bool AlgalonSmashHoldsGround(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return botAI && state && !IsAlgalonPhased(bot) &&
           (AlgalonCosmicSmashMarkerNear(botAI, bot->GetPosition(), ULDUAR_ALGALON_COSMIC_SMASH_HOLD_RADIUS) ||
            DyingStarNear(*state, bot->GetPosition(), ULDUAR_ALGALON_STAR_DYING_HOLD_RADIUS));
}

std::vector<HazardCircle> GetAlgalonDodgeHazards(Player* bot, float markerClearance)
{
    std::vector<HazardCircle> hazards;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return hazards;

    for (AlgalonScanUnit const& marker : state->markers)
        hazards.emplace_back(marker.position, markerClearance);

    for (AlgalonScanUnit const& hole : state->holes)
        hazards.emplace_back(hole.position, ULDUAR_ALGALON_HOLE_EXIT_RADIUS);

    bool const phased = IsAlgalonPhased(bot);
    for (AlgalonScanUnit const& star : state->stars)
        if (StarDying(star) || (phased && star.underDying))
            hazards.emplace_back(star.position, ULDUAR_ALGALON_STAR_DYING_RADIUS);

    return hazards;
}

bool AlgalonUnderStarNear(Player* bot, float radius)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    return std::any_of(state->stars.begin(), state->stars.end(), [bot, radius](AlgalonScanUnit const& star)
                       { return star.underDying && bot->GetExactDist2d(star.position) < radius; });
}

bool AlgalonPathCrossesHole(Player* bot, float x, float y, float clearance)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && HoleAcrossPath(*state, bot->GetPosition(), x, y, IsAlgalonPhased(bot), clearance);
}

bool AlgalonWalkEntersField(Player* bot, float x, float y, float standClearance)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || state->holes.empty())
        return false;

    for (AlgalonScanUnit const& hole : state->holes)
        if (hole.position.GetExactDist2d(x, y) < standClearance)
            return true;

    return HoleAcrossPath(*state, bot->GetPosition(), x, y, false, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE) != nullptr;
}

bool AlgalonWalkAround(Player* bot, Position const& to, Position& next)
{
    next = to;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return true;

    AlgalonScanUnit const* hole =
        HoleAcrossPath(*state, bot->GetPosition(), to.GetPositionX(), to.GetPositionY(), IsAlgalonPhased(bot));
    return !hole || FindHoleDetour(bot, *state, *hole, to, next);
}

bool AlgalonPhasedInField(Player* bot)
{
    return IsAlgalonPhased(bot) && AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS);
}

Position FindAlgalonSmashDodge(Player* bot)
{
    HazardSweepCache sweep;
    Position anchor;
    Position const* prefer = GetAlgalonDodgeAnchor(bot, anchor) ? &anchor : nullptr;
    Position clear;
    if (Unit* boss = prefer ? nullptr : MeleeDodgeTarget(bot))
    {
        Position const at = boss->GetPosition();
        float const reach = bot->GetMeleeRange(boss) - ULDUAR_ALGALON_MELEE_SPOT_INSET;
        clear = FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE, AlgalonPathRule::Clear, &at, sweep,
                                     [&at, reach](float x, float y) { return at.GetExactDist2d(x, y) <= reach; });
    }

    if (clear == Position())
        clear = FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE, AlgalonPathRule::Clear, prefer, sweep);

    if (clear == Position())
        clear =
            FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, AlgalonPathRule::Clear, prefer, sweep);

    if (clear == Position())
        clear =
            FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, AlgalonPathRule::Field, prefer, sweep);

    if (clear == Position())
        clear =
            FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, AlgalonPathRule::Any, prefer, sweep);

    return clear;
}

Position FindAlgalonFieldExit(Player* bot)
{
    Position clear;
    HazardSweepCache sweep;
    Position anchor;
    Position const* prefer = GetAlgalonSlotAnchor(bot, anchor) ? &anchor : nullptr;
    for (AlgalonPathRule rule : {AlgalonPathRule::Clear, AlgalonPathRule::Field, AlgalonPathRule::Any})
    {
        clear = FindAlgalonClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS, rule, prefer, sweep);
        if (clear != Position())
            break;
    }

    return clear;
}

bool IsAlgalonCosmicSmashDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AlgalonEngaged(botAI))
        return false;

    bool const smash = AlgalonCosmicSmashThreatens(bot);
    bool const star = !smash && AlgalonDyingStarThreatens(bot);

    return smash || star;
}

bool IsAlgalonLeaveBlackHoleDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AlgalonEngaged(botAI))
        return false;

    if (IsAlgalonPhased(bot))
        return AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS) ||
               AlgalonUnderStarNear(bot, ULDUAR_ALGALON_STAR_DYING_RADIUS);

    return !AlgalonBigBangCasting(botAI) && AlgalonHoleNear(bot, ULDUAR_ALGALON_SHELTER_RADIUS);
}
}
