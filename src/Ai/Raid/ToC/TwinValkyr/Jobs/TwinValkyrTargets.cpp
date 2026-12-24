/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrTargets.h"

#include <string>

#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidDirectTargeting.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrState.h"
#include "TwinValkyrTanks.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
Unit* GetTwinDpsTarget(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state)
        return nullptr;

    Player* bot = botAI->GetBot();
    size_t const tankCount = TwinTankGuids(bot).size();
    bool const melee = !PlayerbotAI::IsRanged(bot);
    TwinStand const stand = GetTwinCampStand(bot);
    Position const anchor = stand.role != TwinStandRole::None ? stand.spot : bot->GetPosition();
    auto const reachable = [&](Unit* twin)
    { return twin && (!melee || twin->GetExactDist2d(anchor) <= TWIN_STACK_MELEE_REACH); };

    Unit* target = nullptr;
    Unit* skull = GetRaidHumanSkull(botAI, [](Unit* unit) { return TwinColourOf(unit) != TwinColour::None; });
    if (reachable(skull))
        target = skull;

    Unit* pact = target ? nullptr : GetTwinCastingPact(botAI);
    Map* map = bot->GetMap();
    if (pact && TwinColourOf(pact) == state->pull.raid && !(map && map->IsHeroic()))
        pact = nullptr;

    if (reachable(pact))
        target = pact;

    if (!target)
    {
        TwinColour const held = EssenceOf(bot);
        Unit* fjola = GetFjola(botAI);
        Unit* eydis = GetEydis(botAI);
        Unit* pick = nullptr;
        Unit* sister = nullptr;
        if (!fjola || !eydis)
        {
            pick = fjola ? fjola : eydis;
        }
        else if (tankCount == 1)
        {
            pick = fjola;
        }
        else
        {
            pick = held == TwinColour::Light ? eydis : fjola;
            sister = pick == fjola ? eydis : fjola;
        }

        if (reachable(pick))
            target = pick;
        else if (reachable(sister))
            target = sister;
    }

    return target;
}
}
