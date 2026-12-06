/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimStartPack.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimState.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{
constexpr std::array<float, 3> PACK_SIGHT_RADII = {10.0f, 18.0f, 26.0f};

bool ThorimPackSightSpot(Player* bot, Unit* mob, Position& out)
{
    bool found = false;
    for (float const radius : PACK_SIGHT_RADII)
        for (int step = 0; step < ULDUAR_THORIM_PACK_SIGHT_BEARINGS; ++step)
        {
            float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(step) /
                                  static_cast<float>(ULDUAR_THORIM_PACK_SIGHT_BEARINGS);
            Position spot;
            if (!ThorimArenaFloorPoint(bot, mob->GetPositionX() + std::cos(bearing) * radius,
                                       mob->GetPositionY() + std::sin(bearing) * radius, spot) ||
                !ThorimSightFrom(bot, mob, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()))
                continue;

            if (!found || bot->GetExactDist(spot) < bot->GetExactDist(out))
            {
                out = spot;
                found = true;
            }
        }

    return found;
}
}

bool ThorimStartPackOn(Player* bot)
{
    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsThorimStartPackMob(attacker))
            return true;

    return false;
}

bool ThorimFightingStartPack(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || PlayerbotAI::IsHeal(bot))
        return false;

    if (ThorimPackSeekTarget(botAI, bot))
        return true;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || !target->IsInCombat() || !target->IsHostileTo(bot))
        return false;

    return IsThorimStartPackMob(target) && bot->GetDistance(target) <= ULDUAR_THORIM_DPS_TARGET_RANGE;
}

Unit* ThorimPackSeekTarget(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = botAI ? ThorimStateOf(bot) : nullptr;
    if (!state || state->packSeekMob.IsEmpty() || !bot->IsAlive() || PlayerbotAI::IsHeal(bot) ||
        GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet || PastThorimPortcullis(bot) ||
        ThorimIsLeverBot(botAI, bot))
        return nullptr;

    Unit* mob = botAI->GetUnit(state->packSeekMob);
    return mob && mob->IsAlive() && mob->IsHostileTo(bot) ? mob : nullptr;
}

bool IsThorimPackSeekDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* mob = ThorimPackSeekTarget(botAI, bot);
    return mob && !bot->isMoving() &&
           (bot->GetDistance(mob) > ULDUAR_THORIM_DPS_TARGET_RANGE || !bot->IsWithinLOSInMap(mob));
}

bool ThorimPackSeekStep(PlayerbotAI* botAI, Player* bot, Position& out)
{
    Unit* mob = ThorimPackSeekTarget(botAI, bot);
    if (!mob)
        return false;

    PathGenerator path(bot);
    path.CalculatePath(mob->GetPositionX(), mob->GetPositionY(), mob->GetPositionZ(), false);
    if (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_NOT_USING_PATH))
        return ThorimPackSightSpot(bot, mob, out);

    G3D::Vector3 const& end = path.GetActualEndPosition();
    Position const closest(end.x, end.y, end.z);
    bool const walkable = bot->GetExactDist(closest) > ULDUAR_THORIM_PACK_SEEK_ARRIVED;
    if ((!walkable || mob->GetExactDist(closest) > ULDUAR_THORIM_PACK_SEEK_REACH) &&
        ThorimPackSightSpot(bot, mob, out))
        return true;

    out = closest;
    return walkable;
}

void ThorimTickStartPack(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (state.leverPulled)
    {
        state.packSeekMob = ObjectGuid::Empty;
        return;
    }

    if (!ThorimSplitActive(botAI) || PastThorimPortcullis(bot) ||
        (state.packScanMs && GetMSTimeDiffToNow(state.packScanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    uint32 const now = std::max<uint32>(getMSTime(), 1);
    state.packScanMs = now;

    Position const& centre = ULDUAR_THORIM_NEAR_ARENA_CENTER;
    bool hurt = !state.packHurtMs;
    Unit* stray = nullptr;
    GuidVector const& units = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get();
    for (ObjectGuid const& guid : units)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !IsThorimStartPackMob(unit) || !unit->IsAlive() || !unit->IsHostileTo(bot))
            continue;

        auto const [health, fresh] = state.packHealth.try_emplace(guid, unit->GetHealth());
        hurt = hurt || fresh || unit->GetHealth() < health->second;
        health->second = unit->GetHealth();

        if (!stray || unit->GetExactDist2d(&centre) > stray->GetExactDist2d(&centre))
            stray = unit;
    }

    if (hurt)
        state.packHurtMs = now;

    if (!state.packSeekMob.IsEmpty())
    {
        Unit* sought = botAI->GetUnit(state.packSeekMob);
        if (sought && sought->IsAlive())
            return;

        state.packSeekMob = ObjectGuid::Empty;
        state.packHurtMs = now;
        return;
    }

    if (stray && getMSTimeDiff(state.packHurtMs, now) >= ULDUAR_THORIM_PACK_STALL_MS)
        state.packSeekMob = stray->GetGUID();
}
}
