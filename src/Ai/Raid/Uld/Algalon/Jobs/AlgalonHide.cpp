/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonHide.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AlgalonBigBang.h"
#include "AlgalonUnder.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
int32 HideWalkMs(AlgalonEncounterState const& state, Player* bot, float walk)
{
    float const speed = std::max(1.0f, bot->GetSpeed(MOVE_RUN));
    int32 walkMs = static_cast<int32>(walk / speed * IN_MILLISECONDS);
    if (state.nitroRunners.count(bot->GetGUID()) && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) &&
        walk > ULDUAR_ALGALON_NITRO_MIN_WALK)
    {
        float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
        float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
        walkMs = walk <= boosted
                     ? static_cast<int32>(walk / fast * IN_MILLISECONDS)
                     : static_cast<int32>(NITRO_BOOSTS_DURATION_MS + (walk - boosted) / speed * IN_MILLISECONDS);
        walkMs = std::max(walkMs, static_cast<int32>(ULDUAR_ALGALON_NITRO_MIN_WALK / speed * IN_MILLISECONDS));
    }

    return walkMs;
}

int32 SmashImpactMs(AlgalonEncounterState const& state, AlgalonScanUnit const& marker, uint32 now)
{
    auto const seen = state.markerSeenMs.find(marker.guid);
    return seen == state.markerSeenMs.end() ? -static_cast<int32>(ULDUAR_ALGALON_MARKER_LIFETIME_MS)
                                            : MsUntil(seen->second + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS, now);
}

Position WalkPoint(Position const& from, Position const& to, float walk, int32 ms, int32 walkMs)
{
    float const length = from.GetExactDist2d(to);
    float const share = walkMs > 0 ? std::clamp(static_cast<float>(ms) / walkMs, 0.0f, 1.0f) : 1.0f;
    float const t = length > 0.0f ? std::min(1.0f, walk * share / length) : 0.0f;
    return Position(from.GetPositionX() + (to.GetPositionX() - from.GetPositionX()) * t,
                    from.GetPositionY() + (to.GetPositionY() - from.GetPositionY()) * t, to.GetPositionZ());
}

AlgalonScanUnit const* SmashAcrossPath(AlgalonEncounterState const& state, Position const& from, Position const& to,
                                       float walk, int32 startMs, int32 walkMs, int32 tailMs, uint32 now)
{
    for (AlgalonScanUnit const& marker : state.markers)
    {
        int32 const into = SmashImpactMs(state, marker, now) - startMs;
        if (into <= -ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_SPREAD_MS || into >= walkMs + tailMs)
            continue;

        Position const at = WalkPoint(from, to, walk, into, walkMs);
        Position const late = WalkPoint(from, to, walk, into + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_SPREAD_MS, walkMs);
        if (SegmentDistance(at, late.GetPositionX(), late.GetPositionY(), marker.position) <
            ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE)
            return &marker;
    }

    return nullptr;
}

bool ClipsOtherHole(AlgalonEncounterState const& state, Position const& from, Position const& via, Position const& to)
{
    for (AlgalonScanUnit const& hole : state.holes)
        if (hole.position.GetExactDist2d(to) > 0.5f &&
            SegmentDistance(from, via.GetPositionX(), via.GetPositionY(), hole.position) <
                ULDUAR_ALGALON_HOLE_PATH_CLEARANCE)
            return true;

    return false;
}

