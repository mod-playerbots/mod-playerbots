/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTANKS_H
#define PLAYERBOTS_YOGGSARONTANKS_H

#include <optional>
#include <vector>

#include "ObjectGuid.h"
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
bool IsYoggSaronHoldableGuardian(Unit* unit);
bool YoggSaronTankLeavesDraggedMark(Player* bot, Unit* target);

bool YoggSaronHoldableGuardianWithin(Player* bot, float radius);

GuidVector GetYoggSaronGuardiansInSight(PlayerbotAI* botAI);

bool YoggSaronGuardianLoose(PlayerbotAI* botAI);
bool YoggSaronGuardianLoose(PlayerbotAI* botAI, GuidVector const& guardians);
bool YoggSaronTauntFadesShort(Player* bot, Unit* guardian);

bool YoggSaronGuardianThreatAllows(Player* bot, Unit* guardian, bool holding);

float YoggSaronTankThreatLead(Player* tank, Unit* guardian);

uint32 YoggSaronGuardiansOn(Player* tank);
uint32 YoggSaronPileWeight(Player* tank);

uint32 YoggSaronPileHealedOn(Player* tank);

Position const& YoggSaronPileSpot(Player* tank);
bool YoggSaronPileHolds(Player* bot, Unit* guardian);
bool YoggSaronTankTauntReady(Player* tank, Unit* guardian);
Player* YoggSaronLighterPile(Player* bot, Unit* guardian);

bool YoggSaronTankSwapLive(Player* bot, YoggSaronEncounterState const& state);
void ReleaseYoggSaronTankSwap(YoggSaronEncounterState& state, Player* bot);
Player* YoggSaronTankSwapHolder(PlayerbotAI* botAI);

bool YoggSaronTankShedding(PlayerbotAI* botAI);

bool YoggSaronTankLowHold(Player* bot);

bool YoggSaronTankWrathHeld(PlayerbotAI* botAI);

Player* YoggSaronTankLayOnHandsTarget(PlayerbotAI* botAI);

Player* YoggSaronVigilanceTarget(PlayerbotAI* botAI);

Player* YoggSaronTankRebirthCorpse(PlayerbotAI* botAI);
bool YoggSaronTankRebirthOver(PlayerbotAI* botAI);

struct YoggSaronPileTurnPlan
{
    float heading = 0.0f;
    int before = 0;
    int after = 0;
};

std::vector<float> YoggSaronPileBearings(Player* bot);
std::optional<YoggSaronPileTurnPlan> YoggSaronPileTurn(PlayerbotAI* botAI);
Unit* YoggSaronPileTarget(Player* bot, std::vector<Unit*> const& candidates, Unit* current);
}

#endif
