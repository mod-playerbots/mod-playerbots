/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLCOMMON_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLCOMMON_H

#include <array>
#include <vector>

#include "Define.h"
#include "EncounterHelpers.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class SpellInfo;
class Unit;

namespace ToCFactionChampionsFight
{
struct OpenerSpell
{
    std::array<uint32, 6> ranks;
};

constexpr OpenerSpell INTIMIDATING_SHOUT{{5246, 0, 0, 0, 0, 0}};
constexpr OpenerSpell PSYCHIC_SCREAM{{10890, 10888, 8124, 8122, 0, 0}};
constexpr OpenerSpell HUNGERING_COLD{{49203, 0, 0, 0, 0, 0}};
constexpr OpenerSpell HOWL_OF_TERROR{{17928, 5484, 0, 0, 0, 0}};
constexpr OpenerSpell FROST_NOVA{{42917, 27088, 10230, 6131, 865, 122}};
constexpr OpenerSpell DRAGONS_BREATH{{42950, 42949, 33043, 33042, 33041, 31661}};
constexpr OpenerSpell SHADOWFURY{{47847, 47846, 30414, 30413, 30283, 0}};

struct Vec
{
    float x;
    float y;
};

Vec Rotate(Vec v, float degrees);
Vec Unit2(float x, float y);
bool OnFloor(Position const& spot);
Position Along(Position const& from, Vec dir, float distance);
std::vector<Player*> GroupOnMap(Player* bot);
uint32 KnownOpenerRank(Player* player, OpenerSpell const& spell);
SpellInfo const* ReadyInstant(Player* player, uint32 rank);
float SpellRadius(SpellInfo const* info, Unit* caster);
bool Clear(Position const& spot, std::vector<EncounterHelpers::HazardCircle> const& hazards);
float MeleeClearance(PlayerbotAI* botAI, Position const& spot);
}

#endif
