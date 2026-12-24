/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceFocus.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsTargets.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "ThreatManager.h"
#include "Timer.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 HEALTH_SAMPLE_MS = 250;
constexpr uint32 HEALTH_LOG_MS = 2500;
constexpr uint32 FOCUS_WINDOW_MS = 2000;
constexpr uint32 FOCUS_LOOKAHEAD_MS = 4000;
constexpr uint32 FOCUS_MIN_CHAMPIONS = 2;

constexpr uint32 REPICK_SHIFT_ENTRIES = 2;
constexpr float REPICK_SHIFT_PCT = 0.01f;
constexpr float REPICK_SHIFT_MIN = 100000.0f;
constexpr uint32 REPICK_MIN_MS = 8750;
constexpr uint32 REPICK_MAX_MS = 9250;
constexpr uint32 REPICK_LEAD_MS = 1000;
constexpr uint32 REPICK_LATE_MS = 250;
constexpr float SWITCH_MELEE = 1.1f;
constexpr float SWITCH_RANGED = 1.3f;
constexpr float PICK_MARGIN = 1.1f;
constexpr float SCORE_MELEE_FREE = 5.0f;
constexpr float SCORE_RANGED_FREE = 35.0f;
constexpr float SCORE_MELEE_FACTOR = 15.0f;
constexpr float SCORE_RANGED_FACTOR = 25.0f;
constexpr uint32 SCORE_HEALTH_CAP = 40000;
constexpr float SCORE_HEALTH_CAPPED = 2.0f;
constexpr float SCORE_HEALTH_BASE = 60000.0f;
constexpr float SCORE_HEALTH_SCALE = 10000.0f;
constexpr uint32 SCORE_ARMOR_SAMPLE = 10000;

bool IsPhysicalChampion(uint32 entry) { return IsFactionChampionMelee(entry) || IsHunter(entry); }

float ChampionScore(Creature* champion, Player* player, bool melee)
{
    float const free = melee ? SCORE_MELEE_FREE : SCORE_RANGED_FREE;
    float const factor = melee ? SCORE_MELEE_FACTOR : SCORE_RANGED_FACTOR;
    float const dist = std::max(champion->GetDistance2d(player) - free, 0.0f);
    uint32 const health = player->GetHealth();
    float const healthMod = health > SCORE_HEALTH_CAP
                                ? SCORE_HEALTH_CAPPED
                                : (SCORE_HEALTH_BASE - static_cast<float>(health)) / SCORE_HEALTH_SCALE;
    float const armorMod =
        melee ? static_cast<float>(Unit::CalcArmorReducedDamage(champion, player, SCORE_ARMOR_SAMPLE, nullptr)) /
                    static_cast<float>(SCORE_ARMOR_SAMPLE)
              : 1.0f;
    return factor / (factor + dist) * healthMod * armorMod;
}

float const* FindThreat(ThreatSnapshot const& snapshot, ObjectGuid const& guid)
{
    auto const found = std::lower_bound(snapshot.begin(), snapshot.end(), guid,
                                        [](auto const& entry, ObjectGuid const& key) { return entry.first < key; });
    return found != snapshot.end() && found->first == guid ? &found->second : nullptr;
}

void SetThreat(ThreatSnapshot& snapshot, ObjectGuid const& guid, float threat)
{
    auto const found = std::lower_bound(snapshot.begin(), snapshot.end(), guid,
                                        [](auto const& entry, ObjectGuid const& key) { return entry.first < key; });
    if (found != snapshot.end() && found->first == guid)
    {
        found->second = threat;
        return;
    }

    snapshot.insert(found, {guid, threat});
}

bool InLeadWindow(RepickClock const& clock, uint32 now)
{
    if (!clock.seen)
        return false;

    uint32 const since = getMSTimeDiff(clock.repickMs, now);
    return since + REPICK_LEAD_MS >= REPICK_MIN_MS && since <= REPICK_MAX_MS + REPICK_LATE_MS;
}

Player* PredictPick(Creature* champion, bool melee)
{
    Player* best = nullptr;
    float bestScore = 0.0f;
    float secondScore = 0.0f;
    float currentScore = 0.0f;
    Unit* const current = champion->GetVictim();
    for (ThreatReference const* ref : champion->GetThreatMgr().GetUnsortedThreatList())
    {
        Unit* victim = ref->GetVictim();
        Player* player = victim ? victim->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || ref->GetThreat() <= 0.0f || !ref->IsOnline() ||
            player->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL))
            continue;

        float const score = ChampionScore(champion, player, melee);
        if (player == current)
            currentScore = score;

        if (score > bestScore)
        {
            secondScore = bestScore;
            bestScore = score;
            best = player;
        }
        else if (score > secondScore)
            secondScore = score;
    }

    if (!best)
        return nullptr;

    if (currentScore > 0.0f && best != current)
    {
        float const needed = champion->IsWithinMeleeRange(best) ? SWITCH_MELEE : SWITCH_RANGED;
        if (bestScore <= currentScore * needed)
            return current->ToPlayer();
    }

    return bestScore >= secondScore * PICK_MARGIN ? best : nullptr;
}

uint32 CountFor(std::unordered_map<ObjectGuid, uint32> const& counts, ObjectGuid guid)
{
    auto const found = counts.find(guid);
    return found != counts.end() ? found->second : 0;
}
}

