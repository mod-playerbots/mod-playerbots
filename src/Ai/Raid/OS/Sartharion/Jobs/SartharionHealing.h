/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONHEALING_H
#define _PLAYERBOT_SARTHARIONHEALING_H

#include "SartharionCommon.h"

namespace OsSartharion
{
inline constexpr uint32 SPELL_BEACON_OF_LIGHT = 53563;
inline constexpr uint32 SPELL_GUARDIAN_SPIRIT = 47788;

Player* BeaconDutyBot(Player* bot);
bool BeaconOnMainTank(PlayerbotAI* botAI);
Player* BeaconDueOn(PlayerbotAI* botAI);

struct WaveHotCast
{
    Player* tank = nullptr;
    uint32 spellId = 0;
};

WaveHotCast WaveHotFor(PlayerbotAI* botAI);

bool GuardianSpiritKept(PlayerbotAI* botAI);
Player* GuardianSpiritDueOn(PlayerbotAI* botAI);
void InterruptForGuardianSpirit(Player* bot);
}

#endif
