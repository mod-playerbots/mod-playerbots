/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_TOCHELPERS_RESISTAURA_H
#define PLAYERBOTS_RAID_TOCHELPERS_RESISTAURA_H

#include "Define.h"
#include "RaidResistAura.h"
#include "ToCData.h"

class PlayerbotAI;

namespace TrialOfTheCrusaderHelpers
{

uint8 ToCResistWantedSchools(PlayerbotAI* botAI, uint8 previous);
bool ToCResistFireWantsMastery(PlayerbotAI* botAI);
bool ToCResistFrostWantsMastery(PlayerbotAI* botAI);

inline constexpr RaidResistAuraConfig TOC_RESIST_AURA{TRIAL_OF_THE_CRUSADER_MAP_ID, &ToCResistWantedSchools,
                                                      &ToCResistFireWantsMastery, &ToCResistFrostWantsMastery};

bool IsToCResistPaladinHolding(PlayerbotAI* botAI);
bool IsToCResistHunterHolding(PlayerbotAI* botAI);

}

#endif