bool FindSmashDetour(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& smash, Position const& to,
                     int32 startMs, uint32 now, Position& waypoint, float& length)
{
    Position const from = bot->GetPosition();
    float best = std::numeric_limits<float>::max();
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        float const x = smash.position.GetPositionX() + std::cos(angle) * ULDUAR_ALGALON_SMASH_DETOUR_RADIUS;
        float const y = smash.position.GetPositionY() + std::sin(angle) * ULDUAR_ALGALON_SMASH_DETOUR_RADIUS;
        if (!AlgalonSpotInRoom(x, y) || !ClearOfHoles(state, x, y))
            continue;

        Position const point(x, y, to.GetPositionZ());
        if (ClipsOtherHole(state, from, point, to) || ClipsOtherHole(state, point, to, to))
            continue;

        float const first = from.GetExactDist2d(point);
        float const second = std::max(0.0f, point.GetExactDist2d(to) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
        int32 const walkMs = HideWalkMs(state, bot, first + second);
        int32 const firstMs = first + second > 0.0f ? static_cast<int32>(walkMs * first / (first + second)) : 0;
        if (SmashAcrossPath(state, from, point, first, startMs, firstMs, 0, now) ||
            SmashAcrossPath(state, point, to, second, startMs + firstMs, walkMs - firstMs,
                            ULDUAR_ALGALON_FIELD_PULSE_MS, now))
            continue;

        float const legs = from.GetExactDist2d(x, y) + to.GetExactDist2d(x, y);
        if (legs < best)
        {
            best = legs;
            waypoint = point;
        }
    }

    if (best == std::numeric_limits<float>::max())
        return false;

    length = best;
    return true;
}

float HideRoute(AlgalonEncounterState const& state, Player* bot, Position const& shelter, int32 startMs, Position& next,
                bool& clear)
{
    next = shelter;
    clear = true;
    float const straight = bot->GetExactDist2d(shelter);
    if (state.markers.empty())
        return straight;

    uint32 const now = getMSTime();
    float const walk = std::max(0.0f, straight - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
    AlgalonScanUnit const* smash = SmashAcrossPath(state, bot->GetPosition(), shelter, walk, startMs,
                                                   HideWalkMs(state, bot, walk), ULDUAR_ALGALON_FIELD_PULSE_MS, now);
    if (!smash)
        return straight;

    float length = straight;
    if (!FindSmashDetour(bot, state, *smash, shelter, startMs, now, next, length))
    {
        next = shelter;
        clear = false;
        return straight;
    }

    return length;
}
}

bool SmashLandsInCast(AlgalonEncounterState const& state, uint32 now)
{
    if (state.markers.empty())
        return false;

    if (state.bigBangCasting)
        return true;

    if (!state.nextBigBangMs)
        return false;

    int32 const castIn = MsUntil(state.nextBigBangMs, now);
    for (AlgalonScanUnit const& marker : state.markers)
        if (SmashImpactMs(state, marker, now) >= castIn)
            return true;

    return false;
}

bool CaughtOutside(AlgalonEncounterState const& state, Player* member, int32 deathMs)
{
    if (!CanStayOut(member) || member->GetGUID() == state.bigBangSoaker)
        return false;

    if (!IsBot(member))
    {
        AlgalonScanUnit const* hole = NearestShelter(state, member->GetPosition());
        if (!hole)
            return true;

        float const walk = std::max(0.0f, member->GetExactDist2d(hole->position) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
        float const speed = std::max(1.0f, member->GetSpeed(MOVE_RUN));
        return static_cast<int32>(walk / speed * IN_MILLISECONDS) + ULDUAR_ALGALON_LAST_IN_MARGIN_MS > deathMs;
    }

    AlgalonScanUnit const* hole = ShelterHole(member, state);
    int32 const slack = AlgalonHideSlackMs(member);
    if (!hole || slack == std::numeric_limits<int32>::max())
        return true;

    Position next;
    bool clear = true;
    float const route = HideRoute(state, member, hole->position, std::max(0, slack), next, clear);
    int32 const walkMs = HideWalkMs(state, member, std::max(0.0f, route - ULDUAR_ALGALON_SHELTER_IN_RADIUS));
    return std::max(0, slack) + walkMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS > deathMs;
}

namespace
{
AlgalonScanUnit const* HumanHole(AlgalonEncounterState const& state, Player* human)
{
    AlgalonScanUnit const* best = nullptr;
    for (AlgalonScanUnit const& hole : state.holes)
        if (!best || human->GetExactDist2d(hole.position) < human->GetExactDist2d(best->position))
            best = &hole;

    return best;
}

bool WalkClipsOtherHole(AlgalonEncounterState const& state, Position const& from, AlgalonScanUnit const& to)
{
    for (AlgalonScanUnit const& hole : state.holes)
    {
        if (hole.guid == to.guid)
            continue;

        float const start = hole.position.GetExactDist2d(from);
        float const limit =
            std::min(ULDUAR_ALGALON_HOLE_PATH_CLEARANCE, std::max(start - 0.5f, ULDUAR_ALGALON_SHELTER_RADIUS));
        if (SegmentDistance(from, to.position.GetPositionX(), to.position.GetPositionY(), hole.position) < limit)
            return true;
    }

    return false;
}
}

void CountHidersOut(Group* group, AlgalonEncounterState& state)
{
    auto const nearest = [&state](Player* human) { return HumanHole(state, human); };

    state.hidersOut.clear();
    if (!state.bigBangCasting)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!CanStayOut(member))
            continue;

        ObjectGuid const guid = member->GetGUID();
        if (guid == state.bigBangSoaker || guid == state.bigBangBackup || guid == state.handler ||
            AlgalonHoldsConstellation(member))
            continue;

        AlgalonScanUnit const* hole = IsBot(member) ? ShelterHole(member, state) : nearest(member);
        if (hole)
            ++state.hidersOut[hole->guid];
    }
}

