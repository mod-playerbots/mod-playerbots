/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrCamp.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "TwinValkyrEssence.h"
#include "TwinValkyrSoak.h"
#include "TwinValkyrSoakPlanner.h"
#include "TwinValkyrState.h"
#include "TwinValkyrTanks.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
Position const TWIN_LIGHT_CAMP_PORTAL{586.2006f, 162.1455f, 394.6261f};
Position const TWIN_DARK_CAMP_PORTAL{586.0602f, 117.5148f, 394.3140f};
Position const TWIN_STAGING_SOAK_PORTAL{541.0211f, 117.2629f, 395.3148f};
constexpr float TWIN_CAMP_Z = 394.6f;
constexpr float TWIN_STAGING_SOAK_IN = 7.0f;
constexpr float TWIN_STAGING_SOAK_SIDE = -3.0f;
constexpr float TWIN_STAGING_SOAK_SPACING = 3.0f;
constexpr float TWIN_STACK_IN = 4.0f;
constexpr float TWIN_TANK_OUT = 9.0f;
constexpr float TWIN_TANK_SIDE = 2.5f;
constexpr float TWIN_TANK_LEAD = 5.0f;
constexpr float TWIN_SOAK_ARC_DEGREES = 240.0f;
constexpr float TWIN_SOAK_WALL_OUT = 18.0f;
constexpr float TWIN_SOAK_WALL_SIDE = 10.0f;
constexpr size_t TWIN_SOAKERS_25 = 4;
constexpr size_t TWIN_SOAKERS_10 = 2;
constexpr uint32 TWIN_STAND_DEAL_MS = 1000;

struct CampFrame
{
    float px;
    float py;
    float ux;
    float uy;
    float wx;
    float wy;
};

CampFrame FrameAt(Position const& portal)
{
    float const dx = ARENA_CENTER.GetPositionX() - portal.GetPositionX();
    float const dy = ARENA_CENTER.GetPositionY() - portal.GetPositionY();
    float const span = std::max(std::hypot(dx, dy), 1.0f);
    float const ux = dx / span;
    float const uy = dy / span;
    float const wx = ux >= 0.0f ? -uy : uy;
    float const wy = ux >= 0.0f ? ux : -ux;
    return {portal.GetPositionX(), portal.GetPositionY(), ux, uy, wx, wy};
}

CampFrame FrameOf(TwinCamp camp)
{
    return FrameAt(camp == TwinCamp::Light ? TWIN_LIGHT_CAMP_PORTAL : TWIN_DARK_CAMP_PORTAL);
}

Position CampPoint(TwinCamp camp, float along, float side)
{
    CampFrame const frame = FrameOf(camp);
    return Position(frame.px + frame.ux * along + frame.wx * side, frame.py + frame.uy * along + frame.wy * side,
                    TWIN_CAMP_Z);
}

float TankSide(TwinColour twin, size_t tankCount)
{
    if (tankCount == 1)
        return 0.0f;

    return twin == TwinColour::Light ? TWIN_TANK_SIDE : -TWIN_TANK_SIDE;
}

Position SoakSlot(TwinCamp camp, size_t index, size_t count)
{
    if (count > 1 && index + 1 == count)
        return CampPoint(camp, TWIN_STACK_IN - TWIN_SOAK_WALL_OUT,
                         camp == TwinCamp::Light ? TWIN_SOAK_WALL_SIDE : -TWIN_SOAK_WALL_SIDE);

    size_t const ring = count > 1 ? count - 1 : count;
    CampFrame const frame = FrameOf(camp);
    Position const stack = CampStackSpot(camp);
    float const degrees = -TWIN_SOAK_ARC_DEGREES / 2.0f +
                          TWIN_SOAK_ARC_DEGREES * (static_cast<float>(index) + 0.5f) / static_cast<float>(ring);
    float const angle = degrees * static_cast<float>(M_PI) / 180.0f;
    float const along = TwinValkyrSoakPlanner::TWIN_SOAK_RING * std::cos(angle);
    float const side = TwinValkyrSoakPlanner::TWIN_SOAK_RING * std::sin(angle);
    return Position(stack.GetPositionX() + frame.ux * along + frame.wx * side,
                    stack.GetPositionY() + frame.uy * along + frame.wy * side, TWIN_CAMP_Z);
}

