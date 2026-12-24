/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSTANDS_H
#define PLAYERBOTS_ULDTHORIMSTANDS_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
ThorimPhase2Role ResolveThorimPhase2Role(PlayerbotAI* botAI, Player* bot);
ThorimPhase2Role GetThorimPhase2Role(PlayerbotAI* botAI, Player* bot);
bool TryGetThorimPhase2Spot(PlayerbotAI* botAI, Player* bot, ThorimPhase2Role role, Position& position);
void ThorimReleaseStalledWalk(PlayerbotAI* botAI, Player* bot);
void ThorimReleaseRetargetedWalk(PlayerbotAI* botAI, Position const& target);
void ThorimReleaseRetargetedCampWalk(PlayerbotAI* botAI, Position const& target);

bool IsThorimPhase2WalkDue(PlayerbotAI* botAI, Player* bot);
bool IsThorimSifBlizzardDue(PlayerbotAI* botAI, Player* bot);
}

#endif
