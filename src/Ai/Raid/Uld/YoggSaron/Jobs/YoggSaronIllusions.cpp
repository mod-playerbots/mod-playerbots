/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronIllusions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronPortals.h"

namespace UldYoggSaron
{
bool YoggSaronBrainRoomApproachable(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    if (!YoggSaronInfluenceTentaclesCleared(botAI))
        return false;

    uint32 doorEntry = 0;
    switch (YoggSaronRoomOf(bot))
    {
        case YOGG_SARON_ROOM_BRAIN:
            for (uint32 entry = GO_CHAMBER_ILLUSION_DOORS; entry <= GO_STORMWIND_ILLUSION_DOORS; ++entry)
                if (GameObject* open = YoggSaronNearestDoor(botAI, entry))
                    if (open->GetGoState() == GO_STATE_ACTIVE)
                        return true;

            return false;
        case YOGG_SARON_ROOM_STORMWIND:
            doorEntry = GO_STORMWIND_ILLUSION_DOORS;
            break;
        case YOGG_SARON_ROOM_ICECROWN:
            doorEntry = GO_ICECROWN_ILLUSION_DOORS;
            break;
        case YOGG_SARON_ROOM_CHAMBER:
            doorEntry = GO_CHAMBER_ILLUSION_DOORS;
            break;
        default:
            return false;
    }

    GameObject* door = YoggSaronNearestDoor(botAI, doorEntry);

    return door && door->GetGoState() == GO_STATE_ACTIVE;
}

YoggSaronRoomState YoggSaronRoomStateOf(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    YoggSaronRoomState state = YOGG_SARON_ROOM_STATE_NONE;
    switch (YoggSaronRoomOf(bot))
    {
        case YOGG_SARON_ROOM_BRAIN:
            state = YOGG_SARON_ROOM_STATE_AT_BRAIN;
            break;
        case YOGG_SARON_ROOM_STORMWIND:
        case YOGG_SARON_ROOM_ICECROWN:
        case YOGG_SARON_ROOM_CHAMBER:
        {
            if (YoggSaronInfluenceTentaclesCleared(botAI))
            {
                state = YoggSaronBrainRoomApproachable(botAI) ? YOGG_SARON_ROOM_STATE_TO_BRAIN
                                                              : YOGG_SARON_ROOM_STATE_DOOR_SHUT;
                break;
            }

            if (YoggSaronReprisalHold(botAI))
            {
                state = YOGG_SARON_ROOM_STATE_REPRISAL;
                break;
            }

            Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
            if (target && target->IsAlive() && bot->IsWithinLOSInMap(target))
                state = YOGG_SARON_ROOM_STATE_FIGHTING;
            else if (YoggSaronIllusionStaged(botAI))
                state = YOGG_SARON_ROOM_STATE_STAGED;
            else
                state = YOGG_SARON_ROOM_STATE_WALKING_IN;
            break;
        }
        default:
            break;
    }

    return state;
}

std::vector<Unit*> GetYoggSaronSkullsInArc(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (reads && reads->skullsInArcRead)
    {
        std::vector<Unit*> cached;
        for (ObjectGuid const& guid : reads->skullsInArc)
            if (Creature* skull = ObjectAccessor::GetCreature(*bot, guid))
                cached.push_back(skull);

        return cached;
    }

    std::list<Creature*> skulls;
    bot->GetCreatureListWithEntryInGrid(skulls, NPC_LAUGHING_SKULL, ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS);

    std::vector<Unit*> inArc;
    for (Creature* skull : skulls)
    {
        if (!skull->IsAlive())
            continue;

        if (bot->GetExactDist2d(skull) > ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS)
            continue;

        if (bot->HasInArc(static_cast<float>(M_PI), skull))
            inArc.push_back(skull);
    }

    if (reads)
    {
        reads->skullsInArcRead = true;
        for (Unit* skull : inArc)
            reads->skullsInArc.push_back(skull->GetGUID());
    }

    return inArc;
}

std::vector<Position> GetYoggSaronSkullsInRange(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> skulls;
    bot->GetCreatureListWithEntryInGrid(skulls, NPC_LAUGHING_SKULL, ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS);

    std::vector<Position> found;
    for (Creature* skull : skulls)
        if (skull->IsAlive() && bot->GetExactDist2d(skull) <= ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS)
            found.push_back(skull->GetPosition());

    return found;
}

uint32 YoggSaronSkullsAhead(std::vector<Position> const& skulls, float x, float y, float heading)
{
    uint32 ahead = 0;
    for (Position const& skull : skulls)
        if (YoggSaronHeadingGap(std::atan2(skull.GetPositionY() - y, skull.GetPositionX() - x), heading) <
            static_cast<float>(M_PI) / 2.0f)
            ++ahead;

    return ahead;
}

uint32 YoggSaronAngledSkullHeading(std::vector<Position> const& skulls, float x, float y, float targetBearing,
                                   float& heading)
{
    heading = Position::NormalizeOrientation(targetBearing);
    uint32 fewest = YoggSaronSkullsAhead(skulls, x, y, heading);

    int32 const steps =
        static_cast<int32>(ULDUAR_YOGG_SARON_SKULL_TARGET_TURN / ULDUAR_YOGG_SARON_SKULL_TARGET_STEP + 0.5f);
    for (int32 step = 1; fewest && step <= steps; ++step)
    {
        float const turn = step * ULDUAR_YOGG_SARON_SKULL_TARGET_STEP;
        for (float const side : {turn, -turn})
        {
            float const candidate = Position::NormalizeOrientation(targetBearing + side);
            uint32 const ahead = YoggSaronSkullsAhead(skulls, x, y, candidate);
            if (ahead < fewest)
            {
                fewest = ahead;
                heading = candidate;
            }
        }
    }

    return fewest;
}

bool YoggSaronFacingClearOfSkulls(std::vector<Position> const& skulls, float x, float y, float targetX,
                                  float targetY)
{
    float heading = 0.0f;
    return YoggSaronAngledSkullHeading(skulls, x, y, std::atan2(targetY - y, targetX - x), heading) == 0;
}

namespace
{
struct IllusionMobInRangeCheck
{
    Acore::AnyUnitInObjectRangeCheck inRange;
    Position centre;
    float radius;

