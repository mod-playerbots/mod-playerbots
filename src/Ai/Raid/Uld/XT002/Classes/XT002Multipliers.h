/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMULTIPLIERS_XT002_H
#define PLAYERBOTS_ULDMULTIPLIERS_XT002_H

#include "Define.h"
#include "Multiplier.h"
#include "RaidCombatHelpers.h"
#include "RaidSplash.h"

class XT002BurstWindowMultiplier : public Multiplier
{
public:
    XT002BurstWindowMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "xt002 burst window") {}
    float GetValue(Action* action) override;

private:
    struct Window
    {
        bool allowAll;
        bool allowLust;
    };

    struct Facts
    {
        bool burst = false;
        bool lust = false;
    };

    Window EvaluateWindow();

    uint32 cachedAtMs = 0;
    Window cachedValue = {true, true};
    RaidActionCache<Facts> _facts;
};

class XT002TargetGuardMultiplier : public Multiplier
{
public:
    XT002TargetGuardMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "xt002 target guard") {}
    float GetValue(Action* action) override;

private:
    struct Facts
    {
        bool movement = false;
        bool attack = false;
        bool genericRedirect = false;
        bool genericAvoidAoe = false;
        bool reachSpell = false;
        bool immunitySpell = false;
        bool dpsAssist = false;
        bool tankAssist = false;
        bool heal = false;
        bool encounterMover = false;
        bool retarget = false;
    };

    RaidActionCache<Facts> _facts;
};

class XT002ThreatBrakeMultiplier : public Multiplier
{
public:
    XT002ThreatBrakeMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "xt002 threat brake") {}
    float GetValue(Action* action) override;

private:
    RaidSplashCache _splash;
};

#endif
