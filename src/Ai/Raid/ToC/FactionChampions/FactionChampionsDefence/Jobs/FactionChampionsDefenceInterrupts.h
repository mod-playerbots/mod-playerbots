/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEINTERRUPTS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEINTERRUPTS_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"

class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
KickDuty KeepOrElectKicker(FactionChampionsDefenceState& state, std::vector<Member> const& members, Unit* warlock);

Unit* FactionChampionsChannelInterruptTarget(PlayerbotAI* botAI, char const*& spell);
}

#endif