void AssignOwnHoles(Group* group, AlgalonEncounterState& state)
{
    if (!state.bigBangCasting)
    {
        state.ownHoles.clear();
        return;
    }

    for (auto own = state.ownHoles.begin(); own != state.ownHoles.end();)
        own = InFight(FindGroupMember(group, own->first)) && FindScanned(state.holes, own->second)
                  ? std::next(own)
                  : state.ownHoles.erase(own);

    std::unordered_set<ObjectGuid> taken;
    for (auto const& own : state.ownHoles)
        taken.insert(own.second);

    std::vector<std::pair<Player*, ObjectGuid>> chased;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!CanStayOut(member))
            continue;

        ObjectGuid const guid = member->GetGUID();
        if (guid == state.bigBangSoaker || guid == state.bigBangBackup || state.ownHoles.count(guid))
            continue;

        if (!IsBot(member))
        {
            if (AlgalonScanUnit const* hole = HumanHole(state, member))
                taken.insert(hole->guid);

            continue;
        }

        AlgalonScanUnit const* hole = ShelterHole(member, state);
        if (!AlgalonHoldsConstellation(member))
        {
            if (hole)
                taken.insert(hole->guid);

            continue;
        }

        auto const kite = state.kiteHoleAssignments.find(guid);
        if (hole && guid == state.handler && kite != state.kiteHoleAssignments.end() &&
            kite->second == hole->guid)
        {
            taken.insert(hole->guid);
            continue;
        }

        chased.emplace_back(member, hole ? hole->guid : ObjectGuid::Empty);
    }

    while (!chased.empty())
    {
        auto pick = chased.end();
        AlgalonScanUnit const* pickHole = nullptr;
        float best = std::numeric_limits<float>::max();
        for (auto entry = chased.begin(); entry != chased.end(); ++entry)
        {
            Player* const bot = entry->first;
            for (AlgalonScanUnit const& hole : state.holes)
            {
                float const distance = bot->GetExactDist2d(hole.position);
                if (distance >= best || taken.count(hole.guid) ||
                    std::any_of(chased.begin(), chased.end(), [&](auto const& other)
                                { return other.first != bot && other.second == hole.guid; }) ||
                    !ShelterInReach(bot, state, hole) || WalkClipsOtherHole(state, bot->GetPosition(), hole))
                    continue;

                best = distance;
                pick = entry;
                pickHole = &hole;
            }
        }

        if (!pickHole)
            return;

        state.ownHoles[pick->first->GetGUID()] = pickHole->guid;
        taken.insert(pickHole->guid);
        chased.erase(pick);
    }
}

void BreakHidersCasts(Group* group, AlgalonEncounterState& state)
{
    if (!state.bigBangCasting)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !CanStayOut(member) || !member->IsMovementPreventedByCasting())
            continue;

        AlgalonScanUnit const* hole = ShelterHole(member, state);
        if (!hole || member->GetExactDist2d(hole->position) <= ULDUAR_ALGALON_SHELTER_IN_RADIUS ||
            !AlgalonShouldRunForShelter(member))
            continue;

        memberAI->RequestSpellInterrupt();
    }
}

