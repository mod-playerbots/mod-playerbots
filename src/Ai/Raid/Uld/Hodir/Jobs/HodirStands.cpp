/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirStands.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <list>
#include <optional>
#include <string>
#include <vector>

#include "AiObjectContext.h"
#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "HodirCommon.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include "HodirState.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirThreat.h"
#include "UldTargets.h"

using namespace EncounterHelpers;

namespace UldHodir
{
static float HodirBuffWalk(Player* bot)
{
    return bot->HasAura(SPELL_HODIR_STARLIGHT) || bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA)
               ? ULDUAR_HODIR_BUFF_WALK
               : ULDUAR_HODIR_BUFF_WALK_UNBUFFED;
}

static bool FindHodirStarlightStand(PlayerbotAI* botAI, Player* bot, Position& out)
{
    std::optional<HodirStarlightLatch>& held = Mine(bot).starlight;

    std::vector<Position> const zones =
        GetDynamicObjectPositions(bot, ULDUAR_HODIR_STARLIGHT_SEARCH_RADIUS, SPELL_HODIR_STARLIGHT);
    if (zones.empty())
    {
        held.reset();

        return false;
    }

    Unit* hodir = GetHodir(botAI);

    auto standRejects = [&](Position const& stand) -> char const*
    {
        if (hodir)
        {
            float const gap = stand.GetExactDist2d(hodir);
            if (gap < hodir->GetMeleeRange(bot) || gap > ULDUAR_HODIR_CASTER_MAX_BOSS_GAP)
                return "noreach";

            if (IsHodirThreatKeptOut(botAI, bot, stand))
                return "threat";
        }

        return nullptr;
    };

    if (held)
    {
        bool stillUp = false;
        for (Position const& zone : zones)
        {
            if (zone.GetExactDist2d(&held->zone) <= ULDUAR_HODIR_STARLIGHT_ZONE_MATCH)
            {
                stillUp = true;
                break;
            }
        }

        if (stillUp)
        {
            if (standRejects(held->stand))
            {
                uint32 const now = getMSTime();
                if (!held->rejectedSince)
                    held->rejectedSince = now;

                if (getMSTimeDiff(held->rejectedSince, now) < ULDUAR_HODIR_STAND_REJECT_DROP_MS)
                    return false;
            }
            else
            {
                held->rejectedSince = 0;
                out = held->stand;

                return true;
            }
        }

        held.reset();
    }

    bool found = false;
    float bestWalk = 0.0f;
    Position bestZone;

    for (Position const& zone : zones)
    {
        float const walk = bot->GetExactDist2d(&zone);
        if (walk > HodirBuffWalk(bot))
            continue;

        if (found && walk >= bestWalk)
            continue;

        float const bearing = std::atan2(bot->GetPositionY() - zone.GetPositionY(),
                                         bot->GetPositionX() - zone.GetPositionX());

        Position const stand = ValidateStaticFloorPoint(
            bot, Position(zone.GetPositionX() + std::cos(bearing) * ULDUAR_HODIR_STARLIGHT_STAND_RADIUS,
                          zone.GetPositionY() + std::sin(bearing) * ULDUAR_HODIR_STARLIGHT_STAND_RADIUS,
                          zone.GetPositionZ()));

        if (standRejects(stand))
            continue;

        out = stand;
        bestZone = zone;
        bestWalk = walk;
        found = true;
    }

    if (found)
        held = HodirStarlightLatch{bestZone, out};

    return found;
}

