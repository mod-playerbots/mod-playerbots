/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaDefensives.h"

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

#include <algorithm>

using namespace EncounterHelpers;

namespace UldFreya
{
Player* GetFreyaStackedSnaplasherTank(FreyaWaveState const& state)
{
    Unit* snaplasher = state.snaplasher;
    Unit* victim = snaplasher ? snaplasher->GetVictim() : nullptr;
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank || !tank->IsAlive() || !PlayerbotAI::IsTank(tank))
        return nullptr;

    uint32 stacks = 0;
    for (uint32 spellId : {SPELL_HARDENED_BARK_STACK_10, SPELL_HARDENED_BARK_STACK_25})
        if (Aura const* bark = snaplasher->GetAura(spellId))
            stacks = std::max<uint32>(stacks, bark->GetStackAmount());

    return stacks >= ULDUAR_FREYA_ADD_TANK_DEFENSIVE_STACKS ? tank : nullptr;
}

namespace
{
Unit* GetFreyaForHold(PlayerbotAI* botAI)
{
    Unit* freya = GetFreyaScan(botAI).Boss();
    if (!freya)
        freya = GetFreyaBossByEntry(botAI);

    if (!freya || !freya->IsAlive() || !freya->IsInCombat() || !freya->HasAura(SPELL_ATTUNED_TO_NATURE))
        return nullptr;

    return freya;
}

struct FreyaTankExternal
{
    uint32 spellId;
    char const* castName;
};

constexpr FreyaTankExternal FREYA_TANK_EXTERNALS[] = {
    {SPELL_FREYA_PAIN_SUPPRESSION, "pain suppression"},
    {SPELL_FREYA_GUARDIAN_SPIRIT, "guardian spirit"},
    {SPELL_FREYA_HAND_OF_SACRIFICE, "hand of sacrifice"},
};

constexpr uint32 FREYA_TANK_DAMAGE_CUTS[] = {
    SPELL_FREYA_SHIELD_WALL,
    SPELL_FREYA_DIVINE_PROTECTION,
    SPELL_FREYA_BARKSKIN,
    SPELL_FREYA_ICEBOUND_FORTITUDE,
};

bool HasFreyaTankDamageCut(Player* tank)
{
    for (uint32 spellId : FREYA_TANK_DAMAGE_CUTS)
        if (tank->HasAura(spellId))
            return true;

    return false;
}

bool IsFreyaLasherOn(Player* player)
{
    for (Unit* attacker : player->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->GetEntry() == NPC_DETONATING_LASHER)
            return true;

    return false;
}
}  // namespace

bool IsFreyaAddTankDefensiveHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
        return false;

    float const health = bot->GetHealthPct();
    if (health < ULDUAR_FREYA_ADD_TANK_DEFENSIVE_LAST_RESORT_PCT ||
        (health < ULDUAR_FREYA_ADD_TANK_LASHER_LAST_RESORT_PCT && IsFreyaLasherOn(bot)))
        return false;

    Unit* freya = GetFreyaForHold(botAI);
    return freya && freya->GetVictim() != bot;
}

bool IsFreyaAddTankExternalHeld(PlayerbotAI* botAI)
{
    Player* addTank = GetGroupAssistTank(botAI->GetBot(), 0);
    if (!addTank)
        return false;

    Unit* freya = GetFreyaForHold(botAI);
    return freya && freya->GetVictim() != addTank;
}

bool HasFreyaTankExternal(Player* tank, uint32 forMs)
{
    for (FreyaTankExternal const& external : FREYA_TANK_EXTERNALS)
    {
        Aura const* aura = tank->GetAura(external.spellId);
        if (aura && (aura->GetDuration() < 0 || static_cast<uint32>(aura->GetDuration()) >= forMs))
            return true;
    }

    return false;
}

bool IsFreyaAddTankCovered(Player* tank)
{
    if (HasFreyaTankExternal(tank, ULDUAR_FREYA_ADD_TANK_EXTERNAL_LEAD_MS))
        return true;

    if (RunningTankDefensive(tank, true, 0))
        return HasFreyaTankDamageCut(tank);

    return ReadyTankDefensive(tank, true, 0) != nullptr;
}

char const* GetFreyaTankExternal(PlayerbotAI* botAI, Player*& tank)
{
    Player* bot = botAI->GetBot();
    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    tank = GetFreyaStackedSnaplasherTank(state);
    if (!tank || tank == bot || IsFreyaAddTankCovered(tank))
        return nullptr;

    for (FreyaTankExternal const& external : FREYA_TANK_EXTERNALS)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(external.spellId);
        if (info && bot->IsWithinDistInMap(tank, info->GetMaxRange(true, bot)) && bot->IsWithinLOSInMap(tank) &&
            botAI->CanCastSpell(external.spellId, tank))
            return external.castName;
    }

    return nullptr;
}

bool IsFreyaAddTankDefensiveDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);
    if (GetFreyaStackedSnaplasherTank(state) != bot)
        return false;

    if (HasFreyaTankExternal(bot))
        return false;

    return NextTankDefensive(botAI, bot, true) != 0;
}

bool IsFreyaAddTankExternalDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot))
        return false;

    Player* tank = nullptr;
    return GetFreyaTankExternal(botAI, tank) != nullptr;
}
}
