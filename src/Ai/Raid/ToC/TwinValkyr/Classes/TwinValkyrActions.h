/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_TOCACTIONS_TWINVALKYR_H
#define PLAYERBOTS_RAID_TOCACTIONS_TWINVALKYR_H

#include "Action.h"
#include "AttackAction.h"
#include "MovementActions.h"
#include "RaidDirectTargeting.h"
#include "RaidRedirectThreat.h"
#include "ToCSharedActions.h"
#include "TwinValkyrOrbs.h"

class TwinValkyrInterruptPactAction : public Action
{
public:
    static constexpr char const* Name = "twin valkyr interrupt pact";

    TwinValkyrInterruptPactAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrEssenceActionBase : public MovementAction
{
public:
    TwinValkyrEssenceActionBase(PlayerbotAI* botAI, std::string const name, bool vortex)
        : MovementAction(botAI, name), _vortex(vortex) {}
    bool Execute(Event event) override;

protected:
    bool AcquireEssence(ToCTwinValkyr::TwinColour colour, ToCTwinValkyr::TwinEssenceReason reason);

private:
    bool const _vortex;
    ToCTwinValkyr::TwinWaitBudget _orbWait;
};

class TwinValkyrSwapEssenceForVortexAction : public TwinValkyrEssenceActionBase
{
public:
    static constexpr char const* Name = "twin valkyr swap essence for vortex";

    TwinValkyrSwapEssenceForVortexAction(PlayerbotAI* botAI) : TwinValkyrEssenceActionBase(botAI, Name, true) {}
};

class TwinValkyrTakeCampEssenceAction : public TwinValkyrEssenceActionBase
{
public:
    static constexpr char const* Name = "twin valkyr take camp essence";

    TwinValkyrTakeCampEssenceAction(PlayerbotAI* botAI) : TwinValkyrEssenceActionBase(botAI, Name, false) {}
};

class TwinValkyrWalkToNextPortalAction : public MovementAction
{
public:
    static constexpr char const* Name = "twin valkyr walk to next portal";

    TwinValkyrWalkToNextPortalAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    ToCTwinValkyr::TwinWaitBudget _orbWait;
};

class TwinValkyrCastOrbCoverAction : public Action
{
public:
    static constexpr char const* Name = "twin valkyr cast orb cover";

    TwinValkyrCastOrbCoverAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrCastVortexDefensiveAction : public Action
{
public:
    static constexpr char const* Name = "twin valkyr cast vortex defensive";

    TwinValkyrCastVortexDefensiveAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrMoveToCampStandAction : public MovementAction
{
public:
    static constexpr char const* Name = "twin valkyr move to camp stand";

    TwinValkyrMoveToCampStandAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    ToCTwinValkyr::TwinWaitBudget _orbWait;
};

class TwinValkyrDodgeOrbAction : public MovementAction
{
public:
    static constexpr char const* Name = "twin valkyr dodge orb";

    TwinValkyrDodgeOrbAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    Position _dodgeSpot;
    uint32 _dodgeSpotMs = 0;
};

class TwinValkyrSoakOrbAction : public MovementAction
{
public:
    static constexpr char const* Name = "twin valkyr soak orb";

    TwinValkyrSoakOrbAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrTankHoldAction : public ToCMainTankHoldAction
{
public:
    TwinValkyrTankHoldAction(PlayerbotAI* botAI, std::string const name) : ToCMainTankHoldAction(botAI, name) {}

protected:
    bool HoldTwin(Unit* twin);

private:
    bool FetchTwin(Unit* twin);
    bool WalkToSpot(Unit* twin);
    bool WalkFacingTwin(Position const& to, Unit* twin);

    bool _spotWalk = false;
    bool _leading = false;
    uint32 _leadReachedMs = 0;
};

class TwinValkyrMainTankHoldLightTwinAction : public TwinValkyrTankHoldAction
{
public:
    static constexpr char const* Name = "twin valkyr main tank hold light twin";

    TwinValkyrMainTankHoldLightTwinAction(PlayerbotAI* botAI) : TwinValkyrTankHoldAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrAssistTankHoldDarkTwinAction : public TwinValkyrTankHoldAction
{
public:
    static constexpr char const* Name = "twin valkyr assist tank hold dark twin";

    TwinValkyrAssistTankHoldDarkTwinAction(PlayerbotAI* botAI) : TwinValkyrTankHoldAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class TwinValkyrRedirectThreatAction : public RaidRedirectThreatAction
{
public:
    static constexpr char const* Name = "twin valkyr redirect threat";

    TwinValkyrRedirectThreatAction(PlayerbotAI* botAI) : RaidRedirectThreatAction(botAI, Name) {}

protected:
    Player* GetRedirectTank() override;
    Unit* GetThreatDumpTarget() override;
};

class TwinValkyrFocusTwinAction : public RaidDirectAttackAction
{
public:
    static constexpr char const* Name = "twin valkyr focus twin";

    TwinValkyrFocusTwinAction(PlayerbotAI* botAI) : RaidDirectAttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

#endif
