/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESMULTIPLIERS_H
#define _PLAYERBOT_DRAKESMULTIPLIERS_H

#include "DrakesCommon.h"
#include "Multiplier.h"

#include <string>

class DrakeTankLockMultiplier : public Multiplier
{
public:
    DrakeTankLockMultiplier(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : Multiplier(botAI, name), _drake(drake) {}
    float GetValue(Action* action) override;

private:
    OsDrakes::SoloDrake _drake;
};

#endif
