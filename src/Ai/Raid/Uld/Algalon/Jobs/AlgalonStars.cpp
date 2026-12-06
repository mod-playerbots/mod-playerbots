/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonStars.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonExplosions.h"
#include "Group.h"
#include "Map.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <RtiTargetValue.h>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool IsDamageDealer(Player* member) { return !PlayerbotAI::IsHeal(member) && !PlayerbotAI::IsTank(member); }

bool IsRangedDps(Player* member) { return PlayerbotAI::IsRanged(member) && IsDamageDealer(member); }

bool SeenSinceBigBang(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return static_cast<int32>(star.firstSeenMs - state.lastBigBangEndMs) > 0;
}

bool NextWaveUp(AlgalonEncounterState const& state)
{
    return state.lastBigBangEndMs && std::any_of(state.stars.begin(), state.stars.end(),
                                                 [&state](AlgalonScanUnit const& star)
                                                 { return SeenSinceBigBang(state, star); });
}

bool StarTeamReinforced(Player* bot, AlgalonEncounterState const& state)
{
    return bot->GetMap()->Is25ManRaid() && !state.bigBangCasting &&
           state.bigBangCount + 1 == ULDUAR_ALGALON_STAR_TEAM_EXTRA_BIG_BANG && NextWaveUp(state);
}

bool WaveLeftover(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return !state.bigBangCasting && !star.under && state.bigBangCount + 1 == ULDUAR_ALGALON_STAR_LEFTOVER_BIG_BANG &&
           NextWaveUp(state) && !SeenSinceBigBang(state, star);
}

bool StarClearOfTanks(AlgalonEncounterState const& state, Group* group, Unit* boss, AlgalonScanUnit const& star,
                      bool bossRing)
{
    if (bossRing && boss && boss->GetExactDist2d(star.position) < ULDUAR_ALGALON_STAR_BOSS_CLEARANCE)
        return false;

    for (ObjectGuid const& guid : state.swapPair)
    {
        Player* tank = FindGroupMember(group, guid);
        if (CanStayOut(tank) && tank->GetExactDist2d(star.position) < ULDUAR_ALGALON_STAR_TANK_CLEARANCE)
            return false;
    }

    Player* handler = FindGroupMember(group, state.handler);
    return !CanStayOut(handler) || handler->GetExactDist2d(star.position) >= ULDUAR_ALGALON_STAR_TANK_CLEARANCE;
}

enum class StarFilter
{
    Any,
    Tanks,
    TanksAndRing,
    Clear,
};

bool StarPassesFilter(AlgalonEncounterState const& state, Group* group, Unit* boss, AlgalonScanUnit const& star,
                      StarFilter filter)
{
    if (filter == StarFilter::Clear && NearestRaidMember(group, star.position) < ULDUAR_ALGALON_STAR_CLEAR_RADIUS)
        return false;

    return filter == StarFilter::Any || StarClearOfTanks(state, group, boss, star, filter != StarFilter::Tanks);
}

