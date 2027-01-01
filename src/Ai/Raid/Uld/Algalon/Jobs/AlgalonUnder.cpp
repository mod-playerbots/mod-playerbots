/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonUnder.h"
#include "AlgalonStars.h"
#include "Creature.h"
#include "RtiTargetValue.h"
#include "Spell.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <tuple>

namespace UldAlgalon
{
namespace
{
bool PlaceInBand(AlgalonScanUnit& star, int32 fromMs, int32 toMs)
{
    int32 const second = IN_MILLISECONDS;
    int32 const last = toMs - star.nextTickMs;
    int32 const lowest = std::max(0, (fromMs - star.nextTickMs + second - 1) / second);
    int32 const highest = last / second + 1;
    if (!star.tickHp || last < 0 || highest <= lowest)
        return false;

    star.underLo = lowest * star.tickHp;
    star.underHi = highest * star.tickHp;
    return true;
}

uint32 StopLineHp(AlgalonScanUnit const& star)
{
    uint32 const half = star.tickHp / 2;
    return std::max(star.underLo + 1, star.underHi > half ? star.underHi - half : 0);
}

uint32 BulkLeftHp(AlgalonScanUnit const& star)
{
    uint32 const stop = StopLineHp(star);
    uint32 const due = star.health > star.pendingHp ? star.health - star.pendingHp : 0;
    return due > stop ? due - stop : 0;
}

int32 BulkWorkMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    uint32 const left = BulkLeftHp(star);
    if (!left)
        return 0;

    float const measured = state.bulkPctPerSec > 0.0f ? TeamSpeed(state, state.bulkPctPerSec, state.bulkTeam)
                                                      : TeamSpeed(state, state.teamKillPctPerSec, state.teamKillTeam);
    float const pctPerSec = measured > 0.0f ? std::min(measured, ULDUAR_ALGALON_UNDER_TEAM_PCT_PER_SEC)
                                            : ULDUAR_ALGALON_UNDER_TEAM_PCT_PER_SEC;
    float const closing = std::max(1.0f, pctPerSec - ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC);
    return static_cast<int32>(left / (star.tickHp * closing) * IN_MILLISECONDS) + ULDUAR_ALGALON_UNDER_SWITCH_MS;
}

void MarkUnder(AlgalonEncounterState& state, uint32 now)
{
    int32 const from = MsUntil(state.underFromMs, now);
    int32 const to = MsUntil(state.underToMs, now);
    bool const frozen = UnderFrozen(state, now);
    for (AlgalonScanUnit& star : state.stars)
    {
        star.under = state.underStars.count(star.guid) > 0;
        star.underLo = 0;
        star.underHi = 0;
        if (star.under)
            PlaceInBand(star, from, to);

        star.underDying =
            star.under && frozen && star.tickHp && DrainDeathMs(star) <= ULDUAR_ALGALON_UNDER_DYING_MS;
    }
}

void PlanPairStar(AlgalonEncounterState& state)
{
    auto const reach = [](AlgalonScanUnit const& star)
    { return star.position.GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT); };
    bool const holeUp = PairHoleUp(state);
    AlgalonScanUnit const* latched = holeUp ? nullptr : FindScanned(state.stars, state.pairStar);
    if (latched && reach(*latched) <= ULDUAR_ALGALON_PAIR_STAR_KEEP_REACH)
        return;

    auto const price = [&reach](AlgalonScanUnit const& star)
    {
        float const toHold = star.position.GetExactDist2d(ULDUAR_ALGALON_HOLD_SPOT);
        return std::make_pair(toHold < ULDUAR_ALGALON_STAR_BOSS_CLEARANCE, reach(star));
    };
    state.pairStar =
        GuidOf(holeUp ? nullptr
                      : Cheapest(state.stars, price, [&reach](AlgalonScanUnit const& star)
                                 { return reach(star) <= ULDUAR_ALGALON_TANK_SHELTER_REACH; }));
}

void PlanShelterStar(AlgalonEncounterState& state)
{
    if (!state.holes.empty())
        state.shelterStar = ObjectGuid::Empty;
    else if (FindScanned(state.stars, state.pairStar))
        state.shelterStar = state.pairStar;
    else if (!FindScanned(state.stars, state.shelterStar))
        state.shelterStar = GuidOf(Cheapest(
            state.stars, [](AlgalonScanUnit const& star)
            { return star.position.GetExactDist2d(ULDUAR_ALGALON_HOLD_SPOT); }, Always));
}