    bool operator()(Unit* unit)
    {
        if (!unit->IsAlive())
            return false;

        return std::find(ULDUAR_YOGG_SARON_ILLUSION_MOBS.begin(), ULDUAR_YOGG_SARON_ILLUSION_MOBS.end(),
                         unit->GetEntry()) != ULDUAR_YOGG_SARON_ILLUSION_MOBS.end() &&
               centre.GetExactDist2d(unit) <= radius && inRange(unit);
    }
};
}

Unit* YoggSaronLiveIllusionMob(PlayerbotAI* botAI, float radius, Position const* centre)
{
    Player* bot = botAI->GetBot();
    Position const around = centre ? *centre : bot->GetPosition();

    float const sweep = bot->GetExactDist2d(around.GetPositionX(), around.GetPositionY()) + radius;

    std::vector<Unit*> found;
    IllusionMobInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(bot, sweep), around, radius};
    Acore::UnitListSearcher<IllusionMobInRangeCheck> searcher(bot, found, check);
    Cell::VisitObjects(bot, searcher, sweep);

    return found.empty() ? nullptr : found.front();
}

std::vector<Unit*> GetYoggSaronRoomIllusionMobs(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Position middle;
    if (!YoggSaronRoomMiddle(bot, middle))
        return {};

    float const radius = ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS;
    float const sweep = bot->GetExactDist2d(middle.GetPositionX(), middle.GetPositionY()) + radius;

    std::vector<Unit*> found;
    IllusionMobInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(bot, sweep), middle, radius};
    Acore::UnitListSearcher<IllusionMobInRangeCheck> searcher(bot, found, check);
    Cell::VisitObjects(bot, searcher, sweep);

    std::sort(found.begin(), found.end(),
              [bot](Unit* left, Unit* right) { return bot->GetExactDist(left) < bot->GetExactDist(right); });

    return found;
}

