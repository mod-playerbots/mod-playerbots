/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONTANKS_H
#define PLAYERBOTS_ULDMIMIRONTANKS_H

#include "MimironCommon.h"

class Spell;

namespace UldMimiron
{
struct MimironFightState;

bool IsMimironTankAnchorSlot(PlayerbotAI* botAI, Player* bot);

bool IsMimironTankDragReady(PlayerbotAI* botAI, Player* bot);
void UpdateMimironTankDrag(MimironFightState& state, PlayerbotAI* botAI, Player* bot);

bool IsMimironBombTank(PlayerbotAI* botAI, Player* bot);
Unit* GetMimironBombBotToTaunt(PlayerbotAI* botAI, Player* bot);

bool IsMimironJunkBotHolder(PlayerbotAI* botAI, Player* bot);
Unit* GetMimironJunkBotHoldTarget(PlayerbotAI* botAI, Player* bot);
Unit* GetMimironJunkBotTaunt(PlayerbotAI* botAI, Player* bot);
bool IsMimironJunkBotHoldDue(PlayerbotAI* botAI, Player* bot);

Unit* GetMimironPhase4TankFocus(PlayerbotAI* botAI, Player* bot);

bool IsMimironPhase4AcuTank(Player* bot);
Unit* GetMimironPhase4AcuTankFocus(PlayerbotAI* botAI, Player* bot);

Spell* GetMimironPlasmaBlastCast(Unit* cannon);

Unit* GetMimironPlasmaVictim(Player* bot);
bool HasMimironTankDefensive(Unit* victim);

bool IsMimironAcuMarkDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironPhase4FocusDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironBombTankHoldDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironBombTankFormDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironPlasmaDefensiveDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironRedirectDue(PlayerbotAI* botAI, Player* bot);
}

#endif
