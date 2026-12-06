/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyDefensives.h"

#include "IronAssemblyCommon.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidDefensive.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "UldScripts.h"
#include "Unit.h"

#include <algorithm>
#include <cstdio>

namespace UldIronAssembly
{
static float IronAssemblyFusionPunchLanding(Unit* steelbreaker, Player* bot, SpellInfo const* punch)
{
    SpellEffectInfo const& hit = punch->Effects[EFFECT_0];
    float const raw = static_cast<float>(hit.BasePoints + std::max(hit.DieSides, 1));
    float const done =
        steelbreaker->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, SPELL_SCHOOL_MASK_NATURE);
    float const resist = Unit::GetEffectiveResistChance(steelbreaker, SPELL_SCHOOL_MASK_NATURE, bot, punch);
    float const taken =
        bot->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, SPELL_SCHOOL_MASK_NATURE);
    return raw * done * (1.0f - resist) * taken;
}

uint32 IronAssemblyFusionPunchIncomingMs(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !PlayerbotAI::IsTank(bot) || !IronAssemblyFormationActive(botAI))
        return 0;

    Unit* steelbreaker = GetIronAssemblyMember(botAI, NPC_STEELBREAKER);
    Spell* punch = steelbreaker ? steelbreaker->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    SpellInfo const* info = punch ? punch->GetSpellInfo() : nullptr;
    if (!info || punch->m_targets.GetUnitTarget() != bot ||
        (info->Id != SPELL_FUSION_PUNCH_10_MAN && info->Id != SPELL_FUSION_PUNCH_25_MAN))
    {
        return 0;
    }

    uint32 const remainingMs = static_cast<uint32>(std::max(punch->GetCastTimeRemaining(), 1));
    if (remainingMs > ULDUAR_IRON_ASSEMBLY_FUSION_PUNCH_DECIDE_MS)
        return 0;

    float const expected = IronAssemblyFusionPunchLanding(steelbreaker, bot, info);
    float const floor = bot->GetMaxHealth() * RAID_DEFENSIVE_FLOOR_PCT / 100.0f;
    bool const under = static_cast<float>(bot->GetHealth()) - expected < floor;

    return under ? remainingMs : 0;
}

bool IsIronAssemblyFusionPunchDefensiveDue(PlayerbotAI* botAI, Player* bot)
{
    uint32 const needMs = IronAssemblyFusionPunchIncomingMs(botAI, bot);
    return needMs && NextMagicDefensive(botAI, bot, needMs);
}
}
