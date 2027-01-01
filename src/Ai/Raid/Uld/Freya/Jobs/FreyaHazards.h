/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAHAZARDS_H
#define PLAYERBOTS_ULDFREYAHAZARDS_H

#include "FreyaCommon.h"
#include <functional>

namespace UldFreya
{
using EncounterHelpers::HazardCircle;
using Hazards = std::vector<HazardCircle>;

Hazards Join(Hazards hazards, Hazards const& more);
Hazards Bombs(Player* bot, float range, float keep = ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS,
              WorldObject const* from = nullptr);
Hazards Beams(Player* bot, float range, float keep = ULDUAR_FREYA_SUN_BEAM_CLEARANCE);
Hazards Pools(Player* bot, float range);
Hazards LowLashers(Player* bot, float range, float keep, bool spareChaser = false);
Hazards EscapeLashers(Player* bot);
Hazards EscapeHazards(Player* bot);

bool BombWithin(Player* bot, WorldObject const* from, float range);
bool ChasedByLow(Player* bot, Unit* lasher);

bool Clear(Position const& spot, Hazards const& hazards);
bool WalkCrosses(Position const& from, Position const& to, Hazards const& hazards);
bool WalkKeepsOff(Position const& from, Position const& to, Hazards const& hazards);
bool WalkBombed(Player* bot, Position const& to, Hazards const& bombs);
bool WalkBombed(Player* bot, Position const& to);

class FreyaSweep
{
public:
    using Accept = std::function<bool(float, float)>;

    explicit FreyaSweep(Player* bot, float reach = ULDUAR_FREYA_HAZARD_SEARCH_RADIUS) : _bot(bot), _reach(reach) {}
    void Or(Hazards const& hazards, Position const* toward = nullptr, Accept const& accept = {});
    void OrStaticFloor(Hazards const& hazards, Position const* toward = nullptr, Accept const& accept = {});

    Position spot;

private:
    Player* _bot;
    float _reach;
    EncounterHelpers::HazardSweepCache _cache;
};

inline constexpr uint32 ULDUAR_FREYA_HOP_LATCH_MS = 3000;

bool Drop(FreyaHop& hop);
bool Latched(FreyaHop const& hop, uint32 latchMs = ULDUAR_FREYA_HOP_LATCH_MS);
bool Hopping(Player* bot, FreyaHop const& hop, uint32 latchMs = ULDUAR_FREYA_HOP_LATCH_MS);
bool Booked(RaidWalkAction& walk, FreyaHop const& hop);
bool FinishHop(RaidWalkAction& walk, Player* bot, FreyaHop const& hop);
bool StepTo(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Position const& spot, MovementPriority priority);
bool HopTo(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Position const& spot,
           MovementPriority priority = MovementPriority::MOVEMENT_FORCED);
bool WalkOn(RaidWalkAction& walk, Player* bot, FreyaHop& hop, bool usable, std::function<Position()> const& find);
}

#endif
