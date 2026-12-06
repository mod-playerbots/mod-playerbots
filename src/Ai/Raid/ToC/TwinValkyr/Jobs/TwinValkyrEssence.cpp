/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrEssence.h"

#include <cmath>
#include <string>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrState.h"
#include "TwinValkyrTanks.h"
#include "TwinValkyrVortex.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_NITRO_MIN_WALK = 15.0f;
constexpr float TWIN_NEXT_PORTAL_DIST = 10.0f;
constexpr float TWIN_PREPULL_PORTAL_CLEAR = 42.0f;

bool PortalNearIdleTwin(PlayerbotAI* botAI, TwinValkyrState const& state, TwinPortal const& portal)
{
    if (state.pull.engaged)
        return false;

    for (ObjectGuid const& guid : {state.fjola, state.eydis})
    {
        Creature* twin = ResolveAlive(botAI, guid);
        if (twin && !twin->IsInCombat() && twin->GetExactDist2d(portal.position) < TWIN_PREPULL_PORTAL_CLEAR)
            return true;
    }

    return false;
}
}

TwinColour BaseColourOf(Player* bot)
{
    return TankRoleOf(bot) == TwinTankRole::Eydis ? TwinColour::Light : TwinColour::Dark;
}

TwinEssenceWant BaseWant(PlayerbotAI* botAI, TwinValkyrState const& state)
{
    Player* bot = botAI->GetBot();
    if (TankRoleOf(bot) != TwinTankRole::None)
        return {BaseColourOf(bot), TwinEssenceReason::Tank};

    auto const stand = state.stands.find(bot->GetGUID());
    if (stand != state.stands.end() && stand->second.role == TwinStandRole::Soak)
        return {SoakColourOf(state.pull), TwinEssenceReason::Soak};

    return {state.pull.raid, TwinEssenceReason::Stack};
}

TwinEssenceWant WantedEssence(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = StateOf(botAI);
    if (!state || (state->fjola.IsEmpty() && state->eydis.IsEmpty()))
        return {};

    Player* bot = botAI->GetBot();
    if (state->vortex != TwinColour::None)
    {
        TwinColour const held = EssenceOf(bot);
        if (TankRoleOf(bot) != TwinTankRole::None && held != TwinColour::None && held != state->vortex)
            return {held, TwinEssenceReason::Hold};

        return {state->vortex, TwinEssenceReason::Vortex};
    }

    return BaseWant(botAI, *state);
}

bool MustSwap(Player* bot, TwinEssenceWant const& want, bool urgentOnly)
{
    if (urgentOnly && want.reason != TwinEssenceReason::Vortex)
        return false;

    return TwinEssenceClickDue(bot, want);
}

Creature* NextPortal(PlayerbotAI* botAI, TwinValkyrState const& state, Position& spot, TwinEssenceReason& reason)
{
    Player* bot = botAI->GetBot();
    if (!state.pull.engaged || !bot->IsAlive() || state.vortex == TwinColour::None ||
        TankRoleOf(bot) != TwinTankRole::None || EssenceOf(bot) != state.vortex)
        return nullptr;

    TwinEssenceWant const next = BaseWant(botAI, state);
    if (next.colour == state.vortex)
        return nullptr;

    Creature* portal = GetEssencePortal(bot, next.colour);
    if (!portal)
        return nullptr;

    reason = next.reason;

    TwinStand const stand = GetTwinCampStand(bot);
    Position const toward = stand.role != TwinStandRole::None ? stand.spot : bot->GetPosition();
    float const angle = portal->GetAngle(toward.GetPositionX(), toward.GetPositionY());
    spot.Relocate(portal->GetPositionX() + TWIN_NEXT_PORTAL_DIST * std::cos(angle),
                  portal->GetPositionY() + TWIN_NEXT_PORTAL_DIST * std::sin(angle), portal->GetPositionZ());
    return portal;
}

TwinEssenceWant GetWantedEssence(PlayerbotAI* botAI)
{
    if (!botAI)
        return {};

    return WantedEssence(botAI);
}

bool TwinValkyrMustSwapEssence(PlayerbotAI* botAI, bool urgentOnly)
{
    return botAI && MustSwap(botAI->GetBot(), GetWantedEssence(botAI), urgentOnly);
}

bool TwinEssenceClickDue(Player* bot, TwinEssenceWant const& want)
{
    return want.colour != TwinColour::None && want.colour != EssenceOf(bot);
}

Creature* GetEssencePortal(Player* bot, TwinColour colour, bool fastest)
{
    if (!bot || colour == TwinColour::None)
        return nullptr;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state)
        return nullptr;

    TwinStand const stand = GetTwinCampStand(bot);
    auto const walk = [&](TwinPortal const& portal)
    {
        float const there = bot->GetExactDist2d(portal.position);
        return fastest || stand.role == TwinStandRole::None ? there
                                                            : there + portal.position.GetExactDist2d(stand.spot);
    };

    TwinPortal const* best = nullptr;
    for (TwinPortal const& portal : state->portals)
        if (portal.colour == colour && !PortalNearIdleTwin(botAI, *state, portal) &&
            (!best || walk(portal) < walk(*best)))
            best = &portal;

    return best ? ResolveAlive(botAI, best->guid) : nullptr;
}

bool TwinValkyrArrived(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    return state && !state->portals.empty();
}

bool TwinValkyrBoostEssenceWalk(PlayerbotAI* botAI, TwinEssenceReason reason, Creature* portal)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot && portal ? StateOf(botAI) : nullptr;
    if (!state || !state->pull.engaged || reason != TwinEssenceReason::Vortex ||
        bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) || !NitroBoostsReady(bot))
        return false;

    float const walk = bot->GetExactDist2d(portal);
    if (walk <= TWIN_NITRO_MIN_WALK || VortexWalkFits(botAI, *state, walk) || !UseNitroBoosts(bot))
        return false;

    return true;
}

bool TwinValkyrNextPortalDue(PlayerbotAI* botAI, Position& spot, Creature*& portal, TwinEssenceReason& reason)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot ? StateOf(botAI) : nullptr;
    TwinValkyrMine* mine = state ? Mine(bot) : nullptr;
    if (!mine)
        return false;

    portal = NextPortal(botAI, *state, spot, reason);
    if (!portal)
    {
        mine->nextPortalParked = false;
        return false;
    }

    return ParkedWalkDue(mine->nextPortalParked, bot->GetExactDist2d(spot));
}
}
