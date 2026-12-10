/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceWalls.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Creature.h"
#include "FactionChampionsChain.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsIce.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float WALL_MIN_OFF_CENTRE = 34.0f;
constexpr std::array<float, 2> WALL_STAND_DISTS = {27.0f, 22.0f};
constexpr float WALL_HEAL_REACH = 38.0f;
constexpr uint32 WALL_WALK_MAX_MS = 6000;
constexpr float WALL_ARRIVE = 1.5f;
constexpr uint32 WALL_AIRBORNE_MS = 8000;
constexpr uint32 WALL_CHAIN_MS = 4000;

Member const* VictimMember(std::vector<Member> const& members, Unit* champion)
{
    Unit* victim = champion->GetVictim();
    auto const member = victim ? FindMember(members, victim->GetGUID()) : members.end();
    return member != members.end() ? &*member : nullptr;
}

bool WallDk(FactionChampionsDefenceState const& state, Player* player)
{
    if (player->getClass() != CLASS_DEATH_KNIGHT)
        return false;

    PlayerbotAI* playerAI = GET_PLAYERBOT_AI(player);
    return playerAI && player->HasSpell(SPELL_DEATH_GRIP) &&
           InControl(player) && player->GetGUID() != state.grip.dk && !FactionChampionsChainLink(playerAI) &&
           (!FactionChampionsIceDutyOf(player).IsEmpty() || !FactionChampionsIsPackTank(player));
}

bool WallVictim(std::vector<Member> const& members, Player* dk, Unit* champion, Member const* victim)
{
    if (!victim || victim->player == dk)
        return false;

    ObjectGuid const own = FactionChampionsIceDutyOf(dk);
    if (!own.IsEmpty())
        return own == champion->GetGUID() && OwnChainsHold(dk, champion);

    return !IsTankMember(victim->player) &&
           std::none_of(members.begin(), members.end(), [champion](Member const& member)
                        { return FactionChampionsIceDutyOf(member.player) == champion->GetGUID(); });
}

bool WallWalkFits(Player* dk, Unit* champion, Position const& stand)
{
    return FactionChampionsIceDutyOf(dk) != champion->GetGUID() ||
           OwnChainsHold(dk, champion, WalkMs(dk, stand) + GRIP_READY_SLACK_MS);
}

uint32 WallWalkBudget(Player* dk, Unit* champion)
{
    if (FactionChampionsIceDutyOf(dk) != champion->GetGUID())
        return WALL_WALK_MAX_MS;

    Aura const* chains = champion->GetAura(SPELL_CHAINS_OF_ICE, dk->GetGUID());
    if (!chains)
        return 0;

    if (chains->GetDuration() < 0)
        return WALL_WALK_MAX_MS;

    int32 const spare = chains->GetDuration() - ICE_RECAST_LEFT_MS - static_cast<int32>(GRIP_READY_SLACK_MS);
    return static_cast<uint32>(std::clamp<int32>(spare, 0, static_cast<int32>(WALL_WALK_MAX_MS)));
}

bool WallGrippable(FactionChampionsDefenceState const& state, PlayerbotAI* botAI, Unit* champion, Unit* killTarget,
                   uint32 now)
{
    auto const air = state.airborneMs.find(champion->GetGUID());
    return IsFactionChampionMelee(champion->GetEntry()) && champion != killTarget && !MidJump(champion) &&
           (air == state.airborneMs.end() || getMSTimeDiff(air->second, now) >= WALL_AIRBORNE_MS) &&
           !champion->HasAuraType(SPELL_AURA_MOD_ROOT) && !champion->HasUnitState(UNIT_STATE_LOST_CONTROL) &&
           std::find(state.guarded.begin(), state.guarded.end(), champion->GetGUID()) == state.guarded.end() &&
           GripLands(champion) && !FactionChampionsCcProtected(botAI, champion);
}

bool DeriveWallStand(FactionChampionsDefenceState const& state, Player* dk, Unit* champion, Unit* victim,
                     std::vector<Member> const& members, uint32 maxWalkMs, Position& stand)
{
    float const minAway = victim->GetExactDist2d(champion) + GRIP_MIN_GAIN;
    bool found = false;
    float best = 0.0f;
    for (float distance : WALL_STAND_DISTS)
    {
        for (uint32 bearing = 0; bearing < GRIP_BEARINGS; ++bearing)
        {
            float const angle = 2.0f * static_cast<float>(M_PI) * bearing / GRIP_BEARINGS;
            Position const spot(champion->GetPositionX() + distance * std::cos(angle),
                                champion->GetPositionY() + distance * std::sin(angle), champion->GetPositionZ());
            float const offCentre = ARENA_CENTER.GetExactDist2d(spot);
            float const away = victim->GetExactDist2d(&spot);
            if (offCentre > ARENA_FLOOR_RADIUS || offCentre < WALL_MIN_OFF_CENTRE || away < minAway ||
                (found && away <= best) || WalkMs(dk, spot) > maxWalkMs)
                continue;

            bool const healed = std::any_of(members.begin(), members.end(),
                                            [dk, &spot](Member const& member)
                                            {
                                                return member.healer && member.player != dk &&
                                                       member.player->GetExactDist2d(&spot) <= WALL_HEAL_REACH;
                                            });
            bool const clear = std::none_of(state.hazards.begin(), state.hazards.end(),
                                            [&spot](HazardSource const& source)
                                            { return spot.GetExactDist2d(source.pos) < source.clearance; });
            if (!healed || !clear)
                continue;

            stand = spot;
            best = away;
            found = true;
        }
    }

    return found;
}
}

