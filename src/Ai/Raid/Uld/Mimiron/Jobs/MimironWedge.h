/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONWEDGE_H
#define PLAYERBOTS_ULDMIMIRONWEDGE_H

#include <optional>
#include <vector>

#include "MimironCommon.h"

class Group;

namespace UldMimiron
{
struct MimironFightState;

Position const& GetMimironPhase1StackAnchor(PlayerbotAI* botAI, Player* bot);
void UpdateMimironPhase1Camp(MimironFightState& state, PlayerbotAI* botAI, Player* bot, Unit* focus);

bool MimironMeleeArcIndex(Group* group, Player* bot, bool phase4, uint32& index, uint32& count);
float MimironPhase2ClumpOffset(uint32 index, uint32 count);

MimironBurstSector GetMimironOtherGroupSector(PlayerbotAI* botAI, Player* bot, Unit* vx001);
MimironBurstSector GetMimironOtherClumpSector(PlayerbotAI* botAI, Player* bot, Unit* vx001);
MimironBurstSector GetMimironClumpBandSector(PlayerbotAI* botAI, Player* bot, Unit* vx001);
std::optional<float> GetMimironPhase2BombLean(PlayerbotAI* botAI, Player* bot, Unit* frostBomb);

bool IsMimironSpotInSector(Unit* vx001, MimironBurstSector const& sector, Position const& dest);

Position ClampMimironAnchorToRoom(Position anchor);

void MimironWedgeSlot(float firstRow, uint32 rows, uint32 index, uint32 count, float halfAngle,
                      float spacing, float& outRadius, float& outOffset);

uint32 MimironRangedWedgeRows(uint32 count);

bool IsMimironWedgeMember(Player* member);

uint32 MimironHardModeWedgeIndex(Group* group, Player* bot, uint32 rows, uint32 count);

void MimironStickyShiftIntoRange(Player* bot, std::vector<Position> const& slots, Unit* focus, float& shiftX,
                                 float& shiftY);
void UpdateMimironStickyShift(MimironFightState& state, std::vector<Position> const& slots, Unit* focus);

Position MimironPhase1CampSlot(Player* bot, Position const& anchor, Unit* focus, uint32 index,
                               uint32 count);

float GetMimironWedgeCentreline(PlayerbotAI* botAI, Player* bot);
void UpdateMimironWedgeAim(MimironFightState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
