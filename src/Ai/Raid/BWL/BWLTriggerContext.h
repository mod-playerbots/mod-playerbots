/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLTRIGGERCONTEXT_H
#define PLAYERBOTS_BWLTRIGGERCONTEXT_H

#include "BWLTriggers.h"
#include "BossAuraTriggers.h"
#include "NamedObjectContext.h"

class RaidBwlTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidBwlTriggerContext()
    {
        Register<BwlSuppressionDeviceTrigger>("bwl suppression device");

        Register<BossFireResistanceTrigger>(
            "bwl razorgore fire resistance", "razorgore the untamed");
        Register<BwlRazorgoreNotMindControlledTrigger>("bwl razorgore not mind controlled");

        Register<BossFireResistanceTrigger>(
            "bwl vaelastrasz fire resistance", "vaelastrasz the corrupt");
        Register<BwlVaelastraszPositioningTrigger>("bwl vaelastrasz positioning");
        Register<BwlVaelastraszBurningAdrenalineTrigger>("bwl vaelastrasz burning adrenaline");

        Register<BossFireResistanceTrigger>("bwl broodlord fire resistance", "broodlord lashlayer");
        Register<BwlBroodlordRangedTooCloseTrigger>("bwl broodlord ranged too close");

        Register<BossFireResistanceTrigger>("bwl firemaw fire resistance", "firemaw");
        Register<BwlBlackDrakeNotVictimTrigger>("bwl firemaw not victim", "firemaw");
        Register<BwlBlackDrakeNotVictimTrigger>("bwl ebonroc not victim", "ebonroc");
        Register<BwlEbonrocShadowTankSwapTrigger>("bwl ebonroc shadow tank swap");
        Register<BossFireResistanceTrigger>("bwl flamegor fire resistance", "flamegor");
        Register<BwlBlackDrakeNotVictimTrigger>("bwl flamegor not victim", "flamegor");

        Register<BossFireResistanceTrigger>("bwl chromaggus fire resistance", "chromaggus");
        Register<BwlAfflictionBronzeTrigger>("bwl affliction bronze");

        Register<BwlNefarianPositioningTrigger>("bwl nefarian positioning");
        Register<BwlNefarianWildMagicTrigger>("bwl nefarian wild magic");
        Register<BwlNefarianCorruptedTotemTrigger>("bwl nefarian corrupted totem");

        Register<BwlDeathTalonWyrmguardTrackTrigger>("bwl death talon wyrmguard track");
        Register<BwlDeathTalonWyrmguardPullTaggedTrigger>("bwl death talon wyrmguard pull tagged");
        Register<BwlDeathTalonWyrmguardMarkTrigger>("bwl death talon wyrmguard mark");
        Register<BwlDeathTalonWyrmguardResetTrigger>("bwl death talon wyrmguard reset");
        Register<BwlDeathTalonWyrmguardHoldActiveTrigger>("bwl death talon wyrmguard hold active");
        Register<BwlDeathTalonWyrmguardTakeTrigger>("bwl death talon wyrmguard take");
        Register<BwlDeathTalonWyrmguardTankSpreadTrigger>("bwl death talon wyrmguard tank spread");
        Register<BwlDeathTalonWyrmguardPullBackTrigger>("bwl death talon wyrmguard pull back");
        Register<BwlDeathTalonWyrmguardTakePositionTrigger>(
            "bwl death talon wyrmguard take position");
        Register<BwlDeathTalonWyrmguardWaitFollowTrigger>("bwl death talon wyrmguard wait follow");
        Register<BwlDeathTalonWyrmguardEbonrocCallTrigger>(
            "bwl death talon wyrmguard ebonroc call");
        Register<BwlDeathTalonWyrmguardRangedTrigger>("bwl death talon wyrmguard ranged");
        Register<BwlDeathTalonWyrmguardBearFormTrigger>("bwl death talon wyrmguard bear form");
        Register<BwlDeathTalonWyrmguardDefensiveStanceTrigger>(
            "bwl death talon wyrmguard defensive stance");
    }
};

#endif
