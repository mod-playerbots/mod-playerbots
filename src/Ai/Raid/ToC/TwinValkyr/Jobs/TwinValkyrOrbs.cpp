/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrOrbs.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCSharedHelpers.h"
#include "TwinValkyrEssence.h"
#include "TwinValkyrState.h"
#include "TwinValkyrVortex.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_ORB_BLAST_MARGIN = 0.5f;
constexpr float TWIN_ORB_SAFE_PASS = TWIN_ORB_BLAST_RADIUS + TWIN_ORB_BLAST_MARGIN;
constexpr float TWIN_ORB_CATCH_PATH = 2.5f;
constexpr float TWIN_ORB_PULSE_STRIDE = 3.5f;
constexpr uint32 TWIN_ORB_PASS_HORIZON_MS = 1500;
constexpr uint32 TWIN_ORB_PASS_STEP_MS = 100;
constexpr uint32 TWIN_ORB_WAIT_MS = 3000;
constexpr uint32 TWIN_ORB_WAIT_GAP_MS = 2000;
constexpr float TWIN_HEAL_STOP_RANGE = 40.0f;
constexpr float TWIN_HEAL_STOP_PCT = 35.0f;

struct TwinAlly
{
    ObjectGuid guid;
    Position position;
    TwinColour essence = TwinColour::None;
};

std::vector<TwinAlly> const& Allies(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<TwinAlly>> memo;
    return memo.Get(bot, [bot](std::vector<TwinAlly>& out)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && member->IsInMap(bot))
                out.push_back({member->GetGUID(), member->GetPosition(), EssenceOf(member)});
        }
    });
}

bool OtherColourAllyNear(Player* bot, TwinColour colour, float radius)
{
    for (TwinAlly const& ally : Allies(bot))
        if (ally.guid != bot->GetGUID() && ally.essence != colour && bot->GetExactDist2d(ally.position) <= radius)
            return true;

    return false;
}

float PathEntry(TwinOrb const& orb, Position const& centre, float radius)
{
    float const flight = orb.position.GetExactDist2d(orb.destination);
    if (flight <= 0.0f)
        return orb.position.GetExactDist2d(centre) <= radius ? 0.0f : -1.0f;

    float const dx = (orb.destination.GetPositionX() - orb.position.GetPositionX()) / flight;
    float const dy = (orb.destination.GetPositionY() - orb.position.GetPositionY()) / flight;
    float const ox = orb.position.GetPositionX() - centre.GetPositionX();
    float const oy = orb.position.GetPositionY() - centre.GetPositionY();
    float const c = ox * ox + oy * oy - radius * radius;
    if (c <= 0.0f)
        return 0.0f;

    float const b = ox * dx + oy * dy;
    float const disc = b * b - c;
    if (disc < 0.0f)
        return -1.0f;

    float const along = -b - std::sqrt(disc);
    return along >= 0.0f && along <= flight ? along : -1.0f;
}

Position PathPoint(TwinOrb const& orb, float along)
{
    float const flight = orb.position.GetExactDist2d(orb.destination);
    float const scale = flight > 0.0f ? std::min(along, flight) / flight : 0.0f;
    float const dx = orb.destination.GetPositionX() - orb.position.GetPositionX();
    float const dy = orb.destination.GetPositionY() - orb.position.GetPositionY();
    return Position(orb.position.GetPositionX() + dx * scale, orb.position.GetPositionY() + dy * scale,
                    orb.position.GetPositionZ());
}

float SegmentGap(Position const& point, Position const& from, Position const& to)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const px = point.GetPositionX() - from.GetPositionX();
    float const py = point.GetPositionY() - from.GetPositionY();
    float const span = dx * dx + dy * dy;
    float const part = span > 0.0f ? std::clamp((px * dx + py * dy) / span, 0.0f, 1.0f) : 0.0f;
    return std::hypot(px - dx * part, py - dy * part);
}