void CarryBulkSpeed(AlgalonEncounterState& state)
{
    bool const measured =
        state.bulkCycle == state.underPlanCycle && state.bulkCycleMs >= ULDUAR_ALGALON_STAR_LOG_MS;
    state.bulkPctPerSec = measured ? std::min(state.bulkCycleLostPct * IN_MILLISECONDS / state.bulkCycleMs,
                                              ULDUAR_ALGALON_STAR_KILL_PEAK_PCT_PER_SEC)
                                   : 0.0f;
    state.bulkTeam = measured ? (state.bulkCycleTeamMs + state.bulkCycleMs / 2) / state.bulkCycleMs : 0;
}

float FinisherRank(Player* member)
{
    constexpr std::array<uint8, 6> order = {CLASS_HUNTER, CLASS_PRIEST,  CLASS_SHAMAN,
                                            CLASS_DRUID,  CLASS_WARLOCK, CLASS_MAGE};
    return static_cast<float>(std::find(order.begin(), order.end(), member->getClass()) - order.begin());
}

bool LastFinishWindow(AlgalonEncounterState const& state, int32 toCast)
{
    return state.bigBangCount + 1 == ULDUAR_ALGALON_UNDER_FINISH_HELP_BIG_BANG &&
           toCast <= ULDUAR_ALGALON_UNDER_FINISH_HELP_MS;
}

bool InFinishReach(Player* member, AlgalonScanUnit const& star)
{
    float const reach = member->GetExactDist2d(star.position);
    return reach >= ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN && reach <= ULDUAR_ALGALON_UNDER_FINISH_REACH;
}

std::vector<Player*> FinisherOrder(Group* group, AlgalonEncounterState const& state, AlgalonScanUnit const* inReachOf)
{
    std::vector<Player*> able;
    for (ObjectGuid const& guid : state.starTeam)
    {
        Player* member = FindGroupMember(group, guid);
        if (IsBot(member) && CanStayOut(member))
            able.push_back(member);
    }

    auto const key = [inReachOf](Player* member)
    {
        bool const away = inReachOf && !InFinishReach(member, *inReachOf);
        float const order = away ? member->GetExactDist2d(inReachOf->position) : FinisherRank(member);
        return std::make_tuple(away, order, member->GetGUID());
    };
    SortBy(able, key);
    return able;
}

uint32 FinishersNeeded(AlgalonScanUnit const& star, int32 toCast)
{
    float const left = static_cast<float>(BulkLeftHp(star)) / static_cast<float>(star.tickHp);
    float const seconds =
        std::max(1.0f, static_cast<float>(toCast - ULDUAR_ALGALON_UNDER_SWITCH_MS) / IN_MILLISECONDS);
    return static_cast<uint32>(std::ceil(left / (ULDUAR_ALGALON_UNDER_FINISHER_PCT_PER_SEC * seconds)));
}

void ValidateUnderFinish(Group* group, AlgalonEncounterState& state)
{
    AlgalonScanUnit const* finish = FindScanned(state.stars, state.finishLatch);
    if (finish && finish->under && BulkLeftHp(*finish) && state.starTeam.count(state.finisherLatch) &&
        CanStayOut(FindGroupMember(group, state.finisherLatch)))
        return;

    DropFinish(state);
}

uint32 FinishHandOverHp(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    uint32 const pair = ULDUAR_ALGALON_STAR_TEAM_10;
    uint32 const members = std::max(static_cast<uint32>(state.starTeam.size()), pair);
    return star.tickHp * ULDUAR_ALGALON_UNDER_FINISH_TICKS * members / pair;
}

bool HandOverFinish(Group* group, AlgalonEncounterState& state, AlgalonScanUnit const& star, int32 toCast)
{
    uint32 const left = BulkLeftHp(star);
    if (!state.finishLatch.IsEmpty() || !left || left > FinishHandOverHp(state, star))
        return false;

    bool const last = LastFinishWindow(state, toCast);
    std::vector<Player*> const order = FinisherOrder(group, state, last ? &star : nullptr);
    if (order.size() < 2)
        return false;

    DropFinish(state);
    state.finishLatch = star.guid;
    state.finisherLatch = order.front()->GetGUID();
    state.finishPaired = last;
    if (state.bulkStar == star.guid)
        state.bulkStar = ObjectGuid::Empty;

    return true;
}

AlgalonScanUnit const* PickBulkStar(AlgalonEncounterState const& state)
{
    auto const mostLeft = [](AlgalonScanUnit const& star) { return -static_cast<int64>(BulkLeftHp(star)); };
    return Cheapest(state.stars, mostLeft, [&state](AlgalonScanUnit const& star)
                    { return star.under && star.guid != state.finishLatch && BulkLeftHp(star); });
}

