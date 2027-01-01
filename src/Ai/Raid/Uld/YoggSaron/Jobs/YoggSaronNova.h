/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONNOVA_H
#define PLAYERBOTS_YOGGSARONNOVA_H

#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

std::vector<Creature*> GetYoggSaronNovaThreats(Player* bot, float radius);
bool YoggSaronFervorNovaNear(Player* bot);
bool YoggSaronNovaFrail(Player* bot);
uint32 YoggSaronNovaNeedMs(Player* target, bool now);
bool YoggSaronGuardianDiedWithin(Player* bot, uint32 ms);
ObjectGuid NovaGuardian(Player* bot);
void StampYoggSaronNovaGates(YoggSaronEncounterState& state, Player* bot);
void AppendYoggSaronTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions);
char const* ReadyExternal(Player* bot, Player* victim);

bool YoggSaronNovaHold(Player* bot);
bool YoggSaronShadowAuraHeld(Player* bot);
bool YoggSaronShadowAuraOtherHeld(Player* bot);
bool YoggSaronBattleRezHeld(Player* bot);

bool ShadowAuraDue(Player* bot);
bool NovaRaidCoverDue(Player* bot);
bool CastNovaRaidCover(Player* bot);
bool NovaButtonDue(Player* bot);
bool PressNovaButton(Player* bot);
bool NovaExternalDue(Player* bot);
bool CastNovaExternal(Player* bot);
}

#endif
