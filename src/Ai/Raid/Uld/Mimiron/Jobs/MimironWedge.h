/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONWEDGE_H
#define PLAYERBOTS_ULDMIMIRONWEDGE_H

#include "MimironState.h"

namespace UldMimiron
{
uint32 IndexOf(Player* bot, std::vector<Player*> const& members);

bool IsWedgeMember(Player* member);
std::vector<Player*> const& WedgeMembers(Player* bot);
std::vector<Position> RangedWedge(Position const& anchor, float centreline, uint32 count);
uint32 FirefighterWedgeIndex(Player* bot, std::vector<Player*> const& members);
Point ClampToRoom(Point anchor);
float East();
float WedgeCentreline(Player* bot);
void UpdateWedgeAim(MimironFightState& state, Player* bot);

Position CampSlot(Player* bot, Unit* focus, uint32 index, uint32 count);
void UpdateCamp(MimironFightState& state, Player* bot);

Point StickyShift(Player* bot, std::vector<Position> const& slots, Unit* focus);
void UpdateStickyShift(MimironFightState& state, std::vector<Position> const& slots, Unit* focus);

std::vector<Player*> const& MeleeArc(Player* bot, bool phase4);
float ClumpOffset(uint32 index, uint32 count);

std::optional<MimironSector> OtherGroupSector(Player* bot);
std::optional<MimironSector> OtherClumpSector(Player* bot);
std::optional<MimironSector> ClumpBandSector(Player* bot);
std::optional<float> Phase2BombLean(Player* bot, Point frostBomb);
}

#endif
