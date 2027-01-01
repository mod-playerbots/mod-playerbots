/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONHIDE_H
#define PLAYERBOTS_ULDALGALONHIDE_H

#include "AlgalonState.h"

namespace UldAlgalon
{
bool SmashLandsInCast(AlgalonEncounterState const& state, uint32 now);
bool CaughtOutside(AlgalonEncounterState const& state, Player* member, int32 deathMs);
void CountHidersOut(Group* group, AlgalonEncounterState& state);
void AssignOwnHoles(Group* group, AlgalonEncounterState& state);
void BreakHidersCasts(Group* group, AlgalonEncounterState const& state);

enum class AlgalonHideRole : uint8
{
    None,
    Soak,
    Backup,
    Run,
    In,
    Exit,
    NoShelter,
    Wait,
    Hold,
};
AlgalonHideRole GetAlgalonHideRole(Player* bot);
bool AlgalonShouldRunForShelter(Player* bot);
int32 AlgalonHideSlackMs(Player* bot);
bool AlgalonHiderInCast(Player* bot);
bool AlgalonWalkMeetsSmash(Player* bot, Position const& to);
bool AlgalonWaitsInHole(Player* bot);
bool IsAlgalonBigBangHideDue(Player* bot);
bool HideFromBigBang(RaidWalkAction& self, Player* bot, Position& walk);
}

#endif
