/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxSurvival.h"

#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"
#include "VezaxState.h"

#include <utility>

using namespace EncounterHelpers;

namespace UldVezax
{
bool VezaxCarriesProfoundDarkness(PlayerbotAI* botAI)
{
    return botAI->GetBot()->HasAura(SPELL_VEZAX_PROFOUND_DARKNESS);
}

Player* VezaxTankBuffHolder(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN || !PlayerbotAI::IsHeal(bot))
        return nullptr;

    return VezaxMainTankHolder(botAI);
}

Player* VezaxMainTankHolder(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!VezaxEncounterActive(botAI))
        return nullptr;

    Player* holder = GetGroupMainTank(bot);
    if (!holder)
    {
        Unit* victim = GetVezax(botAI)->GetVictim();
        holder = victim ? victim->ToPlayer() : nullptr;
        if (holder && !PlayerbotAI::IsTank(holder))
            holder = nullptr;
    }

    if (!holder || holder == bot || !holder->IsAlive() || !holder->IsInWorld() ||
        holder->GetMapId() != bot->GetMapId())
        return nullptr;

    return holder;
}

bool VezaxHolderTakesTankBuffs(PlayerbotAI* botAI) { return VezaxTankBuffHolder(botAI) != nullptr; }

Player* VezaxTankBuffTarget(PlayerbotAI* botAI, std::string const& spell)
{
    Player* holder = VezaxTankBuffHolder(botAI);
    if (!holder || botAI->HasAura(spell, holder, false, spell == "beacon of light"))
        return nullptr;

    Player* bot = botAI->GetBot();
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !bot->IsWithinDistInMap(holder, info->GetMaxRange(true)) || !bot->IsWithinLOSInMap(holder))
        return nullptr;

    return botAI->CanCastSpell(spell, holder) ? holder : nullptr;
}

bool VezaxLateSurgeRunning(PlayerbotAI* botAI)
{
    Unit* vezax = GetVezax(botAI);
    VezaxEncounterState const* state = VezaxStateOf(botAI);
    return vezax && state && state->animusSurges == ULDUAR_VEZAX_LATE_SURGE &&
           vezax->HasAura(SPELL_VEZAX_SURGE_OF_DARKNESS);
}

bool VezaxHoldsExternalsForLateSurge(PlayerbotAI* botAI)
{
    VezaxEncounterState const* state = VezaxStateOf(botAI);
    if (!state || !state->animusSummoned || state->animusSurges > ULDUAR_VEZAX_LATE_SURGE)
        return false;

    if (state->animusSurges == ULDUAR_VEZAX_LATE_SURGE && !VezaxLateSurgeRunning(botAI))
        return false;

    return VezaxMainTankHolder(botAI) != nullptr;
}

char const* VezaxLateSurgeExternal(PlayerbotAI* botAI, Player*& holder)
{
    static constexpr std::pair<char const*, uint32> externals[] = {
        {"pain suppression", SPELL_VEZAX_PAIN_SUPPRESSION}, {"guardian spirit", SPELL_VEZAX_GUARDIAN_SPIRIT}};

    holder = nullptr;
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsHeal(bot) || !VezaxLateSurgeRunning(botAI))
        return nullptr;

    Player* tank = VezaxMainTankHolder(botAI);
    if (!tank || !bot->IsWithinLOSInMap(tank))
        return nullptr;

    for (auto const& [spell, aura] : externals)
    {
        if (tank->HasAura(aura) || !VezaxSpellInReach(botAI, bot, spell, tank) || !botAI->CanCastSpell(spell, tank))
            continue;

        holder = tank;
        return spell;
    }

    return nullptr;
}

bool IsVezaxSurgeOfDarknessDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* boss = GetVezax(botAI);
    if (!boss || !boss->HasAura(SPELL_VEZAX_SURGE_OF_DARKNESS))
        return false;

    return boss->GetVictim() == bot;
}
}
