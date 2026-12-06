/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsTargets.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsIce.h"
#include "Map.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCEncounterGate.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr KillOrderRow DANGER_ORDER[] = {
    {ToCFactionChampions::NPC_ALLIANCE_ROGUE, ToCFactionChampions::NPC_HORDE_ROGUE},
    {ToCFactionChampions::NPC_ALLIANCE_DEATH_KNIGHT, ToCFactionChampions::NPC_HORDE_DEATH_KNIGHT},
    {ToCFactionChampions::NPC_ALLIANCE_PALADIN_RETRIBUTION, ToCFactionChampions::NPC_HORDE_PALADIN_RETRIBUTION},
    {ToCFactionChampions::NPC_ALLIANCE_WARRIOR, ToCFactionChampions::NPC_HORDE_WARRIOR},
};

constexpr float PACK_RADIUS = 20.0f;
constexpr float PACK_SEED_RADIUS = 15.0f;
constexpr float PULLED_FROM_PACK = 20.0f;
constexpr float PULLED_CLEAR = 12.0f;
constexpr float PULLED_SWITCH_MIN_PCT = 30.0f;
constexpr float GRIP_JUMP_YD = 10.0f;
constexpr uint32 GRIP_JUMP_MS = 1000;
constexpr uint32 TRACK_STEP_MS = 200;
constexpr float ESCAPE_DIST = 20.0f;

size_t DangerRank(uint32 entry)
{
    for (size_t rank = 0; rank < std::size(DANGER_ORDER); ++rank)
        if (entry == static_cast<uint32>(DANGER_ORDER[rank].alliance) ||
            entry == static_cast<uint32>(DANGER_ORDER[rank].horde))
            return rank;

    return std::size(DANGER_ORDER);
}

std::vector<uint32> const& ChampionEntries()
{
    static std::vector<uint32> const entries = []
    {
        std::vector<uint32> list;
        for (KillOrderRow const& row : KILL_ORDER)
        {
            list.push_back(static_cast<uint32>(row.alliance));
            list.push_back(static_cast<uint32>(row.horde));
        }

        return list;
    }();

    return entries;
}

bool CastsFear(uint32 entry)
{
    switch (static_cast<ToCFactionChampions>(entry))
    {
        case ToCFactionChampions::NPC_ALLIANCE_WARLOCK:
        case ToCFactionChampions::NPC_HORDE_WARLOCK:
        case ToCFactionChampions::NPC_ALLIANCE_PRIEST_DISCIPLINE:
        case ToCFactionChampions::NPC_HORDE_PRIEST_DISCIPLINE:
        case ToCFactionChampions::NPC_ALLIANCE_PRIEST_SHADOW:
        case ToCFactionChampions::NPC_HORDE_PRIEST_SHADOW:
        case ToCFactionChampions::NPC_ALLIANCE_WARRIOR:
        case ToCFactionChampions::NPC_HORDE_WARRIOR:
            return true;
        default:
            return false;
    }
}

bool PackMean(FactionChampionsState const& state, ObjectGuid killTarget, float aroundX, float aroundY, float& x,
              float& y)
{
    float sumX = 0.0f;
    float sumY = 0.0f;
    uint32 count = 0;
    for (Champion const& champion : state.champions)
    {
        if (!champion.inCombat || champion.guid == killTarget ||
            Dist2d(aroundX, aroundY, champion.x, champion.y) > PACK_RADIUS)
            continue;

        sumX += champion.x;
        sumY += champion.y;
        ++count;
    }

    if (!count)
        return false;

    x = sumX / count;
    y = sumY / count;
    return true;
}

void TrackHealer(FactionChampionsState& state, Champion const& champion, uint32 now)
{
    std::vector<TrackPoint>& track = state.tracks[champion.guid];
    track.erase(std::remove_if(track.begin(), track.end(),
                               [now](TrackPoint const& point) { return getMSTimeDiff(point.ms, now) > GRIP_JUMP_MS; }),
                track.end());

    if (std::any_of(track.begin(), track.end(), [&champion](TrackPoint const& point)
                    { return Dist2d(point.x, point.y, champion.x, champion.y) >= GRIP_JUMP_YD; }))
        state.gripped.insert(champion.guid);

    if (track.empty() || getMSTimeDiff(track.back().ms, now) >= TRACK_STEP_MS)
        track.push_back({now, champion.x, champion.y});
}