bool CaughtFirst(Player* bot, TwinOrb const& orb)
{
    if (orb.speed <= 0.0f)
        return false;

    float const reach = PathEntry(orb, bot->GetPosition(), TWIN_ORB_DODGE_CLEARANCE);
    for (TwinAlly const& ally : Allies(bot))
    {
        if (ally.guid == bot->GetGUID() || ally.essence != orb.colour ||
            SegmentGap(ally.position, orb.position, orb.destination) > TWIN_ORB_CATCH_PATH)
            continue;

        float const caught = PathEntry(orb, ally.position, TWIN_ORB_TRIGGER_RADIUS);
        if (caught < 0.0f || (reach >= 0.0f && caught + TWIN_ORB_PULSE_STRIDE >= reach))
            continue;

        if (SegmentGap(bot->GetPosition(), PathPoint(orb, caught), PathPoint(orb, caught + TWIN_ORB_PULSE_STRIDE)) >=
            TWIN_ORB_BLAST_RADIUS + TWIN_ORB_BLAST_MARGIN)
            return true;
    }

    return false;
}

void AppendOrbPath(TwinOrb const& orb, std::vector<Position>& hazards)
{
    float const dx = orb.destination.GetPositionX() - orb.position.GetPositionX();
    float const dy = orb.destination.GetPositionY() - orb.position.GetPositionY();
    float const length = std::sqrt(dx * dx + dy * dy);
    float const reach = std::min(length, TWIN_ORB_HORIZON);

    auto const pointAt = [&](float along)
    {
        float const scale = length > 0.0f ? along / length : 0.0f;
        return Position(orb.position.GetPositionX() + dx * scale, orb.position.GetPositionY() + dy * scale,
                        orb.position.GetPositionZ());
    };

    for (float along = 0.0f; along < reach; along += 1.0f)
        hazards.push_back(pointAt(along));

    hazards.push_back(pointAt(reach));
}

std::vector<Position> OrbHazards(PlayerbotAI* botAI)
{
    std::vector<Position> hazards;
    TwinValkyrState const* state = StateOf(botAI);
    if (!state || state->orbs.empty())
        return hazards;

    Player* bot = botAI->GetBot();
    TwinColour const held = EssenceOf(bot);
    bool splashChecked = false;
    bool splash = false;
    for (TwinOrb const& orb : state->orbs)
    {
        if (held == TwinColour::None || orb.colour != held)
        {
            if (!CaughtFirst(bot, orb))
                AppendOrbPath(orb, hazards);

            continue;
        }

        if (!splashChecked)
        {
            splash = OtherColourAllyNear(bot, held, TWIN_ORB_SPLASH_ALLY_RADIUS);
            splashChecked = true;
        }

        if (splash)
            AppendOrbPath(orb, hazards);
    }

    return hazards;
}

float ClosestOrbPass(Player* bot, TwinValkyrState const& state, Position const& to, TwinColour held)
{
    float const fromX = bot->GetPositionX();
    float const fromY = bot->GetPositionY();
    float const walk = bot->GetExactDist2d(to);
    float const walkX = walk > 0.0f ? (to.GetPositionX() - fromX) / walk : 0.0f;
    float const walkY = walk > 0.0f ? (to.GetPositionY() - fromY) / walk : 0.0f;
    float const speed = bot->GetSpeed(MOVE_RUN);

    float closest = std::numeric_limits<float>::max();
    bool splashChecked = false;
    bool splash = false;
    for (TwinOrb const& orb : state.orbs)
    {
        bool const same = held != TwinColour::None && orb.colour == held;
        if (same && !splashChecked)
        {
            splash = OtherColourAllyNear(bot, held, TWIN_ORB_SPLASH_ALLY_RADIUS);
            splashChecked = true;
        }

        if (same ? !splash : CaughtFirst(bot, orb))
            continue;

        float const flight = orb.position.GetExactDist2d(orb.destination);
        float const flyX =
            flight > 0.0f ? (orb.destination.GetPositionX() - orb.position.GetPositionX()) / flight : 0.0f;
        float const flyY =
            flight > 0.0f ? (orb.destination.GetPositionY() - orb.position.GetPositionY()) / flight : 0.0f;
        for (uint32 ms = 0; ms <= TWIN_ORB_PASS_HORIZON_MS; ms += TWIN_ORB_PASS_STEP_MS)
        {
            float const seconds = ms / static_cast<float>(IN_MILLISECONDS);
            float const walked = std::min(speed * seconds, walk);
            float const flown = std::min(orb.speed * seconds, flight);
            float const dx = fromX + walkX * walked - (orb.position.GetPositionX() + flyX * flown);
            float const dy = fromY + walkY * walked - (orb.position.GetPositionY() + flyY * flown);
            closest = std::min(closest, std::hypot(dx, dy));
        }
    }

    return closest;
}

