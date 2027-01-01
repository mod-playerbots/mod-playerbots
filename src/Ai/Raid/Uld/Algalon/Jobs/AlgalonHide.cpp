/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonHide.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "AlgalonExplosions.h"
#include "AlgalonUnder.h"
#include "Playerbots.h"
#include "Spell.h"
#include "Timer.h"
#include <algorithm>
#include <iterator>
#include <limits>
#include <unordered_set>
#include <utility>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
constexpr int32 NO_LIMIT = std::numeric_limits<int32>::max();

struct HidePath
{
    Position next;
    float length = 0.0f;
    bool clear = true;
};

int32 HideWalkMs(AlgalonEncounterState const& state, Player* bot, float walk)
{
    if (!state.nitroRunners.count(bot->GetGUID()) || bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) ||
        walk <= ULDUAR_ALGALON_NITRO_MIN_WALK)
        return RunMs(bot, walk);

    float const speed = std::max(1.0f, bot->GetSpeed(MOVE_RUN));
    float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
    float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    int32 const walkMs =
        walk <= boosted ? static_cast<int32>(walk / fast * IN_MILLISECONDS)
                        : static_cast<int32>(NITRO_BOOSTS_DURATION_MS + (walk - boosted) / speed * IN_MILLISECONDS);
    return std::max(walkMs, RunMs(bot, ULDUAR_ALGALON_NITRO_MIN_WALK));
}

int32 SmashImpactMs(AlgalonEncounterState const& state, AlgalonScanUnit const& marker, uint32 now)
{
    auto const seen = state.markerSeenMs.find(marker.guid);
    return seen == state.markerSeenMs.end() ? -ULDUAR_ALGALON_MARKER_LIFETIME_MS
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
        if (SegmentDistance(at, late, marker.position) < ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE)
            return &marker;
    }

    return nullptr;
}

bool ClipsOtherHole(AlgalonEncounterState const& state, Position const& from, Position const& via, Position const& to)
{
    return std::any_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& hole)
                       { return hole.position.GetExactDist2d(to) > 0.5f &&
                                SegmentDistance(from, via, hole.position) < ULDUAR_ALGALON_HOLE_PATH_CLEARANCE; });
}

HidePath HideRoute(AlgalonEncounterState const& state, Player* bot, Position const& to, int32 startMs)
{
    HidePath path{to, bot->GetExactDist2d(to)};
    uint32 const now = getMSTime();
    float const walk = YardsToShelter(*bot, to);
    AlgalonScanUnit const* smash =
        state.markers.empty() ? nullptr
                              : SmashAcrossPath(state, *bot, to, walk, startMs, HideWalkMs(state, bot, walk),
                                                ULDUAR_ALGALON_FIELD_PULSE_MS, now);
    if (!smash)
        return path;

    auto const legs = [&](Position const& point) { return bot->GetExactDist2d(point) + to.GetExactDist2d(point); };
    auto const open = [&](Position const& point)
    {
        if (!AlgalonSpotInRoom(point) || !ClearOfHoles(state, point) || ClipsOtherHole(state, *bot, point, to) ||
            ClipsOtherHole(state, point, to, to))
            return false;

        float const first = bot->GetExactDist2d(point);
        float const second = YardsToShelter(point, to);
        int32 const walkMs = HideWalkMs(state, bot, first + second);
        int32 const firstMs = first + second > 0.0f ? static_cast<int32>(walkMs * first / (first + second)) : 0;
        return !SmashAcrossPath(state, *bot, point, first, startMs, firstMs, 0, now) &&
               !SmashAcrossPath(state, point, to, second, startMs + firstMs, walkMs - firstMs,
                                ULDUAR_ALGALON_FIELD_PULSE_MS, now);
    };
    Ring const ring = RingAround(smash->position, ULDUAR_ALGALON_SMASH_DETOUR_RADIUS, to.GetPositionZ());
    Position const* waypoint = Cheapest(ring, legs, open);
    if (waypoint)
        return {*waypoint, legs(*waypoint)};

    path.clear = false;
    return path;
}

int32 RouteMs(AlgalonEncounterState const& state, Player* bot, HidePath const& path)
{
    return HideWalkMs(state, bot, std::max(0.0f, path.length - ULDUAR_ALGALON_SHELTER_IN_RADIUS));
}

