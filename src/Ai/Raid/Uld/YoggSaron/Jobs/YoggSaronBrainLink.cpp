/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronBrainLink.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "YoggSaronPortals.h"
#include "YoggSaronTentacles.h"
#include <cmath>

namespace UldYoggSaron
{
namespace
{
constexpr float RING_SLACK = 0.5f;
constexpr float CRUSHER_SEARCH_RADIUS = 80.0f;

bool Expired(YoggSaronBrainLinkPair const& pair, uint32 now)
{
    return getMSTimeDiff(pair.seenMs, now) > ULDUAR_YOGG_SARON_BRAIN_LINK_PAIR_TTL_MS;
}

Player* PartnerToClose(Player* bot)
{
    if (!OnPlatformLevel(bot))
        return nullptr;

    Player* partner = YoggSaronBrainLinkPartner(bot);
    return partner && bot->GetExactDist2d(partner) > ULDUAR_YOGG_SARON_BRAIN_LINK_CLOSE ? partner : nullptr;
}

void PushOff(Position& spot, Position const& center, float radius, float fallbackHeading)
{
    float const gap = spot.GetExactDist2d(center);
    if (gap >= radius)
        return;

    float const heading = gap > 0.1f ? center.GetAngle(&spot) : fallbackHeading;
    spot.Relocate(center.GetPositionX() + std::cos(heading) * radius,
                  center.GetPositionY() + std::sin(heading) * radius);
}
}

void PruneYoggSaronBrainLinks(YoggSaronEncounterState& state)
{
    std::erase_if(state.brainLinkPairs, [now = getMSTime()](auto const& pair) { return Expired(pair, now); });
}

Player* YoggSaronBrainLinkPartner(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return nullptr;

    ObjectGuid other;
    for (YoggSaronBrainLinkPair const& pair : state->brainLinkPairs)
        if (!Expired(pair, getMSTime()))
        {
            if (pair.owner == bot->GetGUID())
                other = pair.partner;
            else if (pair.partner == bot->GetGUID())
                other = pair.owner;
        }

    Player* partner = other ? ObjectAccessor::FindPlayer(other) : nullptr;
    return partner && partner->IsAlive() && partner->GetMapId() == bot->GetMapId() ? partner : nullptr;
}

bool BrainLinkTooFar(Player* bot)
{
    return YoggSaronInPhase2(bot) && PartnerToClose(bot) && !YoggSaronPortalWalkPending(bot);
}

bool CloseBrainLink(YoggSaronWalker& legs, Player* bot)
{
    Player* partner = PartnerToClose(bot);
    if (!partner)
        return false;

    Position spot((bot->GetPositionX() + partner->GetPositionX()) / 2.0f,
                  (bot->GetPositionY() + partner->GetPositionY()) / 2.0f, bot->GetPositionZ());
    PushOff(spot, ULDUAR_YOGG_SARON_MIDDLE, ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS + RING_SLACK,
            bot->GetOrientation());
    for (Creature* crusher : LivingAround(bot, {NPC_CRUSHER_TENTACLE}, CRUSHER_SEARCH_RADIUS))
        if (!YoggSaronCrusherStunHolds(bot, crusher))
            PushOff(spot, crusher->GetPosition(), ULDUAR_YOGG_SARON_CRUSH_RANGE, crusher->GetAngle(bot));

    Position const leg = YoggSaronBodyRoute(bot, spot);
    if (!YoggSaronWalkMeetsDeathRay(bot, leg.GetPositionX(), leg.GetPositionY()))
        return legs.GoNear(leg);

    YoggSaronHoldWalkForDeathRay(bot);
    return false;
}
}