bool CriticalAllyNear(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInMap(bot) && member->GetHealthPct() < TWIN_HEAL_STOP_PCT &&
            bot->GetExactDist2d(member) <= TWIN_HEAL_STOP_RANGE)
            return true;
    }

    return false;
}

TwinWalkWait DecideWalkWait(PlayerbotAI* botAI, TwinValkyrState const& state, Position const& to,
                            TwinEssenceReason reason, TwinColour swap, TwinWaitBudget& budget)
{
    Player* bot = botAI->GetBot();
    if (reason == TwinEssenceReason::Vortex && !VortexWalkFits(botAI, state, bot->GetExactDist2d(to)))
        return TwinWalkWait::None;

    TwinColour const held = EssenceOf(bot);
    float const stand = ClosestOrbPass(bot, state, bot->GetPosition(), held);
    bool const homeward = swap == TwinColour::None && reason != TwinEssenceReason::Vortex;
    if (homeward && stand >= TWIN_ORB_SAFE_PASS && PlayerbotAI::IsHeal(bot) && CriticalAllyNear(bot))
        return TwinWalkWait::Heal;

    float const moved = swap != TwinColour::None ? ClosestOrbPass(bot, state, bot->GetPosition(), swap)
                                                  : ClosestOrbPass(bot, state, to, held);
    if (moved >= TWIN_ORB_SAFE_PASS || moved >= stand || !budget.Allow(getMSTime()))
        return TwinWalkWait::None;

    return swap != TwinColour::None ? TwinWalkWait::Swap : TwinWalkWait::Orb;
}
}

bool TwinWaitBudget::Allow(uint32 now)
{
    if (!lastMs || getMSTimeDiff(lastMs, now) > TWIN_ORB_WAIT_GAP_MS)
        sinceMs = now;

    lastMs = now;
    return getMSTimeDiff(sinceMs, now) <= TWIN_ORB_WAIT_MS;
}

bool TwinOrbSpotClear(PlayerbotAI* botAI, Position const& spot, float clearance)
{
    for (Position const& hazard : OrbHazards(botAI))
        if (hazard.GetExactDist2d(spot) < clearance)
            return false;

    return true;
}

bool TwinOrbThreatens(PlayerbotAI* botAI, float clearance)
{
    return botAI && !TwinOrbSpotClear(botAI, botAI->GetBot()->GetPosition(), clearance);
}

bool FindTwinOrbDodgeSpot(PlayerbotAI* botAI, Position& spot)
{
    if (!botAI)
        return false;

    Player* bot = botAI->GetBot();
    std::vector<Position> const points = OrbHazards(botAI);
    Position const candidate = FindNearestPositionClearOfHazards(bot, points, TWIN_ORB_DODGE_SEARCH_CLEARANCE,
                                                                 TWIN_ORB_DODGE_SEARCH_RADIUS);
    if (candidate == Position())
        return false;

    spot = candidate;
    return true;
}

TwinWalkWait TwinValkyrWalkWait(PlayerbotAI* botAI, Position const& to, TwinEssenceReason reason, TwinColour swap,
                                TwinWaitBudget& budget)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state)
        return TwinWalkWait::None;

    return DecideWalkWait(botAI, *state, to, reason, swap, budget);
}

bool TwinValkyrDodgeYields(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot ? StateOf(botAI) : nullptr;
    if (!state)
        return false;

    TwinEssenceWant const want = GetWantedEssence(botAI);
    if (want.reason != TwinEssenceReason::Vortex || !TwinEssenceClickDue(bot, want))
        return false;

    Creature* portal = GetEssencePortal(bot, want.colour, true);
    return !portal || !VortexWalkFits(botAI, *state, bot->GetExactDist2d(portal));
}
}
