/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXANIMUS_H
#define PLAYERBOTS_ULDVEZAXANIMUS_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace EncounterHelpers
{
struct BurstHoldState;
}

namespace UldVezax
{
bool VezaxAnimusDue(PlayerbotAI* botAI);
bool TryGetVezaxAnimusAge(PlayerbotAI* botAI, uint32& ageMs);
char const* VezaxAnimusRedirectSpell(Player* bot);
bool IsVezaxAnimusOnBot(Player* bot);
bool VezaxAnimusPhaseActive(PlayerbotAI* botAI);
bool VezaxTargetingAnimus(PlayerbotAI* botAI);
bool VezaxAnimusOffAnchor(PlayerbotAI* botAI);
float VezaxMeleeHoldDistance(Player* bot, Unit* vezax);
bool TryGetVezaxAnimusMeleeSpot(Player* bot, Unit* animus, Position& spot);

bool IsVezaxAnimusSwitchDue(PlayerbotAI* botAI, Player* bot, EncounterHelpers::BurstHoldState& tankHold);
bool IsVezaxAnimusRedirectDue(PlayerbotAI* botAI, Player* bot);
bool IsVezaxAnimusBringBackDue(Player* bot);
bool IsVezaxAnimusMeleeSpotDue(PlayerbotAI* botAI, Player* bot);
}

#endif