int32 PacedKillWithoutFinisherMs(AlgalonEncounterState const& state, AlgalonScanUnit const& paced, uint32 now)
{
    if (paced.lossMeasured && paced.guid == state.focusStar &&
        getMSTimeDiff(state.focusSinceMs, now) >= ULDUAR_ALGALON_STAR_LOG_MS)
        return StarDeathAt(paced, paced.lossPctPerSec);

    float const drain = ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC;
    float const known = TeamSpeed(state, state.teamKillPctPerSec, state.teamKillTeam);
    float const team = known > drain ? known : ULDUAR_ALGALON_STAR_KILL_SLOW_PCT_PER_SEC;
    float const members = static_cast<float>(state.starTeam.size());
    return StarDeathAt(paced, drain + (team - drain) * (members - 1.0f) / members);
}
}

bool UnderFrozen(AlgalonEncounterState const& state, uint32 now)
{
    return state.bigBangCasting ||
           (state.lastBigBangEndMs && getMSTimeDiff(state.lastBigBangEndMs, now) < ULDUAR_ALGALON_UNDER_KEEP_MS);
}

void PlanUnderStars(AlgalonEncounterState& state, uint32 now)
{
    if (UnderFrozen(state, now))
    {
        MarkUnder(state, now);
        return;
    }

    if (state.underPlanCycle != state.bigBangCount)
    {
        CarryBulkSpeed(state);
        state.underPlanCycle = state.bigBangCount;
        state.underStars.clear();
        state.underReleased.clear();
        state.underLateMs.clear();
        state.bulkStar = ObjectGuid::Empty;
        DropFinish(state);
    }

    PlanPairStar(state);
    PlanShelterStar(state);
    if (!state.nextBigBangMs || state.phase != AlgalonPhase::One)
    {
        state.underStars.clear();
        MarkUnder(state, now);
        return;
    }

    int32 const toCast = MsUntil(state.nextBigBangMs, now);

    if (state.disperser.IsEmpty())
    {
        if (!state.underNoSoakMs)
            state.underNoSoakMs = now;

        if (getMSTimeDiff(state.underNoSoakMs, now) >= ULDUAR_ALGALON_UNDER_SOAKER_GRACE_MS)
        {
            for (AlgalonScanUnit const& star : state.stars)
                if (state.underStars.count(star.guid))
                    state.underReleased.insert(star.guid);

            state.underStars.clear();
        }

        MarkUnder(state, now);
        return;
    }

    state.underNoSoakMs = 0;
    int32 const toHit = toCast + ULDUAR_ALGALON_BIG_BANG_CAST_MS;
    int32 const from = toHit - ULDUAR_ALGALON_UNDER_LEAD_MS;
    int32 const to = toHit + ULDUAR_ALGALON_UNDER_TAIL_MS;
    int32 const stretchFrom = toHit - (ULDUAR_ALGALON_HIDE_MARGIN_MS + ULDUAR_ALGALON_UNDER_HIDE_STRETCH_MS -
                                       ULDUAR_ALGALON_UNDER_DEATH_LEAD_MS);
    state.underFromMs = now + static_cast<uint32>(std::max(0, from));
    state.underToMs = now + static_cast<uint32>(std::max(0, to));

    std::unordered_set<ObjectGuid> const planned = std::move(state.underStars);
    state.underStars.clear();
    bool const releasing =
        toCast <= ULDUAR_ALGALON_UNDER_RELEASE_FROM_MS && toCast > ULDUAR_ALGALON_UNDER_RELEASE_TO_MS;
    std::vector<AlgalonScanUnit const*> kept;
    std::vector<AlgalonScanUnit const*> candidates;
    for (AlgalonScanUnit& star : state.stars)
    {
        if (state.underReleased.count(star.guid) || star.guid == state.shelterStar ||
            star.guid == state.pairStar || !PlaceInBand(star, from, to))
            continue;

        bool const keeps = planned.count(star.guid);
        if (DrainDeathMs(star) >= (keeps ? stretchFrom : from))
            (keeps ? kept : candidates).push_back(&star);
        else if (keeps)
            state.underReleased.insert(star.guid);
    }

    SortBy(kept, [&state](AlgalonScanUnit const* star)
           { return std::make_pair(star->guid != state.finishLatch, BulkLeftHp(*star)); });

    int32 work = 0;
    for (AlgalonScanUnit const* star : kept)
    {
        int32 const own = BulkWorkMs(state, *star);
        if (releasing && work + own > toCast)
        {
            auto const since = state.underLateMs.try_emplace(star->guid, now).first;
            if (getMSTimeDiff(since->second, now) >= ULDUAR_ALGALON_UNDER_LATE_HOLD_MS)
            {
                state.underReleased.insert(star->guid);
                continue;
            }
        }
        else
            state.underLateMs.erase(star->guid);

        work += own;
        state.underStars.insert(star->guid);
    }

    int32 const available = toCast - ULDUAR_ALGALON_UNDER_FINISH_MS;
    SortBy(candidates, [&state](AlgalonScanUnit const* star) { return BulkWorkMs(state, *star); });
    for (AlgalonScanUnit const* star : candidates)
    {
        int32 const own = BulkWorkMs(state, *star);
        if (work + own > available)
            break;

        work += own;
        state.underStars.insert(star->guid);
    }

    MarkUnder(state, now);
}

