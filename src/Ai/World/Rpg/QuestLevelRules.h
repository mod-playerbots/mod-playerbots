/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_QUESTLEVELRULES_H
#define PLAYERBOTS_QUESTLEVELRULES_H

// How many levels above the bot a quest may be before the bot refuses it. Shared by the NewRPG
// capable check and the quest-giver teleport index so both agree.
constexpr int32 QUEST_MAX_LEVELS_ABOVE_BOT = 3;

// Adapted from the CMaNGOS playerbots project (https://github.com/cmangos/playerbots), GPL v2.
constexpr float QUEST_TRAVEL_RANGE_BASE = 1000.0f;
constexpr float QUEST_TRAVEL_RANGE_PER_LEVEL_SQ = 75.0f;
constexpr float QUEST_TRAVEL_RANGE_MAX = 10000.0f;

constexpr uint32 QUEST_AREA_MIN_BOT_LEVEL = 5;

#endif
