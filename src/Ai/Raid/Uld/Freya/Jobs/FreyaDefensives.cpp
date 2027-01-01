/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaDefensives.h"
#include "FreyaBurn.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "UldScripts.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr uint32 ULDUAR_FREYA_ADD_TANK_DEFENSIVE_STACKS = 25;
constexpr float ULDUAR_FREYA_ADD_TANK_DEFENSIVE_LAST_RESORT_PCT = 25.0f;
constexpr float ULDUAR_FREYA_ADD_TANK_LASHER_LAST_RESORT_PCT = 50.0f;
constexpr int32 ULDUAR_FREYA_ADD_TANK_EXTERNAL_LEAD_MS = 1500;

struct TankExternal
{
    uint32 spellId;
    char const* castName;
};

constexpr TankExternal TANK_EXTERNALS[] = {
    {33206, "pain suppression"}, {47788, "guardian spirit"}, {6940, "hand of sacrifice"}};
constexpr uint32 SHIELD_WALL = 871;
constexpr uint32 DIVINE_PROTECTION = 498;
constexpr uint32 BARKSKIN = 22812;
constexpr uint32 ICEBOUND_FORTITUDE = 48792;

Player* StackedTank(Player* bot)
{
    Unit* snaplasher = WaveOf(bot).snaplasher;
    Player* tank = snaplasher ? HeldBy(snaplasher) : nullptr;
    return tank && tank->IsAlive() && PlayerbotAI::IsTank(tank) &&
                   std::max(snaplasher->GetAuraCount(SPELL_HARDENED_BARK_STACK_10),
                            snaplasher->GetAuraCount(SPELL_HARDENED_BARK_STACK_25)) >=
                       ULDUAR_FREYA_ADD_TANK_DEFENSIVE_STACKS
               ? tank
               : nullptr;
}

bool HasExternal(Player* tank, int32 forMs)
{
    return std::ranges::any_of(TANK_EXTERNALS,
                               [tank, forMs](TankExternal const& external)
                               {
                                   Aura const* aura = tank->GetAura(external.spellId);
                                   return aura && (aura->GetDuration() < 0 || aura->GetDuration() >= forMs);
                               });
}

bool Covered(Player* tank)
{
    if (HasExternal(tank, ULDUAR_FREYA_ADD_TANK_EXTERNAL_LEAD_MS))
        return true;

    if (RunningTankDefensive(tank, true, 0))
        return tank->HasAura(SHIELD_WALL) || tank->HasAura(DIVINE_PROTECTION) || tank->HasAura(BARKSKIN) ||
               tank->HasAura(ICEBOUND_FORTITUDE);

    return ReadyTankDefensive(tank, true, 0) != nullptr;
}

bool FreyaHitsAnother(Player* bot, Player* tank)
{
    Unit* freya = ViewOf(bot).freya;
    if (!freya)
        freya = Hostile(bot, NPC_FREYA);

    return freya && !Burning(bot) && freya->IsInCombat() && freya->HasAura(SPELL_ATTUNED_TO_NATURE) &&
           freya->GetVictim() != tank;
}

bool LasherOn(Player* player)
{
    return std::ranges::any_of(player->getAttackers(), [](Unit* attacker)
                               { return attacker->IsAlive() && attacker->GetEntry() == NPC_DETONATING_LASHER; });
}
}

uint32 AddTankDefensive(Player* bot)
{
    if (!ViewOf(bot).tank || StackedTank(bot) != bot || HasExternal(bot, 0))
        return 0;

    return NextTankDefensive(AiOf(bot), bot, true);
}

bool PressAddTankDefensive(Player* bot)
{
    uint32 const spellId = AddTankDefensive(bot);
    return spellId && AiOf(bot)->CastSpell(spellId, bot);
}

bool AddTankSavesDefensives(Player* bot)
{
    float const health = bot->GetHealthPct();
    return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) &&
           health >= ULDUAR_FREYA_ADD_TANK_DEFENSIVE_LAST_RESORT_PCT &&
           (health >= ULDUAR_FREYA_ADD_TANK_LASHER_LAST_RESORT_PCT || !LasherOn(bot)) && FreyaHitsAnother(bot, bot);
}

char const* ExternalToGive(Player* bot)
{
    Player* tank = ViewOf(bot).heal ? StackedTank(bot) : nullptr;
    if (!tank)
        return nullptr;

    if (!Covered(tank) && tank != bot)
        for (TankExternal const& external : TANK_EXTERNALS)
        {
            SpellInfo const* info = sSpellMgr->GetSpellInfo(external.spellId);
            if (info && bot->IsWithinDistInMap(tank, info->GetMaxRange(true, bot)) && bot->IsWithinLOSInMap(tank) &&
                AiOf(bot)->CanCastSpell(external.spellId, tank))
                return external.castName;
        }

    return nullptr;
}

bool GiveExternal(Player* bot)
{
    char const* external = ExternalToGive(bot);
    return external && AiOf(bot)->CastSpell(external, StackedTank(bot));
}

bool HoldsExternals(Player* bot)
{
    Player* addTank = EncounterHelpers::GetGroupAssistTank(bot, 0);
    return addTank && FreyaHitsAnother(bot, addTank);
}
}