AlgalonScanUnit const* UnderBulkStar(Group* group, AlgalonEncounterState& state, uint32 now)
{
    ValidateUnderFinish(group, state);
    AlgalonScanUnit const* latched = FindScanned(state.stars, state.bulkStar);
    if (!latched || !latched->under || !BulkLeftHp(*latched))
    {
        state.bulkStar = ObjectGuid::Empty;
        latched = nullptr;
    }

    if (state.bigBangCasting || !state.nextBigBangMs)
        return nullptr;

    int32 const toCast = MsUntil(state.nextBigBangMs, now);
    if (!state.finishLatch.IsEmpty() && state.finishStar.IsEmpty() && LastFinishWindow(state, toCast))
        state.finishPaired = true;

    if (latched && !HandOverFinish(group, state, *latched, toCast))
        return latched;

    int32 work = 0;
    for (AlgalonScanUnit const& star : state.stars)
        if (star.under && BulkLeftHp(star))
            work += BulkWorkMs(state, star);

    if (!latched && toCast > work + ULDUAR_ALGALON_UNDER_BULK_SLACK_MS)
        return nullptr;

    AlgalonScanUnit const* next = PickBulkStar(state);
    if (next && HandOverFinish(group, state, *next, toCast))
        next = PickBulkStar(state);

    if (next)
        state.bulkStar = next->guid;

    return next;
}

AlgalonScanUnit const* FinishThroughPacedKill(Group* group, AlgalonEncounterState& state, AlgalonScanUnit const& paced,
                                              uint32 now)
{
    int32 const toCast = MsUntil(state.nextBigBangMs, now);
    if (state.starTeam.size() <= ULDUAR_ALGALON_STAR_TEAM_10 || state.urgent ||
        !LastFinishWindow(state, toCast) || state.finishStar.IsEmpty() ||
        PacedKillWithoutFinisherMs(state, paced, now) > toCast - ULDUAR_ALGALON_STAR_BIG_BANG_LEAD_MS)
        return nullptr;

    ValidateUnderFinish(group, state);
    AlgalonScanUnit const* finish = FindScanned(state.stars, state.finishLatch);
    if (!finish)
        return nullptr;

    state.finishPaired = true;
    state.finishHelpLatch.clear();
    return finish;
}

void ElectFinishHelp(Group* group, AlgalonEncounterState& state, bool teamFree, uint32 now)
{
    std::unordered_set<ObjectGuid> const helping = std::move(state.finishHelpLatch);
    state.finishHelpLatch.clear();
    AlgalonScanUnit const* star = FindScanned(state.stars, state.finishLatch);
    int32 const toCast = MsUntil(state.nextBigBangMs, now);
    if (!star || !star->tickHp || !LastFinishWindow(state, toCast))
        return;

    std::vector<Player*> const order = FinisherOrder(group, state, star);
    uint32 serving = 0;
    uint32 inReach = 0;
    auto const count = [&serving, &inReach, star](Player* member, int32 by)
    {
        serving += by;
        inReach += InFinishReach(member, *star) ? by : 0;
    };

    for (Player* member : order)
    {
        if (helping.count(member->GetGUID()))
            state.finishHelpLatch.insert(member->GetGUID());

        if (member->GetGUID() == state.finisherLatch || state.finishHelpLatch.count(member->GetGUID()))
            count(member, 1);
    }

    uint32 const least = state.finishPaired && (teamFree || order.size() > 2) ? 2 : 1;
    uint32 const wanted = teamFree ? std::max(least, FinishersNeeded(*star, toCast)) : least;
    for (Player* member : order)
    {
        ObjectGuid const guid = member->GetGUID();
        uint32 const has = teamFree && InFinishReach(member, *star) ? inReach : serving;
        if (has >= wanted || guid == state.finisherLatch || !state.finishHelpLatch.insert(guid).second)
            continue;

        count(member, 1);
    }

    uint32 const kept = teamFree ? wanted + 1 : wanted;
    for (auto member = order.rbegin(); member != order.rend() && (teamFree ? inReach : serving) > kept; ++member)
        if ((!teamFree || InFinishReach(*member, *star)) && state.finishHelpLatch.erase((*member)->GetGUID()))
            count(*member, -1);
}

