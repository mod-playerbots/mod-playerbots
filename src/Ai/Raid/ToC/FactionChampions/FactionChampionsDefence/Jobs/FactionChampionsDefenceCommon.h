/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCECOMMON_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCECOMMON_H

#include <unordered_map>
#include <vector>

#include "FactionChampionsDefenceState.h"
#include "ObjectGuid.h"
#include "Position.h"

class Aura;
class Player;
class Unit;

namespace ToCFactionChampionsFight
{
constexpr float BLADESTORM_RADIUS = 8.0f;

constexpr float GRIP_ELECT_REACH = 50.0f;

constexpr uint32 GRIP_BEARINGS = 16;
constexpr float GRIP_KEEP_RANGE = 29.0f;
constexpr uint32 GRIP_DUTY_MS = 8000;

constexpr uint32 GRIP_READY_SLACK_MS = 1000;

constexpr float CHAINS_OF_ICE_RANGE = 20.0f;

constexpr int32 ICE_RECAST_LEFT_MS = 4000;

constexpr uint32 FOCUS_PREEMPT_CHAMPIONS = 4;

struct Member
{
    Player* player;
    bool healer;
};

std::vector<Member> MembersOnMap(Player* bot);
void SortByRole(std::vector<Member>& members, bool healersFirst);
bool LastsAtLeast(Aura const* aura, int32 ms);
bool MidCast(Player* player);
bool CanPayFor(Player* player, uint32 spellId);
bool IsWarrior(uint32 entry);
bool IsHunter(uint32 entry);
bool SpellReady(Player* player, uint32 spellId);
bool FreeToAct(Player* player);
bool IsTankMember(Player* player);
std::vector<Member>::const_iterator FindMember(std::vector<Member> const& members, ObjectGuid guid);
bool GripLands(Unit* target);
uint32 WalkMs(Player* player, Position const& spot);
bool GripReadyInTime(Player* dk, Position const& stand, bool walk);
bool FrostRuneReady(Player* player);
bool SnareImmune(Unit* champion);
bool OwnChainsHold(Player* dk, Unit* champion, uint32 spareMs = 0);
Unit* DutyTarget(std::unordered_map<ObjectGuid, SpellDuty> const& duties, Player* bot, uint32& spellId);
}

#endif
