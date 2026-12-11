/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirIcicles.h"

#include <list>
#include <vector>

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "HodirCommon.h"
#include "HodirStands.h"
#include "HodirState.h"
#include "UldTargets.h"

using namespace EncounterHelpers;

namespace UldHodir
{
static Creature* NearestHodirIcicle(Player* bot, uint32 entry, float radius)
{
    Creature* icicle = bot->FindNearestCreature(entry, radius);
    return IsHodirIcicleLethal(icicle) ? icicle : nullptr;
}

float GetHodirShelterPark(Creature* shelter)
{
    return shelter && shelter->GetEntry() == NPC_HODIR_ICICLE_DRIFT ? ULDUAR_HODIR_BIG_SHARDS_CLEAR
                                                                    : ULDUAR_HODIR_SAFE_AREA_TOLERANCE;
}

float GetHodirShelterRelease(Creature* shelter)
{
    return GetHodirShelterPark(shelter) +
           (ULDUAR_HODIR_SAFE_AREA_RELEASE - ULDUAR_HODIR_SAFE_AREA_TOLERANCE);
}

Creature* GetHodirShelter(PlayerbotAI* botAI, Player* bot)
{
    UldTargetReadScope const share(botAI);
    if (!bot || !GetHodir(botAI))
        return nullptr;

    ObjectGuid& latched = Mine(bot).shelter;

    std::vector<Creature*> candidates;
    std::list<Creature*> found;

    bot->GetCreatureListWithEntryInGrid(found, NPC_SNOWPACKED_ICICLE, ULDUAR_HODIR_ROOM_SEARCH_RADIUS);
    for (Creature* target : found)
        if (target && target->IsAlive())
            candidates.push_back(target);

    if (IsHodirFlashFreezeIncoming(botAI))
    {
        found.clear();
        bot->GetCreatureListWithEntryInGrid(found, NPC_HODIR_ICICLE_DRIFT, ULDUAR_HODIR_ROOM_SEARCH_RADIUS);
        for (Creature* drift : found)
            if (IsHodirIcicleLethal(drift))
                candidates.push_back(drift);
    }

    if (candidates.empty())
    {
        latched = ObjectGuid::Empty;

        return nullptr;
    }

    Creature* best = nullptr;

    if (!latched.IsEmpty())
        for (Creature* candidate : candidates)
            if (candidate->GetGUID() == latched)
            {
                best = candidate;
                break;
            }

    if (!best)
    {
        float bestDist = 0.0f;
        for (Creature* candidate : candidates)
        {
            float const dist = bot->GetExactDist2d(candidate);
            if (!best || dist < bestDist)
            {
                best = candidate;
                bestDist = dist;
            }
        }

        latched = best->GetGUID();
    }

    return best;
}

bool IsHodirInLandedShelter(PlayerbotAI* botAI, Player* bot)
{
    Creature* shelter = GetHodirShelter(botAI, bot);
    return shelter && shelter->GetEntry() == NPC_SNOWPACKED_ICICLE &&
           bot->GetExactDist2d(shelter) <= GetHodirShelterPark(shelter);
}

bool IsHodirShelterWalkDue(PlayerbotAI* botAI, Player* bot)
{
    if (!GetHodir(botAI))
        return false;

    if (!IsHodirFlashFreezeIncoming(botAI))
        return false;

    Creature* shelter = GetHodirShelter(botAI, bot);
    if (!shelter)
        return false;

    return bot->GetExactDist2d(shelter) > GetHodirShelterRelease(shelter);
}

bool IsHodirIcicleDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!GetHodir(botAI))
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    if (NearestHodirIcicle(bot, NPC_HODIR_ICICLE_SMALL,
                           ULDUAR_HODIR_ICE_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN))
        return true;

    Creature* drift = NearestHodirIcicle(bot, NPC_HODIR_ICICLE_DRIFT,
                                         ULDUAR_HODIR_BIG_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN);
    if (!drift)
        return false;

    return drift->FindNearestCreature(NPC_SNOWPACKED_ICICLE, ULDUAR_HODIR_SAFE_AREA_RADIUS) == nullptr;
}

Position FindHodirDodgeSpot(PlayerbotAI* botAI, Player* bot, std::vector<HazardCircle> const& hazards)
{
    Position preference;
    Position const* preferNear = GetHodirDodgePreference(botAI, bot, preference) ? &preference : nullptr;

    Position dest = FindNearestPositionClearOfHazards(bot, hazards, ULDUAR_HODIR_DODGE_LEASH, ULDUAR_HODIR_SWEEP_STEP,
                                                      ULDUAR_HODIR_SWEEP_ANGLE_STEP, preferNear);

    if (IsEmptyPosition(dest))
        dest = FindNearestPositionClearOfHazards(
            bot,
            CollectHodirIcicleHazards(bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS,
                                      ULDUAR_HODIR_ICE_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN,
                                      ULDUAR_HODIR_BIG_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN),
            ULDUAR_HODIR_DODGE_LEASH * 2.0f, ULDUAR_HODIR_SWEEP_STEP, ULDUAR_HODIR_SWEEP_ANGLE_STEP, preferNear);

    return dest;
}
}
