/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDSTRATEGYCONTEXT_H
#define PLAYERBOTS_RAIDSTRATEGYCONTEXT_H

#include "Aq20Strategy.h"
#include "Aq40Strategy.h"
#include "BTStrategy.h"
#include "BWLStrategy.h"
#include "EoEStrategy.h"
#include "GruulStrategy.h"
#include "HyjalStrategy.h"
#include "ICCStrategy.h"
#include "KaraStrategy.h"
#include "MCStrategy.h"
#include "MagStrategy.h"
#include "NaxxStrategy.h"
#include "OSStrategy.h"
#include "OnyStrategy.h"
#include "RSStrategy.h"
#include "SSCStrategy.h"
#include "SWPStrategy.h"
#include "Strategy.h"
#include "TKStrategy.h"
#include "ToCRaidStrategy.h"
#include "UldStrategy.h"
#include "VoAStrategy.h"
#include "ZAStrategy.h"
#include "ZGStrategy.h"

class RaidStrategyContext : public NamedObjectContext<Strategy>
{
public:
    RaidStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        Register<RaidAq20Strategy>("aq20");
        Register<RaidAq40Strategy>("aq40");
        Register<RaidMcStrategy>("moltencore");
        Register<RaidBwlStrategy>("bwl");
        Register<RaidZulGurubStrategy>("zulgurub");
        Register<RaidKarazhanStrategy>("karazhan");
        Register<RaidGruulsLairStrategy>("gruulslair");
        Register<RaidMagtheridonStrategy>("magtheridon");
        Register<RaidNaxxStrategy>("naxx");
        Register<RaidSscStrategy>("ssc");
        Register<RaidTempestKeepStrategy>("tempestkeep");
        Register<RaidHyjalStrategy>("hyjal");
        Register<RaidBlackTempleStrategy>("blacktemple");
        Register<RaidZulAmanStrategy>("zulaman");
        Register<RaidSwpStrategy>("sunwell");
        Register<RaidOsStrategy>("wotlk-os");
        Register<RaidEoEStrategy>("wotlk-eoe");
        Register<RaidVoAStrategy>("voa");
        Register<RaidUlduarStrategy>("ulduar");
        Register<RaidOnyxiaStrategy>("onyxia");
        Register<RaidIccStrategy>("icc");
        Register<RaidRsStrategy>("rs");
        Register<RaidTrialOfTheCrusaderStrategy>("trialofthecrusader");
    }
};

#endif
