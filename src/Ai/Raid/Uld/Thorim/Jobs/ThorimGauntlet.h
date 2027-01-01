/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMGAUNTLET_H
#define PLAYERBOTS_ULDTHORIMGAUNTLET_H

#include "ThorimCommon.h"

namespace UldThorim
{
inline constexpr uint8 ULDUAR_THORIM_GAUNTLET_WAYPOINTS = 8;

inline constexpr float ULDUAR_THORIM_LEAD_COHESION_DISTANCE = 30.0f;
inline constexpr uint32 ULDUAR_THORIM_LEAD_STALL_MS = 15000;

inline constexpr float ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE = 30.0f;
inline constexpr float ULDUAR_THORIM_LEAD_COLOSSUS_STOP_MARGIN = 1.0f;

inline constexpr float ULDUAR_THORIM_LEAD_FOLLOW_DISTANCE = 25.0f;
inline constexpr float ULDUAR_THORIM_CORRIDOR_FOLLOW_DISTANCE = 5.0f;

inline constexpr float ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE = 3.0f;
inline constexpr float ULDUAR_THORIM_BACK_AWAY_FROM = 2.0f * static_cast<float>(M_PI) / 3.0f;
inline constexpr float ULDUAR_THORIM_BACK_AWAY_KEEP = 11.0f * static_cast<float>(M_PI) / 18.0f;

inline constexpr float ULDUAR_THORIM_RUNE_GIANT_TRAIL_RANGE = 32.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_TRAIL_CLEARANCE = 14.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_DOOR_REACH = 12.0f;

inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE = 30.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_MELEE_MARGIN = 1.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_LIFT = 3.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURN = static_cast<float>(M_PI) / 12.0f;
inline constexpr int ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURNS = 12;

inline const Position ULDUAR_THORIM_RUNE_GIANT_DOOR_SPOT = Position(2146.2f, -428.0f, 438.247f);

struct ThorimEncounterState;

Position const& GetThorimGauntletWaypoint(bool leftLane, uint8 index);
std::optional<uint8> ThorimResolveGauntletIndex(Player* bot);
bool ThorimIsLeverBot(Player* bot);
bool IsThorimCorridorMob(Unit const* unit);
bool ThorimMayOpenPack(Player* bot, Unit const* mob);
Unit* ThorimGauntletColossusPull(Player* bot);
Unit* ThorimGauntletColossusHeld(Player* bot);
Unit* ThorimGauntletGiantHeld(Player* bot);
bool ThorimGiantBehindBlind(Player* bot);
Spot ThorimGiantSightStep(Player* bot);
bool ThorimLeverWait(Player* bot);
bool IsThorimGauntletFollowDue(Player* bot);
bool IsThorimLeverDue(Player* bot);
bool IsThorimGauntletLeadDue(Player* bot);
void UpdateThorimGauntletLead(ThorimEncounterState& state, Player* bot);

bool FollowThroughGauntlet(RaidWalkAction& self, Player* bot);
bool PullLever(RaidWalkAction& self, Player* bot);
bool LeadThroughGauntlet(RaidWalkAction& self, Player* bot);
bool StepIntoGiantSight(RaidWalkAction& self, Player* bot);
}

#endif