static bool FindHodirFireStand(PlayerbotAI* botAI, Player* bot, Position& out)
{
    std::optional<HodirFireLatch>& held = Mine(bot).fireStand;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_TOASTY_FIRE, ULDUAR_HODIR_ROOM_SEARCH_RADIUS);

    Unit* hodir = GetHodir(botAI);

    auto standRejects = [&](Position const& stand)
    {
        if (!hodir)
            return false;

        float const gap = stand.GetExactDist2d(hodir);
        return gap < ULDUAR_HODIR_RANGED_MIN_BOSS_GAP || gap > ULDUAR_HODIR_CASTER_MAX_BOSS_GAP;
    };

    auto standFor = [&](Creature* fire)
    {
        float const gap = bot->GetExactDist2d(fire);
        if (gap <= ULDUAR_HODIR_FIRE_STAND_RADIUS)
            return bot->GetPosition();

        float const bearing = std::atan2(bot->GetPositionY() - fire->GetPositionY(),
                                         bot->GetPositionX() - fire->GetPositionX());
        return ValidateStaticFloorPoint(
            bot, Position(fire->GetPositionX() + std::cos(bearing) * ULDUAR_HODIR_FIRE_STAND_RADIUS,
                          fire->GetPositionY() + std::sin(bearing) * ULDUAR_HODIR_FIRE_STAND_RADIUS,
                          fire->GetPositionZ()));
    };

    if (held)
    {
        bool const burning = std::any_of(found.begin(), found.end(), [&](Creature* fire)
                                         { return fire && fire->IsAlive() && fire->GetGUID() == held->fire; });
        if (burning && !standRejects(held->stand))
        {
            held->rejectedSince = 0;
            out = held->stand;

            return true;
        }

        if (burning)
        {
            uint32 const now = getMSTime();
            if (!held->rejectedSince)
                held->rejectedSince = now;

            if (getMSTimeDiff(held->rejectedSince, now) < ULDUAR_HODIR_STAND_REJECT_DROP_MS)
                return false;
        }

        held.reset();
    }

    bool picked = false;
    float bestWalk = 0.0f;
    ObjectGuid bestFire;

    for (Creature* fire : found)
    {
        if (!fire || !fire->IsAlive())
            continue;

        float const walk = bot->GetExactDist2d(fire);
        if (walk > HodirBuffWalk(bot) + ULDUAR_HODIR_FIRE_STAND_RADIUS)
            continue;

        if (picked && walk >= bestWalk)
            continue;

        Position const stand = standFor(fire);
        if (bot->GetExactDist2d(&stand) > HodirBuffWalk(bot) || standRejects(stand))
            continue;

        out = stand;
        bestFire = fire->GetGUID();
        bestWalk = walk;
        picked = true;
    }

    if (picked)
        held = HodirFireLatch{bestFire, out};

    return picked;
}

bool GetHodirDodgePreference(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!PlayerbotAI::IsMelee(bot))
    {
        float tolerance = 0.0f;
        return GetHodirAnchor(botAI, bot, out, tolerance);
    }

    Unit* boss = GetHodir(botAI);
    if (!boss)
        return false;

    out = boss->GetPosition();
    return true;
}

