/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONUNDER_H
#define PLAYERBOTS_ULDALGALONUNDER_H

#include "AlgalonStars.h"
#include "AlgalonState.h"

namespace UldAlgalon
{
void PlanUnderStars(AlgalonEncounterState& state, uint32 now);
AlgalonScanUnit const* UnderBulkStar(Group* group, AlgalonEncounterState& state, uint32 now);
AlgalonScanUnit const* FinishThroughPacedKill(Group* group, AlgalonEncounterState& state, AlgalonScanUnit const& paced,
                                              uint32 now);
void ElectFinishHelp(Group* group, AlgalonEncounterState& state, bool teamFree, uint32 now);
void ShareFinish(AlgalonEncounterState& state, AlgalonScanUnit const* finish);
void DropFinish(AlgalonEncounterState& state);
void StopCastsAtLine(Player* bot, Group* group, AlgalonEncounterState const& state, StarPick pick);
void CommitBulkSpeed(AlgalonEncounterState& state, uint32 now);
bool UnderFrozen(AlgalonEncounterState const& state, uint32 now);
int32 CastStarDeathMs(AlgalonEncounterState const& state, int32 remaining, uint32 now);
int32 UnderHideExtraMs(AlgalonEncounterState const& state, int32 remaining, uint32 now);
}

#endif
