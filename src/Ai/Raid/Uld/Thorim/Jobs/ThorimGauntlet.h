/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMGAUNTLET_H
#define PLAYERBOTS_ULDTHORIMGAUNTLET_H

#include "ObjectGuid.h"
#include "Position.h"
#include "ThorimCommon.h"

class LastMovement;
class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

namespace UldThorim
{
inline constexpr uint8 ULDUAR_THORIM_GAUNTLET_WAYPOINTS = 7;

Position const& GetThorimGauntletWaypoint(bool leftLane, uint8 index);

bool ThorimGauntletLaneIndexInLane(WorldObject const* who, bool leftLane, uint8& index);
bool ThorimGauntletLaneIndex(WorldObject const* who, uint8& index, bool& leftLane);

inline constexpr float ULDUAR_THORIM_LEAD_COHESION_DISTANCE = 30.0f;
inline constexpr uint32 ULDUAR_THORIM_LEAD_STALL_MS = 15000;

inline constexpr float ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE = 30.0f;
inline constexpr float ULDUAR_THORIM_LEAD_COLOSSUS_STOP_MARGIN = 1.0f;
inline constexpr float ULDUAR_THORIM_LEAD_COLOSSUS_GATHER_DISTANCE = 20.0f;

inline constexpr float ULDUAR_THORIM_LEAD_FOLLOW_DISTANCE = 25.0f;

Player* ThorimGauntletLeader(PlayerbotAI* botAI);

bool ThorimIsBotGauntletLeader(PlayerbotAI* botAI, Player* bot);
bool ThorimIsLeverBot(PlayerbotAI* botAI, Player* bot);

bool ThorimGauntletFighting(PlayerbotAI* botAI, Player* bot);

bool ThorimTrailsGauntletLeader(PlayerbotAI* botAI, Player* bot, Player* leader);
Position ThorimGauntletTrailSpot(Player* bot, Player* leader);

bool ThorimLeverUsable(Player* bot, ObjectGuid& lever);
bool ThorimLeverWaiting(PlayerbotAI* botAI, Player* bot, ObjectGuid& lever);

bool ThorimGauntletLeadStep(PlayerbotAI* botAI, Player* bot, Position& out);

Unit* ThorimGauntletLeadColossus(PlayerbotAI* botAI, Player* bot);

Unit* ThorimGauntletColossusPull(PlayerbotAI* botAI, Player* bot);

Unit* ThorimGauntletLeadRuneGiant(PlayerbotAI* botAI, Player* bot);

inline constexpr float ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE = 3.0f;

Unit* ThorimGauntletGiantHeld(PlayerbotAI* botAI, Player* bot);

bool ThorimGauntletGiantHold(PlayerbotAI* botAI, Player* bot, Position& out);

bool ThorimGiantWalkBooked(LastMovement const& booking);

inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE = 30.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_MELEE_MARGIN = 1.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_LIFT = 3.0f;
inline constexpr float ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURN = static_cast<float>(M_PI) / 12.0f;
inline constexpr int ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURNS = 12;

bool ThorimGiantBehindBlind(PlayerbotAI* botAI, Player* bot);
bool ThorimGiantSightStep(PlayerbotAI* botAI, Player* bot, Position& out);

bool ThorimResolveGauntletIndex(PlayerbotAI* botAI, Player* bot, uint8& index);

bool IsThorimGauntletFollowDue(PlayerbotAI* botAI, Player* bot);
bool IsThorimLeverDue(PlayerbotAI* botAI, Player* bot);
bool IsThorimGauntletLeadDue(PlayerbotAI* botAI, Player* bot);

struct ThorimEncounterState;
void UpdateThorimGauntletLead(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