Champion const* FindCandidate(FactionChampionsState const& state, ObjectGuid guid)
{
    if (guid.IsEmpty())
        return nullptr;

    for (Champion const& champion : state.champions)
        if (champion.guid == guid)
            return champion.inCombat ? &champion : nullptr;

    return nullptr;
}

Champion const* BestPulled(FactionChampionsState const& state, ObjectGuid exclude)
{
    Champion const* best = nullptr;
    for (Champion const& champion : state.champions)
        if (champion.inCombat && champion.touchable && champion.pulled && champion.guid != exclude &&
            (!best || champion.packDist > best->packDist))
            best = &champion;

    return best;
}

Champion const* BestCandidate(FactionChampionsState const& state, bool touchable, ObjectGuid exclude)
{
    for (Champion const& champion : state.champions)
        if (champion.inCombat && champion.touchable == touchable && champion.guid != exclude)
            return &champion;

    return nullptr;
}

Champion const* LiveChampion(PlayerbotAI* botAI, Unit* unit)
{
    if (!unit || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live ? FindCandidate(*state, unit->GetGUID()) : nullptr;
}
}

void ScanChampions(FactionChampionsState& state, Player* bot)
{
    static ToCEntrySet const championSet(ChampionEntries());
    std::vector<Creature*> creatures;
    GetCreatureListWithEntriesInGrid(bot, creatures, championSet, CHAMPION_SEARCH_RADIUS);

    state.champions.clear();
    for (Creature* creature : creatures)
    {
        if (!creature || !creature->IsAlive())
            continue;

        Champion champion;
        champion.guid = creature->GetGUID();
        champion.entry = creature->GetEntry();
        champion.rank = KillRank(champion.entry);
        champion.inCombat = creature->IsInCombat();
        champion.touchable = !(creature->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL) &&
                               creature->IsImmunedToDamage(SPELL_SCHOOL_MASK_MAGIC));
        champion.healthPct = creature->GetHealthPct();
        champion.ccAura = PlayerCcAura(creature);
        champion.disarmed = creature->HasAuraType(SPELL_AURA_MOD_DISARM);
        champion.x = creature->GetPositionX();
        champion.y = creature->GetPositionY();
        champion.healer = IsFactionChampionHealer(champion.entry);
        champion.iced = std::any_of(state.ice.begin(), state.ice.end(),
                                    [creature](auto const& duty)
                                    {
                                        return duty.second == creature->GetGUID() &&
                                               creature->HasAura(SPELL_CHAINS_OF_ICE, duty.first);
                                    });
        Unit* victim = creature->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        champion.covered = champion.iced || (victimPlayer && PlayerbotAI::IsTank(victimPlayer));
        champion.escapee = creature->GetExactDist2d(&state.packCentre) > ESCAPE_DIST && !champion.covered;
        state.champions.push_back(champion);
    }

    std::sort(state.champions.begin(), state.champions.end(),
              [](Champion const& a, Champion const& b)
              { return a.rank != b.rank ? a.rank < b.rank : a.guid < b.guid; });
}

