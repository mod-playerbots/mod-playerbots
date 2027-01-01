/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxSurvival.h"
#include "EncounterHelpers.h"
#include "SpellInfo.h"
#include "VezaxCommon.h"
#include "VezaxState.h"
#include <algorithm>

namespace UldVezax
{
namespace
{
struct External
{
    char const* spell;
    uint32 aura;
};

constexpr External EXTERNALS[] = {{"pain suppression", SPELL_VEZAX_PAIN_SUPPRESSION},
                                  {"guardian spirit", SPELL_VEZAX_GUARDIAN_SPIRIT}};

Player* MainTankHolder(Player* bot)
{
    VezaxView const& view = ViewOf(bot);
    if (!view.engaged)
        return nullptr;

    Player* holder = EncounterHelpers::GetGroupMainTank(bot);
    if (!holder)
    {
        holder = HeldBy(view.vezax);
        if (holder && !PlayerbotAI::IsTank(holder))
            return nullptr;
    }

    return holder && holder != bot && holder->IsAlive() && holder->IsInWorld() &&
                   holder->GetMapId() == bot->GetMapId()
               ? holder
               : nullptr;
}

Player* TankBuffHolder(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && ViewOf(bot).heal ? MainTankHolder(bot) : nullptr;
}

bool LateSurgeRunning(Player* bot)
{
    return StateOf(bot).animusSurges == ULDUAR_VEZAX_LATE_SURGE &&
           ViewOf(bot).vezax->HasAura(SPELL_VEZAX_SURGE_OF_DARKNESS);
}

char const* LateSurgeExternal(Player* bot, Player* tank)
{
    for (External const& external : EXTERNALS)
        if (!tank->HasAura(external.aura) && SpellInReach(bot, external.spell, tank) &&
            AiOf(bot)->CanCastSpell(external.spell, tank))
            return external.spell;

    return nullptr;
}

Player* LateSurgeTank(Player* bot)
{
    Player* tank = ViewOf(bot).heal && LateSurgeRunning(bot) ? MainTankHolder(bot) : nullptr;
    return tank && bot->IsWithinLOSInMap(tank) ? tank : nullptr;
}
}

Player* VezaxTankBuff::operator()(Player* bot) const
{
    Player* holder = TankBuffHolder(bot);
    if (!holder || AiOf(bot)->HasAura(spell, holder, false, ownCopy))
        return nullptr;

    SpellInfo const* info = SpellNamed(bot, spell);
    return info && bot->IsWithinDistInMap(holder, info->GetMaxRange(true)) && bot->IsWithinLOSInMap(holder) &&
                   AiOf(bot)->CanCastSpell(spell, holder)
               ? holder
               : nullptr;
}

bool HolderTakesTankBuffs(Player* bot) { return TankBuffHolder(bot); }

bool CarriesProfoundDarkness(Player* bot) { return bot->HasAura(SPELL_VEZAX_PROFOUND_DARKNESS); }

bool HoldsExternalsForLateSurge(Player* bot)
{
    VezaxState const& state = StateOf(bot);
    return state.animusSummoned &&
           (state.animusSurges < ULDUAR_VEZAX_LATE_SURGE || LateSurgeRunning(bot)) && MainTankHolder(bot);
}

bool LateSurgeExternalDue(Player* bot)
{
    Player* tank = LateSurgeTank(bot);
    return tank && LateSurgeExternal(bot, tank);
}

bool CastLateSurgeExternal(Player* bot)
{
    Player* tank = LateSurgeTank(bot);
    char const* external = tank ? LateSurgeExternal(bot, tank) : nullptr;
    return external && AiOf(bot)->CastSpell(external, tank);
}

bool SurgeOnTank(Player* bot)
{
    VezaxView const& view = ViewOf(bot);
    return view.tank && view.vezax && view.vezax->HasAura(SPELL_VEZAX_SURGE_OF_DARKNESS) &&
           view.vezax->GetVictim() == bot;
}

bool DefendAgainstSurge(Player* bot)
{
    static char const* const defensives[] = {"shield wall",       "icebound fortitude", "vampiric blood",
                                             "survival instincts", "divine protection",  "last stand",
                                             "barkskin",           "shield block"};
    PlayerbotAI* botAI = AiOf(bot);
    return SurgeOnTank(bot) && std::ranges::any_of(defensives, [&](char const* defensive)
                                                   { return botAI->CanCastSpell(defensive, bot) &&
                                                            botAI->CastSpell(defensive, bot); });
}
}
