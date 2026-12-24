/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSCOMMON_H
#define PLAYERBOTS_TOCJARAXXUSCOMMON_H

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include "RaidDefensive.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

namespace ToCJaraxxus
{
inline constexpr uint32 SPELL_LEGION_FLAME_TRAIL = 66199;
inline constexpr uint32 SPELL_MISTRESS_KISS = 66334;
inline constexpr uint32 SPELL_BURNING_INFERNO = 66242;
inline constexpr uint32 SPELL_NETHER_PORTAL_SPAWN = 66263;

inline constexpr float JARAXXUS_COMBAT_REACH = 5.0f;

inline constexpr uint32 JARAXXUS_INFERNO_FIRST_TICK_MS = 1000;
inline constexpr uint32 JARAXXUS_INFERNO_TICKS = 5;
inline constexpr uint32 JARAXXUS_INFERNO_LEAD_MS = 2000;
inline constexpr float JARAXXUS_CARRIER_DEFENSIVE_PCT = 50.0f;
inline constexpr float JARAXXUS_CARRIER_HEALER_REACH = 30.0f;

inline constexpr float JARAXXUS_PORTAL_TRIGGER = 12.0f;
inline constexpr float JARAXXUS_PORTAL_CLEAR = 14.0f;
inline constexpr uint32 JARAXXUS_PORTAL_SPAWN_LEAD_MS = 1000;

inline constexpr float JARAXXUS_THREAT_CAP = 0.9f;
inline constexpr float JARAXXUS_THREAT_RELEASE = 0.8f;

inline constexpr float JARAXXUS_LEGION_FLAME_RADIUS = 3.0f;
inline constexpr float JARAXXUS_LEGION_FLAME_TRIGGER = 4.0f;
inline constexpr float JARAXXUS_LEGION_FLAME_CLEAR = 6.0f;
inline constexpr float JARAXXUS_LEGION_FLAME_SEARCH = 15.0f;
inline constexpr float JARAXXUS_FLAME_CARRIER_MIN_LEG = 6.0f;
inline constexpr float JARAXXUS_FLAME_CARRIER_RAID_CLEAR = 8.0f;
inline constexpr float JARAXXUS_FLAME_CARRIER_BOSS_CLEAR = 15.0f;
inline constexpr float JARAXXUS_FLAME_ARRIVE = 1.5f;
inline constexpr float JARAXXUS_FLAME_STAND_REACH = 10.0f;
inline constexpr float JARAXXUS_DODGE_REACH_MARGIN = 0.5f;
inline constexpr float JARAXXUS_SCAN_RADIUS = 200.0f;
inline constexpr uint32 JARAXXUS_SCAN_MS = 200;

enum class JaraxxusFlameRole : uint8
{
    None,
    Carrier,
    Dodge
};

constexpr float SWEEP_RING_STEP = 2.0f;
constexpr float SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;

Creature* ResolveAlive(Player* bot, ObjectGuid guid);
Creature* FirstAlive(Player* bot, std::vector<ObjectGuid> const& guids);
Unit* FindJaraxxus(Player* bot);
std::vector<Player*> AliveMembersOnMap(Player* bot);
bool IsEmptyPosition(Position const& position);

Unit* GetJaraxxus(PlayerbotAI* botAI);
bool HasIncinerateFlesh(Unit* unit);
bool IsLegionFlameCarrier(Unit* unit);
bool HasMistressKiss(Unit* unit);
bool IsJaraxxusAdd(Unit* unit);
bool JaraxxusSpellHasCastTime(PlayerbotAI* botAI, std::string const& spell, bool withChannels = true);
}

#endif