void UpdatePack(FactionChampionsState& state, uint32 now)
{
    ObjectGuid const killTarget = state.killTarget;
    float x = 0.0f;
    float y = 0.0f;
    bool found = PackMean(state, killTarget, state.packCentre.GetPositionX(), state.packCentre.GetPositionY(), x, y);
    if (!found)
    {
        Champion const* densest = nullptr;
        uint32 most = 0;
        for (Champion const& champion : state.champions)
        {
            if (!champion.inCombat || champion.guid == killTarget)
                continue;

            uint32 const packed = static_cast<uint32>(std::count_if(
                state.champions.begin(), state.champions.end(), [&champion](Champion const& other)
                { return other.inCombat && Dist2d(other.x, other.y, champion.x, champion.y) <= PACK_SEED_RADIUS; }));
            if (!densest || packed > most)
            {
                densest = &champion;
                most = packed;
            }
        }

        found = densest && PackMean(state, killTarget, densest->x, densest->y, x, y);
    }

    if (found)
        state.packCentre.Relocate(x, y, state.packAnchor.GetPositionZ());

    for (Champion& champion : state.champions)
    {
        champion.packDist = state.packCentre.GetExactDist2d(champion.x, champion.y);
        champion.pulled = false;
        if (!champion.healer)
            continue;

        TrackHealer(state, champion, now);
        if (champion.packDist < PULLED_FROM_PACK)
            state.gripped.erase(champion.guid);

        if (!champion.inCombat || champion.packDist < PULLED_FROM_PACK || !state.gripped.count(champion.guid))
            continue;

        champion.pulled = std::none_of(state.champions.begin(), state.champions.end(),
                                       [&champion](Champion const& other)
                                       {
                                           return other.guid != champion.guid &&
                                                  Dist2d(other.x, other.y, champion.x, champion.y) < PULLED_CLEAR;
                                       });
    }
}

Champion const* BlobHealer(FactionChampionsState const& state)
{
    Champion const* kill = FindCandidate(state, state.killTarget);
    if (!kill)
        return nullptr;

    Champion const* best = nullptr;
    float bestDist = 0.0f;
    for (Champion const& champion : state.champions)
    {
        if (!champion.healer || !champion.inCombat || champion.pulled || champion.guid == kill->guid ||
            champion.guid == state.suspended)
            continue;

        float const dist = std::hypot(champion.x - kill->x, champion.y - kill->y);
        if (!best || dist < bestDist)
        {
            best = &champion;
            bestDist = dist;
        }
    }

    return best;
}

void UpdateDanger(FactionChampionsState& state)
{
    ObjectGuid const kill = state.killTarget;
    Champion const* best = nullptr;
    auto const held = [](Champion const& champion) { return champion.ccAura || champion.disarmed; };
    for (Champion const& champion : state.champions)
    {
        if (!champion.inCombat || champion.pulled || champion.iced || champion.guid == kill ||
            champion.guid == state.suspended || DangerRank(champion.entry) == std::size(DANGER_ORDER))
            continue;

        if (!best || std::make_pair(held(champion), DangerRank(champion.entry)) <
                         std::make_pair(held(*best), DangerRank(best->entry)))
            best = &champion;
    }

    state.danger = best ? best->guid : ObjectGuid::Empty;
}

void UpdateKillLatch(FactionChampionsState& state)
{
    ObjectGuid const latched = state.killTarget;
    Champion const* current = FindCandidate(state, latched);
    Champion const* suspended = FindCandidate(state, state.suspended);
    if (!suspended)
        state.suspended.Clear();

    Champion const* skulled = FindCandidate(state, state.skulled);
    if (skulled && skulled->touchable)
    {
        if (skulled->guid != latched)
        {
            if (skulled->guid == state.suspended)
                state.suspended.Clear();

            state.killTarget = skulled->guid;
        }

        return;
    }

    ObjectGuid next = latched;
    if (current && current->touchable)
    {
        Champion const* best = BestCandidate(state, true, ObjectGuid::Empty);
        bool const healerBack = suspended && suspended->healer && !current->healer;
        if (suspended && suspended->touchable && (healerBack || suspended->healthPct <= current->healthPct))
        {
            next = suspended->guid;
            state.suspended.Clear();
        }
        else if (!current->healer && best && best->healer)
        {
            next = best->guid;
        }
        else if (!current->pulled && state.outOnce != current->guid && current->healthPct > PULLED_SWITCH_MIN_PCT)
        {
            if (Champion const* pulled = BestPulled(state, current->guid))
                next = pulled->guid;
        }
    }
    else if (current)
    {
        Champion const* other = BestPulled(state, current->guid);
        if (!other)
            other = BestCandidate(state, true, current->guid);

        if (other)
        {
            state.suspended = current->guid;
            next = other->guid;
        }
    }
    else
    {
        Champion const* best = BestPulled(state, ObjectGuid::Empty);
        if (!best)
            best = BestCandidate(state, true, ObjectGuid::Empty);
        if (!best)
            best = BestCandidate(state, false, ObjectGuid::Empty);

        next = best ? best->guid : ObjectGuid::Empty;
        if (best)
        {
            if (best->guid == state.suspended)
                state.suspended.Clear();

            if (!best->healer)
                for (Champion const& champion : state.champions)
                    if (champion.healer && champion.inCombat && !champion.touchable)
                    {
                        state.suspended = champion.guid;
                        break;
                    }
        }
    }

    state.killTarget = next;

    if (state.outOnce != next)
        state.outOnce.Clear();

    Champion const* held = FindCandidate(state, next);
    if (held && held->pulled)
        state.outOnce = next;
}