int32 AlgalonHideSlackMs(Player* bot)
{
    if (!AlgalonBigBangLatched(bot) || IsAlgalonPhased(bot) || AlgalonStaysOut(bot))
        return std::numeric_limits<int32>::max();

    AlgalonEncounterState const* state = FindState(bot);
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!state || !botAI || state->holes.empty())
        return std::numeric_limits<int32>::max();

    AlgalonScanUnit const* shelter = ShelterHole(bot, *state);
    if (!shelter)
        return std::numeric_limits<int32>::max();

    Position const& to = shelter->position;
    float const straight = std::max(0.0f, bot->GetExactDist2d(to) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
    int32 const straightMs = HideWalkMs(*state, bot, straight);
    int32 const remaining = AlgalonBigBangRemainingMs(botAI);
    uint32 const now = getMSTime();

    bool const tank = state->swapPair.count(bot->GetGUID()) || state->handler == bot->GetGUID();
    if (tank && remaining < straightMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS)
        return std::numeric_limits<int32>::max();

    int32 const underExtra = UnderHideExtraMs(*state, remaining, now);
    int32 const starDeath = CastStarDeathMs(*state, remaining, now);
    int32 margin = ULDUAR_ALGALON_HIDE_MARGIN_MS + underExtra;
    uint32 const explosion =
        bot->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25 : ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10;
    bool last = false;
    bool starBound = false;
    if (AlgalonHoldsConstellation(bot))
    {
        int32 lastMargin = ULDUAR_ALGALON_LAST_IN_MARGIN_MS + ULDUAR_ALGALON_HOLD_LEAVE_LEAD_MS;
        starBound = underExtra && !(tank && bot->GetHealth() > explosion);
        if (starBound)
            lastMargin = starDeath == std::numeric_limits<int32>::max()
                             ? margin
                             : lastMargin + std::max(0, remaining - starDeath);

        auto const out = state->hidersOut.find(shelter->guid);
        last = out != state->hidersOut.end() && out->second && lastMargin < margin;
        if (last)
            margin = lastMargin;
    }

    int32 const slack = remaining - straightMs - margin;
    int32 const start = std::max(0, slack);
    auto const crossed = [&](int32 from)
    {
        return SmashAcrossPath(*state, bot->GetPosition(), to, straight, from, straightMs,
                               ULDUAR_ALGALON_FIELD_PULSE_MS, now);
    };
    AlgalonScanUnit const* const smash = crossed(start);
    if (!smash)
        return slack;

    if (!last)
    {
        if (start > 0 && state->shelterAssignments.count(bot->GetGUID()) && !crossed(0))
            return 0;

        int32 early = start;
        for (AlgalonScanUnit const* across = smash; across; across = early >= 0 ? crossed(early) : nullptr)
            early = SmashImpactMs(*state, *across, now) - straightMs - ULDUAR_ALGALON_FIELD_PULSE_MS -
                    ULDUAR_ALGALON_SMASH_IN_LEAD_MS;

        if (early >= 0)
            return early;
    }

    Position next;
    bool round = true;
    float const route = HideRoute(*state, bot, to, start, next, round);
    int32 const walkMs = HideWalkMs(*state, bot, std::max(0.0f, route - ULDUAR_ALGALON_SHELTER_IN_RADIUS));
    int32 const routeSlack = remaining - walkMs - margin;

    if (!round || routeSlack > 0 || !state->shelterAssignments.count(bot->GetGUID()))
    {
        int32 late = start;
        for (AlgalonScanUnit const* across = smash; across; across = crossed(late))
            late = SmashImpactMs(*state, *across, now) + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_SPREAD_MS;

        int32 const waitIn = late + straightMs;
        int32 const go = std::max(0, routeSlack);
        int32 const deathLimit = last && !starBound ? std::numeric_limits<int32>::max() : starDeath;
        bool const outUnderStar = waitIn + ULDUAR_ALGALON_LAST_IN_MARGIN_MS > deathLimit;
        bool const inFirst =
            round ? go + walkMs < waitIn
                  : go + walkMs + ULDUAR_ALGALON_FIELD_PULSE_MS <= deathLimit &&
                        !SmashAcrossPath(*state, bot->GetPosition(), to, straight, go, walkMs, 0, now);
        if (waitIn + ULDUAR_ALGALON_LAST_IN_MARGIN_MS <= remaining && !(outUnderStar && inFirst))
            return late;
    }

    if (tank && remaining < walkMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS)
        return std::numeric_limits<int32>::max();

    return routeSlack;
}