void UpdateWalls(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                 std::vector<Unit*> const& champions, Unit* killTarget, uint32 now)
{
    for (Unit* champion : champions)
        if (IsFactionChampionMelee(champion->GetEntry()) && MidJump(champion))
            state.airborneMs[champion->GetGUID()] = now;

    auto const findChampion = [&champions](ObjectGuid guid) -> Unit*
    {
        auto const found = std::find_if(champions.begin(), champions.end(),
                                        [guid](Unit* champion) { return champion->GetGUID() == guid; });
        return found != champions.end() ? *found : nullptr;
    };

    std::vector<ObjectGuid> released;
    for (auto const& [dkGuid, duty] : state.walls)
    {
        auto const member = FindMember(members, dkGuid);
        Player* dk = member != members.end() ? member->player : nullptr;
        Unit* champion = dk ? findChampion(duty.champion) : nullptr;
        bool keep = champion && champion != killTarget && WallDk(state, dk);
        if (keep && duty.gripped)
            keep = getMSTimeDiff(duty.grippedMs, now) < WALL_CHAIN_MS &&
                   !champion->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) && !SnareImmune(champion);
        else if (keep)
            keep = getMSTimeDiff(duty.sinceMs, now) < GRIP_DUTY_MS && GripReadyInTime(dk, duty.stand, true) &&
                   champion->GetExactDist2d(&duty.stand) <= GRIP_KEEP_RANGE &&
                   WallVictim(members, dk, champion, VictimMember(members, champion)) &&
                   WallWalkFits(dk, champion, duty.stand) && WallGrippable(state, botAI, champion, killTarget, now);

        if (!keep)
            released.push_back(dkGuid);
    }

    for (ObjectGuid const& dk : released)
        state.walls.erase(dk);

    std::vector<Player*> dks;
    for (Member const& member : members)
    {
        Player* player = member.player;
        if (!state.walls.count(player->GetGUID()) && WallDk(state, player) &&
            player->GetSpellHistory()->GetRemainingCooldown(SPELL_DEATH_GRIP) <= GRIP_READY_SLACK_MS + WALL_WALK_MAX_MS)
            dks.push_back(player);
    }

    std::sort(dks.begin(), dks.end(),
              [](Player* a, Player* b)
              {
                  bool const aIce = !FactionChampionsIceDutyOf(a).IsEmpty();
                  if (aIce != !FactionChampionsIceDutyOf(b).IsEmpty())
                      return aIce;

                  return a->GetGUID() < b->GetGUID();
              });

    struct Candidate
    {
        Unit* champion;
        Member const* victim;
    };

    for (Player* dk : dks)
    {
        std::vector<Candidate> candidates;
        for (Unit* champion : champions)
        {
            bool const taken = std::any_of(state.walls.begin(), state.walls.end(), [champion](auto const& held)
                                           { return held.second.champion == champion->GetGUID(); });
            Member const* victim = VictimMember(members, champion);
            if (!taken && dk->GetExactDist2d(champion) <= GRIP_ELECT_REACH &&
                WallVictim(members, dk, champion, victim) &&
                WallGrippable(state, botAI, champion, killTarget, now))
                candidates.push_back({champion, victim});
        }

        std::sort(candidates.begin(), candidates.end(),
                  [](Candidate const& a, Candidate const& b)
                  {
                      if (a.victim->healer != b.victim->healer)
                          return a.victim->healer;

                      if (a.victim->player->GetHealthPct() != b.victim->player->GetHealthPct())
                          return a.victim->player->GetHealthPct() < b.victim->player->GetHealthPct();

                      return a.champion->GetGUID() < b.champion->GetGUID();
                  });

        for (Candidate const& candidate : candidates)
        {
            Position stand;
            if (!DeriveWallStand(state, dk, candidate.champion, candidate.victim->player, members,
                                 WallWalkBudget(dk, candidate.champion), stand) ||
                !GripReadyInTime(dk, stand, true) || !WallWalkFits(dk, candidate.champion, stand))
                continue;

            state.walls[dk->GetGUID()] = {candidate.champion->GetGUID(), stand, now, 0, false};
            break;
        }
    }
}

Unit* FactionChampionsWallGrip(PlayerbotAI* botAI, Position& stand, uint32& spellId, bool* gripped)
{
    spellId = 0;
    if (!botAI || botAI->GetBot()->getClass() != CLASS_DEATH_KNIGHT)
        return nullptr;

    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return nullptr;

    Player* bot = botAI->GetBot();
    auto const duty = state->walls.find(bot->GetGUID());
    Creature* champion = duty != state->walls.end() ? AliveCreature(bot, duty->second.champion) : nullptr;
    if (!champion)
        return nullptr;

    if (gripped)
        *gripped = duty->second.gripped;

    stand = duty->second.stand;
    if (!duty->second.gripped && bot->GetExactDist2d(&stand) > WALL_ARRIVE)
        return champion;

    stand = bot->GetPosition();
    if (!duty->second.gripped)
    {
        if (!MidJump(champion) && bot->IsWithinCombatRange(champion, GRIP_RANGE) && bot->IsWithinLOSInMap(champion) &&
            SpellReady(bot, SPELL_DEATH_GRIP))
            spellId = SPELL_DEATH_GRIP;

        return champion;
    }

    SpellInfo const* chains = sSpellMgr->GetSpellInfo(SPELL_CHAINS_OF_ICE);
    if (chains && !MidJump(champion) && !champion->IsImmunedToSpell(chains) &&
        bot->IsWithinCombatRange(champion, CHAINS_OF_ICE_RANGE) && SpellReady(bot, SPELL_CHAINS_OF_ICE) &&
        FrostRuneReady(bot) && bot->IsWithinLOSInMap(champion))
        spellId = SPELL_CHAINS_OF_ICE;

    return champion;
}
}