Position StagingSoakSpot(size_t index, size_t count)
{
    CampFrame const frame = FrameAt(TWIN_STAGING_SOAK_PORTAL);
    float const side = TWIN_STAGING_SOAK_SIDE + TWIN_STAGING_SOAK_SPACING * (static_cast<float>(index) -
                                                                             (static_cast<float>(count) - 1.0f) / 2.0f);
    return Position(frame.px + frame.ux * TWIN_STAGING_SOAK_IN + frame.wx * side,
                    frame.py + frame.uy * TWIN_STAGING_SOAK_IN + frame.wy * side, TWIN_CAMP_Z);
}

std::vector<Player*> CampBots(Player* bot, Group* group)
{
    std::vector<Player*> bots;
    if (!group)
    {
        bots.push_back(bot);
        return bots;
    }

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
            member->GetInstanceId() == bot->GetInstanceId() && GET_PLAYERBOT_AI(member))
            bots.push_back(member);
    }

    std::sort(bots.begin(), bots.end(), [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
    return bots;
}

int32 SoakRank(Player* member, std::vector<ObjectGuid> const& tanks)
{
    if (!member->IsAlive() || std::find(tanks.begin(), tanks.end(), member->GetGUID()) != tanks.end() ||
        PlayerbotAI::IsTank(member) || PlayerbotAI::IsTank(member, true) || PlayerbotAI::IsHeal(member) ||
        !PlayerbotAI::IsRangedDps(member))
        return -1;

    switch (member->getClass())
    {
        case CLASS_HUNTER:
            return 0;
        case CLASS_PRIEST:
            return 1;
        default:
            return 2;
    }
}

std::vector<ObjectGuid> PickSoakers(std::vector<Player*> const& bots, std::vector<ObjectGuid> const& tanks,
                                    size_t wanted)
{
    std::vector<std::tuple<int32, ObjectGuid>> ranked;
    for (Player* member : bots)
    {
        int32 const rank = SoakRank(member, tanks);
        if (rank >= 0)
            ranked.emplace_back(rank, member->GetGUID());
    }

    std::sort(ranked.begin(), ranked.end());
    std::vector<ObjectGuid> soakers;
    for (auto const& [rank, guid] : ranked)
        if (soakers.size() < wanted)
            soakers.push_back(guid);

    return soakers;
}
}

TwinCamp CampFor(TwinColour raid) { return raid == TwinColour::Light ? TwinCamp::Dark : TwinCamp::Light; }

TwinColour SoakColourOf(TwinPull const& pull)
{
    switch (pull.camp)
    {
        case TwinCamp::Light:
            return TwinColour::Light;
        case TwinCamp::Dark:
            return TwinColour::Dark;
        default:
            return OtherColour(pull.raid);
    }
}

Position CampStackSpot(TwinCamp camp) { return CampPoint(camp, TWIN_STACK_IN, 0.0f); }

Position CampTankSpot(TwinCamp camp, TwinColour twin, size_t tankCount)
{
    return CampPoint(camp, -TWIN_TANK_OUT, TankSide(twin, tankCount));
}

Position CampLeadPoint(TwinCamp camp, TwinColour twin, size_t tankCount)
{
    return CampPoint(camp, TWIN_TANK_LEAD - TWIN_TANK_OUT, TankSide(twin, tankCount));
}