void ShareFinish(AlgalonEncounterState& state, AlgalonScanUnit const* finish)
{
    state.finishStar = GuidOf(finish);
    state.finisher = finish ? state.finisherLatch : ObjectGuid::Empty;
    DropFrom(state.finishHelp,
             [&](ObjectGuid const& guid) { return !finish || !state.finishHelpLatch.count(guid); });
    if (finish)
        for (ObjectGuid const& guid : state.finishHelpLatch)
            state.finishHelp.insert(guid);
}

void DropFinish(AlgalonEncounterState& state)
{
    state.finishLatch = ObjectGuid::Empty;
    state.finisherLatch = ObjectGuid::Empty;
    state.finishHelpLatch.clear();
    state.finishPaired = false;
}

void StopCastsAtLine(Player* bot, Group* group, AlgalonEncounterState const& state, StarPick pick)
{
    ObjectGuid const skull = group->GetTargetIcon(RtiTargetValue::skullIndex);
    for (Player* member : Bots(group))
    {
        ObjectGuid const focus = StarFocusOf(state, member->GetGUID());
        for (CurrentSpellTypes const type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL})
        {
            Spell* spell = member->GetCurrentSpell(type);
            ObjectGuid const target = spell ? spell->m_targets.GetUnitTargetGUID() : ObjectGuid::Empty;
            AlgalonScanUnit const* scanned = target.IsEmpty() ? nullptr : FindScanned(state.stars, target);
            if (!scanned || !scanned->under ||
                (target == focus && target == state.focusStar && pick != StarPick::Under))
                continue;

            bool const left = target != focus && target != skull;
            Creature* star = Resolve(bot, target);
            if (star && (left || star->GetHealth() <= StopLineHp(*scanned) + scanned->pendingHp))
                member->InterruptSpell(type);
        }
    }
}

void CommitBulkSpeed(AlgalonEncounterState& state, uint32 now)
{
    AlgalonScanUnit const* star = FindScanned(state.stars, state.bulkFrom);
    uint32 const span = getMSTimeDiff(state.bulkFromMs, now);
    if (star && span && star->healthPct < state.bulkFromPct)
    {
        float const lost = state.bulkFromPct - star->healthPct;
        if (state.bulkCycle != state.bulkFromCycle)
        {
            state.bulkCycle = state.bulkFromCycle;
            state.bulkCycleLostPct = 0.0f;
            state.bulkCycleMs = 0;
            state.bulkCycleTeamMs = 0;
        }

        state.bulkCycleLostPct += lost;
        state.bulkCycleMs += span;
        state.bulkCycleTeamMs += state.bulkFromTeam * span;
        if (span >= ULDUAR_ALGALON_STAR_LOG_MS)
        {
            state.bulkPctPerSec = std::min(lost * IN_MILLISECONDS / span, ULDUAR_ALGALON_STAR_KILL_PEAK_PCT_PER_SEC);
            state.bulkTeam = state.bulkFromTeam;
        }
    }

    state.bulkFrom = ObjectGuid::Empty;
}

int32 CastStarDeathMs(AlgalonEncounterState const& state, int32 remaining, uint32 now)
{
    int32 earliest = std::numeric_limits<int32>::max();
    if (!state.bigBangCasting)
        return earliest;

    int32 const age = state.lastTickMs ? static_cast<int32>(getMSTimeDiff(state.lastTickMs, now)) : 0;
    for (AlgalonScanUnit const& star : state.stars)
    {
        if (!star.tickHp)
            continue;

        int32 const death = DrainDeathMs(star) - age;
        if (death <= remaining + ULDUAR_ALGALON_UNDER_TAIL_MS)
            earliest = std::min(earliest, death);
    }

    return earliest;
}

int32 UnderHideExtraMs(AlgalonEncounterState const& state, int32 remaining, uint32 now)
{
    int32 const earliest = CastStarDeathMs(state, remaining, now);
    if (earliest == std::numeric_limits<int32>::max())
        return 0;

    int32 const extra =
        std::max(ULDUAR_ALGALON_UNDER_HIDE_EXTRA_MS,
                 remaining - earliest + ULDUAR_ALGALON_UNDER_DEATH_LEAD_MS - ULDUAR_ALGALON_HIDE_MARGIN_MS);
    return std::min(extra, ULDUAR_ALGALON_UNDER_HIDE_STRETCH_MS);
}
}
