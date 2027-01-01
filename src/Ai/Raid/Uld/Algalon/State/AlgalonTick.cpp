/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBerserk.h"
#include "AlgalonBigBang.h"
#include "AlgalonBuffs.h"
#include "AlgalonDefensives.h"
#include "AlgalonExplosions.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonPositions.h"
#include "AlgalonPredict.h"
#include "AlgalonScan.h"
#include "AlgalonStars.h"
#include "AlgalonState.h"
#include "AlgalonStateWrite.h"
#include "AlgalonTanks.h"
#include "AlgalonUnder.h"
#include "Creature.h"
#include "Playerbots.h"
#include "Spell.h"
#include "Timer.h"
#include <algorithm>
#include <iterator>
#include <limits>

using namespace EncounterHelpers;

namespace UldAlgalon
{
void AlgalonTickEncounterState(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID)
        return;

    AlgalonEncounterState* state = &algalonEncounterStates.For(bot->GetInstanceId());
    AlgalonTickPrediction(*state, bot);
    uint32 const now = getMSTime();
    if (state->lastTickMs && getMSTimeDiff(state->lastTickMs, now) < ULDUAR_ALGALON_STATE_TICK_MS)
        return;

    state->lastTickMs = now;

    Creature* boss = FindAlgalon(bot);
    if (!boss)
        return;

    state->boss = boss->GetGUID();
    bool const fighting = boss->IsInCombat();
    if (fighting && !state->engagedMs)
        state->engagedMs = now;

    Group* group = bot->GetGroup();
    if (!group)
        return;

    std::vector<Player*> const tanks = OrderedTanks(bot);
    EnsureSwapPair(bot, boss, *state, tanks);
    EnsureTankHealers(bot, boss, *state);

    if (!state->introEndMs && fighting && Selectable(boss))
    {
        state->introEndMs = now;
        state->nextBigBangMs = now + ULDUAR_ALGALON_FIRST_BIG_BANG_MS;
        state->nextSmashImpactMs = now + ULDUAR_ALGALON_FIRST_SMASH_IMPACT_MS;
    }

    EnsureAlgalonSlotAssignments(bot, *state);

    if (fighting)
        ScanRoom(boss, *state, now);

    AlgalonPhase const phase = ReadPhase(boss, *state);
    state->phase = phase;
    state->engaged = phase == AlgalonPhase::Intro || phase == AlgalonPhase::One || phase == AlgalonPhase::Two;
    HoldPetSplash(group, *state, phase == AlgalonPhase::One);
    if (!state->engaged)
        return;

    ReleaseMelee(boss, *state, now);

    ObjectGuid const holder = GuidOf(BossHolder(boss));
    if (!state->firstHoldMs && state->introEndMs && state->swapPair.count(holder))
    {
        state->firstHoldMs = now;
        if (getMSTimeDiff(state->introEndMs, now) <= ULDUAR_ALGALON_PULL_HOLD_MS)
            state->firstHolder = holder;
    }

    while (state->nextSmashImpactMs &&
           MsUntil(state->nextSmashImpactMs, now) + ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS < 0)
        state->nextSmashImpactMs += ULDUAR_ALGALON_COSMIC_SMASH_INTERVAL_MS;

    Spell* const bang = CurrentBigBang(boss);
    bool const casting = bang != nullptr;
    if (casting && !state->bigBangCasting)
    {
        ++state->bigBangCount;
        state->nextBigBangMs = now + ULDUAR_ALGALON_BIG_BANG_INTERVAL_MS;
        state->shelterAssignments.clear();
        state->ownHoles.clear();
        uint32 const hit = now + static_cast<uint32>(std::max(0, bang->GetCastTimeRemaining()));
        state->underFromMs = hit - ULDUAR_ALGALON_UNDER_LEAD_MS;
        state->underToMs = hit + ULDUAR_ALGALON_UNDER_TAIL_MS;
        state->bigBangHitMs = hit;
        state->nitroRunners.clear();
        for (Player* member : Bots(group))
            if (NitroBoostsReady(member))
                state->nitroRunners.insert(member->GetGUID());

        ElectBigBangSoakers(bot, boss, *state);
        CallBigBang(group, boss, *state, true);
        state->humanSoakCalled = false;
    }
    else if (casting)
    {
        KeepBigBangSoaker(group, *state);
        CallBigBang(group, boss, *state, false);
        CallHumanSoak(group, boss, *state);
    }
    else if (state->bigBangCasting)
    {
        state->lastBigBangEndMs = now;
        state->lastSoaker = state->bigBangSoaker;
        state->bigBangSoaker = ObjectGuid::Empty;
        state->bigBangBackup = ObjectGuid::Empty;
    }

    state->bigBangCasting = casting;
    CountHidersOut(group, *state);
    AssignOwnHoles(group, *state);
    BreakHidersCasts(group, *state);

    if (!casting)
    {
        int32 const castBy = state->nextBigBangMs
                                 ? MsUntil(state->nextBigBangMs, now) + ULDUAR_ALGALON_BIG_BANG_CAST_MS -
                                       ULDUAR_ALGALON_SOAK_DISPERSION_MS
                                 : std::numeric_limits<int32>::max();
        state->disperser = GuidOf(ElectDisperser(group, castBy, nullptr));
    }