static bool DeriveHodirAnchor(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance)
{
    if (!GetHodir(botAI))
        return false;

    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    if (mainTank || PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
    {
        HodirHoldLatch const* hold = HodirHoldOf(botAI, bot);
        if (!hold)
            return false;

        out = HodirTankSpot(bot, GetHodir(botAI), *hold, !mainTank);
        tolerance = ULDUAR_HODIR_TANK_HOLD_TOLERANCE;
        return true;
    }

    if (!PlayerbotAI::IsRanged(bot))
        return false;

    bool found = false;
    Position stand;
    if (FindHodirStarlightStand(botAI, bot, stand))
    {
        out = stand;
        tolerance = ULDUAR_HODIR_STARLIGHT_STAND_TOLERANCE;
        found = true;
    }
    else if (FindHodirFireStand(botAI, bot, stand))
    {
        out = stand;
        tolerance = ULDUAR_HODIR_FIRE_STAND_TOLERANCE;
        found = true;
    }

    return found;
}

bool GetHodirAnchor(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance)
{
    UldTargetReadScope const share(botAI);
    return DeriveHodirAnchor(botAI, bot, out, tolerance);
}

bool IsHodirStandWalkDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!IsHodirEngaged(botAI))
        return false;

    if (bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED))
        return false;

    if (PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot))
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (target && target->IsAlive() &&
            (target->GetEntry() == NPC_HODIR_FLASH_FREEZE_BLOCK || target->GetEntry() == NPC_HODIR_FLASH_FREEZE_PLAYER))
        {
            return false;
        }
    }

    if (IsHodirShelterWalkDue(botAI, bot))
        return false;

    if (IsHodirIcicleDodgeDue(botAI, bot))
        return false;

    if (IsHodirBitingColdShedArmed(botAI, bot))
        return false;

    if (IsHodirStormCloudSpreadDue(botAI, bot))
        return false;

    HodirStormGather gather;
    if (GetHodirStormGather(botAI, bot, gather))
        return false;

    Position anchor;
    float tolerance = 0.0f;
    if (GetHodirAnchor(botAI, bot, anchor, tolerance))
    {
        if (IsHodirWalkThroughLiveIcicle(bot, anchor, ULDUAR_HODIR_ICE_SHARDS_CLEAR,
                                         ULDUAR_HODIR_BIG_SHARDS_CLEAR))
            return false;

        return bot->GetExactDist2d(&anchor) > tolerance;
    }

    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* hodir = GetHodir(botAI);
    if (hodir && bot->GetExactDist2d(hodir) < ULDUAR_HODIR_RANGED_MIN_BOSS_GAP)
        return true;

    if (hodir && bot->GetExactDist2d(hodir) > ULDUAR_HODIR_CASTER_MAX_BOSS_GAP)
        return true;

    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest friendly players"))
    {
        Unit* ally = botAI->GetUnit(guid);
        if (!ally || ally == bot || !ally->IsAlive() || !ally->IsPlayer())
            continue;

        if (!PlayerbotAI::IsRanged(ally->ToPlayer()) && !PlayerbotAI::IsHeal(ally->ToPlayer()))
            continue;

        if (bot->GetExactDist2d(ally) < ULDUAR_HODIR_DECLUMP_RADIUS)
            return true;
    }

    return false;
}

Position FindHodirRangedSpot(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    std::vector<HazardCircle> hazards;

    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest friendly players"))
    {
        Unit* ally = botAI->GetUnit(guid);
        if (!ally || ally == bot || !ally->IsAlive() || !ally->IsPlayer())
            continue;

        if (!PlayerbotAI::IsRanged(ally->ToPlayer()) && !PlayerbotAI::IsHeal(ally->ToPlayer()))
            continue;

        if (bot->GetExactDist2d(ally) <= ULDUAR_HODIR_DODGE_LEASH)
            hazards.emplace_back(ally->GetPosition(), ULDUAR_HODIR_DECLUMP_RADIUS);
    }

    for (HazardCircle const& icicle : CollectHodirIcicleHazards(bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS,
                                                               ULDUAR_HODIR_ICE_SHARDS_CLEAR,
                                                               ULDUAR_HODIR_BIG_SHARDS_CLEAR))
        hazards.push_back(icicle);

    Unit* hodir = GetHodir(botAI);
    if (hodir)
        hazards.emplace_back(hodir->GetPosition(), ULDUAR_HODIR_RANGED_MIN_BOSS_GAP);

    auto inBand = [&](float x, float y)
    { return !hodir || hodir->GetExactDist2d(x, y) <= ULDUAR_HODIR_CASTER_MAX_BOSS_GAP; };

    Position const dest = FindNearestPositionClearOfHazards(
        bot, hazards, ULDUAR_HODIR_CASTER_MAX_BOSS_GAP, ULDUAR_HODIR_SWEEP_STEP, ULDUAR_HODIR_SWEEP_ANGLE_STEP, nullptr,
        inBand);

    return dest;
}
}
