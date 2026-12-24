/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusHealing.h"

#include <algorithm>

#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
uint32 IncinerateAbsorbLeft(Unit* unit)
{
    Aura* aura = unit ? unit->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_INCINERATE_FLESH, unit)) : nullptr;
    AuraEffect* absorb = aura ? aura->GetEffect(EFFECT_0) : nullptr;
    if (!absorb || absorb->GetAuraType() != SPELL_AURA_SCHOOL_HEAL_ABSORB)
        return 0;

    return static_cast<uint32>(std::max(absorb->GetAmount(), 0));
}

Unit* IncinerateFleshTargetFor(Player* bot)
{
    if (!StateOf(bot))
        return nullptr;

    thread_local ToCGroupMemo<ObjectGuid> incinerateTarget;
    ObjectGuid const guid = incinerateTarget.Get(bot, [bot](ObjectGuid& lowest)
    {
        for (Player* member : AliveMembersOnMap(bot))
            if (HasIncinerateFlesh(member) && (lowest.IsEmpty() || member->GetGUID() < lowest))
                lowest = member->GetGUID();
    });

    return guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
}

Unit* GetIncinerateFleshTarget(PlayerbotAI* botAI)
{
    return botAI ? IncinerateFleshTargetFor(botAI->GetBot()) : nullptr;
}
}
