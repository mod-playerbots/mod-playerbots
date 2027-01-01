/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXBURST_H
#define PLAYERBOTS_ULDVEZAXBURST_H

#include "Multiplier.h"
#include "RaidCombatHelpers.h"
#include <string>

namespace UldVezax
{
class VezaxBurstForAnimusMultiplier : public Multiplier
{
public:
    VezaxBurstForAnimusMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "vezax burst for the animus multiplier") {}
    float GetValue(Action* action) override;

private:
    RaidActionCache<std::string> _burstNames;
};
}

#endif
