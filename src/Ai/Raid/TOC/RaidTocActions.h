
#ifndef PLAYERBOTS_RAIDTOCACTIONS_H
#define PLAYERBOTS_RAIDTOCACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "MovementActions.h"

class PlayerbotAI;

class TocTwinValkyrTouchAction : public MovementAction
{
public:
    TocTwinValkyrTouchAction(PlayerbotAI* botAI) : MovementAction(botAI, "toc twin valkyr touch") {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    enum Phase
    {
        PHASE_IDLE,
        PHASE_TO_CLEANSING_PORTAL,
        PHASE_TO_ORIGINAL_PORTAL,
        PHASE_RETURN_TO_SPOT,
    };

    Phase phase = PHASE_IDLE;
        uint32 cleansingPortalEntry = 0;
        uint32 originalPortalEntry = 0;
    Position originalSpot;

    bool HasLightTouch() const;
    bool HasDarkTouch() const;
    bool HasLightEssence() const;
    bool HasDarkEssence() const;
    Unit* FindPortal(uint32 entry) const;
};

class TocOffhealAction : public Action
{
public:
    TocOffhealAction(PlayerbotAI* botAI) : Action(botAI, "toc offheal") {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool HealerHasTouch() const;
    bool GroupHasBetterOffhealer() const;
};

class TocIcehowlDodgeAction : public MovementAction
{
public:
    TocIcehowlDodgeAction(PlayerbotAI* botAI) : MovementAction(botAI, "toc icehowl dodge") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class TocAnubSubmergeAction : public MovementAction
{
public:
    TocAnubSubmergeAction(PlayerbotAI* botAI) : MovementAction(botAI, "toc anub submerge move") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class TocJaraxxusAddsAction : public AttackAction
{
public:
    TocJaraxxusAddsAction(PlayerbotAI* botAI) : AttackAction(botAI, "toc jaraxxus adds") {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    static bool HasInterruptMelee(Player* player);
};

class TocBurningBileAction : public MovementAction
{
public:
    TocBurningBileAction(PlayerbotAI* botAI) : MovementAction(botAI, "toc burning bile") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