AlgalonScanUnit const* HoleTakenBy(AlgalonEncounterState const& state, Player* member)
{
    if (IsBot(member))
        return ShelterHole(member, state);

    return Cheapest(
        state.holes, [member](AlgalonScanUnit const& hole) { return member->GetExactDist2d(hole.position); }, Always);
}

bool StaysOut(AlgalonEncounterState const& state, ObjectGuid const& guid)
{
    return guid == state.bigBangSoaker || guid == state.bigBangBackup;
}

bool WalkClipsOtherHole(AlgalonEncounterState const& state, Position const& from, AlgalonScanUnit const& to)
{
    auto const clips = [&](AlgalonScanUnit const& hole)
    {
        float const start = hole.position.GetExactDist2d(from);
        return hole.guid != to.guid &&
               SegmentDistance(from, to.position, hole.position) <
                   std::min(ULDUAR_ALGALON_HOLE_PATH_CLEARANCE, std::max(start - 0.5f, ULDUAR_ALGALON_SHELTER_RADIUS));
    };
    return std::any_of(state.holes.begin(), state.holes.end(), clips);
}

void BoostHideRun(Player* bot, float walk)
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

    char const* const speed = bot->getClass() == CLASS_HUNTER  ? "aspect of the cheetah"
                              : bot->getClass() == CLASS_ROGUE ? "sprint"
                                                               : nullptr;
    if (speed &&
        AlgalonBigBangRemainingMs(bot) < HideWalkMs(*state, bot, walk) + ULDUAR_ALGALON_LAST_IN_MARGIN_MS &&
        !AiOf(bot)->HasAura(speed, bot) && AiOf(bot)->CanCastSpell(speed, bot))
        CastOn(bot, speed, bot);
}
}

bool SmashLandsInCast(AlgalonEncounterState const& state, uint32 now)
{
    if (state.markers.empty() || state.bigBangCasting)
        return !state.markers.empty();

    int32 const castIn = MsUntil(state.nextBigBangMs, now);
    return state.nextBigBangMs &&
           std::any_of(state.markers.begin(), state.markers.end(), [&](AlgalonScanUnit const& marker)
                       { return SmashImpactMs(state, marker, now) >= castIn; });
}

bool CaughtOutside(AlgalonEncounterState const& state, Player* member, int32 deathMs)
{
    if (!CanStayOut(member) || member->GetGUID() == state.bigBangSoaker)
        return false;

    bool const bot = IsBot(member);
    AlgalonScanUnit const* hole = bot ? ShelterHole(member, state) : NearestShelter(state, *member);
    int32 const slack = bot ? AlgalonHideSlackMs(member) : 0;
    if (!hole || slack == NO_LIMIT)
        return true;

    int32 const start = std::max(0, slack);
    int32 const walkMs = bot ? RouteMs(state, member, HideRoute(state, member, hole->position, start))
                             : RunMs(member, YardsToShelter(*member, hole->position));
    return start + walkMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS > deathMs;
}

