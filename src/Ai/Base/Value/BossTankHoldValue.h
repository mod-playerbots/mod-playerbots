/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BOSSTANKHOLDVALUE_H
#define PLAYERBOTS_BOSSTANKHOLDVALUE_H

#include "EncounterHelpers.h"
#include "Value.h"

class PlayerbotAI;

class BossTankHoldValue : public ManualSetValue<EncounterHelpers::BurstHoldState>
{
public:
    BossTankHoldValue(PlayerbotAI* botAI)
        : ManualSetValue<EncounterHelpers::BurstHoldState>(botAI, {}, "boss tank hold") {}
};

#endif
