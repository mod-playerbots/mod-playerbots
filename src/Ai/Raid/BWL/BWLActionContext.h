/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLACTIONCONTEXT_H
#define PLAYERBOTS_BWLACTIONCONTEXT_H

#include "Action.h"
#include "BWLActions.h"
#include "BossAuraActions.h"
#include "NamedObjectContext.h"

class RaidBwlActionContext : public NamedObjectContext<Action>
{
public:
    RaidBwlActionContext()
    {
        Register<BwlOnyxiaScaleCloakAuraCheckAction>("bwl check onyxia scale cloak");
        Register<BwlTurnOffSuppressionDeviceAction>("bwl turn off suppression device");

        Register<BossFireResistanceAction>(
            "bwl razorgore fire resistance", "razorgore the untamed");
        Register<BwlRazorgoreAvoidAoeAction>("bwl razorgore avoid aoe");
        Register<BwlRazorgoreMarkBossAction>("bwl razorgore mark boss");

        Register<BossFireResistanceAction>(
            "bwl vaelastrasz fire resistance", "vaelastrasz the corrupt");
        Register<BwlVaelastraszMoveAwayAction>("bwl vaelastrasz move away");

        Register<BossFireResistanceAction>("bwl broodlord fire resistance", "broodlord lashlayer");
        Register<BwlBroodlordRangedMoveAwayAction>("bwl broodlord ranged move away");

        Register<BossFireResistanceAction>("bwl firemaw fire resistance", "firemaw");
        Register<BwlBlackDrakeAvoidBreathAction>("bwl firemaw avoid breath", "firemaw");
        Register<BwlBlackDrakeAvoidBreathAction>("bwl ebonroc avoid breath", "ebonroc");
        Register<BossFireResistanceAction>("bwl flamegor fire resistance", "flamegor");
        Register<BwlBlackDrakeAvoidBreathAction>("bwl flamegor avoid breath", "flamegor");

        Register<BossFireResistanceAction>("bwl chromaggus fire resistance", "chromaggus");
        Register<BwlUseHourglassSandAction>("bwl use hourglass sand");
        Register<BossRearFlankAction>("bwl nefarian rear flank", "nefarian");
        Register<BwlNefarianKillCorruptedTotemAction>("bwl nefarian kill corrupted totem");

        Register<BwlDeathTalonWyrmguardTrackAction>("bwl death talon wyrmguard track");
        Register<BwlDeathTalonWyrmguardMarkAction>("bwl death talon wyrmguard mark");
        Register<BwlDeathTalonWyrmguardResetAction>("bwl death talon wyrmguard reset");
        Register<BwlDeathTalonWyrmguardHoldSelectAction>("bwl death talon wyrmguard hold select");
        Register<BwlDeathTalonWyrmguardTakeAction>("bwl death talon wyrmguard take");
        Register<BwlDeathTalonWyrmguardTankSpreadAction>("bwl death talon wyrmguard tank spread");
        Register<BwlDeathTalonWyrmguardPullBackAction>("bwl death talon wyrmguard pull back");
        Register<BwlDeathTalonWyrmguardTakePositionAction>(
            "bwl death talon wyrmguard take position");
        Register<BwlDeathTalonWyrmguardWaitFollowAction>("bwl death talon wyrmguard wait follow");
        Register<BwlDeathTalonWyrmguardReleaseAction>("bwl death talon wyrmguard release");
        Register<BwlDeathTalonWyrmguardEbonrocCallAction>("bwl death talon wyrmguard ebonroc call");
        Register<BwlDeathTalonWyrmguardRangedMoveAwayAction>(
            "bwl death talon wyrmguard ranged move away");
    }
};

#endif
