/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCESTATE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCESTATE_H

#include <unordered_map>
#include <utility>
#include <vector>

#include "ObjectGuid.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
struct HazardSource
{
    ObjectGuid guid;
    uint32 spellId = 0;
    Position pos;
    Position walk;
    ObjectGuid victim;
    float radius = 0.0f;
    float clearance = 0.0f;
    ObjectGuid kicker;
};

struct KickDuty
{
    ObjectGuid bot;
    char const* spell = nullptr;
    bool melee = false;
};

struct CcDispel
{
    ObjectGuid member;
    char const* spell = nullptr;
};

struct GripDuty
{
    ObjectGuid dk;
    ObjectGuid target;
    Position stand;
    uint32 sinceMs = 0;
    bool fromHere = false;
};

struct WallDuty
{
    ObjectGuid champion;
    Position stand;
    uint32 sinceMs = 0;
    uint32 grippedMs = 0;
    bool gripped = false;
};

struct SpellDuty
{
    ObjectGuid target;
    uint32 spellId = 0;
};

struct LayOnHandsDuty
{
    ObjectGuid member;
    uint32 spellId = 0;
    uint32 sinceMs = 0;
};

struct HealthSample
{
    uint32 ms = 0;
    uint32 health = 0;
};

using ThreatSnapshot = std::vector<std::pair<ObjectGuid, float>>;

struct RepickClock
{
    uint32 repickMs = 0;
    bool seen = false;
    ThreatSnapshot threat;
};

struct FactionChampionsDefenceMine
{
    std::vector<uint32> petHolds;
};

struct FactionChampionsDefenceState
{
    ObjectGuid physical{};
    ObjectGuid nextFocus{};
    std::unordered_map<ObjectGuid, RepickClock> clocks;
    ThreatSnapshot threatScratch;
    std::unordered_map<ObjectGuid, uint32> predicted;
    std::unordered_map<ObjectGuid, uint32> predictedPhysical;
    std::unordered_map<ObjectGuid, ObjectGuid> totemKillers;
    std::unordered_map<ObjectGuid, ObjectGuid> grips;
    std::unordered_map<ObjectGuid, KickDuty> kicks;
    GripDuty grip;
    std::unordered_map<ObjectGuid, WallDuty> walls;
    std::unordered_map<ObjectGuid, uint32> airborneMs;
    std::unordered_map<ObjectGuid, SpellDuty> freedoms;
    std::unordered_map<ObjectGuid, SpellDuty> snares;
    std::unordered_map<ObjectGuid, SpellDuty> peels;
    std::unordered_map<ObjectGuid, SpellDuty> protects;
    std::unordered_map<ObjectGuid, SpellDuty> battleRes;
    std::unordered_map<ObjectGuid, uint32> layOnHands;
    std::unordered_map<ObjectGuid, LayOnHandsDuty> layOnHandsDuties;
    std::unordered_map<ObjectGuid, std::vector<HealthSample>> healthLog;
    uint32 healthSampleMs = 0;

    uint32 memoMs = 0;
    bool memoValid = false;
    std::vector<HazardSource> hazards;
    std::vector<ObjectGuid> totems;
    std::unordered_map<ObjectGuid, uint32> aoeBreaks;
    std::unordered_map<ObjectGuid, CcDispel> ccDispels;
    ObjectGuid massDispeller;
    ObjectGuid massDispelTarget;
    ObjectGuid purger;
    ObjectGuid purgeTarget;
    char const* purgeSpell = nullptr;
    ObjectGuid packPurger;
    ObjectGuid packPurgeTarget;
    char const* packPurgeSpell = nullptr;
    std::vector<ObjectGuid> guarded;
    std::unordered_map<ObjectGuid, FactionChampionsDefenceMine> mine;
};

FactionChampionsDefenceState const* DefenceOf(PlayerbotAI* botAI);
FactionChampionsDefenceMine* DefenceMineFor(Player* self);
void FactionChampionsTrackWallGrip(PlayerbotAI* botAI, Unit* champion);
void TickFactionChampionsDefence(PlayerbotAI* botAI);
}

#endif