namespace
{
bool YoggSaronIllusionHealerStationNow(PlayerbotAI* botAI, Position& station)
{
    Player* bot = botAI->GetBot();

    Position middle;
    if (!YoggSaronRoomMiddle(bot, middle))
        return false;

    std::vector<Unit*> const mobs = GetYoggSaronRoomIllusionMobs(botAI);
    if (mobs.empty())
    {
        station = middle;
        return true;
    }

    float x = 0.0f;
    float y = 0.0f;
    for (Unit* mob : mobs)
    {
        x += mob->GetPositionX();
        y += mob->GetPositionY();
    }

    x /= static_cast<float>(mobs.size());
    y /= static_cast<float>(mobs.size());

    station = Position(x, y, middle.GetPositionZ());

    return true;
}
}

bool YoggSaronIllusionHealerStation(PlayerbotAI* botAI, Position& station)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (reads && reads->healerStationRead)
    {
        station = reads->healerStation;
        return reads->healerStationFound;
    }

    bool const found = YoggSaronIllusionHealerStationNow(botAI, station);

    if (reads)
    {
        reads->healerStationRead = true;
        reads->healerStationFound = found;
        reads->healerStation = station;
    }

    return found;
}

bool YoggSaronInfluenceTentaclesCleared(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const brainRoom = YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN;
    float const radius = brainRoom ? ULDUAR_YOGG_SARON_BRAIN_ROOM_RADIUS + ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS
                                   : ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS;

    Position middle;
    Position const around = !brainRoom && YoggSaronRoomMiddle(bot, middle) ? middle : bot->GetPosition();

    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (reads)
        for (YoggSaronPassReads::ClearRead const& answer : reads->tentaclesCleared)
            if (answer.radius == radius && answer.x == around.GetPositionX() &&
                answer.y == around.GetPositionY())
                return answer.cleared;

    bool const cleared = !YoggSaronLiveIllusionMob(botAI, radius, &around);
    if (reads)
        reads->tentaclesCleared.push_back(
            {around.GetPositionX(), around.GetPositionY(), radius, cleared});

    return cleared;
}

bool YoggSaronReprisalHold(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->reprisalHold.count(bot->GetGUID()) != 0;
}

Player* YoggSaronRoomHealer(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    Group* group = bot->GetGroup();
    if (!group || (room != YOGG_SARON_ROOM_STORMWIND && room != YOGG_SARON_ROOM_ICECROWN &&
                   room != YOGG_SARON_ROOM_CHAMBER))
        return nullptr;

    Player* nearest = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !PlayerbotAI::IsHeal(member) ||
            YoggSaronRoomOf(member) != room)
            continue;

        if (!nearest || bot->GetExactDist2d(member) < bot->GetExactDist2d(nearest))
            nearest = member;
    }

    return nearest;
}

Player* YoggSaronReprisalHealTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    Group* group = bot->GetGroup();
    if (!group || !bot->IsAlive() || !PlayerbotAI::IsHeal(bot) ||
        bot->GetHealthPct() < ULDUAR_YOGG_SARON_REPRISAL_STOP_PCT ||
        (room != YOGG_SARON_ROOM_STORMWIND && room != YOGG_SARON_ROOM_ICECROWN && room != YOGG_SARON_ROOM_CHAMBER))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || state->reprisalHold.empty())
        return nullptr;

    Player* lowest = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !state->reprisalHold.count(member->GetGUID()) ||
            member->GetHealthPct() >= ULDUAR_YOGG_SARON_REPRISAL_RESUME_PCT || YoggSaronRoomOf(member) != room ||
            !bot->IsWithinDistInMap(member, sPlayerbotAIConfig.HealDistance) || !bot->IsWithinLOSInMap(member))
            continue;

        if (!lowest || member->GetHealthPct() < lowest->GetHealthPct())
            lowest = member;
    }

    return lowest;
}

