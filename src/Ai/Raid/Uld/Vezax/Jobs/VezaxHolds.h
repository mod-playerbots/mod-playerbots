/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXHOLDS_H
#define PLAYERBOTS_ULDVEZAXHOLDS_H

#include "RaidCombatHelpers.h"
#include "VezaxCommon.h"

namespace UldVezax
{
bool HardModePending(Player* bot);
bool DamageHeld(Player* bot);
bool AreaDamageHeld(Player* bot);
bool LustWaitsForTankLead(Player* bot);
bool LooksOffVictim(Player* bot);

bool HushedPetOut(Player* bot);
bool DamageHoldDue(Player* bot);
bool HoldDamage(Player* bot);

bool HoldTargetDue(Player* bot);
bool AttackVezax(RaidTankAction& act, Player* bot);

bool VetoLifeTap(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoCastOutsideField(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoPastHolder(Player* bot, Action* action, RaidSplashCache& splash);

class VezaxDamageHoldMultiplier : public Multiplier
{
public:
    VezaxDamageHoldMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "vezax damage hold multiplier") {}
    float GetValue(Action* action) override;

private:
    enum class Reach : uint8
    {
        None,
        CurrentTarget,
        Area
    };

    RaidActionCache<Reach> _reaches;
};
}

#endif
