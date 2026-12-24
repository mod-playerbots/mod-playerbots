/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRORBS_H
#define PLAYERBOTS_TOCTWINVALKYRORBS_H

#include "Position.h"
#include "TwinValkyrCommon.h"

namespace ToCTwinValkyr
{
inline constexpr float TWIN_ORB_TRIGGER_RADIUS = 3.0f;
inline constexpr float TWIN_ORB_BLAST_RADIUS = 6.0f;
inline constexpr float TWIN_ORB_DODGE_CLEARANCE = 4.0f;
inline constexpr float TWIN_ORB_DODGE_SEARCH_CLEARANCE = 5.0f;
inline constexpr float TWIN_ORB_DODGE_SEARCH_RADIUS = 12.0f;
inline constexpr float TWIN_ORB_HORIZON = 7.0f;
inline constexpr float TWIN_ORB_SPLASH_ALLY_RADIUS = 7.0f;

bool TwinOrbThreatens(PlayerbotAI* botAI, float clearance);
bool TwinOrbSpotClear(PlayerbotAI* botAI, Position const& spot, float clearance);
bool FindTwinOrbDodgeSpot(PlayerbotAI* botAI, Position& spot);

enum class TwinWalkWait : uint8
{
    None,
    Orb,
    Swap,
    Heal
};

struct TwinWaitBudget
{
    uint32 sinceMs = 0;
    uint32 lastMs = 0;
    bool Allow(uint32 now);
};

TwinWalkWait TwinValkyrWalkWait(PlayerbotAI* botAI, Position const& to, TwinEssenceReason reason, TwinColour swap,
                                TwinWaitBudget& budget);
bool TwinValkyrDodgeYields(PlayerbotAI* botAI);
}

#endif
