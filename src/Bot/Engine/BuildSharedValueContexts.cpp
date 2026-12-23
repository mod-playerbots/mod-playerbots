/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AiObjectContext.h"
#include "Aq40ValueContext.h"
#include "BTValueContext.h"
#include "GDValueContext.h"
#include "GruulValueContext.h"
#include "HyjalValueContext.h"
#include "KaraValueContext.h"
#include "MagValueContext.h"
#include "MaraValueContext.h"
#include "MechValueContext.h"
#include "MgTValueContext.h"
#include "SSCValueContext.h"
#include "SWPValueContext.h"
#include "TKValueContext.h"
#include "UBValueContext.h"
#include "UldValueContext.h"
#include "ZAValueContext.h"
#include "ValueContext.h"

void AiObjectContext::BuildSharedValueContexts(
    SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    valueContexts.Add(new ValueContext());
    valueContexts.Add(new RaidAq40ValueContext());
    valueContexts.Add(new RaidBlackTempleValueContext());
    valueContexts.Add(new RaidGruulsLairValueContext());
    valueContexts.Add(new RaidHyjalValueContext());
    valueContexts.Add(new RaidKarazhanValueContext());
    valueContexts.Add(new RaidMagtheridonValueContext());
    valueContexts.Add(new RaidSscValueContext());
    valueContexts.Add(new RaidSwpValueContext());
    valueContexts.Add(new RaidTempestKeepValueContext());
    valueContexts.Add(new RaidZulAmanValueContext());
    valueContexts.Add(new VanillaDungeonMaraudonValueContext());
    valueContexts.Add(new TbcDungeonMechValueContext());
    valueContexts.Add(new TbcDungeonMgTValueContext());
    valueContexts.Add(new TbcDungeonUnderbogValueContext());
    valueContexts.Add(new WotlkDungeonGDValueContext());
    valueContexts.Add(new RaidUlduarValueContext());
}
