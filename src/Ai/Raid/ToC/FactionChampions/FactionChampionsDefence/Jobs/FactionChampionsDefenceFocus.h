/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEFOCUS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEFOCUS_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"

class Player;
class PlayerbotAI;
class Unit;
struct RaidPredictedHit;

namespace ToCFactionChampionsFight
{
void UpdateFocusClock(FactionChampionsDefenceState& state, std::vector<Unit*> const& champions, uint32 now);
void UpdateHealthLog(FactionChampionsDefenceState& state, std::vector<Member> const& members, uint32 now);

bool FactionChampionsPersonalHit(PlayerbotAI* botAI, RaidPredictedHit& hit);

ObjectGuid FactionChampionsNextFocus(PlayerbotAI* botAI);
}

#endif
