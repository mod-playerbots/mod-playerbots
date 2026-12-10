
#ifndef PLAYERBOTS_RAIDTOCTRIGGERS_H
#define PLAYERBOTS_RAIDTOCTRIGGERS_H

#include "GenericTriggers.h"
#include "Trigger.h"

class PlayerbotAI;

class TocChampionsChasedTrigger : public Trigger
{
public:
    TocChampionsChasedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc champions chased", 1) {}
    bool IsActive() override;
};

class TocTwinValkyrFightTrigger : public Trigger
{
public:
    TocTwinValkyrFightTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc twin valkyr fight", 1) {}
    bool IsActive() override;
};

class TocIcehowlChargeTrigger : public Trigger
{
public:
    TocIcehowlChargeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc icehowl charge", 1) {}
    bool IsActive() override;
};

class TocGormokTankSwapTrigger : public TankSwapTriggerBase
{
public:
    TocGormokTankSwapTrigger(PlayerbotAI* botAI)
        : TankSwapTriggerBase(botAI, "toc gormok tank swap", 66636, 3, "gormok the impaler")
    {
    }
};

class TocBurningBileTrigger : public Trigger
{
public:
    TocBurningBileTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc burning bile", 1) {}
    bool IsActive() override;
};

class TocAnubSubmergeTrigger : public Trigger
{
public:
    TocAnubSubmergeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc anub submerge", 1) {}
    bool IsActive() override;
};

class TocJaraxxusAddsTrigger : public Trigger
{
public:
    TocJaraxxusAddsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc jaraxxus adds", 1) {}
    bool IsActive() override;
};

class TocJaraxxusNetherPowerTrigger : public Trigger
{
public:
    TocJaraxxusNetherPowerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toc jaraxxus nether power", 1) {}
    bool IsActive() override;
};

#endif
