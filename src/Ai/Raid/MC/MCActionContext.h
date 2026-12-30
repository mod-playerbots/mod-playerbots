/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MCACTIONCONTEXT_H
#define PLAYERBOTS_MCACTIONCONTEXT_H

#include "Action.h"
#include "BossAuraActions.h"
#include "MCActions.h"
#include "NamedObjectContext.h"

class RaidMcActionContext : public NamedObjectContext<Action>
{
public:
    RaidMcActionContext()
    {
        Register<BossShadowResistanceAction>("mc lucifron shadow resistance", "lucifron");
        Register<BossFireResistanceAction>("mc magmadar fire resistance", "magmadar");
        Register<BossShadowResistanceAction>("mc gehennas shadow resistance", "gehennas");
        Register<BossFireResistanceAction>("mc garr fire resistance", "garr");
        Register<BossFireResistanceAction>("mc baron geddon fire resistance", "baron geddon");
        Register<McMoveFromGroupAction>("mc move from group");
        Register<McMoveFromBaronGeddonAction>("mc move from baron geddon");
        Register<McShazzrahMoveAwayAction>("mc shazzrah move away");
        Register<BossFireResistanceAction>(
            "mc sulfuron harbinger fire resistance", "sulfuron harbinger");
        Register<BossFireResistanceAction>(
            "mc golemagg fire resistance", "golemagg the incinerator");
        Register<McGolemaggMarkBossAction>("mc golemagg mark boss");
        Register<McGolemaggMainTankAttackGolemaggAction>("mc golemagg main tank attack golemagg");
        Register<McGolemaggAssistTankAttackCoreRagerAction>(
            "mc golemagg assist tank attack core rager");
        Register<BossShadowResistanceAction>(
            "mc majordomo shadow resistance", "majordomo executus");
        Register<BossFireResistanceAction>("mc ragnaros fire resistance", "ragnaros");
        Register<McCoreHoundMarkAction>("mc core hound mark");
        Register<McMoveFromLavaAction>("mc move from lava");
        Register<McGolemaggBackOffAction>("mc golemagg back off");
        Register<McGolemaggHealerPositionAction>("mc golemagg healer position");
        Register<McMajordomoStopAttackAction>("mc majordomo stop attack");
    }
};

#endif
