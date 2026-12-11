/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBEACON_H
#define PLAYERBOTS_YOGGSARONBEACON_H

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
bool YoggSaronBeaconHealReaches(Unit* unit);
bool YoggSaronStagedBeaconHealReaches(Unit* unit);

bool YoggSaronMarkCaster(Unit* caster);

bool YoggSaronMarkKicker(Player* bot);

uint32 YoggSaronTauntSpellId(Player* player);

bool YoggSaronMayDrag(Player* bot);
bool YoggSaronDraggerWrathHeld(PlayerbotAI* botAI);
void UpdateYoggSaronBeaconDrags(YoggSaronEncounterState& state, PlayerbotAI* botAI);
Unit* YoggSaronBeaconDragGuardian(PlayerbotAI* botAI, bool claim);

bool YoggSaronBeaconDragging(Player* bot);
bool YoggSaronPullsMark(Player* member);

Position const* YoggSaronBeaconStageSpot(Player* bot);
bool YoggSaronBeaconStageWalking(Player* bot);

Position const& YoggSaronBeaconDragSpot(Player* bot);
Position const& YoggSaronBeaconReachSpot(Player* bot);
bool YoggSaronBeaconTauntSent(Player* bot);

struct YoggSaronHunterStand
{
    Position spot;
    bool lane = false;
    bool walk = false;
    char const* shot = nullptr;
};
YoggSaronHunterStand YoggSaronBeaconHunterStand(PlayerbotAI* botAI, Unit* mark, uint32 leftMs);

Unit* YoggSaronBeaconReturning(Player* bot);

uint8 YoggSaronLooseGuardianTier(Player* bot, Unit* guardian);

Unit* YoggSaronHealedGuardianOn(PlayerbotAI* botAI, Player* victim);

Player* YoggSaronBeaconExternalVictim(PlayerbotAI* botAI);

bool YoggSaronBeaconImmunityHeld(PlayerbotAI* botAI);
bool YoggSaronPaladinSacrificeHeld(PlayerbotAI* botAI);

bool YoggSaronBeaconHunterHold(PlayerbotAI* botAI);
Unit* YoggSaronHunterDeterrenceMark(PlayerbotAI* botAI);
float YoggSaronHunterDeterrenceHeading(PlayerbotAI* botAI, Unit* mark);

bool YoggSaronBeaconBearHeld(PlayerbotAI* botAI);

bool YoggSaronInBearForm(Player* druid);
bool YoggSaronBearReady(Player* druid);

bool YoggSaronDrainLifeChannelling(Unit* guardian);
Spell* YoggSaronDrainLifeKickable(Unit* guardian);
bool YoggSaronHealingCut(Unit* guardian);
bool YoggSaronBeaconHealOn(Unit* guardian);
void YoggSaronTickBeacon(YoggSaronEncounterState& state, PlayerbotAI* botAI);
}

#endif