float TeamWalkSeconds(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
{
    float total = 0.0f;
    uint32 count = 0;
    for (ObjectGuid const& guid : state.starTeam)
    {
        Player* member = FindGroupMember(group, guid);
        if (!CanStayOut(member))
            continue;

        total += member->GetExactDist2d(star.position);
        ++count;
    }

    if (!count)
        return 0.0f;

    float const mean = total / static_cast<float>(count);
    return std::max(0.0f, mean - ULDUAR_ALGALON_STAR_TEAM_REACH) / ULDUAR_ALGALON_RUN_SPEED;
}

struct StarSpan
{
    int32 from;
    int32 to;
};

int32 DroppedDeathMs(AlgalonScanUnit const& star)
{
    float const carry = std::min(star.lossPctPerSec, ULDUAR_ALGALON_STAR_DROPPED_PCT_PER_SEC);
    float const carried = carry * ULDUAR_ALGALON_STAR_DROP_CARRY_MS / IN_MILLISECONDS;
    if (star.healthPct <= carried)
        return StarDeathAt(star, carry);

    return static_cast<int32>(ULDUAR_ALGALON_STAR_DROP_CARRY_MS) +
           static_cast<int32>((star.healthPct - carried) / ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC * IN_MILLISECONDS);
}

struct StarBlackout
{
    StarSpan span;
    char const* label;
};

struct MergedBlackout
{
    StarSpan span;
    std::string label;
};

struct StarPlan
{
    std::vector<StarBlackout> blackouts;
    std::vector<MergedBlackout> merged;
    bool hadDeath = false;
    int32 lastDeath = 0;
    std::vector<std::pair<AlgalonScanUnit const*, int32>> deaths;
};

StarPlan PlanStars(AlgalonEncounterState const& state, uint32 now)
{
    StarPlan plan;

    if (state.lastBigBangEndMs)
    {
        int32 const tail =
            MsUntil(state.lastBigBangEndMs, now) + static_cast<int32>(ULDUAR_ALGALON_STAR_BIG_BANG_TAIL_MS);
        if (tail > 0)
            plan.blackouts.push_back({{0, tail}, "prebang"});
    }

    if (state.nextBigBangMs && !state.bigBangCasting)
    {
        int32 const cast = MsUntil(state.nextBigBangMs, now);
        plan.blackouts.push_back({{cast - static_cast<int32>(ULDUAR_ALGALON_STAR_BIG_BANG_LEAD_MS),
                                   cast + static_cast<int32>(ULDUAR_ALGALON_BIG_BANG_CAST_MS +
                                                             ULDUAR_ALGALON_STAR_BIG_BANG_TAIL_MS)},
                                  "prebang"});
    }

    for (auto const& [marker, seenMs] : state.markerSeenMs)
    {
        int32 const impact = MsUntil(seenMs + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS, now);
        if (impact + static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS) < 0)
            continue;

        plan.blackouts.push_back({{impact - static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_LEAD_MS),
                                   impact + static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS)},
                                  "smash"});
    }

    if (state.nextSmashImpactMs)
    {
        for (uint8 i = 0; i < ULDUAR_ALGALON_SMASH_FORECAST; ++i)
        {
            int32 const impact = MsUntil(state.nextSmashImpactMs, now) +
                                 i * static_cast<int32>(ULDUAR_ALGALON_COSMIC_SMASH_INTERVAL_MS);
            plan.blackouts.push_back({{impact - static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_LEAD_MS),
                                       impact + static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS)},
                                      "smash"});
        }
    }

    std::vector<StarBlackout> sorted = plan.blackouts;
    std::sort(sorted.begin(), sorted.end(),
              [](StarBlackout const& a, StarBlackout const& b) { return a.span.from < b.span.from; });
    for (StarBlackout const& blackout : sorted)
    {
        if (blackout.span.to < 0)
            continue;

        if (plan.merged.empty() || blackout.span.from > plan.merged.back().span.to)
        {
            plan.merged.push_back({blackout.span, blackout.label});
            continue;
        }

        MergedBlackout& last = plan.merged.back();
        last.span.to = std::max(last.span.to, blackout.span.to);
        if (last.label.find(blackout.label) == std::string::npos)
            last.label += std::string("+") + blackout.label;
    }

    plan.hadDeath = state.lastStarDeathMs != 0;
    plan.lastDeath = plan.hadDeath ? MsUntil(state.lastStarDeathMs, now) : 0;
    for (AlgalonScanUnit const& star : state.stars)
        if (!star.under)
            plan.deaths.emplace_back(&star, StarDeathAt(star, star.lossPctPerSec));

    return plan;
}

int32 ForecastDeath(StarPlan const& plan, AlgalonScanUnit const* star)
{
    for (auto const& [candidate, death] : plan.deaths)
        if (candidate == star)
            return death;

    return 0;
}

char const* StarCollision(StarPlan const& plan, StarSpan when, AlgalonScanUnit const* self, int32 separation,
                          bool meteors = true)
{
    for (StarBlackout const& blackout : plan.blackouts)
        if ((meteors || std::strcmp(blackout.label, "smash")) && when.from <= blackout.span.to &&
            when.to >= blackout.span.from)
            return blackout.label;

    if (plan.hadDeath && when.from < plan.lastDeath + separation)
        return "gap";

    for (auto const& [star, death] : plan.deaths)
        if (star != self && when.from < death + separation && when.to > death - separation)
            return "spacing";

    return nullptr;
}