char const* YoggSaronReprisalHealSpell(PlayerbotAI* botAI, Player* target)
{
    Player* bot = botAI->GetBot();
    std::vector<char const*> heals;
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            heals = {"penance", "flash heal"};
            if (!botAI->HasAura("renew", target, false, true))
                heals.push_back("renew");
            break;
        case CLASS_SHAMAN:
            heals = {"riptide", "healing wave", "lesser healing wave"};
            break;
        case CLASS_PALADIN:
            heals = {"holy shock", "holy light", "flash of light"};
            break;
        case CLASS_DRUID:
            if (!botAI->HasAura("rejuvenation", target, false, true))
                heals.push_back("rejuvenation");
            heals.insert(heals.end(), {"swiftmend", "nourish"});
            break;
        default:
            break;
    }

    for (char const* heal : heals)
        if (botAI->CanCastSpell(heal, target))
            return heal;

    return nullptr;
}

void YoggSaronTickReprisal(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ObjectGuid const guid = bot->GetGUID();
    bool const held = state.reprisalHold.count(guid) != 0;

    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    bool const inIllusion =
        room == YOGG_SARON_ROOM_STORMWIND || room == YOGG_SARON_ROOM_ICECROWN || room == YOGG_SARON_ROOM_CHAMBER;

    float const line = held ? ULDUAR_YOGG_SARON_REPRISAL_RESUME_PCT : ULDUAR_YOGG_SARON_REPRISAL_STOP_PCT;
    bool hold = inIllusion && bot->IsAlive() && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) &&
                bot->GetHealthPct() < line;
    hold = hold && !YoggSaronInfluenceTentaclesCleared(botAI) &&
           !YoggSaronInduceMadnessWithin(botAI, ULDUAR_YOGG_SARON_REPRISAL_ALL_IN_MS);

    bool const roomHealer = hold && YoggSaronRoomHealer(botAI);
    bool const healerComing = hold && !roomHealer && YoggSaronHealerOnTheWayDown(botAI);
    hold = roomHealer || healerComing;

    if (hold)
        state.reprisalHold.insert(guid);
    else if (held)
        state.reprisalHold.erase(guid);
}