void CountHidersOut(Group* group, AlgalonEncounterState& state)
{
    state.hidersOut.clear();
    if (!state.bigBangCasting)
        return;

    for (Player* member : Unphased(group))
    {
        ObjectGuid const guid = member->GetGUID();
        if (StaysOut(state, guid) || guid == state.handler || AlgalonHoldsConstellation(member))
            continue;

        if (AlgalonScanUnit const* hole = HoleTakenBy(state, member))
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
    for (Player* member : Unphased(group))
    {
        ObjectGuid const guid = member->GetGUID();
        if (StaysOut(state, guid) || state.ownHoles.count(guid))
            continue;

        AlgalonScanUnit const* hole = HoleTakenBy(state, member);
        auto const kite = state.kiteHoleAssignments.find(guid);
        bool const kitesThere = hole && guid == state.handler && kite != state.kiteHoleAssignments.end() &&
                                kite->second == hole->guid;
        if (IsBot(member) && AlgalonHoldsConstellation(member) && !kitesThere)
            chased.emplace_back(member, GuidOf(hole));
        else if (hole)
            taken.insert(hole->guid);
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
                    !ShelterInReach(bot, state, hole) || WalkClipsOtherHole(state, *bot, hole))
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

void BreakHidersCasts(Group* group, AlgalonEncounterState const& state)
{
    if (!state.bigBangCasting)
        return;

    for (Player* member : Unphased(group))
    {
        AlgalonScanUnit const* hole =
            IsBot(member) && member->IsMovementPreventedByCasting() ? ShelterHole(member, state) : nullptr;
        if (!hole || member->GetExactDist2d(hole->position) <= ULDUAR_ALGALON_SHELTER_IN_RADIUS ||
            !AlgalonShouldRunForShelter(member))
            continue;

        AiOf(member)->RequestSpellInterrupt();
    }
}

int32 AlgalonHideSlackMs(Player* bot)
{
    AlgalonEncounterState const* state = AlgalonHiderInCast(bot) ? FindState(bot) : nullptr;
    AlgalonScanUnit const* shelter = state ? ShelterHole(bot, *state) : nullptr;
    if (!shelter)
        return NO_LIMIT;

    Position const& to = shelter->position;
    float const straight = YardsToShelter(*bot, to);
    int32 const straightMs = HideWalkMs(*state, bot, straight);
    int32 const remaining = AlgalonBigBangRemainingMs(bot);
    uint32 const now = getMSTime();
    ObjectGuid const guid = bot->GetGUID();
    bool const tank = state->swapPair.count(guid) || state->handler == guid;
    if (tank && remaining < straightMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS)
        return NO_LIMIT;

    int32 const underExtra = UnderHideExtraMs(*state, remaining, now);
    int32 const starDeath = CastStarDeathMs(*state, remaining, now);
    int32 margin = ULDUAR_ALGALON_HIDE_MARGIN_MS + underExtra;
    bool last = false;
    bool starBound = false;
    if (AlgalonHoldsConstellation(bot))
    {
        int32 lastMargin = ULDUAR_ALGALON_LAST_IN_MARGIN_MS + ULDUAR_ALGALON_HOLD_LEAVE_LEAD_MS;
        starBound = underExtra && !(tank && bot->GetHealth() > ExplosionMax(bot));
        if (starBound)
            lastMargin = starDeath == NO_LIMIT ? margin : lastMargin + std::max(0, remaining - starDeath);

        auto const out = state->hidersOut.find(shelter->guid);
        last = out != state->hidersOut.end() && out->second && lastMargin < margin;
        if (last)
            margin = lastMargin;
    }

    int32 const slack = remaining - straightMs - margin;
    int32 const start = std::max(0, slack);
    auto const crossed = [&](int32 from)
    {
        return SmashAcrossPath(*state, *bot, to, straight, from, straightMs, ULDUAR_ALGALON_FIELD_PULSE_MS, now);
    };

    AlgalonScanUnit const* const smash = crossed(start);
    bool const latched = state->shelterAssignments.count(guid);
    if (!smash)
    {
        bool const runs = latched && !last && slack > 0 && slack <= ULDUAR_ALGALON_HIDE_KEEP_MS;
        return runs && !crossed(0) ? 0 : slack;
    }

    if (!last)
    {
        if (start > 0 && latched && !crossed(0))
            return 0;

        int32 early = start;
        for (AlgalonScanUnit const* across = smash; across; across = early >= 0 ? crossed(early) : nullptr)
            early = SmashImpactMs(*state, *across, now) - straightMs - ULDUAR_ALGALON_FIELD_PULSE_MS -
                    ULDUAR_ALGALON_SMASH_IN_LEAD_MS;

        if (early >= 0)
            return early;
    }

    HidePath const path = HideRoute(*state, bot, to, start);
    int32 const walkMs = RouteMs(*state, bot, path);
    int32 const routeSlack = remaining - walkMs - margin;
    if (!path.clear || routeSlack > 0 || !latched)
    {
        int32 late = start;
        for (AlgalonScanUnit const* across = smash; across; across = crossed(late))
            late = SmashImpactMs(*state, *across, now) + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_SPREAD_MS;

        int32 const waitIn = late + straightMs;
        int32 const go = std::max(0, routeSlack);
        int32 const deathLimit = last && !starBound ? NO_LIMIT : starDeath;
        bool const outUnderStar = waitIn + ULDUAR_ALGALON_LAST_IN_MARGIN_MS > deathLimit;
        bool const inFirst = path.clear ? go + walkMs < waitIn
                                        : go + walkMs + ULDUAR_ALGALON_FIELD_PULSE_MS <= deathLimit &&
                                              !SmashAcrossPath(*state, *bot, to, straight, go, walkMs, 0, now);
        if (waitIn + ULDUAR_ALGALON_LAST_IN_MARGIN_MS <= remaining && !(outUnderStar && inFirst))
            return late;
    }

    return tank && remaining < walkMs + ULDUAR_ALGALON_LAST_IN_MARGIN_MS ? NO_LIMIT : routeSlack;
}

bool AlgalonShouldRunForShelter(Player* bot) { return AlgalonHideSlackMs(bot) <= 0; }

AlgalonHideRole GetAlgalonHideRole(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged)
        return AlgalonHideRole::None;

    if (IsAlgalonPhased(bot))
        return AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS) ? AlgalonHideRole::In : AlgalonHideRole::Exit;

    if (!state->bigBangCasting)
        return AlgalonHideRole::None;

    if (state->bigBangSoaker == bot->GetGUID())
        return AlgalonHideRole::Soak;

    if (state->bigBangBackup == bot->GetGUID())
        return AlgalonHideRole::Backup;

    int32 const slack = AlgalonHideSlackMs(bot);
    if (slack == NO_LIMIT)
        return AlgalonHideRole::NoShelter;

    if (slack > 0)
        return AlgalonHoldsConstellation(bot) ? AlgalonHideRole::Hold : AlgalonHideRole::Wait;

    return AlgalonHideRole::Run;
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
    float const walk = hole ? YardsToShelter(*bot, to) : bot->GetExactDist2d(to);
    return SmashAcrossPath(*state, *bot, to, walk, 0, HideWalkMs(*state, bot, walk),
                           hole ? ULDUAR_ALGALON_FIELD_PULSE_MS : 0, getMSTime());
}

