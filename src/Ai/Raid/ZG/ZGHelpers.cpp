/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGHelpers.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThreatHelpers.h"

namespace ZulGurubHelpers
{
bool IsGazedByMandokir(Player* bot)
{
    uint32 const gaze = static_cast<uint32>(ZulGurubSpells::SPELL_THREATENING_GAZE);
    if (bot->HasAura(gaze))
        return true;

    Unit* mandokir = FindThreatTarget(bot, "bloodlord mandokir");
    Spell const* spell = mandokir ? mandokir->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return spell && spell->GetSpellInfo()->Id == gaze && spell->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}
}  // namespace ZulGurubHelpers