bool InSmashRecovery(StarPlan const& plan, AlgalonEncounterState const& state, uint32 now, bool raidLow, int32 finish)
{
    int32 const recovery = static_cast<int32>(ULDUAR_ALGALON_STAR_SMASH_RECOVERY_MS);
    if (raidLow && state.lastSmashImpactMs && finish < MsUntil(state.lastSmashImpactMs, now) + recovery)
        return true;

    int32 const tail = static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS);
    int32 const landing = static_cast<int32>(ULDUAR_ALGALON_MARKER_LIFETIME_MS - ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS);
    for (StarBlackout const& blackout : plan.blackouts)
    {
        int32 const impact = blackout.span.to - tail;
        if (!std::strcmp(blackout.label, "smash") && impact > -landing && finish >= blackout.span.to &&
            finish < impact + recovery)
            return true;
    }

    return false;
}

int32 StarSeparation(StarPlan const& plan, StarSpan when, AlgalonScanUnit const* self)
{
    for (StarBlackout const& blackout : plan.blackouts)
        if (when.from <= blackout.span.to && when.to >= blackout.span.from)
            return -1;

    auto const away = [&when](int32 death)
    { return death < when.from ? when.from - death : (death > when.to ? death - when.to : 0); };

    int32 nearest = std::numeric_limits<int32>::max();
    if (plan.hadDeath)
        nearest = away(plan.lastDeath);

    for (auto const& [star, death] : plan.deaths)
        if (star != self)
            nearest = std::min(nearest, away(death));

    return nearest;
}

StarSpan FinishBand(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
{
    int32 const walk = static_cast<int32>(TeamWalkSeconds(state, group, star) * IN_MILLISECONDS);
    bool const hit = star.lossMeasured && star.lossPctPerSec >= ULDUAR_ALGALON_STAR_KILL_MEASURED_PCT_PER_SEC;
    if (hit && star.guid == state.focusStar)
    {
        int32 const finish = walk + StarDeathAt(star, star.lossPctPerSec);
        return {finish, finish};
    }

    int32 const start = walk + (hit ? 0 : static_cast<int32>(ULDUAR_ALGALON_STAR_KILL_START_MS));
    float const fast = std::max(ULDUAR_ALGALON_STAR_KILL_FAST_PCT_PER_SEC,
                                TeamSpeed(state, state.teamKillPctPerSec, state.teamKillTeam));
    return {start + StarDeathAt(star, fast), start + StarDeathAt(star, ULDUAR_ALGALON_STAR_KILL_SLOW_PCT_PER_SEC)};
}

bool SerialDue(StarPlan const& plan, AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
{
    int32 const death = ForecastDeath(plan, &star);
    uint32 index = 0;
    for (auto const& [other, otherDeath] : plan.deaths)
        if (other != &star && (otherDeath < death || (otherDeath == death && other < &star)))
            ++index;

    int32 budget = static_cast<int32>((index + 1) * ULDUAR_ALGALON_STAR_SERIAL_SECONDS * IN_MILLISECONDS) +
                   static_cast<int32>(TeamWalkSeconds(state, group, star) * IN_MILLISECONDS);
    for (MergedBlackout const& blackout : plan.merged)
        budget += std::max(0, std::min(death, blackout.span.to) - std::max(0, blackout.span.from));

    return death <= budget;
}

bool RaidAffordsExplosion(Player* bot, Group* group) { return !RaidUnderExplosionLine(bot, group, InFight); }

bool LeftoverCanWait(StarPlan const& plan, StarSpan finish, AlgalonScanUnit const* star, int32 gap)
{
    int32 const hold = static_cast<int32>(ULDUAR_ALGALON_STAR_LEFTOVER_HOLD_MS);
    return !StarCollision(plan, {finish.from + hold, finish.to + hold}, star, gap);
}

bool PetSpellSplashes(SpellInfo const* info)
{
    if (!info || info->IsPositive())
        return false;

    if (info->IsTargetingArea() || info->IsAffectingArea())
        return true;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (info->Effects[i].ChainTarget > 1)
            return true;

    return false;
}

bool StarNearPet(AlgalonEncounterState const& state, Pet* pet)
{
    Unit* victim = pet->GetVictim();
    ObjectGuid const except = victim ? victim->GetGUID() : ObjectGuid::Empty;
    float const aroundVictim =
        victim ? std::max(ULDUAR_ALGALON_SPLASH_RADIUS, ULDUAR_ALGALON_SPLASH_PAST_REACH + victim->GetCombatReach())
               : 0.0f;
    for (AlgalonScanUnit const& star : state.stars)
    {
        if (star.guid == except)
            continue;

        if (pet->GetExactDist2d(star.position) <= ULDUAR_ALGALON_SPLASH_RADIUS ||
            (victim && victim->GetExactDist2d(star.position) <= aroundVictim))
            return true;
    }

    return false;
}
}

void ElectStarTeam(Player* bot, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    bool const reinforced = StarTeamReinforced(bot, state);
    std::vector<ObjectGuid> leaving;
    for (ObjectGuid const& guid : state.starTeam)
    {
        Player* member = FindGroupMember(group, guid);
        if (!InFight(member) || !IsDamageDealer(member) || (!reinforced && state.starTeamExtras.count(guid)))
            leaving.push_back(guid);
    }

    for (ObjectGuid const& guid : leaving)
    {
        state.starTeam.erase(guid);
        state.starTeamExtras.erase(guid);
    }

    size_t const core =
        bot->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_TEAM_25 : ULDUAR_ALGALON_STAR_TEAM_10;
    size_t const extras = reinforced ? ULDUAR_ALGALON_STAR_TEAM_EXTRA_25 : 0;
    size_t const size = core + extras;
    if (state.starTeam.size() >= size)
        return;

    std::vector<Player*> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (InFight(member) && IsDamageDealer(member) && GET_PLAYERBOT_AI(member) &&
            !state.starTeam.count(member->GetGUID()))
            candidates.push_back(member);
    }

    std::sort(candidates.begin(), candidates.end(),
              [](Player* a, Player* b)
              {
                  bool const aRanged = IsRangedDps(a);
                  bool const bRanged = IsRangedDps(b);
                  return aRanged != bRanged ? aRanged : a->GetGUID() < b->GetGUID();
              });

    for (Player* candidate : candidates)
    {
        if (state.starTeam.size() >= size)
            break;

        if (state.starTeam.size() - state.starTeamExtras.size() < core)
            state.starTeam.insert(candidate->GetGUID());
        else if (state.starTeamExtras.size() < extras && IsRangedDps(candidate))
        {
            state.starTeam.insert(candidate->GetGUID());
            state.starTeamExtras.insert(candidate->GetGUID());
        }
    }
}

