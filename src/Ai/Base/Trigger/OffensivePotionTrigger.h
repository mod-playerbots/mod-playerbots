/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OFFENSIVEPOTIONTRIGGER_H
#define PLAYERBOTS_OFFENSIVEPOTIONTRIGGER_H

#include "Trigger.h"

class PlayerbotAI;

class OffensivePotionTrigger : public Trigger
{
public:
    OffensivePotionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "offensive potion", 1 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

#endif