void UpdateFocusClock(FactionChampionsDefenceState& state, std::vector<Unit*> const& champions, uint32 now)
{
    state.predicted.clear();
    state.predictedPhysical.clear();
    for (Unit* unit : champions)
    {
        Creature* champion = unit->ToCreature();
        if (!champion)
            continue;

        RepickClock& clock = state.clocks[champion->GetGUID()];
        ThreatSnapshot& threat = state.threatScratch;
        threat.clear();
        uint32 moved = 0;
        for (ThreatReference const* ref : champion->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* victim = ref->GetVictim();
            if (!victim || !victim->IsPlayer())
                continue;

            float const value = ref->GetThreat();
            SetThreat(threat, victim->GetGUID(), value);
            float const* was = FindThreat(clock.threat, victim->GetGUID());
            if (was && std::fabs(value - *was) > std::max(*was * REPICK_SHIFT_PCT, REPICK_SHIFT_MIN))
                ++moved;
        }

        clock.threat.swap(threat);
        if (moved >= REPICK_SHIFT_ENTRIES)
        {
            clock.repickMs = now;
            clock.seen = true;
        }

        if (!InLeadWindow(clock, now) || champion->HasUnitState(UNIT_STATE_LOST_CONTROL))
            continue;

        if (Player* pick = PredictPick(champion, IsFactionChampionMelee(champion->GetEntry())))
        {
            ++state.predicted[pick->GetGUID()];
            if (IsPhysicalChampion(champion->GetEntry()))
                ++state.predictedPhysical[pick->GetGUID()];
        }
    }

    ObjectGuid next;
    uint32 most = 0;
    for (auto const& entry : state.predicted)
        if (entry.second > most || (entry.second == most && entry.first < next))
        {
            next = entry.first;
            most = entry.second;
        }

    state.nextFocus = most >= FOCUS_PREEMPT_CHAMPIONS ? next : ObjectGuid::Empty;
}

void UpdateHealthLog(FactionChampionsDefenceState& state, std::vector<Member> const& members, uint32 now)
{
    if (getMSTimeDiff(state.healthSampleMs, now) < HEALTH_SAMPLE_MS)
        return;

    state.healthSampleMs = now;
    std::unordered_map<ObjectGuid, std::vector<HealthSample>> kept;
    for (Member const& member : members)
    {
        std::vector<HealthSample>& log = kept[member.player->GetGUID()];
        auto const held = state.healthLog.find(member.player->GetGUID());
        if (held != state.healthLog.end())
            for (HealthSample const& sample : held->second)
                if (getMSTimeDiff(sample.ms, now) <= HEALTH_LOG_MS)
                    log.push_back(sample);

        log.push_back({now, member.player->GetHealth()});
    }

    state.healthLog = std::move(kept);
}

bool FactionChampionsPersonalHit(PlayerbotAI* botAI, RaidPredictedHit& hit)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return false;

    Player* bot = botAI->GetBot();
    uint32 on = 0;
    bool physical = false;
    for (Unit* champion : FactionChampionsInCombat(botAI))
    {
        if (champion->GetVictim() != bot)
            continue;

        ++on;
        physical = physical || IsPhysicalChampion(champion->GetEntry());
    }

    uint32 const predicted = CountFor(state->predicted, bot->GetGUID());
    if (predicted > on)
    {
        on = predicted;
        physical = physical || CountFor(state->predictedPhysical, bot->GetGUID()) > 0;
    }

    hit.focus = on >= FOCUS_PREEMPT_CHAMPIONS;
    if (on < FOCUS_MIN_CHAMPIONS)
        return false;

    uint32 const now = getMSTime();
    uint32 const health = bot->GetHealth();
    float const floor = bot->GetMaxHealth() * RAID_DEFENSIVE_FLOOR_PCT / 100.0f;
    float projected = 0.0f;
    auto const log = state->healthLog.find(bot->GetGUID());
    if (log != state->healthLog.end())
    {
        auto const from = std::find_if(log->second.begin(), log->second.end(), [now](HealthSample const& sample)
                                       { return getMSTimeDiff(sample.ms, now) <= FOCUS_WINDOW_MS; });
        uint32 const elapsed = from != log->second.end() ? getMSTimeDiff(from->ms, now) : 0;
        if (elapsed >= HEALTH_SAMPLE_MS && from->health > health)
            projected = static_cast<float>(from->health - health) * FOCUS_LOOKAHEAD_MS / static_cast<float>(elapsed);
    }

    if (on >= FOCUS_PREEMPT_CHAMPIONS && !IsTankMember(bot))
        projected = std::max({projected, static_cast<float>(health) - floor + 1.0f, 1.0f});

    if (projected <= 0.0f || static_cast<float>(health) - projected >= floor)
        return false;

    hit.startMs = now;
    hit.durationMs = FOCUS_LOOKAHEAD_MS;
    hit.damage = static_cast<uint32>(projected);
    hit.school = physical ? SPELL_SCHOOL_MASK_NORMAL : SPELL_SCHOOL_MASK_MAGIC;
    hit.measured = true;
    return true;
}

ObjectGuid FactionChampionsNextFocus(PlayerbotAI* botAI)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    return state ? state->nextFocus : ObjectGuid::Empty;
}
}