Unit* FactionChampionsKillTarget(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live ? AliveCreature(botAI->GetBot(), state->killTarget) : nullptr;
}

Unit* FactionChampionsSuspendedTarget(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live ? AliveCreature(botAI->GetBot(), state->suspended) : nullptr;
}

Unit* FactionChampionsNextTarget(PlayerbotAI* botAI, std::function<bool(Unit*)> const& accept)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return nullptr;

    ObjectGuid const killTarget = state->killTarget;
    for (Champion const& champion : state->champions)
    {
        if (!champion.inCombat || champion.guid == killTarget || champion.guid == state->suspended)
            continue;

        Creature* creature = AliveCreature(botAI->GetBot(), champion.guid);
        if (creature && !FactionChampionsCcProtected(botAI, creature) && (!accept || accept(creature)))
            return creature;
    }

    return nullptr;
}

std::vector<Unit*> FactionChampionsInCombat(PlayerbotAI* botAI)
{
    std::vector<Unit*> out;
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return out;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return out;

    for (Champion const& champion : state->champions)
        if (champion.inCombat)
            if (Creature* creature = AliveCreature(botAI->GetBot(), champion.guid))
                out.push_back(creature);

    return out;
}

bool FactionChampionsFocusBot(PlayerbotAI* botAI)
{
    return botAI && !PlayerbotAI::IsHeal(botAI->GetBot()) && FactionChampionsIceDutyOf(botAI->GetBot()).IsEmpty();
}

bool FactionChampionsPack(PlayerbotAI* botAI, Position& anchor, Position& centre)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return false;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return false;

    anchor = state->packAnchor;
    centre = state->packCentre;
    return true;
}

bool FactionChampionsKillTargetOut(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return false;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live && !state->outOnce.IsEmpty() && state->outOnce == state->killTarget;
}

bool FactionChampionsIsPulled(PlayerbotAI* botAI, Unit* champion)
{
    Champion const* found = LiveChampion(botAI, champion);
    return found && found->pulled;
}

bool FactionChampionsIced(PlayerbotAI* botAI, Unit* champion)
{
    Champion const* found = LiveChampion(botAI, champion);
    return found && found->iced;
}

bool FactionChampionsIsEscapee(PlayerbotAI* botAI, Unit* champion)
{
    Champion const* found = LiveChampion(botAI, champion);
    return found && found->escapee;
}

bool FactionChampionsFearWindowActive(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return false;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live &&
           std::any_of(state->champions.begin(), state->champions.end(),
                       [](Champion const& champion) { return CastsFear(champion.entry); });
}

Unit* FactionChampionsBlobHealer(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    Champion const* healer = state && state->live ? BlobHealer(*state) : nullptr;
    return healer ? AliveCreature(botAI->GetBot(), healer->guid) : nullptr;
}

Unit* FactionChampionsDangerTarget(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live ? AliveCreature(botAI->GetBot(), state->danger) : nullptr;
}
}