void DealStands(TwinValkyrState& state, Player* bot, uint32 now)
{
    Group* group = bot->GetGroup();
    ObjectGuid const groupGuid = group ? group->GetGUID() : ObjectGuid::Empty;
    TwinCamp const camp = state.pull.camp;
    if (state.standDealValid && state.standGroup == groupGuid && state.standCamp == camp &&
        getMSTimeDiff(state.standDealMs, now) < TWIN_STAND_DEAL_MS)
        return;

    state.standDealValid = true;
    state.standDealMs = now;
    state.standGroup = groupGuid;
    state.standCamp = camp;
    state.stands.clear();

    std::vector<ObjectGuid> const tanks = TwinTankGuids(bot);
    std::vector<Player*> const bots = CampBots(bot, group);
    Map* map = bot->GetMap();
    size_t const wanted = map && map->Is25ManRaid() ? TWIN_SOAKERS_25 : TWIN_SOAKERS_10;
    state.soakers = PickSoakers(bots, tanks, wanted);

    for (Player* member : bots)
    {
        TwinStand stand;
        auto const tank = std::find(tanks.begin(), tanks.end(), member->GetGUID());
        auto const soaker = std::find(state.soakers.begin(), state.soakers.end(), member->GetGUID());
        if (tank != tanks.end())
        {
            TwinColour const twin = tank == tanks.begin() ? TwinColour::Light : TwinColour::Dark;
            stand.role = TwinStandRole::Tank;
            stand.spot = CampTankSpot(camp, twin, tanks.size());
        }
        else if (soaker != state.soakers.end())
        {
            size_t const index = static_cast<size_t>(soaker - state.soakers.begin());
            stand.role = TwinStandRole::Soak;
            stand.spot = camp == TwinCamp::Staging ? StagingSoakSpot(index, state.soakers.size())
                                                   : SoakSlot(camp, index, state.soakers.size());
        }
        else
        {
            stand.role = TwinStandRole::Stack;
            stand.spot = CampStackSpot(camp);
        }

        state.stands[member->GetGUID()] = stand;
    }
}

TwinStand GetTwinCampStand(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state)
        return {};

    auto const dealt = state->stands.find(bot->GetGUID());
    return dealt != state->stands.end() ? dealt->second : TwinStand();
}

Position GetTwinTankSpot(Player* bot, Unit* twin)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    TwinCamp const camp = state ? state->pull.camp : TwinCamp::Staging;
    return CampTankSpot(camp, TwinColourOf(twin), bot ? TwinTankGuids(bot).size() : 0);
}

Position GetTwinLeadPoint(Player* bot, Unit* twin)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    TwinCamp const camp = state ? state->pull.camp : TwinCamp::Staging;
    return CampLeadPoint(camp, TwinColourOf(twin), bot ? TwinTankGuids(bot).size() : 0);
}

bool TwinValkyrCampHold(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot ? StateOf(botAI) : nullptr;
    if (!state || GetTwinCampStand(bot).role == TwinStandRole::None)
        return false;

    if (!state->pull.engaged && (TankRoleOf(bot) == TwinTankRole::None ||
                                 (!IsTwinAttackable(GetFjola(botAI)) && !IsTwinAttackable(GetEydis(botAI)))))
        return false;

    for (Unit* twin : {GetFjola(botAI), GetEydis(botAI)})
        if (twin && IsTwinTank(bot, twin) && TwinValkyrFetchDue(botAI, twin))
            return false;

    return true;
}

bool ParkedWalkDue(bool& parked, float distance)
{
    if (distance <= TWIN_STAND_PARK)
    {
        parked = true;
        return false;
    }

    if (parked && distance <= TWIN_STAND_UNPARK)
        return false;

    parked = false;
    return true;
}

bool TwinValkyrStandWalkDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot ? StateOf(botAI) : nullptr;
    if (!state || !state->pull.engaged || !bot->IsAlive() || TankRoleOf(bot) != TwinTankRole::None)
        return false;

    TwinStand const stand = GetTwinCampStand(bot);
    if (stand.role == TwinStandRole::None || MustSwap(bot, WantedEssence(botAI), false))
        return false;

    TwinColour const held = EssenceOf(bot);
    if (state->vortex != TwinColour::None && held == state->vortex && held != BaseWant(botAI, *state).colour)
        return false;

    Position nextSpot;
    TwinEssenceReason nextReason = TwinEssenceReason::None;
    Position soakSpot;
    if (NextPortal(botAI, *state, nextSpot, nextReason) || TwinSoakSpot(bot, soakSpot))
        return false;

    TwinValkyrMine* mine = Mine(bot);
    return mine && ParkedWalkDue(mine->standParked, bot->GetExactDist2d(stand.spot));
}
}
