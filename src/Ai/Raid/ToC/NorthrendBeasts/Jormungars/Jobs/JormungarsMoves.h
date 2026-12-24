/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSMOVES_H
#define PLAYERBOTS_TOCJORMUNGARSMOVES_H

#include <functional>
#include <vector>

#include "JormungarsState.h"

namespace ToCNorthrendBeasts
{
bool IsWormBileCarrierHeldOut(PlayerbotAI* botAI);

char const* WormMoveReasonName(WormMoveReason reason);
bool WormTierParks(WormSpotTier tier);
bool WormHoldParks(WormMoveReason reason, WormSpotTier tier);
bool IsWormCureReason(WormMoveReason reason);

bool PlanWormMove(PlayerbotAI* botAI, JormungarsState* state, WormMovePlan& plan);
bool GetWormMovePlan(PlayerbotAI* botAI, WormMovePlan& plan);
bool WormSpotStillSafe(WormMovePlan const& plan, Position const& spot);

bool IsWormSpotHeld(PlayerbotAI* botAI);
bool IsWormWalkInFlight(PlayerbotAI* botAI);
bool WormReachCrossesPool(PlayerbotAI* botAI);
bool WormReachIntoSpew(PlayerbotAI* botAI);

bool UrgentAt(JormungarsState const& state, ObjectGuid const& self, float x, float y, bool toxin,
              bool sweepHolder, bool sprayDodge, float halfArc, uint32 castRemainingMs);
}

#endif