    for (auto const& [marker, seenMs] : state->markerSeenMs)
    {
        uint32 const impact = seenMs + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS;
        if (MsUntil(impact, now) <= 0 && (!state->lastSmashImpactMs || MsUntil(impact, state->lastSmashImpactMs) > 0))
            state->lastSmashImpactMs = impact;
    }

    for (Player* member : Bots(group))
        if (member->HasAura(SPELL_ALGALON_DIVINE_SACRIFICE, member->GetGUID()))
            member->RemoveOwnedAura(SPELL_ALGALON_DIVINE_SACRIFICE);

    TrackRevived(group, *state);
    BreakSpentIceBlocks(group, *state);
    BreakPersonalCasts(group, *state);

    state->urgent = phase == AlgalonPhase::One && state->holes.empty() &&
                    (casting || BigBangDueWithin(*state, ULDUAR_ALGALON_SHELTER_WINDOW_SECONDS, now));

    Player* handler = ElectHandler(bot, *state, tanks);
    state->handler = GuidOf(handler);
    ReleaseKiteHoles(*state, handler, now);

    state->fireTotemShaman = GuidOf(ElectFireTotemShaman(group, state->fireTotemShaman));
    state->lightJudge = GuidOf(ElectLightJudge(group, boss, state->lightJudge));
    TrackBerserk(group, boss, *state, now);

    if (phase != AlgalonPhase::Intro)
    {
        TrackUnreachable(group, boss, *state, now);
        CallHumanTank(bot, boss, *state, now);
        CallHumanTankCut(bot, boss, *state, now);
    }

    if (phase != AlgalonPhase::One)
    {
        state->focusStar = ObjectGuid::Empty;
        DropFinish(*state);
        ShareFinish(*state, nullptr);
        state->pairStar = ObjectGuid::Empty;
        state->healerFirst = ObjectGuid::Empty;
        state->shadowAuraPaladin = ObjectGuid::Empty;
        return;
    }

    state->shadowAuraPaladin = GuidOf(ElectShadowAuraPaladin(group, state->shadowAuraPaladin));

    AlgalonScanUnit const* focus = FindScanned(state->stars, state->focusStar);
    if (focus && focus->lossMeasured && focus->lossPctPerSec >= ULDUAR_ALGALON_STAR_KILL_MEASURED_PCT_PER_SEC)
    {
        state->teamKillPctPerSec = std::min(focus->lossPctPerSec, ULDUAR_ALGALON_STAR_KILL_PEAK_PCT_PER_SEC);
        state->teamKillTeam = static_cast<uint32>(state->starTeam.size());
    }

    ElectStarTeam(bot, *state);
    PlanUnderStars(*state, now);

    AlgalonScanUnit const* star = nullptr;
    StarPick pick = PickStar(bot, boss, *state, now, star);
    AlgalonScanUnit const* finish = nullptr;
    if (!star && !state->bigBangCasting)
    {
        if (AlgalonScanUnit const* bulk = UnderBulkStar(group, *state, now))
        {
            star = bulk;
            pick = StarPick::Under;
        }

        finish = FindScanned(state->stars, state->finishLatch);
        ElectFinishHelp(group, *state, !star, now);
    }
    else if (star && !state->bigBangCasting)
        finish = FinishThroughPacedKill(group, *state, *star, now);

    ObjectGuid const previous = state->focusStar;
    ObjectGuid const next = GuidOf(star);
    for (auto left = state->starLeft.begin(); left != state->starLeft.end();)
        left = getMSTimeDiff(left->second.first, now) > ULDUAR_ALGALON_STAR_LOG_MS ? state->starLeft.erase(left)
                                                                                    : std::next(left);

    if (next != previous)
    {
        state->focusByDeadline = false;
        state->focusByPair = false;
        state->focusByLeftover = false;
        state->focusSinceMs = now;
        CommitBulkSpeed(*state, now);
        if (AlgalonScanUnit const* left = FindScanned(state->stars, previous))
            state->starLeft[previous] = {now, left->healthPct};

        state->starLeft.erase(next);
    }

    auto const by = [&](StarPick why) { return star && pick == why; };
    state->focusByDeadline = state->focusByDeadline || by(StarPick::Deadline);
    state->focusByPair = state->focusByPair || by(StarPick::Pair);
    state->focusByLeftover = state->focusByLeftover || by(StarPick::Leftover);
    state->focusStar = next;
    ShareFinish(*state, finish);
    state->healerFirst = GuidOf(HealerFirstStar(*state, group, now));
    StopCastsAtLine(bot, group, *state, pick);

    if (by(StarPick::Under) && state->bulkFrom.IsEmpty() &&
        getMSTimeDiff(state->focusSinceMs, now) >= static_cast<uint32>(ULDUAR_ALGALON_UNDER_SWITCH_MS))
    {
        state->bulkFrom = star->guid;
        state->bulkFromMs = now;
        state->bulkFromPct = star->healthPct;
        state->bulkFromTeam = static_cast<uint32>(state->starTeam.size());
        state->bulkFromCycle = state->bigBangCount;
    }
}

void AlgalonResetEncounterState(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (AlgalonEncounterState* state = algalonEncounterStates.Find(bot->GetInstanceId()))
        HoldPetSplash(bot->GetGroup(), *state, false);

    algalonEncounterStates.Reset(bot->GetInstanceId());
}
}
