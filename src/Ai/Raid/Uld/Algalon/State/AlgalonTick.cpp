/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonState.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#include <vector>

#include "AlgalonBerserk.h"
#include "AlgalonBigBang.h"
#include "AlgalonBuffs.h"
#include "AlgalonDefensives.h"
#include "AlgalonExplosions.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonPositions.h"
#include "AlgalonScan.h"
#include "AlgalonStars.h"
#include "AlgalonStateWrite.h"
#include "AlgalonTanks.h"
#include "AlgalonUnder.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
void AlgalonTickEncounterState(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return;

    uint32 const instanceId = bot->GetInstanceId();
    AlgalonEncounterState* state = &algalonEncounterStates.For(instanceId);
    uint32 const now = getMSTime();
    if (state->lastTickMs && getMSTimeDiff(state->lastTickMs, now) < ULDUAR_ALGALON_STATE_TICK_MS)
        return;

    state->lastTickMs = now;

    Creature* boss = FindAlgalon(bot);
    if (!boss)
        return;

    state->boss = boss->GetGUID();
    if (boss->IsInCombat())
        state->engagedSeen = true;

    Group* group = bot->GetGroup();
    if (!group)
        return;

    std::vector<Player*> const tanks = OrderedTanks(bot);
    EnsureSwapPair(bot, boss, *state, tanks);
    EnsureTankHealers(bot, boss, *state);

    if (!state->introEndMs && boss->IsInCombat() && !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
    {
        state->introEndMs = now;
        state->nextBigBangMs = now + ULDUAR_ALGALON_FIRST_BIG_BANG_MS;
        state->nextSmashImpactMs = now + ULDUAR_ALGALON_FIRST_SMASH_IMPACT_MS;
    }

    EnsureAlgalonSlotAssignments(bot, *state);

    if (boss->IsInCombat())
        ScanRoom(boss, *state, now);

    AlgalonPhase const phase = ReadPhase(boss, *state);
    state->phase = phase;
    state->engaged = phase == AlgalonPhase::Intro || phase == AlgalonPhase::One || phase == AlgalonPhase::Two;
    HoldPetSplash(group, *state, phase == AlgalonPhase::One);
    if (!state->engaged)
        return;

    ReleaseMelee(boss, *state, now);

    if (!state->firstHoldMs && state->introEndMs)
    {
        Player* holder = BossHolder(boss);
        if (holder && state->swapPair.count(holder->GetGUID()))
        {
            state->firstHoldMs = now;
            if (getMSTimeDiff(state->introEndMs, now) <= ULDUAR_ALGALON_PULL_HOLD_MS)
                state->firstHolder = holder->GetGUID();
        }
    }

    while (state->nextSmashImpactMs && MsUntil(state->nextSmashImpactMs, now) +
                                               static_cast<int32>(ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS) < 0)
        state->nextSmashImpactMs += ULDUAR_ALGALON_COSMIC_SMASH_INTERVAL_MS;

    bool const casting = CurrentBigBang(boss) != nullptr;
    if (casting && !state->bigBangCasting)
    {
        ++state->bigBangCount;
        state->nextBigBangMs = now + ULDUAR_ALGALON_BIG_BANG_INTERVAL_MS;
        state->shelterAssignments.clear();
        state->ownHoles.clear();
        if (Spell* bang = CurrentBigBang(boss))
        {
            uint32 const hit = now + static_cast<uint32>(std::max(0, bang->GetCastTimeRemaining()));
            state->underFromMs = hit - ULDUAR_ALGALON_UNDER_LEAD_MS;
            state->underToMs = hit + ULDUAR_ALGALON_UNDER_TAIL_MS;
            state->bigBangHitMs = hit;
        }

        state->nitroRunners.clear();
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (IsBot(member) && NitroBoostsReady(member))
                state->nitroRunners.insert(member->GetGUID());
        }
        ElectBigBangSoakers(bot, boss, *state);
        CallBigBang(group, boss, *state, true);
        state->humanSoakCalled = false;
    }
    else if (casting)
    {
        KeepBigBangSoaker(bot, *state);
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
        int32 const castBy = state->nextBigBangMs ? MsUntil(state->nextBigBangMs, now) +
                                                        static_cast<int32>(ULDUAR_ALGALON_BIG_BANG_CAST_MS) -
                                                        ULDUAR_ALGALON_SOAK_DISPERSION_MS
                                                  : std::numeric_limits<int32>::max();
        Player* disperser = ElectDisperser(group, castBy, nullptr);
        state->disperser = disperser ? disperser->GetGUID() : ObjectGuid::Empty;
    }

    for (auto const& [marker, seenMs] : state->markerSeenMs)
    {
        uint32 const impact = seenMs + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS;
        if (MsUntil(impact, now) <= 0 && (!state->lastSmashImpactMs || MsUntil(impact, state->lastSmashImpactMs) > 0))
            state->lastSmashImpactMs = impact;
    }

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (IsBot(member) && member->HasAura(SPELL_ALGALON_DIVINE_SACRIFICE, member->GetGUID()))
            member->RemoveOwnedAura(SPELL_ALGALON_DIVINE_SACRIFICE);
    }

    BreakSpentIceBlocks(group, *state);
    BreakPersonalCasts(group, *state);

    state->urgent = phase == AlgalonPhase::One && state->holes.empty() &&
                    (casting || BigBangDueWithin(*state, ULDUAR_ALGALON_SHELTER_WINDOW_SECONDS, now));

    Player* handler = ElectHandler(bot, *state, tanks);
    state->handler = handler ? handler->GetGUID() : ObjectGuid::Empty;
    ReleaseKiteHoles(*state, handler, now);

    Player* fireTotem = ElectFireTotemShaman(group, state->fireTotemShaman);
    state->fireTotemShaman = fireTotem ? fireTotem->GetGUID() : ObjectGuid::Empty;

    Player* lightJudge = ElectLightJudge(group, boss, state->lightJudge);
    state->lightJudge = lightJudge ? lightJudge->GetGUID() : ObjectGuid::Empty;

    TrackBerserk(group, boss, *state, now);

    if (phase != AlgalonPhase::Intro)
    {
        TrackUnreachable(group, boss, *state, now);
        CallHumanTank(group, botAI, boss, *state, now);
        CallHumanTankCut(group, botAI, boss, *state, now);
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

    Player* auraPaladin = ElectShadowAuraPaladin(group, state->shadowAuraPaladin);
    state->shadowAuraPaladin = auraPaladin ? auraPaladin->GetGUID() : ObjectGuid::Empty;

    if (AlgalonScanUnit const* focus = FindScanned(state->stars, state->focusStar))
        if (focus->lossMeasured && focus->lossPctPerSec >= ULDUAR_ALGALON_STAR_KILL_MEASURED_PCT_PER_SEC)
        {
            state->teamKillPctPerSec = std::min(focus->lossPctPerSec, ULDUAR_ALGALON_STAR_KILL_PEAK_PCT_PER_SEC);
            state->teamKillTeam = static_cast<uint32>(state->starTeam.size());
        }

    ElectStarTeam(bot, *state);
    PlanUnderStars(*state, now);

    AlgalonScanUnit const* star = nullptr;
    char const* window = StarWindow(bot, boss, *state, now, star);
    AlgalonScanUnit const* finish = nullptr;
    if (!star && !state->bigBangCasting)
    {
        if (AlgalonScanUnit const* bulk = UnderBulkStar(group, *state, now))
        {
            star = bulk;
            window = "under";
        }

        finish = FindScanned(state->stars, state->finishLatch);
        ElectFinishHelp(group, *state, !star, now);
    }
    ObjectGuid const previous = state->focusStar;
    ObjectGuid const next = star ? star->guid : ObjectGuid::Empty;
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

    if (star && !std::strcmp(window, "deadline"))
        state->focusByDeadline = true;
    else if (star && !std::strcmp(window, "pair"))
        state->focusByPair = true;
    else if (star && !std::strcmp(window, "leftover"))
        state->focusByLeftover = true;

    state->focusStar = next;
    ShareFinish(*state, finish);
    AlgalonScanUnit const* healerFirst = HealerFirstStar(*state, group, now);
    state->healerFirst = healerFirst ? healerFirst->guid : ObjectGuid::Empty;
    StopCastsAtLine(bot, group, *state, window);

    if (star && !std::strcmp(window, "under") && state->bulkFrom.IsEmpty() &&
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
    uint32 const instanceId = bot->GetInstanceId();
    if (AlgalonEncounterState* state = algalonEncounterStates.Find(instanceId))
        HoldPetSplash(bot->GetGroup(), *state, false);

    algalonEncounterStates.Reset(instanceId);
}
}