namespace
{
YoggSaronEncounterState& YoggSaronShareStateFor(YoggSaronEncounterState& state)
{
    if (state.shareWave != state.waveOrdinal)
    {
        state.shareWave = state.waveOrdinal;
        state.icecrownCluster.clear();
        state.stormwindShare.clear();
        state.firstTentacle.clear();
    }

    return state;
}

uint8 YoggSaronIcecrownClusterAt(Unit const* unit)
{
    uint8 nearest = 0;
    for (uint8 cluster = 1; cluster < ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT; ++cluster)
        if (unit->GetExactDist2d(ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS[cluster]) <
            unit->GetExactDist2d(ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS[nearest]))
            nearest = cluster;

    return nearest;
}

uint8 YoggSaronIcecrownClusterOf(YoggSaronEncounterState& state, Player* bot)
{
    auto const it = state.icecrownCluster.find(bot->GetGUID());
    if (it != state.icecrownCluster.end())
        return it->second;

    std::array<uint32, ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT> planned{};
    for (auto const& [guid, cluster] : state.icecrownCluster)
        ++planned[cluster];

    constexpr std::array<uint8, ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT> byLandingDistance = {2, 0, 1};
    uint8 joined = byLandingDistance[0];
    for (uint8 const cluster : byLandingDistance)
        if (planned[cluster] < planned[joined])
            joined = cluster;

    state.icecrownCluster[bot->GetGUID()] = joined;
    return joined;
}

bool YoggSaronIcecrownClusterManned(YoggSaronEncounterState const& state, Player* bot, uint8 cluster)
{
    for (auto const& [guid, planned] : state.icecrownCluster)
    {
        if (planned != cluster || guid == bot->GetGUID())
            continue;

        Player* member = ObjectAccessor::FindPlayer(guid);
        if (member && member->IsAlive() && YoggSaronRoomOf(member) == YOGG_SARON_ROOM_ICECROWN)
            return true;
    }

    return false;
}

ObjectGuid YoggSaronFirstTentacleOf(YoggSaronEncounterState& state, Player* bot, YoggSaronRoom room,
                                    std::vector<Unit*> const& mobs)
{
    auto const it = state.firstTentacle.find(bot->GetGUID());
    if (it != state.firstTentacle.end())
        return it->second;

    if (mobs.empty())
        return ObjectGuid::Empty;

    std::unordered_set<ObjectGuid> taken;
    for (auto const& [guid, tentacle] : state.firstTentacle)
    {
        Player* member = ObjectAccessor::FindPlayer(guid);
        if (member && member->IsAlive() && YoggSaronRoomOf(member) == room)
            taken.insert(tentacle);
    }

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && !IsYoggSaronBot(member) && YoggSaronRoomOf(member) == room)
                taken.insert(member->GetTarget());
        }
    }

    Position const& landing = room == YOGG_SARON_ROOM_STORMWIND ? ULDUAR_YOGG_SARON_STORMWIND_KEEPER_ENTRANCE
                                                                : ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_ENTRANCE;
    Unit* farthest = nullptr;
    for (Unit* mob : mobs)
        if (!taken.count(mob->GetGUID()) &&
            (!farthest || mob->GetExactDist2d(landing) > farthest->GetExactDist2d(landing)))
            farthest = mob;

    ObjectGuid const first = farthest ? farthest->GetGUID() : ObjectGuid::Empty;
    state.firstTentacle[bot->GetGUID()] = first;
    return first;
}

uint32 YoggSaronTentacleAttackers(Player* bot, Unit* tentacle, YoggSaronRoom room, bool lowerGuidOnly = false)
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    uint32 attackers = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && !PlayerbotAI::IsHeal(member) &&
            member->GetTarget() == tentacle->GetGUID() && YoggSaronRoomOf(member) == room &&
            (!lowerGuidOnly || member->GetGUID() < bot->GetGUID()))
            ++attackers;
    }

    return attackers;
}

Unit* YoggSaronTentacleToJoin(PlayerbotAI* botAI, std::vector<Unit*> const& mobs, YoggSaronRoom room)
{
    Player* bot = botAI->GetBot();
    Position stage;
    if (!YoggSaronIllusionStageSpot(bot, stage))
        return nullptr;

    std::vector<Unit*> nearStage;
    std::copy_if(mobs.begin(), mobs.end(), std::back_inserter(nearStage), [&stage](Unit* mob)
                 { return mob->GetExactDist2d(stage) <= ULDUAR_YOGG_SARON_STAGE_JOIN_RADIUS; });

    Unit* best = nullptr;
    std::pair<uint32, float> bestKey;
    for (Unit* mob : nearStage)
    {
        std::pair<uint32, float> const key{YoggSaronTentacleAttackers(bot, mob, room), mob->GetExactDist2d(stage)};
        if (!best || key < bestKey)
        {
            best = mob;
            bestKey = key;
        }
    }

    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (best && current && std::find(nearStage.begin(), nearStage.end(), current) != nearStage.end() &&
        (YoggSaronTentacleAttackers(bot, current, room) <= bestKey.first ||
         !YoggSaronTentacleAttackers(bot, current, room, true)))
        return current;

    return best;
}