float TeamSpeed(AlgalonEncounterState const& state, float measured, uint32 measuredTeam)
{
    if (measured <= ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC || !measuredTeam || state.starTeam.empty())
        return measured;

    return ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC + (measured - ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC) *
                                                       static_cast<float>(state.starTeam.size()) /
                                                       static_cast<float>(measuredTeam);
}

int32 FinishFromMs(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
{
    return FinishBand(state, group, star).from;
}

char const* StarWindow(Player* bot, Unit* boss, AlgalonEncounterState const& state, uint32 now,
                       AlgalonScanUnit const*& star)
{
    star = nullptr;
    Group* group = bot->GetGroup();
    if (state.stars.empty())
        return "none";

    if (state.urgent)
    {
        star = UrgentStar(state);
        return "urgent";
    }

    if (state.bigBangCasting)
        return "bigbang";

    StarPlan const plan = PlanStars(state, now);
    int32 const gap = static_cast<int32>(ULDUAR_ALGALON_STAR_PACING_GAP_MS);
    int32 const recovery =
        state.lastBigBangEndMs
            ? MsUntil(state.lastBigBangEndMs, now) + static_cast<int32>(ULDUAR_ALGALON_STAR_VOID_RECOVERY_MS)
            : 0;
    bool const raidLow = !RaidAffordsExplosion(bot, group);
    bool const drained = recovery > 0 && raidLow;

    AlgalonScanUnit const* focus = FindScanned(state.stars, state.focusStar);
    if (focus && !focus->under)
    {
        bool const placed =
            state.focusByDeadline
                ? StarClearOfTanks(state, group, boss, *focus, false)
                : (state.focusByPair || state.focusByLeftover ||
                   NearestRaidMember(group, focus->position) >= ULDUAR_ALGALON_STAR_CLEAR_RADIUS - 2.0f) &&
                      StarClearOfTanks(state, group, boss, *focus, true);
        if (placed)
        {
            int32 const keep = static_cast<int32>(ULDUAR_ALGALON_STAR_KEEP_GAP_MS);
            StarSpan const finish = FinishBand(state, group, *focus);
            int32 const fast = DroppedDeathMs(*focus);
            int32 const slow =
                std::max(fast, focus->tickHp ? DrainDeathMs(*focus)
                                             : StarDeathAt(*focus, ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC));
            bool const meteors = !StarCollision(plan, finish, focus, keep, false);
            bool const carried =
                drained && MsUntil(state.focusSinceMs, state.lastBigBangEndMs) < 0 && finish.from < recovery;
            bool const leftover = meteors && WaveLeftover(state, *focus);
            if (!carried && (leftover || !StarCollision(plan, finish, focus, keep) ||
                             (StarCollision(plan, {fast, slow}, focus, keep, meteors) && finish.to <= slow)))
            {
                star = focus;
                if (state.focusByDeadline)
                    return "deadline";

                return state.focusByPair ? "pair" : state.focusByLeftover ? "leftover" : "open";
            }
        }
    }

    if (state.lastStarDeathMs && getMSTimeDiff(state.lastStarDeathMs, now) < ULDUAR_ALGALON_STAR_PACING_GAP_MS)
        return "gap";

    int32 serialLine = std::numeric_limits<int32>::min();
    for (auto const& [candidate, death] : plan.deaths)
        if (SerialDue(plan, state, group, *candidate))
            serialLine = std::max(serialLine, death);

    AlgalonScanUnit const* pair = BigBangDueWithin(state, ULDUAR_ALGALON_PAIR_STAR_DUE_SECONDS, now)
                                      ? FindScanned(state.stars, state.pairStar)
                                      : nullptr;
    std::vector<AlgalonScanUnit const*> due;
    std::vector<AlgalonScanUnit const*> drainDue;
    for (auto const& [candidate, death] : plan.deaths)
    {
        bool const collides = death <= static_cast<int32>(ULDUAR_ALGALON_STAR_DUE_HORIZON_MS) &&
                              StarCollision(plan, {death, death}, candidate, gap);
        if (collides || death <= serialLine)
            drainDue.push_back(candidate);

        if (collides || death <= serialLine || candidate == pair || WaveLeftover(state, *candidate))
            due.push_back(candidate);
    }

    std::sort(due.begin(), due.end(), [&plan](AlgalonScanUnit const* a, AlgalonScanUnit const* b)
              { return ForecastDeath(plan, a) < ForecastDeath(plan, b); });

    if (!due.empty())
    {
        char const* blocked = "near";
        AlgalonScanUnit const* fallback = nullptr;
        int32 fallbackSeparation = -1;
        for (StarFilter filter : {StarFilter::TanksAndRing, StarFilter::Tanks})
        {
            for (AlgalonScanUnit const* candidate : due)
            {
                bool const ahead = std::find(drainDue.begin(), drainDue.end(), candidate) == drainDue.end();
                if ((ahead && filter == StarFilter::Tanks) ||
                    !StarPassesFilter(state, group, boss, *candidate, filter))
                    continue;

                bool const leftover = WaveLeftover(state, *candidate);
                StarSpan const finish = FinishBand(state, group, *candidate);
                int32 const death = ForecastDeath(plan, candidate);
                bool const healthWait = leftover && raidLow && LeftoverCanWait(plan, finish, candidate, gap);
                char const* held = drained && finish.from < recovery ? "recovery"
                                   : InSmashRecovery(plan, state, now, raidLow, finish.from) ? "smashrecovery"
                                   : !ahead && !leftover && raidLow &&
                                           !StarCollision(plan, {death, death}, candidate, gap)
                                       ? "drainwait"
                                   : healthWait ? "raidhp"
                                                : nullptr;
                char const* collision = held ? held : StarCollision(plan, finish, candidate, gap);
                if (!collision)
                {
                    star = candidate;
                    return !ahead ? "deadline" : candidate == pair ? "pair" : "leftover";
                }

                if (!std::strcmp(blocked, "near"))
                    blocked = collision;

                if (held || ahead)
                    continue;

                int32 const separation = StarSeparation(plan, finish, candidate);
                if (separation > fallbackSeparation)
                {
                    fallback = candidate;
                    fallbackSeparation = separation;
                }
            }
        }

        int32 natural = std::numeric_limits<int32>::max();
        for (AlgalonScanUnit const* candidate : drainDue)
        {
            int32 const death = ForecastDeath(plan, candidate);
            natural = std::min(natural, std::max(0, StarSeparation(plan, {death, death}, candidate)));
        }

        if (fallback && fallbackSeparation > natural)
        {
            star = fallback;
            return "deadline";
        }

        if (!drainDue.empty() || raidLow)
            return blocked;
    }

    if (raidLow)
        return "raidhp";

    std::vector<AlgalonScanUnit const*> open;
    for (AlgalonScanUnit const& candidate : state.stars)
        if (!candidate.under && StarPassesFilter(state, group, boss, candidate, StarFilter::Clear))
            open.push_back(&candidate);

    std::sort(open.begin(), open.end(), [&plan](AlgalonScanUnit const* a, AlgalonScanUnit const* b)
              { return ForecastDeath(plan, a) < ForecastDeath(plan, b); });

    char const* blocked = "near";
    for (AlgalonScanUnit const* candidate : open)
    {
        StarSpan const finish = FinishBand(state, group, *candidate);
        char const* collision = StarCollision(plan, finish, candidate, gap);
        if (!collision && InSmashRecovery(plan, state, now, raidLow, finish.from))
            collision = "smashrecovery";

        if (!collision)
        {
            star = candidate;
            return "open";
        }

        if (!std::strcmp(blocked, "near"))
            blocked = collision;
    }

    return blocked;
}

void HoldPetSplash(Group* group, AlgalonEncounterState& state, bool active)
{
    if (!group)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        Pet* pet = IsBot(member) && InFight(member) ? member->GetPet() : nullptr;
        if (!pet || !pet->IsAlive())
            continue;

        auto held = state.petSplashHeld.find(member->GetGUID());
        if (active && StarNearPet(state, pet))
        {
            std::vector<uint32> splash;
            for (uint8 pos = 0; pos < pet->GetPetAutoSpellSize(); ++pos)
            {
                uint32 const spellId = pet->GetPetAutoSpellOnPos(pos);
                if (pet->HasSpell(spellId) && PetSpellSplashes(sSpellMgr->GetSpellInfo(spellId)))
                    splash.push_back(spellId);
            }

            for (uint32 const spellId : splash)
            {
                pet->ToggleAutocast(sSpellMgr->GetSpellInfo(spellId), false);
                std::vector<uint32>& list = state.petSplashHeld[member->GetGUID()];
                if (std::find(list.begin(), list.end(), spellId) == list.end())
                    list.push_back(spellId);
            }

            continue;
        }

        if (held == state.petSplashHeld.end())
            continue;

        for (uint32 const spellId : held->second)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            if (!info || !pet->HasSpell(spellId))
                continue;

            pet->ToggleAutocast(info, true);
        }

        state.petSplashHeld.erase(held);
    }
}

