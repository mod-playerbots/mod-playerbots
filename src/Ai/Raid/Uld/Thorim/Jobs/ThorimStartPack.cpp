/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimStartPack.h"
#include "PathGenerator.h"
#include "Playerbots.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include <array>
#include <cmath>

namespace UldThorim
{
namespace
{
constexpr std::array<float, 3> PACK_SIGHT_RADII = {10.0f, 18.0f, 26.0f};

Spot SightSpot(Player* bot, Unit* mob)
{
    Spot nearest;
    for (float const radius : PACK_SIGHT_RADII)
        for (int step = 0; step < ULDUAR_THORIM_PACK_SIGHT_BEARINGS; ++step)
        {
            float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(step) /
                                  static_cast<float>(ULDUAR_THORIM_PACK_SIGHT_BEARINGS);
            Position const around = SpotAt(*mob, bearing, radius);
            Spot const spot = ThorimArenaFloorPoint(bot, around.GetPositionX(), around.GetPositionY());
            if (spot && ThorimSightFrom(bot, mob, spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ()) &&
                (!nearest || bot->GetExactDist(*spot) < bot->GetExactDist(*nearest)))
                nearest = spot;
        }

    return nearest;
}

Spot SeekStep(Player* bot, Unit* mob)
{
    PathGenerator path(bot);
    path.CalculatePath(mob->GetPositionX(), mob->GetPositionY(), mob->GetPositionZ(), false);
    if (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_NOT_USING_PATH))
        return SightSpot(bot, mob);

    G3D::Vector3 const& end = path.GetActualEndPosition();
    Position const closest(end.x, end.y, end.z);
    bool const walkable = bot->GetExactDist(closest) > ULDUAR_THORIM_PACK_SEEK_ARRIVED;
    if (!walkable || mob->GetExactDist(closest) > ULDUAR_THORIM_PACK_SEEK_REACH)
        if (Spot const sight = SightSpot(bot, mob))
            return sight;

    return walkable ? Spot(closest) : std::nullopt;
}

bool SeekDue(Player* bot, Unit* mob)
{
    return mob && !bot->isMoving() &&
           (bot->GetDistance(mob) > ULDUAR_THORIM_DPS_TARGET_RANGE || !bot->IsWithinLOSInMap(mob));
}
}

bool ThorimStartPackOn(Player* bot)
{
    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsThorimStartPackMob(attacker))
            return true;

    return false;
}

Unit* ThorimPackSeekTarget(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->packSeekMob.IsEmpty() || !bot->IsAlive() || PlayerbotAI::IsHeal(bot) ||
        GetThorimSquad(bot) != ThorimSquad::Gauntlet || PastThorimPortcullis(bot) || ThorimIsLeverBot(bot))
        return nullptr;

    Unit* mob = LivingUnit(bot, state->packSeekMob);
    return mob && mob->IsHostileTo(bot) ? mob : nullptr;
}

bool ThorimFightingStartPack(Player* bot)
{
    if (PlayerbotAI::IsHeal(bot))
        return false;

    if (ThorimPackSeekTarget(bot))
        return true;

    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && target->IsInCombat() && target->IsHostileTo(bot) &&
           IsThorimStartPackMob(target) && bot->GetDistance(target) <= ULDUAR_THORIM_DPS_TARGET_RANGE;
}

bool IsThorimPackSeekDue(Player* bot) { return SeekDue(bot, ThorimPackSeekTarget(bot)); }

void ThorimTickStartPack(ThorimEncounterState& state, Player* bot)
{
    if (state.leverPulled)
    {
        state.packSeekMob = ObjectGuid::Empty;
        return;
    }

    if (!ThorimSplitActive(bot) || PastThorimPortcullis(bot) ||
        !ScanDue(state.packScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    uint32 const now = state.packScanMs;
    Position const& centre = ULDUAR_THORIM_NEAR_ARENA_CENTER;
    bool hurt = !state.packHurtMs;
    Unit* stray = nullptr;
    for (ObjectGuid const& guid :
         AiOf(bot)->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = LivingUnit(bot, guid);
        if (!unit || !IsThorimStartPackMob(unit) || !unit->IsHostileTo(bot))
            continue;

        auto const [health, fresh] = state.packHealth.try_emplace(guid, unit->GetHealth());
        hurt = hurt || fresh || unit->GetHealth() < health->second;
        health->second = unit->GetHealth();

        if (!stray || unit->GetExactDist2d(centre) > stray->GetExactDist2d(centre))
            stray = unit;
    }

    if (hurt)
        state.packHurtMs = now;

    if (state.packSeekMob.IsEmpty())
    {
        if (stray && getMSTimeDiff(state.packHurtMs, now) >= ULDUAR_THORIM_PACK_STALL_MS)
            state.packSeekMob = stray->GetGUID();

        return;
    }

    if (!LivingUnit(bot, state.packSeekMob))
    {
        state.packSeekMob = ObjectGuid::Empty;
        state.packHurtMs = now;
    }
}

bool WalkToStrayPackMob(RaidWalkAction& self, Player* bot)
{
    Unit* mob = ThorimPackSeekTarget(bot);
    Spot const step = SeekDue(bot, mob) ? SeekStep(bot, mob) : std::nullopt;
    if (!step)
        return false;

    ThorimReleaseStalledWalk(bot);
    return GoTo(self, *step, MovementPriority::MOVEMENT_NORMAL);
}
}
