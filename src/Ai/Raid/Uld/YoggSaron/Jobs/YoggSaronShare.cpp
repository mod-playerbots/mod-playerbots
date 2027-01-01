/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronShare.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronIllusions.h"
#include <algorithm>

namespace UldYoggSaron
{
namespace
{
using Mobs = std::vector<Unit*>;
using Clusters = std::array<uint8, ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT>;

template <class Keep>
Mobs Only(Mobs const& mobs, Keep const& keep)
{
    Mobs kept;
    std::ranges::copy_if(mobs, std::back_inserter(kept), keep);
    return kept;
}

Unit* Among(Mobs const& mobs, ObjectGuid guid)
{
    auto const mob = std::ranges::find_if(mobs, [guid](Unit* unit) { return unit->GetGUID() == guid; });
    return mob == mobs.end() ? nullptr : *mob;
}

bool LivesIn(ObjectGuid guid, YoggSaronRoom room)
{
    Player* member = ObjectAccessor::FindPlayer(guid);
    return member && member->IsAlive() && YoggSaronRoomOf(member) == room;
}

uint8 ClusterAt(Unit const* unit)
{
    return static_cast<uint8>(
        std::ranges::min_element(ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS, {},
                                 [unit](Position const& cluster) { return unit->GetExactDist2d(cluster); }) -
        std::begin(ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS));
}

uint8 OwnCluster(YoggSaronEncounterState& state, Player* bot)
{
    auto const [own, missing] = state.icecrownCluster.try_emplace(bot->GetGUID());
    if (missing)
    {
        constexpr Clusters byLandingDistance = {2, 0, 1};
        own->second = *std::ranges::min_element(byLandingDistance, {},
                                                [&](uint8 cluster)
                                                {
                                                    return std::ranges::count_if(
                                                        state.icecrownCluster, [&](auto const& planned) {
                                                            return planned.first != bot->GetGUID() &&
                                                                   planned.second == cluster;
                                                        });
                                                });
    }

    return own->second;
}

Mobs IcecrownShare(YoggSaronEncounterState& state, Player* bot, Mobs const& mobs)
{
    uint8 const own = OwnCluster(state, bot);
    if (Mobs const mine = Only(mobs, [own](Unit* mob) { return ClusterAt(mob) == own; }); !mine.empty())
        return mine;

    auto const manned = [&](uint8 cluster)
    {
        return std::ranges::any_of(state.icecrownCluster,
                                   [&](auto const& planned)
                                   {
                                       return planned.second == cluster && planned.first != bot->GetGUID() &&
                                              LivesIn(planned.first, YOGG_SARON_ROOM_ICECROWN);
                                   });
    };
    return Only(mobs, [&](Unit* mob) { return !manned(ClusterAt(mob)); });
}

ObjectGuid FirstTentacle(YoggSaronEncounterState& state, Player* bot, YoggSaronRoom room, Mobs const& mobs)
{
    if (auto const known = state.firstTentacle.find(bot->GetGUID()); known != state.firstTentacle.end())
        return known->second;

    if (mobs.empty())
        return ObjectGuid::Empty;

    GuidVector taken;
    for (auto const& [guid, tentacle] : state.firstTentacle)
        if (LivesIn(guid, room))
            taken.push_back(tentacle);

    for (Player* member : Raiders(bot))
        if (member->IsAlive() && !IsYoggSaronBot(member) && YoggSaronRoomOf(member) == room)
            taken.push_back(member->GetTarget());

    Position const& landing = room == YOGG_SARON_ROOM_STORMWIND ? ULDUAR_YOGG_SARON_STORMWIND_KEEPER_ENTRANCE
                                                                : ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_ENTRANCE;
    Unit* farthest = Lowest(
        mobs, [&](Unit* mob) { return std::ranges::find(taken, mob->GetGUID()) == taken.end(); },
        [&](Unit* mob) { return -mob->GetExactDist2d(landing); });

    return state.firstTentacle[bot->GetGUID()] = farthest ? farthest->GetGUID() : ObjectGuid::Empty;
}

uint32 Attackers(Player* bot, Unit* tentacle, YoggSaronRoom room, bool lowerGuidOnly = false)
{
    return static_cast<uint32>(std::ranges::count_if(Raiders(bot),
                                                     [&](Player* member)
                                                     {
                                                         return member != bot && member->IsAlive() &&
                                                                !PlayerbotAI::IsHeal(member) &&
                                                                member->GetTarget() == tentacle->GetGUID() &&
                                                                YoggSaronRoomOf(member) == room &&
                                                                (!lowerGuidOnly || member->GetGUID() < bot->GetGUID());
                                                     }));
}

Mobs StormwindShare(YoggSaronEncounterState& state, Player* bot, Mobs const& mobs)
{
    YoggSaronEncounterState::StormwindShare& own = state.stormwindShare[bot->GetGUID()];
    Unit* target = CurrentTargetOf(bot);
    if (target && (!target->IsAlive() || !IsIllusionMob(target)))
        target = nullptr;

    bool const onFirst = own.role == YoggSaronEncounterState::STORMWIND_FIRST;
    Unit* const first = onFirst ? Among(mobs, FirstTentacle(state, bot, YOGG_SARON_ROOM_STORMWIND, mobs)) : nullptr;
    if (Unit* hold = first ? first : onFirst ? target : nullptr)
    {
        own.held = hold->GetGUID();
        own.heldNear =
            hold->GetExactDist2d(ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT) <= ULDUAR_YOGG_SARON_STORMWIND_HELPER_RADIUS;
    }
    else if (onFirst && !own.held.IsEmpty())
    {
        Unit* held = ObjectAccessor::GetUnit(*bot, own.held);
        if (!held || !held->IsAlive())
            own.role =
                own.heldNear ? YoggSaronEncounterState::STORMWIND_HELPER : YoggSaronEncounterState::STORMWIND_DONE;
    }

    if (own.role == YoggSaronEncounterState::STORMWIND_DONE)
        return Only(mobs, [&](Unit* mob)
                    { return mob == target || !Attackers(bot, mob, YOGG_SARON_ROOM_STORMWIND); });

    return first ? Mobs{first} : mobs;
}

Mobs ShareIn(YoggSaronEncounterState& state, Player* bot, YoggSaronRoom room, Mobs const& mobs)
{
    if (YoggSaronInduceMadnessWithin(bot, ULDUAR_YOGG_SARON_SHARE_LIFT_MS))
        return mobs;

    if (room == YOGG_SARON_ROOM_ICECROWN)
        return IcecrownShare(state, bot, mobs);

    if (room == YOGG_SARON_ROOM_STORMWIND)
        return StormwindShare(state, bot, mobs);

    if (Unit* first = Among(mobs, FirstTentacle(state, bot, room, mobs)))
        return {first};

    return mobs;
}

Unit* TentacleToJoin(Player* bot, Mobs const& mobs, YoggSaronRoom room)
{
    Position const* stage = YoggSaronIllusionStageSpot(bot);
    if (!stage)
        return nullptr;

    Mobs const atStage = Only(
        mobs, [stage](Unit* mob) { return mob->GetExactDist2d(*stage) <= ULDUAR_YOGG_SARON_STAGE_JOIN_RADIUS; });
    Unit* best = Lowest(
        atStage, [](Unit*) { return true; },
        [&](Unit* mob) { return std::make_pair(Attackers(bot, mob, room), mob->GetExactDist2d(*stage)); });

    Unit* current = CurrentTargetOf(bot);
    bool const stay = best && current && std::ranges::find(atStage, current) != atStage.end() &&
                      (Attackers(bot, current, room) <= Attackers(bot, best, room) ||
                       !Attackers(bot, current, room, true));
    return stay ? current : best;
}

Unit* LinkedTentacle(Player* bot, Mobs const& mobs, YoggSaronRoom room, bool idle)
{
    Player* partner = YoggSaronBrainLinkPartner(bot);
    if (!partner || mobs.empty() || YoggSaronRoomOf(partner) != room)
        return nullptr;

    if (PlayerbotAI::IsHeal(partner))
        return *std::ranges::min_element(mobs, {}, [partner](Unit* mob) { return partner->GetExactDist2d(mob); });

    if (!idle && IsYoggSaronBot(partner) && bot->GetGUID() < partner->GetGUID())
        return nullptr;

    return Among(mobs, partner->GetTarget());
}

YoggSaronEncounterState::IllusionShare const* ShareOf(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return nullptr;

    auto const share = state->illusionShare.find(bot->GetGUID());
    return share == state->illusionShare.end() ? nullptr : &share->second;
}
}

bool YoggSaronIllusionTentacleAllowed(Player* bot, Unit* tentacle)
{
    YoggSaronEncounterState::IllusionShare const* share = ShareOf(bot);
    return !share || std::ranges::find(share->allowed, tentacle->GetGUID()) != share->allowed.end();
}

bool YoggSaronIllusionStaged(Player* bot)
{
    YoggSaronEncounterState::IllusionShare const* share = ShareOf(bot);
    return share && share->staged;
}

Position const* YoggSaronIllusionStageSpot(Player* bot)
{
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    return room == YOGG_SARON_ROOM_ICECROWN    ? &ULDUAR_YOGG_SARON_ICECROWN_STAGE_SPOT
           : room == YOGG_SARON_ROOM_STORMWIND ? &ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT
                                               : nullptr;
}

void YoggSaronTickIllusionShare(YoggSaronEncounterState& state, Player* bot)
{
    if (state.shareWave != state.waveOrdinal)
    {
        state.shareWave = state.waveOrdinal;
        state.icecrownCluster.clear();
        state.stormwindShare.clear();
        state.firstTentacle.clear();
    }

    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    if (!IsIllusionRoom(room) || !bot->IsAlive() || PlayerbotAI::IsHeal(bot))
    {
        state.illusionShare.erase(bot->GetGUID());
        return;
    }

    Mobs const mobs = YoggSaronRoomMobs(bot);
    Mobs share = ShareIn(state, bot, room, mobs);
    if (Unit* linked = LinkedTentacle(bot, mobs, room, false))
        share = {linked};

    Unit* marked = AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("rti target")->Get();
    if (marked && std::ranges::find(mobs, marked) != mobs.end() &&
        std::ranges::find(share, marked) == share.end())
        share.push_back(marked);

    bool const idle = !mobs.empty() && share.empty();
    if (Unit* join = idle ? TentacleToJoin(bot, mobs, room) : nullptr)
        share = {join};
    else if (Unit* linked = idle ? LinkedTentacle(bot, mobs, room, true) : nullptr)
        share = {linked};

    YoggSaronEncounterState::IllusionShare& known = state.illusionShare[bot->GetGUID()];
    known.staged = idle && share.empty();
    known.allowed.clear();
    for (Unit* mob : share)
        known.allowed.push_back(mob->GetGUID());
}
}
