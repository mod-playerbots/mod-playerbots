/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionDodges.h"

#include "Creature.h"
#include "GameObject.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTsunami.h"
#include "TemporarySummon.h"
#include "Timer.h"

#include <algorithm>
#include <cmath>
#include <list>

namespace OsSartharion
{
namespace
{
constexpr uint32 FISSURE_BLAST_LEFT_MS = 4900;
constexpr uint32 FISSURE_SPENT_LEFT_MS = 4500;
constexpr uint32 PORTAL_RUN_SLACK_MS = 1500;

bool PortalRunBeatsBlast(Player* bot, uint32 fissureLeftMs)
{
    GameObject* portal = TwilightPortalFor(bot);
    if (!portal || !WaveClearsY(portal->GetPositionY(), ClassifyTsunamiWave(bot)))
        return false;

    float const run = std::max(bot->GetExactDist2d(portal) - portal->GetInteractionDistance(), 0.0f);
    uint32 const runMs = static_cast<uint32>(run / std::max(bot->GetSpeed(MOVE_RUN), 1.0f) * 1000.0f);
    return fissureLeftMs > FISSURE_BLAST_LEFT_MS + PORTAL_RUN_SLACK_MS + runMs;
}

bool FissureHarmless(Player* bot, Creature* fissure)
{
    TempSummon* summon = LoneOffTankRaid(bot) ? fissure->ToTempSummon() : nullptr;
    if (!summon || summon->GetSummonType() != TEMPSUMMON_TIMED_DESPAWN)
        return false;

    return summon->GetTimer() <= FISSURE_SPENT_LEFT_MS || PortalRunBeatsBlast(bot, summon->GetTimer());
}
}

SartharionSnapshot const& SartharionSnapshotFor(PlayerbotAI* botAI)
{
    thread_local PlayerbotAI* cachedFor = nullptr;
    thread_local uint32 cachedAtMs = 0;
    thread_local SartharionSnapshot cached;

    uint32 const now = getMSTime();
    if (cachedFor == botAI && cachedAtMs == now && cachedAtMs)
        return cached;

    cachedFor = botAI;
    cachedAtMs = now;
    cached = SartharionSnapshot();

    Player* bot = botAI->GetBot();
    cached.encounterActive = SartharionEncounterActive(bot);
    if (!cached.encounterActive)
        return cached;

    cached.boss = GetSartharion(bot);
    cached.dodgeLive = ClassifyTsunamiWave(bot) != TsunamiWave::None || FissureNear(bot, FISSURE_CLEAR_RADIUS);
    return cached;
}

bool NeedsPlatformReturn(Player* bot)
{
    if (bot->GetMapId() != OS_MAP_ID || !SartharionEncounterActive(bot))
        return false;

    if (!InsideRoom(bot))
        return true;

    if (PlayerbotAI::IsMainTank(bot) && !MainTankDragDone(bot))
        return false;

    return OffThePlatform(bot);
}

bool NeedsTsunamiDodge(Player* bot)
{
    if (HasTwilightShift(bot))
    {
        if (!TwilightRealmWaveWait(bot) || WaveClearsY(bot->GetPositionY(), ClassifyTsunamiWave(bot)))
            return false;

        return std::abs(bot->GetPositionY() - SafeCorridorY(bot)) > CorridorToleranceFor(bot);
    }

    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    TsunamiWave const wave = ClassifyTsunamiWave(bot);
    if (wave == TsunamiWave::None)
        return false;

    if (WaveClearsY(bot->GetPositionY(), wave))
        return false;

    return std::abs(bot->GetPositionY() - SafeCorridorY(bot)) > CorridorToleranceFor(bot);
}

bool NeedsFissureDodge(Player* bot)
{
    if (!OnThePlatform(bot) || !SartharionEncounterActive(bot))
        return false;

    return FissureNear(bot, FISSURE_CLEAR_RADIUS) != nullptr;
}

Unit* FissureNear(Player* bot, float radius)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NpcId::TwilightFissure, radius);

    Unit* nearest = nullptr;
    float best = 0.0f;
    for (Creature* fissure : found)
    {
        if (!fissure || !fissure->IsAlive() || !InsideRoom(fissure) || FissureHarmless(bot, fissure))
            continue;

        float const distance = bot->GetExactDist2d(fissure);
        if (!nearest || distance < best)
        {
            nearest = fissure;
            best = distance;
        }
    }
    return nearest;
}

bool FissureBlocks(Player* bot, float x, float y)
{
    if (!bot)
        return false;

    float const radius = FISSURE_CLEAR_RADIUS + bot->GetExactDist2d(x, y);

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NpcId::TwilightFissure, radius);

    for (Creature* fissure : found)
    {
        if (!fissure || !fissure->IsAlive() || !InsideRoom(fissure) || FissureHarmless(bot, fissure))
            continue;

        if (fissure->GetExactDist2d(x, y) < FISSURE_CLEAR_RADIUS)
            return true;
    }
    return false;
}

SartharionMechanic LiveMechanic(PlayerbotAI* botAI)
{
    thread_local PlayerbotAI* cachedFor = nullptr;
    thread_local uint32 cachedAtMs = 0;
    thread_local SartharionMechanic cached = SartharionMechanic::None;

    uint32 const now = getMSTime();
    if (cachedFor == botAI && cachedAtMs == now && cachedAtMs)
        return cached;

    cachedFor = botAI;
    cachedAtMs = now;

    Player* bot = botAI->GetBot();
    if (NeedsPlatformReturn(bot))
        cached = SartharionMechanic::OffPlatform;
    else if (NeedsTsunamiDodge(bot))
        cached = SartharionMechanic::Tsunami;
    else if (NeedsFissureDodge(bot))
        cached = SartharionMechanic::Fissure;
    else
        cached = SartharionMechanic::None;

    return cached;
}
}
