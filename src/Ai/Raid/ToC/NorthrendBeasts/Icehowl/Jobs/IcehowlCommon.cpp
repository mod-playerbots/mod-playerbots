/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlCommon.h"

#include "SpellMgr.h"
#include "Unit.h"

namespace ToCNorthrendBeasts
{
bool IsIcehowlStaggered(Unit* icehowl) { return icehowl && icehowl->HasAura(SPELL_STAGGERED_DAZE); }

bool HasIcehowlFrothingRage(Unit* icehowl)
{
    return icehowl && icehowl->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_FROTHING_RAGE, icehowl));
}
}
