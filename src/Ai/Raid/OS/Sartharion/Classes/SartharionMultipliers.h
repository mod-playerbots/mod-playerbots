/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONMULTIPLIERS_H
#define _PLAYERBOT_SARTHARIONMULTIPLIERS_H

#include "Multiplier.h"
#include "RaidSplash.h"

class SartharionMainTankTargetMultiplier : public Multiplier
{
public:
    SartharionMainTankTargetMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion main tank target") {}
    float GetValue(Action* action) override;
};

class SartharionOffTankBossMultiplier : public Multiplier
{
public:
    SartharionOffTankBossMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion off-tank boss lock") {}
    float GetValue(Action* action) override;
};

class SartharionRearFlankMultiplier : public Multiplier
{
public:
    SartharionRearFlankMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion rear flank veto") {}
    float GetValue(Action* action) override;
};

class SartharionBossReachMultiplier : public Multiplier
{
public:
    SartharionBossReachMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion boss reach veto") {}
    float GetValue(Action* action) override;
};

class SartharionMainTankForbearanceMultiplier : public Multiplier
{
public:
    SartharionMainTankForbearanceMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion main tank forbearance")
    {
    }
    float GetValue(Action* action) override;
};

class SartharionThreatBrakeMultiplier : public Multiplier
{
public:
    SartharionThreatBrakeMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion threat brake") {}
    float GetValue(Action* action) override;

private:
    RaidSplashCache _splash;
};

class SartharionHealerTormentMultiplier : public Multiplier
{
public:
    SartharionHealerTormentMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion healer torment hold") {}
    float GetValue(Action* action) override;
};

class SartharionWhelpSplashMultiplier : public Multiplier
{
public:
    SartharionWhelpSplashMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sartharion whelp splash hold") {}
    float GetValue(Action* action) override;

private:
    RaidSplashCache _splash;
};

#endif
