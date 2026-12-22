/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTRIGGERS_H
#define _PLAYERBOT_SARTHARIONTRIGGERS_H

#include "Trigger.h"

class SartharionTargetTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion target";

    SartharionTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionOffTankCooldownTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion offtank cooldown";

    SartharionOffTankCooldownTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionMeleePositioningTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion melee positioning";

    SartharionMeleePositioningTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionTsunamiCorridorTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion tsunami corridor";

    SartharionTsunamiCorridorTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionTwilightFissureTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion twilight fissure";

    SartharionTwilightFissureTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionMainTankHoldTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion main tank hold";

    SartharionMainTankHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionDrakeLandingTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion drake landing";

    SartharionDrakeLandingTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionOffTankHoldTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion offtank hold";

    SartharionOffTankHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionRedirectThreatTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion redirect threat";

    SartharionRedirectThreatTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionMainTankCooldownTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion main tank cooldown";

    SartharionMainTankCooldownTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionBeaconTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion beacon";

    SartharionBeaconTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionGuardianSpiritTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion guardian spirit due";

    SartharionGuardianSpiritTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionWaveHotTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion wave hot due";

    SartharionWaveHotTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionMainTankAuraTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion main tank aura";

    SartharionMainTankAuraTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionDemoralizeTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion demoralize due";

    SartharionDemoralizeTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionTranquilizeTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion tranquilize";

    SartharionTranquilizeTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionRaidHoldTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion raid hold";

    SartharionRaidHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionFlankTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion flank";

    SartharionFlankTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionDrakeRearTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion drake rear";

    SartharionDrakeRearTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionTankShapeshiftTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion tank shapeshift";

    SartharionTankShapeshiftTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionOffPlatformTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion off platform";

    SartharionOffPlatformTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionPortalEnterTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion portal enter";

    SartharionPortalEnterTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionRealmDefensiveTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion realm defensive";

    SartharionRealmDefensiveTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionRealmExitTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion realm exit";

    SartharionRealmExitTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class SartharionRealmReengageTrigger : public Trigger
{
public:
    static constexpr char const* Name = "sartharion realm reengage";

    SartharionRealmReengageTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

#endif
