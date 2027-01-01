/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBEACON_H
#define PLAYERBOTS_YOGGSARONBEACON_H

#include "YoggSaronCommon.h"

class Spell;

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickBeacon(YoggSaronEncounterState& state, Player* bot);
void UpdateYoggSaronBeaconDrags(YoggSaronEncounterState& state, Player* bot);

uint32 YoggSaronTauntSpellId(Player* player);
bool YoggSaronInBearForm(Player* druid);
bool YoggSaronBearReady(Player* druid);

bool YoggSaronBeaconHealReaches(Unit* unit);
bool YoggSaronStagedBeaconHealReaches(Unit* unit);
bool YoggSaronBeaconHealOn(Unit* guardian);
bool YoggSaronHealingCut(Unit* guardian);
bool YoggSaronDrainLifeChannelling(Unit* guardian);
Spell* YoggSaronDrainLifeKickable(Unit* guardian);
bool YoggSaronMarkCaster(Unit* caster);
bool YoggSaronMarkKicker(Player* bot);

bool YoggSaronMayDrag(Player* bot);
Creature* YoggSaronMarkToDrag(Player* bot, bool claim);
bool YoggSaronBeaconDragging(Player* bot);
bool YoggSaronBeaconTauntSent(Player* bot);
bool YoggSaronPullsMark(Player* member);
Unit* YoggSaronBeaconReturning(Player* bot);
bool YoggSaronBeaconBusy(Player* bot);
uint8 YoggSaronLooseGuardianTier(Player* bot, Unit* guardian);
Unit* YoggSaronHealedGuardianOn(Player* victim);
bool YoggSaronPaladinSacrificeHeld(Player* bot);

Position const* YoggSaronBeaconStageSpot(Player* bot);
bool YoggSaronBeaconStageWalking(Player* bot);
Position const& YoggSaronBeaconDragSpot(Player* bot);
Position const& YoggSaronBeaconReachSpot(Player* bot);
}

#endif
