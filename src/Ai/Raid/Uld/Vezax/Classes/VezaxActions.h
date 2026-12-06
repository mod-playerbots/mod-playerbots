/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDACTIONS_VEZAX_H
#define PLAYERBOTS_ULDACTIONS_VEZAX_H

#include "Action.h"
#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldTriggers.h"
#include "Vehicle.h"
#include "VezaxState.h"

class VezaxMarkOfTheFacelessAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax mark of the faceless action";

    VezaxMarkOfTheFacelessAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxMarkOfTheFacelessBreakAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax mark of the faceless break action";

    VezaxMarkOfTheFacelessBreakAction(PlayerbotAI* botAI)
        : MovementAction(botAI, Name)
    {
    }

    bool Execute(Event event) override;
};

class VezaxShadowCrashDodgeAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax shadow crash dodge action";

    VezaxShadowCrashDodgeAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxSearingFlamesInterruptAction : public Action
{
public:
    static constexpr char const* Name = "vezax searing flames interrupt action";

    VezaxSearingFlamesInterruptAction(PlayerbotAI* botAI)
        : Action(botAI, Name)
    {
    }

    bool Execute(Event event) override;
};

class VezaxSurgeOfDarknessAction : public Action
{
public:
    static constexpr char const* Name = "vezax surge of darkness action";

    VezaxSurgeOfDarknessAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxLateSurgeExternalAction : public Action
{
public:
    static constexpr char const* Name = "vezax late surge external action";

    VezaxLateSurgeExternalAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxSaroniteAnimusAction : public AttackAction
{
public:
    static constexpr char const* Name = "vezax saronite animus action";

    VezaxSaroniteAnimusAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxAnimusRedirectAction : public Action
{
public:
    static constexpr char const* Name = "vezax animus redirect action";

    VezaxAnimusRedirectAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxAnimusBringBackAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax animus bring back action";

    VezaxAnimusBringBackAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxAnimusMeleeSpotAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax animus melee spot action";

    VezaxAnimusMeleeSpotAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxShadowCrashSoakAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax shadow crash soak action";

    VezaxShadowCrashSoakAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxHoldTargetAction : public AttackAction
{
public:
    static constexpr char const* Name = "vezax hold target action";

    VezaxHoldTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxDamageHoldAction : public Action
{
public:
    static constexpr char const* Name = "vezax damage hold action";

    VezaxDamageHoldAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class VezaxTankBuffAction : public Action
{
public:
    VezaxTankBuffAction(PlayerbotAI* botAI, std::string const name, std::string const spell)
        : Action(botAI, name), spell(spell)
    {
    }

    bool Execute(Event event) override;

private:
    std::string spell;
};

class VezaxRaidPositionAction : public MovementAction
{
public:
    static constexpr char const* Name = "vezax raid position action";

    VezaxRaidPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;

private:
    bool _slotReached = false;
};

#endif
