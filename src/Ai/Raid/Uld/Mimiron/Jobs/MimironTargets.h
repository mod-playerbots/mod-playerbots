/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONTARGETS_H
#define PLAYERBOTS_ULDMIMIRONTARGETS_H

#include "MimironActions.h"
#include "MimironState.h"

namespace UldMimiron
{
std::vector<ObjectGuid> GetMimironKeptFireBots(PlayerbotAI* botAI, Player* bot);
void UpdateFireBots(MimironFightState& state, Player* bot);
void UpdateRendezvous(MimironFightState& state, Player* bot);
bool VetoSplashNearFireBots(Player* bot, Action* action, RaidSplashCache& splash);

bool OwnsTargets(Player* bot);
Unit* Phase4Focus(Player* bot, bool melee);
bool DpsPriorityDue(Player* bot);
bool AttackKillTarget(MimironFighter& fighter, Player* bot);

bool PetControlDue(Player* bot);
bool CommandPet(Player* bot);

float BombBotApproach(Player* bot, Unit* bombBot);
bool SnareDue(Player* bot);
bool SnareBombBot(Player* bot);
}

#endif
