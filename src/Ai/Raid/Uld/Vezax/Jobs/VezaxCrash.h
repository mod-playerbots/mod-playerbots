/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXCRASH_H
#define PLAYERBOTS_ULDVEZAXCRASH_H

#include "VezaxCommon.h"

namespace UldVezax
{
std::optional<Position> CrashImpact(Player* bot);
bool CrashOnWalkTo(Player* bot, Position const& destination);
bool ReachSpellMeetsCrash(Player* bot);
bool MarkWalkMeetsCrash(Player* bot);

bool VezaxDodgesShadowCrash(Player* bot);
bool CrashDodgeDue(Player* bot);
bool DodgeCrash(RaidWalkAction& walker, Player* bot);

Position StandInField(Player* bot, Position const& slot);
std::optional<Position> FieldToSoak(Player* bot);
bool SoakField(RaidWalkAction& walker, Player* bot);
}

#endif
