/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDACTIONS_ALGALON_H
#define PLAYERBOTS_ULDACTIONS_ALGALON_H

#include "Action.h"
#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Position.h"
#include "RaidRedirectThreat.h"
#include "UldTriggers.h"
#include "Vehicle.h"

class AlgalonBerserkHoldAction : public Action
{
public:
    static constexpr char const* Name = "algalon berserk hold action";

    AlgalonBerserkHoldAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonBigBangSoakAction : public Action
{
public:
    static constexpr char const* Name = "algalon big bang soak action";

    AlgalonBigBangSoakAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonBigBangExternalAction : public Action
{
public:
    static constexpr char const* Name = "algalon big bang external action";

    AlgalonBigBangExternalAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonSoakerPrepAction : public Action
{
public:
    static constexpr char const* Name = "algalon soaker prep action";

    AlgalonSoakerPrepAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonSoakerRescueAction : public Action
{
public:
    static constexpr char const* Name = "algalon soaker rescue action";

    AlgalonSoakerRescueAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonTankHealAction : public Action
{
public:
    static constexpr char const* Name = "algalon tank heal action";

    AlgalonTankHealAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonHealerFirstAction : public Action
{
public:
    static constexpr char const* Name = "algalon healer first action";

    AlgalonHealerFirstAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonTankBeaconAction : public Action
{
public:
    static constexpr char const* Name = "algalon tank beacon action";

    AlgalonTankBeaconAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonTankDefensiveAction : public Action
{
public:
    static constexpr char const* Name = "algalon tank defensive action";

    AlgalonTankDefensiveAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonExplosionCoverAction : public Action
{
public:
    static constexpr char const* Name = "algalon explosion cover action";

    AlgalonExplosionCoverAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonExplosionPersonalAction : public Action
{
public:
    static constexpr char const* Name = "algalon explosion personal action";

    AlgalonExplosionPersonalAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonShadowAuraAction : public Action
{
public:
    static constexpr char const* Name = "algalon shadow aura action";

    AlgalonShadowAuraAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonFireTotemAction : public Action
{
public:
    static constexpr char const* Name = "algalon fire totem action";

    AlgalonFireTotemAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonLightJudgeAction : public Action
{
public:
    static constexpr char const* Name = "algalon light judge action";

    AlgalonLightJudgeAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonBigBangHideAction : public MovementAction
{
public:
    static constexpr char const* Name = "algalon big bang hide action";

    AlgalonBigBangHideAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    Position _walk;
};

class AlgalonCosmicSmashAction : public MovementAction
{
public:
    static constexpr char const* Name = "algalon cosmic smash action";

    AlgalonCosmicSmashAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    Position _walk;
};

class AlgalonLeaveBlackHoleAction : public MovementAction
{
public:
    static constexpr char const* Name = "algalon leave black hole action";

    AlgalonLeaveBlackHoleAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    Position _walk;
};

class AlgalonYieldBossAction : public Action
{
public:
    static constexpr char const* Name = "algalon yield boss action";

    AlgalonYieldBossAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonThreatRedirectAction : public RaidRedirectThreatAction
{
public:
    static constexpr char const* Name = "algalon threat redirect action";

    AlgalonThreatRedirectAction(PlayerbotAI* botAI) : RaidRedirectThreatAction(botAI, Name) {}

protected:
    Player* GetRedirectTank() override;
    Unit* GetThreatDumpTarget() override;
};

class AlgalonTakeBossAction : public AttackAction
{
public:
    AlgalonTakeBossAction(PlayerbotAI* botAI, char const* name) : AttackAction(botAI, name) {}
    bool Execute(Event event) override;
};

class AlgalonTankPickupAction : public AlgalonTakeBossAction
{
public:
    static constexpr char const* Name = "algalon tank pickup action";

    AlgalonTankPickupAction(PlayerbotAI* botAI) : AlgalonTakeBossAction(botAI, Name) {}
};

class AlgalonPhasePunchSwapAction : public AlgalonTakeBossAction
{
public:
    static constexpr char const* Name = "algalon phase punch swap action";

    AlgalonPhasePunchSwapAction(PlayerbotAI* botAI) : AlgalonTakeBossAction(botAI, Name) {}
};

class AlgalonConstellationTauntAction : public AttackAction
{
public:
    static constexpr char const* Name = "algalon constellation taunt action";

    AlgalonConstellationTauntAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonOffTankTauntAction : public Action
{
public:
    static constexpr char const* Name = "algalon off tank taunt action";

    AlgalonOffTankTauntAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonDarkMatterTankAction : public AttackAction
{
public:
    static constexpr char const* Name = "algalon dark matter tank action";

    AlgalonDarkMatterTankAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonConstellationKiteAction : public MovementAction
{
public:
    static constexpr char const* Name = "algalon constellation kite action";

    AlgalonConstellationKiteAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    Position _walk;
};

class AlgalonStarTeamAction : public AttackAction
{
public:
    static constexpr char const* Name = "algalon star team action";

    AlgalonStarTeamAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonStarMarkAction : public Action
{
public:
    static constexpr char const* Name = "algalon star mark action";

    AlgalonStarMarkAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class AlgalonRebirthFormAction : public Action
{
public:
    static constexpr char const* Name = "algalon rebirth form action";

    AlgalonRebirthFormAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;

private:
    uint32 _droppedMs = 0;
};

class AlgalonRaidPositionAction : public MovementAction
{
public:
    static constexpr char const* Name = "algalon raid position action";

    AlgalonRaidPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    bool _slotReached = false;
};

#endif