bool AlgalonWaitsInHole(Player* bot)
{
    AlgalonEncounterState const* state = AlgalonShouldRunForShelter(bot) ? FindState(bot) : nullptr;
    AlgalonScanUnit const* hole = state ? ShelterHole(bot, *state) : nullptr;
    return hole && bot->GetExactDist2d(hole->position) <= ULDUAR_ALGALON_SHELTER_IN_RADIUS &&
           !AlgalonWalkMeetsSmash(bot, hole->position);
}

bool IsAlgalonBigBangHideDue(Player* bot) { return GetAlgalonHideRole(bot) == AlgalonHideRole::Run; }

bool HideFromBigBang(RaidWalkAction& self, Player* bot, Position& walk)
{
    AlgalonEncounterState const* state = FindState(bot);
    AlgalonScanUnit const* hole = state ? ShelterHole(bot, *state) : nullptr;
    if (!hole)
        return false;

    Position const shelter = hole->position;
    LatchAlgalonShelter(bot);
    if (bot->GetExactDist2d(shelter) <= ULDUAR_ALGALON_SHELTER_IN_RADIUS)
        return false;

    for (uint32 const immunity : {SPELL_ALGALON_ICE_BLOCK, SPELL_ALGALON_DIVINE_SHIELD, SPELL_ALGALON_CLOAK_OF_SHADOWS,
                                  SPELL_ALGALON_ANTI_MAGIC_SHELL})
        if (bot->HasAura(immunity))
            bot->RemoveAurasDueToSpell(immunity);

    self.BreakPinningCast();
    ReleaseStalledWalk(bot);
    if (!UseExplosionCover(bot))
        UseExplosionPersonal(bot);

    HidePath const path = HideRoute(*state, bot, shelter, 0);
    Position const next = path.next != shelter ? ValidateFloorPoint(bot, path.next) : shelter;
    BoostHideRun(bot,
                 bot->GetExactDist2d(next) + next.GetExactDist2d(shelter) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
    if (path.clear || !AlgalonCosmicSmashThreatens(bot))
        DropForeignBooking(bot, walk, MovementPriority::MOVEMENT_FORCED);

    walk = next;
    return self.WalkTo(next, MovementPriority::MOVEMENT_FORCED, true) || bot->isMoving();
}
}
