/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNCOMMON_H
#define PLAYERBOTS_ULDKOLOGARNCOMMON_H

#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <vector>

namespace UldKologarn
{
using namespace RaidRows;

enum UlduarKologarnIds
{
    NPC_RIGHT_ARM = 32934,
    NPC_RUBBLE = 33768,
    NPC_KOLOGARN_EYEBEAM_LEFT = 33632,
    NPC_KOLOGARN_EYEBEAM_RIGHT = 33802,

    SPELL_CRUNCH_ARMOR = 63355,
    SPELL_CRUNCH_ARMOR_ALT = 64002,

    SPELL_STONE_GRIP_RIDE_10 = 62056,
    SPELL_STONE_GRIP_RIDE_25 = 63985,
};

inline constexpr float ULDUAR_KOLOGARN_AXIS_Z_PATHING_ISSUE_DETECT = 420.0f;

inline constexpr float ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS = 100.0f;

inline constexpr float ULDUAR_KOLOGARN_WALKWAY_X_MIN = 1745.0f;
inline constexpr float ULDUAR_KOLOGARN_WALKWAY_X_MAX = 1780.0f;
inline constexpr float ULDUAR_KOLOGARN_WALKWAY_Y_MIN = -48.0f;
inline constexpr float ULDUAR_KOLOGARN_WALKWAY_Y_MAX = -2.0f;
inline constexpr float ULDUAR_KOLOGARN_WALKWAY_Y_MIDDLE =
    (ULDUAR_KOLOGARN_WALKWAY_Y_MIN + ULDUAR_KOLOGARN_WALKWAY_Y_MAX) / 2.0f;
inline constexpr float ULDUAR_KOLOGARN_WALKWAY_Z = 448.0f;

inline constexpr float ULDUAR_KOLOGARN_EYEBEAM_RADIUS = 3.0f;
inline constexpr float ULDUAR_KOLOGARN_EYEBEAM_REACT_RADIUS = 8.0f;
inline constexpr float ULDUAR_KOLOGARN_EYEBEAM_SAFE_DISTANCE = 12.0f;
inline constexpr float ULDUAR_KOLOGARN_EYEBEAM_RUN_STEP = 10.0f;

inline constexpr float ULDUAR_KOLOGARN_RUBBLE_HOLD_OFFSET = 18.0f;

inline constexpr uint8 ULDUAR_KOLOGARN_CRUNCH_ARMOR_SWAP_STACKS = 2;

inline constexpr float ULDUAR_KOLOGARN_TAUNT_RANGE = 30.0f;

struct KologarnView
{
    Unit* kologarn = nullptr;
    Unit* rightArm = nullptr;
    std::vector<Unit*> rubble;
    bool engaged = false;
};

std::vector<Creature*> InRoom(Player* bot, std::vector<uint32> const& entries);
KologarnView const& ViewOf(Player* bot);
bool Engaged(Player* bot);
bool RidesStoneGrip(Player* bot);

template <Unit* (*Pick)(Player*)>
bool Take(RaidTankAction& act, Player* bot)
{
    Unit* target = Pick(bot);
    return target && act.Attack(target);
}
}

#endif
