/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLTRIGGERS_H
#define PLAYERBOTS_BWLTRIGGERS_H

#include "Trigger.h"

// General

class BwlSuppressionDeviceTrigger : public Trigger
{
public:
    BwlSuppressionDeviceTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl suppression device") {}
    bool IsActive() override;
};

// Razorgore the Untamed

class BwlRazorgoreNotMindControlledTrigger : public Trigger
{
public:
    BwlRazorgoreNotMindControlledTrigger(PlayerbotAI* botAI, std::string const& name = "bwl razorgore not mind controlled") : Trigger(botAI, name) {}
    bool IsActive() override;
};

// Vaelastrasz the Corrupt

class BwlVaelastraszPositioningTrigger : public Trigger
{
public:
    BwlVaelastraszPositioningTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl vaelastrasz positioning") {}
    bool IsActive() override;
};

class BwlVaelastraszBurningAdrenalineTrigger : public Trigger
{
public:
    BwlVaelastraszBurningAdrenalineTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl vaelastrasz burning adrenaline") {}
    bool IsActive() override;
};

// Broodlord Lashlayer

class BwlBroodlordRangedTooCloseTrigger : public Trigger
{
public:
    BwlBroodlordRangedTooCloseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl broodlord ranged too close") {}
    bool IsActive() override;
};

// Firemaw / Ebonroc / Flamegor

class BwlBlackDrakeNotVictimTrigger : public Trigger
{
public:
    BwlBlackDrakeNotVictimTrigger(PlayerbotAI* botAI, std::string bossName)
        : Trigger(botAI, "bwl " + bossName + " not victim"),
          bossName(std::move(bossName)) {}
    bool IsActive() override;

private:
    const std::string bossName;
};

class BwlEbonrocShadowTankSwapTrigger : public Trigger
{
public:
    BwlEbonrocShadowTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl ebonroc shadow tank swap") {}
    bool IsActive() override;
};

// Chromaggus

class BwlAfflictionBronzeTrigger : public Trigger
{
public:
    BwlAfflictionBronzeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl affliction bronze") {}
    bool IsActive() override;
};

// Nefarian

class BwlNefarianPositioningTrigger : public Trigger
{
public:
    BwlNefarianPositioningTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl nefarian positioning") {}
    bool IsActive() override;
};

class BwlNefarianWildMagicTrigger : public Trigger
{
public:
    BwlNefarianWildMagicTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl nefarian wild magic") {}
    bool IsActive() override;
};

class BwlNefarianCorruptedTotemTrigger : public Trigger
{
public:
    BwlNefarianCorruptedTotemTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl nefarian corrupted totem", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

// Trash

class BwlDeathTalonWyrmguardTrackTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardTrackTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl death talon wyrmguard track") {}
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardPullTaggedTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardPullTaggedTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard pull tagged")
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardResetTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardResetTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard reset", 5 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardMarkTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardMarkTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard mark", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardHoldActiveTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardHoldActiveTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard hold active", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardTakeTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardTakeTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard take", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardTankSpreadTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardTankSpreadTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard tank spread") {}
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardPullBackTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardPullBackTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard pull back") {}
    bool IsActive() override;
};

// The main tank tells the leader what the pull waits for.
class BwlDeathTalonWyrmguardEbonrocCallTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardEbonrocCallTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard ebonroc call", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

// A bot that waits is not at its wait point, or still moves.
class BwlDeathTalonWyrmguardWaitFollowTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardWaitFollowTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard wait follow", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardTakePositionTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardTakePositionTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard take position", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardBearFormTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardBearFormTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard bear form", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardDefensiveStanceTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardDefensiveStanceTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "bwl death talon wyrmguard defensive stance", 1 * IN_MILLISECONDS)
    {
    }
    bool IsActive() override;
};

class BwlDeathTalonWyrmguardRangedTrigger : public Trigger
{
public:
    BwlDeathTalonWyrmguardRangedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bwl death talon wyrmguard ranged") {}
    bool IsActive() override;
};

#endif
