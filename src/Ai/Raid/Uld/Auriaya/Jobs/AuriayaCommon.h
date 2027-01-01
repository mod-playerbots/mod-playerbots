/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYACOMMON_H
#define PLAYERBOTS_ULDAURIAYACOMMON_H

#include "Creature.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <optional>
#include <vector>

namespace UldAuriaya
{
using namespace RaidRows;

enum UlduarAuriayaIds
{
    NPC_AURIAYA_SANCTUM_SENTRY = 34014,
    NPC_AURIAYA_FERAL_DEFENDER = 34035,
    NPC_AURIAYA_SEEPING_FERAL_ESSENCE = 34098,
};

inline constexpr float ULDUAR_AURIAYA_AXIS_Z_PATHING_ISSUE_DETECT = 410.0f;

inline constexpr float ULDUAR_AURIAYA_SEEPING_ESSENCE_RADIUS = 7.0f;
inline constexpr float ULDUAR_AURIAYA_ESSENCE_CLEARANCE = 8.0f;
inline constexpr float ULDUAR_AURIAYA_ESSENCE_LEASH = 12.0f;

inline constexpr float ULDUAR_AURIAYA_SOAK_STAY_ARC_DEG = 90.0f;
inline constexpr float ULDUAR_AURIAYA_SOAK_STAY_MIN = 8.0f;
inline constexpr float ULDUAR_AURIAYA_SOAK_STAY_MAX = 28.0f;
inline constexpr float ULDUAR_AURIAYA_SOAK_TARGET_HALF_ANGLE = RAID_PI / 6.0f;
inline constexpr float ULDUAR_AURIAYA_SOAK_SPOT_TOLERANCE = 1.0f;
inline constexpr float ULDUAR_AURIAYA_MAINTANK_SPOT_TOLERANCE = 3.0f;

inline constexpr int ULDUAR_AURIAYA_STATION_COUNT = 3;
inline constexpr float ULDUAR_AURIAYA_STATION_FOUL_RADIUS = 10.0f;
inline constexpr float ULDUAR_AURIAYA_ROOM_SEARCH_RADIUS = 100.0f;

inline constexpr float ULDUAR_AURIAYA_MELEE_DEFENDER_RANGE = 15.0f;
inline constexpr float ULDUAR_AURIAYA_MELEE_DEFENDER_KEEP = 20.0f;
inline constexpr float ULDUAR_AURIAYA_TARGET_SWITCH_DISTANCE = 10.0f;

inline constexpr float ULDUAR_AURIAYA_SENTRY_TAUNT_REACH = 25.0f;
inline constexpr float ULDUAR_AURIAYA_SENTRY_TAUNT_WALK = 20.0f;
inline constexpr float ULDUAR_AURIAYA_MAINTANK_TAUNT_REACH = 30.0f;
inline constexpr int ULDUAR_AURIAYA_MAINTANK_MAX_SENTRIES = 2;
inline constexpr float ULDUAR_AURIAYA_PACK_RADIUS = 30.0f;
inline constexpr float ULDUAR_AURIAYA_BRACE_RANGE = 35.0f;
inline constexpr uint32 ULDUAR_AURIAYA_BRACE_LEAD_MS = 3000;
inline constexpr float ULDUAR_AURIAYA_SENTRY_CONTACT = 8.0f;
inline constexpr float ULDUAR_AURIAYA_FORM_UP_RADIUS = 100.0f;

extern const Position ULDUAR_AURIAYA_MAINTANK_SPOTS[ULDUAR_AURIAYA_STATION_COUNT];

struct AuriayaView
{
    Creature* boss = nullptr;
    bool engaged = false;
    std::vector<Creature*> pools;
    std::optional<std::optional<Position>> soak;
};

AuriayaView& ViewOf(Player* bot);
bool Engaged(Player* bot);

std::vector<Creature*> RoomCreatures(Player* bot, std::vector<uint32> const& entries);
std::vector<Creature*> InSight(Player* bot, std::vector<uint32> const& entries);
std::vector<Creature*> Sentries(Player* bot);
}

#endif
