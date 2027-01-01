/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MCTRIGGERCONTEXT_H
#define PLAYERBOTS_MCTRIGGERCONTEXT_H

#include "BossAuraTriggers.h"
#include "MCTriggers.h"
#include "NamedObjectContext.h"

class RaidMcTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidMcTriggerContext()
    {
        Register<BossShadowResistanceTrigger>("mc lucifron shadow resistance", "lucifron");
        Register<BossFireResistanceTrigger>("mc magmadar fire resistance", "magmadar");
        Register<BossShadowResistanceTrigger>("mc gehennas shadow resistance", "gehennas");
        Register<BossFireResistanceTrigger>("mc garr fire resistance", "garr");
        Register<BossFireResistanceTrigger>("mc baron geddon fire resistance", "baron geddon");
        Register<McLivingBombDebuffTrigger>("mc living bomb debuff");
        Register<McBaronGeddonInfernoTrigger>("mc baron geddon inferno");
        Register<McShazzrahRangedTrigger>("mc shazzrah ranged");
        Register<BossFireResistanceTrigger>(
            "mc sulfuron harbinger fire resistance", "sulfuron harbinger");
        Register<BossFireResistanceTrigger>(
            "mc golemagg fire resistance", "golemagg the incinerator");
        Register<McGolemaggMarkBossTrigger>("mc golemagg mark boss");
        Register<McGolemaggIsMainTankTrigger>("mc golemagg is main tank");
        Register<McGolemaggIsAssistTankTrigger>("mc golemagg is assist tank");
        Register<BossShadowResistanceTrigger>(
            "mc majordomo shadow resistance", "majordomo executus");
        Register<BossFireResistanceTrigger>("mc ragnaros fire resistance", "ragnaros");
        Register<McCoreHoundMarkTrigger>("mc core hound mark");
        Register<McInLavaTrigger>("mc in lava");
        Register<McGolemaggMagmaSplashTrigger>("mc golemagg magma splash");
        Register<McGolemaggIsHealerTrigger>("mc golemagg is healer");
        Register<McMajordomoDamageShieldTrigger>("mc majordomo damage shield");
    }
};

#endif
