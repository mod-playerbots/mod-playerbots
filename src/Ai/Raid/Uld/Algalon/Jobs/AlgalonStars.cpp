/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonStars.h"
#include "AlgalonExplosions.h"
#include "Map.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace UldAlgalon
{
namespace
{
struct StarDeath
{
    AlgalonScanUnit const* star;
    int32 ms;
    bool drains = false;
};

struct StarSpan
{
    int32 from;
    int32 to;

    bool Meets(StarSpan const& other) const { return from <= other.to && to >= other.from; }
};

struct StarBlackout
{
    StarSpan span;
    bool smash = false;
};

bool IsDamageDealer(Player* member) { return !PlayerbotAI::IsHeal(member) && !PlayerbotAI::IsTank(member); }

bool IsRangedDps(Player* member) { return PlayerbotAI::IsRanged(member) && IsDamageDealer(member); }

bool SeenSinceBigBang(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return MsUntil(star.firstSeenMs, state.lastBigBangEndMs) > 0;
}

bool NewWaveBefore(AlgalonEncounterState const& state, uint32 bigBang)
{
    return !state.bigBangCasting && state.bigBangCount + 1 == bigBang && state.lastBigBangEndMs &&
           std::any_of(state.stars.begin(), state.stars.end(),
                       [&state](AlgalonScanUnit const& star) { return SeenSinceBigBang(state, star); });
}

bool WaveLeftover(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return !star.under && NewWaveBefore(state, ULDUAR_ALGALON_STAR_LEFTOVER_BIG_BANG) &&
           !SeenSinceBigBang(state, star);
}

bool StarClearOfTanks(AlgalonEncounterState const& state, Group* group, Unit* boss, AlgalonScanUnit const& star,
                      bool bossRing)
{
    auto const crowds = [&](ObjectGuid const& guid)
    {
        Player* tank = FindGroupMember(group, guid);
        return CanStayOut(tank) && tank->GetExactDist2d(star.position) < ULDUAR_ALGALON_STAR_TANK_CLEARANCE;
    };
    if (bossRing && boss && boss->GetExactDist2d(star.position) < ULDUAR_ALGALON_STAR_BOSS_CLEARANCE)
        return false;

    return std::none_of(state.swapPair.begin(), state.swapPair.end(), crowds) && !crowds(state.handler);
}

int32 TeamWalkMs(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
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

    float const mean = count ? total / static_cast<float>(count) : 0.0f;
    return static_cast<int32>(std::max(0.0f, mean - ULDUAR_ALGALON_STAR_TEAM_REACH) / ULDUAR_ALGALON_RUN_SPEED *
                              IN_MILLISECONDS);
}

int32 DroppedDeathMs(AlgalonScanUnit const& star)
{
    float const carry = std::min(star.lossPctPerSec, ULDUAR_ALGALON_STAR_DROPPED_PCT_PER_SEC);
    float const carried = carry * ULDUAR_ALGALON_STAR_DROP_CARRY_MS / IN_MILLISECONDS;
    if (star.healthPct <= carried)
        return StarDeathAt(star, carry);

    return ULDUAR_ALGALON_STAR_DROP_CARRY_MS +
           static_cast<int32>((star.healthPct - carried) / ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC * IN_MILLISECONDS);
}

StarSpan FinishBand(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star)
{
    int32 const walk = TeamWalkMs(state, group, star);
    bool const hit = star.lossMeasured && star.lossPctPerSec >= ULDUAR_ALGALON_STAR_KILL_MEASURED_PCT_PER_SEC;
    if (hit && star.guid == state.focusStar)
    {
        int32 const finish = walk + StarDeathAt(star, star.lossPctPerSec);
        return {finish, finish};
    }

    int32 const start = walk + (hit ? 0 : ULDUAR_ALGALON_STAR_KILL_START_MS);
    float const fast = std::max(ULDUAR_ALGALON_STAR_KILL_FAST_PCT_PER_SEC,
                                TeamSpeed(state, state.teamKillPctPerSec, state.teamKillTeam));
    return {start + StarDeathAt(star, fast), start + StarDeathAt(star, ULDUAR_ALGALON_STAR_KILL_SLOW_PCT_PER_SEC)};
}

void SortByDeath(std::vector<StarDeath>& deaths)
{
    SortBy(deaths, [](StarDeath const& death) { return death.ms; });
}

struct StarPlan
{
    StarPlan(AlgalonEncounterState const& state, uint32 now);

    bool Collision(StarSpan when, AlgalonScanUnit const* self, int32 separation, bool meteors = true) const;
    int32 Separation(StarSpan when, AlgalonScanUnit const* self) const;
    bool InSmashRecovery(int32 finish, bool raidLow) const;
    bool SerialDue(Group* group, StarDeath const& star) const;

    AlgalonEncounterState const& state;
    uint32 now;
    std::vector<StarBlackout> blackouts;
    std::vector<StarSpan> merged;
    std::vector<StarDeath> deaths;
};

StarPlan::StarPlan(AlgalonEncounterState const& state, uint32 now) : state(state), now(now)
{
    blackouts.reserve(2 + state.markerSeenMs.size() + ULDUAR_ALGALON_SMASH_FORECAST);
    auto const smash = [this](int32 impact)
    {
        blackouts.push_back(
            {{impact - ULDUAR_ALGALON_STAR_IMPACT_LEAD_MS, impact + ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS}, true});
    };

    int32 const tail = MsUntil(state.lastBigBangEndMs, now) + ULDUAR_ALGALON_STAR_BIG_BANG_TAIL_MS;
    if (state.lastBigBangEndMs && tail > 0)
        blackouts.push_back({{0, tail}});

    int32 const cast = MsUntil(state.nextBigBangMs, now);
    if (state.nextBigBangMs && !state.bigBangCasting)
        blackouts.push_back(
            {{cast - ULDUAR_ALGALON_STAR_BIG_BANG_LEAD_MS,
              cast + ULDUAR_ALGALON_BIG_BANG_CAST_MS + ULDUAR_ALGALON_STAR_BIG_BANG_TAIL_MS}});

    for (auto const& [marker, seenMs] : state.markerSeenMs)
    {
        int32 const impact = MsUntil(seenMs + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS, now);
        if (impact + ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS >= 0)
            smash(impact);
    }

    if (state.nextSmashImpactMs)
        for (uint8 i = 0; i < ULDUAR_ALGALON_SMASH_FORECAST; ++i)
            smash(MsUntil(state.nextSmashImpactMs, now) + i * ULDUAR_ALGALON_COSMIC_SMASH_INTERVAL_MS);

    std::vector<StarBlackout> sorted = blackouts;
    SortBy(sorted, [](StarBlackout const& blackout) { return blackout.span.from; });
    for (StarBlackout const& blackout : sorted)
    {
        if (blackout.span.to < 0)
            continue;

        if (merged.empty() || blackout.span.from > merged.back().to)
        {
            merged.push_back(blackout.span);
            continue;
        }

        merged.back().to = std::max(merged.back().to, blackout.span.to);
    }

    for (AlgalonScanUnit const& star : state.stars)
        if (!star.under)
            deaths.push_back({&star, StarDeathAt(star, star.lossPctPerSec)});
}

bool StarPlan::Collision(StarSpan when, AlgalonScanUnit const* self, int32 separation, bool meteors) const
{
    for (StarBlackout const& blackout : blackouts)
        if ((meteors || !blackout.smash) && when.Meets(blackout.span))
            return true;

    if (state.lastStarDeathMs && when.from < MsUntil(state.lastStarDeathMs, now) + separation)
        return true;

    for (StarDeath const& death : deaths)
        if (death.star != self && when.from < death.ms + separation && when.to > death.ms - separation)
            return true;

    return false;
}

int32 StarPlan::Separation(StarSpan when, AlgalonScanUnit const* self) const
{
    for (StarBlackout const& blackout : blackouts)
        if (when.Meets(blackout.span))
            return -1;

    auto const away = [&when](int32 death) { return std::max({0, when.from - death, death - when.to}); };
    int32 nearest =
        state.lastStarDeathMs ? away(MsUntil(state.lastStarDeathMs, now)) : std::numeric_limits<int32>::max();
    for (StarDeath const& death : deaths)
        if (death.star != self)
            nearest = std::min(nearest, away(death.ms));

    return nearest;
}

bool StarPlan::InSmashRecovery(int32 finish, bool raidLow) const
{
    int32 const recovery = ULDUAR_ALGALON_STAR_SMASH_RECOVERY_MS;
    if (raidLow && state.lastSmashImpactMs && finish < MsUntil(state.lastSmashImpactMs, now) + recovery)
        return true;

    return std::any_of(blackouts.begin(), blackouts.end(),
                       [&](StarBlackout const& blackout)
                       {
                           int32 const impact = blackout.span.to - ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS;
                           return blackout.smash &&
                                  impact > ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS - ULDUAR_ALGALON_MARKER_LIFETIME_MS &&
                                  finish >= blackout.span.to && finish < impact + recovery;
                       });
}

bool StarPlan::SerialDue(Group* group, StarDeath const& star) const
{
    auto const earlier = [&star](StarDeath const& other)
    { return other.ms < star.ms || (other.ms == star.ms && other.star < star.star); };
    int32 const place = static_cast<int32>(std::count_if(deaths.begin(), deaths.end(), earlier)) + 1;
    int32 budget = place * ULDUAR_ALGALON_STAR_SERIAL_SECONDS * IN_MILLISECONDS + TeamWalkMs(state, group, *star.star);
    for (StarSpan const& span : merged)
        budget += std::max(0, std::min(star.ms, span.to) - std::max(0, span.from));

    return star.ms <= budget;
}

bool PetSpellSplashes(SpellInfo const* info)
{
    if (!info || info->IsPositive())
        return false;

    return info->IsTargetingArea() || info->IsAffectingArea() ||
           std::any_of(info->Effects.begin(), info->Effects.end(),
                       [](SpellEffectInfo const& effect) { return effect.ChainTarget > 1; });
}

bool StarNearPet(AlgalonEncounterState const& state, Pet* pet)
{
    Unit* victim = pet->GetVictim();
    float const aroundVictim =
        victim ? std::max(ULDUAR_ALGALON_SPLASH_RADIUS, ULDUAR_ALGALON_SPLASH_PAST_REACH + victim->GetCombatReach())
               : 0.0f;
    return std::any_of(state.stars.begin(), state.stars.end(),
                       [&](AlgalonScanUnit const& star)
                       {
                           return star.guid != GuidOf(victim) &&
                                  (pet->GetExactDist2d(star.position) <= ULDUAR_ALGALON_SPLASH_RADIUS ||
                                   (victim && victim->GetExactDist2d(star.position) <= aroundVictim));
                       });
}

bool FocusHolds(StarPlan const& plan, Group* group, Unit* boss, AlgalonScanUnit const* focus, int32 recovery)
{
    AlgalonEncounterState const& state = plan.state;
    if (!focus || focus->under ||
        (!state.focusByDeadline && !state.focusByPair && !state.focusByLeftover &&
         NearestRaidMember(group, focus->position) < ULDUAR_ALGALON_STAR_CLEAR_RADIUS - 2.0f) ||
        !StarClearOfTanks(state, group, boss, *focus, !state.focusByDeadline))
        return false;

    int32 const keep = ULDUAR_ALGALON_STAR_KEEP_GAP_MS;
    StarSpan const finish = FinishBand(state, group, *focus);
    if (MsUntil(state.focusSinceMs, state.lastBigBangEndMs) < 0 && finish.from < recovery)
        return false;

    bool const meteors = !plan.Collision(finish, focus, keep, false);
    if ((meteors && WaveLeftover(state, *focus)) || !plan.Collision(finish, focus, keep))
        return true;

    int32 const fast = DroppedDeathMs(*focus);
    int32 const slow = std::max(
        fast, focus->tickHp ? DrainDeathMs(*focus) : StarDeathAt(*focus, ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC));
    return finish.to <= slow && plan.Collision({fast, slow}, focus, keep, meteors);
}
}

void ElectStarTeam(Player* bot, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    bool const large = bot->GetMap()->Is25ManRaid();
    size_t const core = large ? ULDUAR_ALGALON_STAR_TEAM_25 : ULDUAR_ALGALON_STAR_TEAM_10;
    size_t const extras = large && NewWaveBefore(state, ULDUAR_ALGALON_STAR_TEAM_EXTRA_BIG_BANG)
                              ? ULDUAR_ALGALON_STAR_TEAM_EXTRA_25
                              : 0;
    DropFrom(state.starTeam,
             [&](ObjectGuid const& guid)
             {
                 Player* member = FindGroupMember(group, guid);
                 bool const gone =
                     !InFight(member) || !IsDamageDealer(member) || (!extras && state.starTeamExtras.count(guid));
                 if (gone)
                     state.starTeamExtras.erase(guid);

                 return gone;
             });

    if (state.starTeam.size() >= core + extras)
        return;

    std::vector<Player*> candidates;
    for (Player* member : Fighters(group))
        if (IsDamageDealer(member) && IsBot(member) && !state.starTeam.count(member->GetGUID()))
            candidates.push_back(member);

    SortBy(candidates, [](Player* member) { return std::make_pair(!IsRangedDps(member), member->GetGUID()); });
    for (Player* candidate : candidates)
    {
        bool const extra = state.starTeam.size() - state.starTeamExtras.size() >= core;
        if (extra && (state.starTeamExtras.size() >= extras || !IsRangedDps(candidate)))
            continue;

        state.starTeam.insert(candidate->GetGUID());
        if (extra)
            state.starTeamExtras.insert(candidate->GetGUID());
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

StarPick PickStar(Player* bot, Unit* boss, AlgalonEncounterState const& state, uint32 now,
                  AlgalonScanUnit const*& star)
{
    star = nullptr;
    Group* group = bot->GetGroup();
    if (state.stars.empty())
        return StarPick::Other;

    if (state.urgent)
    {
        star = UrgentStar(state);
        return StarPick::Other;
    }

    if (state.bigBangCasting)
        return StarPick::Other;

    StarPlan const plan(state, now);
    int32 const gap = ULDUAR_ALGALON_STAR_PACING_GAP_MS;
    bool const raidLow = RaidUnderExplosionLine(group, InFight);
    int32 const recovery = raidLow && state.lastBigBangEndMs ? MsUntil(state.lastBigBangEndMs, now) +
                                                                   ULDUAR_ALGALON_STAR_VOID_RECOVERY_MS
                                                             : 0;

    AlgalonScanUnit const* focus = FindScanned(state.stars, state.focusStar);
    if (FocusHolds(plan, group, boss, focus, recovery))
    {
        star = focus;
        return state.focusByDeadline   ? StarPick::Deadline
               : state.focusByPair     ? StarPick::Pair
               : state.focusByLeftover ? StarPick::Leftover
                                       : StarPick::Other;
    }

    if (state.lastStarDeathMs && getMSTimeDiff(state.lastStarDeathMs, now) < ULDUAR_ALGALON_STAR_PACING_GAP_MS)
        return StarPick::Other;

    int32 serialLine = std::numeric_limits<int32>::min();
    for (StarDeath const& candidate : plan.deaths)
        if (plan.SerialDue(group, candidate))
            serialLine = std::max(serialLine, candidate.ms);

    AlgalonScanUnit const* pair = BigBangDueWithin(state, ULDUAR_ALGALON_PAIR_STAR_DUE_SECONDS, now)
                                      ? FindScanned(state.stars, state.pairStar)
                                      : nullptr;
    std::vector<StarDeath> due;
    bool draining = false;
    for (auto [unit, death, drains] : plan.deaths)
    {
        drains = death <= serialLine || (death <= ULDUAR_ALGALON_STAR_DUE_HORIZON_MS &&
                                         plan.Collision({death, death}, unit, gap));
        draining = draining || drains;
        if (drains || unit == pair || WaveLeftover(state, *unit))
            due.push_back({unit, death, drains});
    }
    SortByDeath(due);

    AlgalonScanUnit const* fallback = nullptr;
    int32 fallbackSeparation = -1;
    for (bool const ring : {true, false})
    {
        for (auto const& [unit, death, drains] : due)
        {
            if ((!drains && !ring) || !StarClearOfTanks(state, group, boss, *unit, ring))
                continue;

            bool const leftover = WaveLeftover(state, *unit);
            StarSpan const finish = FinishBand(state, group, *unit);
            StarSpan const later = {finish.from + ULDUAR_ALGALON_STAR_LEFTOVER_HOLD_MS,
                                    finish.to + ULDUAR_ALGALON_STAR_LEFTOVER_HOLD_MS};
            bool const canWait = leftover ? !plan.Collision(later, unit, gap)
                                          : drains && !plan.Collision({death, death}, unit, gap);
            bool const held =
                finish.from < recovery || plan.InSmashRecovery(finish.from, raidLow) || (raidLow && canWait);
            if (!held && !plan.Collision(finish, unit, gap))
            {
                star = unit;
                return drains ? StarPick::Deadline : unit == pair ? StarPick::Pair : StarPick::Leftover;
            }

            int32 const separation = held || !drains ? -1 : plan.Separation(finish, unit);
            if (separation > fallbackSeparation)
            {
                fallback = unit;
                fallbackSeparation = separation;
            }
        }
    }

    int32 natural = std::numeric_limits<int32>::max();
    for (auto const& [unit, death, drains] : due)
        if (drains)
            natural = std::min(natural, std::max(0, plan.Separation({death, death}, unit)));

    if (fallback && fallbackSeparation > natural)
    {
        star = fallback;
        return StarPick::Deadline;
    }

    if (draining || raidLow)
        return StarPick::Other;

    std::vector<StarDeath> open = plan.deaths;
    SortByDeath(open);
    for (auto const& [unit, death, drains] : open)
    {
        if (NearestRaidMember(group, unit->position) < ULDUAR_ALGALON_STAR_CLEAR_RADIUS ||
            !StarClearOfTanks(state, group, boss, *unit, true))
            continue;

        StarSpan const finish = FinishBand(state, group, *unit);
        if (!plan.Collision(finish, unit, gap) && !plan.InSmashRecovery(finish.from, raidLow))
        {
            star = unit;
            break;
        }
    }

    return StarPick::Other;
}

void HoldPetSplash(Group* group, AlgalonEncounterState& state, bool active)
{
    for (Player* member : Bots(group))
    {
        Pet* pet = InFight(member) ? member->GetPet() : nullptr;
        if (!pet || !pet->IsAlive())
            continue;

        ObjectGuid const guid = member->GetGUID();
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
                std::vector<uint32>& held = state.petSplashHeld[guid];
                if (std::find(held.begin(), held.end(), spellId) == held.end())
                    held.push_back(spellId);
            }

            continue;
        }

        auto const held = state.petSplashHeld.find(guid);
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
    return state && (state->starTeam.count(bot->GetGUID()) || (state->urgent && IsRangedDps(bot)));
}

bool IsAlgalonFinishing(Player* bot, Unit* star)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && star && state->finishStar == star->GetGUID() &&
           (state->finisher == bot->GetGUID() || state->finishHelp.count(bot->GetGUID()));
}

bool IsAlgalonUnderStar(Player* bot, Unit* star)
{
    AlgalonEncounterState const* state = FindState(bot);
    AlgalonScanUnit const* scanned = state && star ? FindScanned(state->stars, star->GetGUID()) : nullptr;
    return scanned && scanned->under;
}

Unit* GetAlgalonStarTarget(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state ? Resolve(bot, StarFocusOf(*state, bot->GetGUID())) : nullptr;
}

uint8 AlgalonAliveStarCount(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state ? static_cast<uint8>(state->stars.size()) : 0;
}

bool AlgalonStarWithin(Player* bot, Position const& spot, float radius, ObjectGuid const& except)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && std::any_of(state->stars.begin(), state->stars.end(), [&](AlgalonScanUnit const& star)
                                { return star.guid != except && spot.GetExactDist2d(star.position) <= radius; });
}

bool IsAlgalonStarTeamDue(Player* bot)
{
    if (IsAlgalonPhased(bot) || !IsAlgalonStarTeam(bot) || !AlgalonEngaged(bot))
        return false;

    Unit* star = GetAlgalonStarTarget(bot);
    return star && CurrentTargetOf(bot) != star;
}

bool AttackStar(RaidTankAction& self, Player* bot)
{
    Unit* star = GetAlgalonStarTarget(bot);
    return star && self.Attack(star);
}
}