bool AlgalonShouldRunForShelter(Player* bot) { return AlgalonHideSlackMs(bot) <= 0; }

void AlgalonBoostHideRun(Player* bot, float walk)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || walk <= ULDUAR_ALGALON_NITRO_MIN_WALK || bot->HasAura(NITRO_BOOSTS_SPEED_SPELL))
        return;

    if (state->nitroRunners.count(bot->GetGUID()))
    {
        if (NitroBoostsReady(bot))
        {
            UseNitroBoosts(bot);
            return;
        }

        DropAlgalonNitroRunner(bot);
    }

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI ||
        AlgalonBigBangRemainingMs(botAI) >= HideWalkMs(*state, bot, walk) + ULDUAR_ALGALON_LAST_IN_MARGIN_MS)
        return;

    char const* const speed = bot->getClass() == CLASS_HUNTER  ? "aspect of the cheetah"
                              : bot->getClass() == CLASS_ROGUE ? "sprint"
                                                               : nullptr;
    if (!speed || botAI->HasAura(speed, bot) || !botAI->CanCastSpell(speed, bot) || !botAI->CastSpell(speed, bot))
        return;
}

AlgalonHideRole GetAlgalonHideRole(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    ObjectGuid const guid = bot ? bot->GetGUID() : ObjectGuid::Empty;

    AlgalonHideRole role = AlgalonHideRole::None;
    Position shelter;
    if (!state || !state->engaged)
        role = AlgalonHideRole::None;
    else if (IsAlgalonPhased(bot))
        role = AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS) ? AlgalonHideRole::In : AlgalonHideRole::Exit;
    else if (!state->bigBangCasting)
        role = AlgalonHideRole::None;
    else if (state->bigBangSoaker == guid)
        role = AlgalonHideRole::Soak;
    else if (state->bigBangBackup == guid)
        role = AlgalonHideRole::Backup;
    else
    {
        int32 const slack = AlgalonHideSlackMs(bot);
        if (slack == std::numeric_limits<int32>::max())
            role = AlgalonHideRole::NoShelter;
        else if (slack > 0)
            role = AlgalonHoldsConstellation(bot) ? AlgalonHideRole::Hold : AlgalonHideRole::Wait;
        else
            role = GetAlgalonShelter(bot, shelter) ? AlgalonHideRole::Run : AlgalonHideRole::NoShelter;
    }

    return role;
}

bool GetAlgalonShelter(Player* bot, Position& shelter)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || state->holes.empty())
        return false;

    AlgalonScanUnit const* hole = ShelterHole(bot, *state);
    if (!hole)
        return false;

    shelter = hole->position;
    return true;
}

bool AlgalonHideRoute(Player* bot, Position const& shelter, Position& next)
{
    next = shelter;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return true;

    bool clear = true;
    HideRoute(*state, bot, shelter, 0, next, clear);
    if (next != shelter)
        next = ValidateFloorPoint(bot, next);

    return clear;
}

bool AlgalonHiderInCast(Player* bot)
{
    return AlgalonBigBangLatched(bot) && !IsAlgalonPhased(bot) && !AlgalonStaysOut(bot);
}

bool AlgalonWalkMeetsSmash(Player* bot, Position const& to)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || state->markers.empty())
        return false;

    bool const hole = std::any_of(state->holes.begin(), state->holes.end(), [&to](AlgalonScanUnit const& candidate)
                                  { return candidate.position.GetExactDist2d(to) <= 0.5f; });
    float const length = bot->GetExactDist2d(to);
    float const walk = hole ? std::max(0.0f, length - ULDUAR_ALGALON_SHELTER_IN_RADIUS) : length;
    return SmashAcrossPath(*state, bot->GetPosition(), to, walk, 0, HideWalkMs(*state, bot, walk),
                           hole ? ULDUAR_ALGALON_FIELD_PULSE_MS : 0, getMSTime()) != nullptr;
}
}