bool IsAlgalonStarTeam(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    return state->starTeam.count(bot->GetGUID()) || (state->urgent && IsRangedDps(bot));
}

bool IsAlgalonFinishing(Player* bot, Unit* star)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && star && !state->finishStar.IsEmpty() && state->finishStar == star->GetGUID() &&
           (state->finisher == bot->GetGUID() || state->finishHelp.count(bot->GetGUID()));
}

Unit* GetAlgalonFocusStar(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return state ? Resolve(bot, state->focusStar) : nullptr;
}

Unit* GetAlgalonStarTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return state ? Resolve(bot, StarFocusOf(*state, bot->GetGUID())) : nullptr;
}

uint8 AlgalonAliveStarCount(PlayerbotAI* botAI)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    return state ? static_cast<uint8>(state->stars.size()) : 0;
}

bool AlgalonStarWithin(PlayerbotAI* botAI, Position const& spot, float radius, ObjectGuid const& except)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state)
        return false;

    for (AlgalonScanUnit const& star : state->stars)
        if (star.guid != except && spot.GetExactDist2d(star.position) <= radius)
            return true;

    return false;
}

bool IsAlgalonStarTeamDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (IsAlgalonPhased(bot) || !IsAlgalonStarTeam(bot) || !AlgalonEngaged(botAI))
        return false;

    Unit* star = GetAlgalonStarTarget(botAI);
    return star && AI_VALUE(Unit*, "current target") != star;
}

bool IsAlgalonStarMarkDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMechanicTrackerBot(bot, ULDUAR_MAP_ID) || !AlgalonEngaged(botAI))
        return false;

    Unit* star = GetAlgalonFocusStar(botAI);
    Group* group = bot->GetGroup();
    return star && group && group->GetTargetIcon(RtiTargetValue::starIndex) != star->GetGUID();
}
}
