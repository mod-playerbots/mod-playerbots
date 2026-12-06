/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirTanks.h"

#include <cmath>
#include <list>
#include <string>

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "HodirCommon.h"
#include "HodirShed.h"

using namespace EncounterHelpers;

namespace UldHodir
{
constexpr float ULDUAR_HODIR_HOLD_FALLBACK_BEARING = 1.0845f;

bool HodirTauntWouldBeSuicide(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || bot->GetHealthPct() >= ULDUAR_HODIR_TAUNT_HEALTH_FLOOR)
        return false;

    if (!HodirFrozenBlowsActive(botAI, bot))
        return false;

    Unit* boss = GetHodir(botAI);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    return victim && victim != bot && victim->IsPlayer() && victim->IsAlive();
}

uint32 GetHodirTankDefensive(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || !bot->IsAlive() || !PlayerbotAI::IsTank(bot) || !IsHodirEngaged(botAI))
        return 0;

    Aura const* blows = HodirFrozenBlowsAura(botAI, bot);
    HodirTankDefensiveLatch& latch = Mine(bot).tankDefensive;

    char const* waiting = nullptr;
    if (!blows || GetHodir(botAI)->GetVictim() != bot)
    {
        latch.victimSince = 0;
        waiting = "idle";
    }
    else if (latch.spentWindow == blows->GetApplyTime())
        waiting = "spent";
    else
    {
        uint32 const now = getMSTime();
        if (!latch.victimSince)
            latch.victimSince = now;

        if (getMSTimeDiff(latch.victimSince, now) < ULDUAR_HODIR_TANK_DEFENSIVE_HOLD_MS)
            waiting = "wait";
    }

    if (waiting)
        return 0;

    return NextTankDefensive(botAI, bot, false);
}

bool IsHodirTankDefensiveHeld(PlayerbotAI* botAI)
{
    return IsHodirEngaged(botAI) && botAI->GetBot()->GetHealthPct() >= ULDUAR_HODIR_TANK_DEFENSIVE_LAST_RESORT_PCT;
}

static float HodirHoldBearing(Unit* hodir, Position const& point)
{
    float const aim =
        std::atan2(point.GetPositionY() - hodir->GetPositionY(), point.GetPositionX() - hodir->GetPositionX());

    Unit* victim = hodir->GetVictim();
    Player* holder = victim ? victim->ToPlayer() : nullptr;
    if (holder && PlayerbotAI::IsAssistTankOfIndex(holder, 0, true))
        return aim + static_cast<float>(M_PI) / 2.0f;

    return aim;
}

void UpdateHodirHold(HodirState& state, PlayerbotAI* botAI, Player* bot)
{
    Unit* hodir = bot ? GetHodir(botAI) : nullptr;
    if (!hodir)
        return;

    HodirHoldLatch& hold = state.hold;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_TOASTY_FIRE, ULDUAR_HODIR_ROOM_SEARCH_RADIUS);

    Creature* pick = nullptr;
    if (!hold.fire.IsEmpty())
        for (Creature* fire : found)
            if (fire && fire->IsAlive() && fire->GetGUID() == hold.fire)
            {
                pick = fire;
                break;
            }

    if (!pick)
    {
        float bestDist = 0.0f;
        for (Creature* fire : found)
        {
            if (!fire || !fire->IsAlive())
                continue;

            float const dist = fire->GetExactDist2d(&ULDUAR_HODIR_CENTRE);
            if (dist > ULDUAR_HODIR_HOLD_FIRE_LEASH)
                continue;

            if (!pick || dist < bestDist)
            {
                pick = fire;
                bestDist = dist;
            }
        }
    }

    ObjectGuid const fire = pick ? pick->GetGUID() : ObjectGuid::Empty;

    if (!hold.set || hold.fire != fire)
    {
        hold.set = true;
        hold.fire = fire;
        hold.point = pick ? pick->GetPosition() : ULDUAR_HODIR_CENTRE;
        hold.offSince = 0;

        hold.bearing = hodir->GetExactDist2d(&hold.point) > ULDUAR_HODIR_HOLD_BEARING_MIN_GAP
                           ? HodirHoldBearing(hodir, hold.point)
                           : ULDUAR_HODIR_HOLD_FALLBACK_BEARING;
    }
    else if (!hodir->isMoving() && hodir->GetExactDist2d(&hold.point) > ULDUAR_HODIR_HOLD_REAIM_GAP)
    {
        uint32 const now = getMSTime();
        if (!hold.offSince)
            hold.offSince = now;
        else if (getMSTimeDiff(hold.offSince, now) >= ULDUAR_HODIR_HOLD_REAIM_MS)
        {
            hold.bearing = HodirHoldBearing(hodir, hold.point);
            hold.offSince = 0;
        }
    }
    else
        hold.offSince = 0;
}

HodirHoldLatch const* HodirHoldOf(PlayerbotAI* botAI, Player* bot)
{
    HodirState const* state = bot && IsHodirEngaged(botAI) ? HodirStateOf(bot) : nullptr;
    if (!state)
        return nullptr;

    HodirHoldLatch const& hold = state->hold;

    return &hold;
}

Position HodirTankSpot(Player* bot, Unit* hodir, HodirHoldLatch const& hold, bool offTank)
{
    float const offset = hodir->GetCombatReach() + bot->GetCombatReach() + CONTACT_DISTANCE;
    float const angle = offTank ? hold.bearing - static_cast<float>(M_PI) / 2.0f : hold.bearing;
    return ValidateStaticFloorPoint(
        bot, Position(hold.point.GetPositionX() + std::cos(angle) * offset,
                      hold.point.GetPositionY() + std::sin(angle) * offset, hold.point.GetPositionZ()));
}

bool IsHodirFrozenBlowsSwapDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetHodir(botAI);
    if (!boss)
        return false;

    bool const frozenBlows = HodirFrozenBlowsActive(botAI, bot);
    bool const holding = boss->GetVictim() == bot;

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
        return frozenBlows && !holding && bot->GetHealthPct() >= ULDUAR_HODIR_TAUNT_HEALTH_FLOOR;

    if (PlayerbotAI::IsMainTank(bot))
        return !frozenBlows && !holding;

    return false;
}

bool IsHodirRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsHodirEngaged(botAI))
        return false;

    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    return !IsHodirBitingColdShedArmed(botAI, bot);
}
}
