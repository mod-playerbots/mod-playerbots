/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironRaidCover.h"
#include "MimironActions.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <array>
#include <utility>

namespace UldMimiron
{
namespace
{
constexpr uint32 SPELL_DIVINE_GUARDIAN = 70940;

struct SacrificeWindow
{
    int32 opensMs;
    int32 closesMs;
};

constexpr std::array<SacrificeWindow, 2> PHASE2_SACRIFICES = {{{-700, 3400}, {11700, 16200}}};

int32 SinceBarrage(MimironState const& state)
{
    return static_cast<int32>(getMSTime() - state.fight.barrageEndsMs);
}

uint32 ReadySacrifice(Player* member)
{
    PlayerbotAI* memberAI = member->getClass() == CLASS_PALADIN ? AiOf(member) : nullptr;
    if (!memberAI || !member->IsAlive() || !RaidHasDivineGuardian(member))
        return 0;

    uint32 const spellId = RaidCoverSpellId(memberAI, RaidCover::DivineSacrifice);
    return spellId && member->HasSpell(spellId) && !member->GetSpellHistory()->HasCooldown(spellId) ? spellId : 0;
}

bool DivineGuardianUp(Player* bot)
{
    return bot->HasAura(SPELL_DIVINE_GUARDIAN) ||
           std::ranges::any_of(Raiders(bot), [bot](Player* member)
                               { return member->IsInMap(bot) && member->HasAura(SPELL_DIVINE_GUARDIAN); });
}

Player* SacrificeCaster(Player* bot)
{
    return Lowest(
        LivingRaiders(bot),
        [](Player* member)
        { return ReadySacrifice(member) && member->GetHealthPct() >= ULDUAR_MIMIRON_SACRIFICE_MIN_PCT; },
        [](Player* member) { return std::make_pair(PlayerbotAI::IsTank(member), member->GetGUID()); });
}

bool SacrificeKept(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    MimironState const* state = bot->getClass() == CLASS_PALADIN ? MimironStateOf(bot) : nullptr;
    return state && !view.phase4 && RaidHasDivineGuardian(bot) &&
           (!view.Phase2() || !state->fight.barrageEndsMs ||
            SinceBarrage(*state) < PHASE2_SACRIFICES.back().closesMs || DivineGuardianUp(bot));
}
}

uint8 SacrificeDue(Player* bot)
{
    MimironState const* state = bot->getClass() == CLASS_PALADIN ? MimironStateOf(bot) : nullptr;
    if (!state || !state->fight.barrageEndsMs || !ViewOf(bot).Phase2())
        return 0;

    int32 const since = SinceBarrage(*state);
    uint8 slot = 0;
    for (SacrificeWindow const& window : PHASE2_SACRIFICES)
    {
        ++slot;
        if ((state->fight.sacrificesSpent & (1 << slot)) || since < window.opensMs || since >= window.closesMs)
            continue;

        if (DivineGuardianUp(bot) || SacrificeCaster(bot) != bot)
            return 0;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(ReadySacrifice(bot));
        return info && !bot->GetSpellHistory()->HasGlobalCooldown(info) ? slot : 0;
    }

    return 0;
}

bool CastSacrifice(Player* bot)
{
    uint8 const slot = SacrificeDue(bot);
    if (!slot)
        return false;

    if (MidCast(bot))
        bot->InterruptNonMeleeSpells(false);

    PlayerbotAI* botAI = AiOf(bot);
    if (!botAI->CastSpell(RaidCoverSpellId(botAI, RaidCover::DivineSacrifice), bot))
        return false;

    FinishRaidCover(botAI, RaidCover::DivineSacrifice);
    NoteMimironSacrifice(bot, slot);
    return true;
}

bool RaidDropping(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return ViewOf(bot).Phase2() && AI_VALUE2(uint8, "aoe heal", "low") < ULDUAR_MIMIRON_STORM_COOLDOWN_LOW_COUNT;
}

bool SacrificeHeld(Player* bot) { return SacrificeKept(bot) || RaidDropping(bot); }
}
