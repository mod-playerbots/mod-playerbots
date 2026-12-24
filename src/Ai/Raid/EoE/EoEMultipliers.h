/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEMULTIPLIERS_H
#define PLAYERBOTS_EOEMULTIPLIERS_H

#include "Multiplier.h"
#include "RaidCombatHelpers.h"
#include "RaidSplash.h"

class MalygosScionTankAssistMultiplier : public Multiplier
{
public:
    MalygosScionTankAssistMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "malygos") {}

    float GetValue(Action* action) override;
};

class MalygosThreatBrakeMultiplier : public Multiplier
{
public:
    MalygosThreatBrakeMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "malygos threat brake") {}

    float GetValue(Action* action) override;

private:
    RaidSplashCache _splash;
};

class MalygosTricksMultiplier : public Multiplier
{
public:
    MalygosTricksMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "malygos tricks on main tank") {}

    float GetValue(Action* action) override;

private:
    RaidActionCache<bool> _tricks;
};

#endif