Unit* YoggSaronLinkedTentacle(Player* bot, std::vector<Unit*> const& mobs, YoggSaronRoom room, bool idle)
{
    Player* partner = YoggSaronBrainLinkPartner(bot);
    if (!partner || mobs.empty() || YoggSaronRoomOf(partner) != room)
        return nullptr;

    if (PlayerbotAI::IsHeal(partner))
        return *std::min_element(mobs.begin(), mobs.end(), [partner](Unit* left, Unit* right)
                                 { return partner->GetExactDist2d(left) < partner->GetExactDist2d(right); });

    if (!idle && IsYoggSaronBot(partner) && bot->GetGUID() < partner->GetGUID())
        return nullptr;

    ObjectGuid const partnerTarget = partner->GetTarget();
    auto const mob =
        std::find_if(mobs.begin(), mobs.end(), [partnerTarget](Unit* unit) { return unit->GetGUID() == partnerTarget; });

    return mob != mobs.end() ? *mob : nullptr;
}
}

void YoggSaronTickIllusionShare(YoggSaronEncounterState& shared, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    bool const applies = (room == YOGG_SARON_ROOM_ICECROWN || room == YOGG_SARON_ROOM_STORMWIND ||
                          room == YOGG_SARON_ROOM_CHAMBER) &&
                         bot->IsAlive() && !PlayerbotAI::IsHeal(bot);

    YoggSaronEncounterState& state = YoggSaronShareStateFor(shared);
    if (!applies)
    {
        state.illusionShare.erase(bot->GetGUID());
        return;
    }

    std::vector<Unit*> const mobs = GetYoggSaronRoomIllusionMobs(botAI);
    YoggSaronEncounterState::IllusionShare& share = state.illusionShare[bot->GetGUID()];
    share.allowed.clear();

    auto const allow = [&share](Unit* mob) { share.allowed.push_back(mob->GetGUID()); };
    auto const liveFirst = [&]() -> Unit*
    {
        ObjectGuid const first = YoggSaronFirstTentacleOf(state, bot, room, mobs);
        auto const mob =
            std::find_if(mobs.begin(), mobs.end(), [first](Unit* unit) { return unit->GetGUID() == first; });

        return mob != mobs.end() ? *mob : nullptr;
    };

    std::string label;
    if (YoggSaronInduceMadnessWithin(botAI, ULDUAR_YOGG_SARON_SHARE_LIFT_MS))
    {
        std::for_each(mobs.begin(), mobs.end(), allow);
        label = "lifted";
    }
    else if (room == YOGG_SARON_ROOM_ICECROWN)
    {
        static constexpr char const* names[ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT] = {"west", "south", "east"};
        uint8 const own = YoggSaronIcecrownClusterOf(state, bot);

        std::array<bool, ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT> live{};
        for (Unit* mob : mobs)
            live[YoggSaronIcecrownClusterAt(mob)] = true;

        if (live[own])
        {
            for (Unit* mob : mobs)
                if (YoggSaronIcecrownClusterAt(mob) == own)
                    allow(mob);

            label = names[own];
        }
        else
        {
            for (uint8 cluster = 0; cluster < ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT; ++cluster)
            {
                if (!live[cluster] || YoggSaronIcecrownClusterManned(state, bot, cluster))
                    continue;

                for (Unit* mob : mobs)
                    if (YoggSaronIcecrownClusterAt(mob) == cluster)
                        allow(mob);
            }

            label = "orphan";
        }
    }
    else if (room == YOGG_SARON_ROOM_CHAMBER)
    {
        Unit* first = liveFirst();
        if (first)
            allow(first);
        else
            std::for_each(mobs.begin(), mobs.end(), allow);

        label = first ? "first" : "free";
    }
    else
    {
        YoggSaronEncounterState::StormwindShare& stormwind = state.stormwindShare[bot->GetGUID()];
        Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        bool const onTentacle =
            target && target->IsAlive() &&
            std::find(ULDUAR_YOGG_SARON_ILLUSION_MOBS.begin(), ULDUAR_YOGG_SARON_ILLUSION_MOBS.end(),
                      target->GetEntry()) != ULDUAR_YOGG_SARON_ILLUSION_MOBS.end();

        Unit* const first = stormwind.role == YoggSaronEncounterState::STORMWIND_FIRST ? liveFirst() : nullptr;
        if (first)
        {
            stormwind.held = first->GetGUID();
            stormwind.heldNear = first->GetExactDist2d(ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT) <=
                                 ULDUAR_YOGG_SARON_STORMWIND_HELPER_RADIUS;
        }
        else if (stormwind.role == YoggSaronEncounterState::STORMWIND_FIRST)
        {
            if (onTentacle)
            {
                stormwind.held = target->GetGUID();
                stormwind.heldNear = target->GetExactDist2d(ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT) <=
                                     ULDUAR_YOGG_SARON_STORMWIND_HELPER_RADIUS;
            }
            else if (!stormwind.held.IsEmpty())
            {
                Unit* held = ObjectAccessor::GetUnit(*bot, stormwind.held);
                if (!held || !held->IsAlive())
                    stormwind.role = stormwind.heldNear ? YoggSaronEncounterState::STORMWIND_HELPER
                                                        : YoggSaronEncounterState::STORMWIND_DONE;
            }
        }

        if (stormwind.role == YoggSaronEncounterState::STORMWIND_DONE)
        {
            for (Unit* mob : mobs)
                if ((onTentacle && mob == target) || !YoggSaronTentacleAttackers(bot, mob, room))
                    allow(mob);

            label = "done";
        }
        else if (first)
        {
            allow(first);
            label = "first";
        }
        else
        {
            std::for_each(mobs.begin(), mobs.end(), allow);
            label = stormwind.role == YoggSaronEncounterState::STORMWIND_HELPER ? "helper" : "spare";
        }
    }

    if (Unit* linked = YoggSaronLinkedTentacle(bot, mobs, room, false))
    {
        share.allowed.assign(1, linked->GetGUID());
        label = "linked";
    }

    Unit* marked = botAI->GetAiObjectContext()->GetValue<Unit*>("rti target")->Get();
    if (marked && std::find(mobs.begin(), mobs.end(), marked) != mobs.end() &&
        std::find(share.allowed.begin(), share.allowed.end(), marked->GetGUID()) == share.allowed.end())
        allow(marked);

    share.staged = false;
    if (!mobs.empty() && share.allowed.empty())
    {
        if (Unit* join = YoggSaronTentacleToJoin(botAI, mobs, room))
        {
            allow(join);
            label = "joined";
        }
        else if (Unit* linked = YoggSaronLinkedTentacle(bot, mobs, room, true))
        {
            allow(linked);
            label = "linked";
        }
        else
        {
            share.staged = true;
            label = "staged";
        }
    }
}

bool YoggSaronIllusionTentacleAllowed(PlayerbotAI* botAI, Unit* tentacle)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return true;

    auto const it = state->illusionShare.find(bot->GetGUID());
    if (it == state->illusionShare.end())
        return true;

    std::vector<ObjectGuid> const& allowed = it->second.allowed;
    return std::find(allowed.begin(), allowed.end(), tentacle->GetGUID()) != allowed.end();
}

bool YoggSaronIllusionStaged(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    auto const it = state->illusionShare.find(bot->GetGUID());

    return it != state->illusionShare.end() && it->second.staged;
}

bool YoggSaronIllusionStageSpot(Player* bot, Position& spot)
{
    switch (YoggSaronRoomOf(bot))
    {
        case YOGG_SARON_ROOM_ICECROWN:
            spot = ULDUAR_YOGG_SARON_ICECROWN_STAGE_SPOT;
            return true;
        case YOGG_SARON_ROOM_STORMWIND:
            spot = ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT;
            return true;
        default:
            return false;
    }
}
}
