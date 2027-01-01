/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronIllusions.h"
#include "GameObject.h"
#include "Playerbots.h"
#include "YoggSaronBrain.h"
#include "YoggSaronPortals.h"
#include "YoggSaronShare.h"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace UldYoggSaron
{
namespace
{
bool DoorOpen(Player* bot, uint32 entry)
{
    GameObject* door = YoggSaronNearestDoor(bot, entry);
    return door && door->GetGoState() == GO_STATE_ACTIVE;
}

std::optional<Position> HealerStation(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::healerStation,
                  [bot]() -> std::optional<Position>
                  {
                      Position const* middle = YoggSaronRoomMiddle(bot);
                      std::vector<Unit*> const mobs = YoggSaronRoomMobs(bot);
                      if (!middle || mobs.empty())
                          return middle ? std::optional<Position>(*middle) : std::nullopt;

                      float x = 0.0f;
                      float y = 0.0f;
                      for (Unit* mob : mobs)
                      {
                          x += mob->GetPositionX();
                          y += mob->GetPositionY();
                      }

                      float const count = static_cast<float>(mobs.size());
                      return Position(x / count, y / count, middle->GetPositionZ());
                  });
}

Player* RoomHealer(Player* bot)
{
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    if (!IsIllusionRoom(room))
        return nullptr;

    return Lowest(
        Raiders(bot),
        [&](Player* member)
        {
            return member != bot && member->IsAlive() && PlayerbotAI::IsHeal(member) && YoggSaronRoomOf(member) == room;
        },
        [bot](Player* member) { return bot->GetExactDist2d(member); });
}

Player* HeldRaiderToHeal(Player* bot)
{
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    if (!bot->IsAlive() || !PlayerbotAI::IsHeal(bot) || bot->GetHealthPct() < ULDUAR_YOGG_SARON_REPRISAL_STOP_PCT ||
        !IsIllusionRoom(room))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || state->reprisalHold.empty())
        return nullptr;

    return Lowest(
        Raiders(bot),
        [&](Player* member)
        {
            return member != bot && member->IsAlive() && state->reprisalHold.count(member->GetGUID()) &&
                   member->GetHealthPct() < ULDUAR_YOGG_SARON_REPRISAL_RESUME_PCT && YoggSaronRoomOf(member) == room &&
                   bot->IsWithinDistInMap(member, sPlayerbotAIConfig.HealDistance) && bot->IsWithinLOSInMap(member);
        },
        [](Player* member) { return member->GetHealthPct(); });
}

std::vector<char const*> HealsOf(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            return {"penance", "flash heal", "renew"};
        case CLASS_SHAMAN:
            return {"riptide", "healing wave", "lesser healing wave"};
        case CLASS_PALADIN:
            return {"holy shock", "holy light", "flash of light"};
        case CLASS_DRUID:
            return {"rejuvenation", "swiftmend", "nourish"};
        default:
            return {};
    }
}

char const* HealFor(Player* bot, Player* target)
{
    for (std::string_view const heal : HealsOf(bot))
    {
        bool const lasting = heal == "renew" || heal == "rejuvenation";
        if (!(lasting && AiOf(bot)->HasAura(heal.data(), target, false, true)) &&
            AiOf(bot)->CanCastSpell(heal.data(), target))
            return heal.data();
    }

    return nullptr;
}

Position const* StageToTake(Player* bot)
{
    Position const* spot =
        YoggSaronRoomStateOf(bot) == YOGG_SARON_ROOM_STATE_STAGED ? YoggSaronIllusionStageSpot(bot) : nullptr;
    return spot && bot->GetExactDist2d(*spot) > ULDUAR_YOGG_SARON_STAGE_ARRIVED_RADIUS ? spot : nullptr;
}

bool WalksIn(Player* bot)
{
    return YoggSaronRoomStateOf(bot) == YOGG_SARON_ROOM_STATE_WALKING_IN && !PlayerbotAI::IsHeal(bot);
}

bool WalkIn(YoggSaronWalker& legs, Player* bot)
{
    Position const* middle = WalksIn(bot) ? YoggSaronRoomMiddle(bot) : nullptr;
    if (!middle)
        return false;

    std::vector<Unit*> const mobs = YoggSaronRoomMobs(bot);
    auto const share =
        std::ranges::find_if(mobs, [bot](Unit* mob) { return YoggSaronIllusionTentacleAllowed(bot, mob); });
    Position const destination = share == mobs.end() ? *middle : (*share)->GetPosition();
    return YoggSaronWalkMakingProgress(bot, "illusion", destination) && legs.GoAnew(destination);
}
}

bool YoggSaronBrainRoomApproachable(Player* bot)
{
    if (!YoggSaronTentaclesCleared(bot))
        return false;

    switch (YoggSaronRoomOf(bot))
    {
        case YOGG_SARON_ROOM_BRAIN:
            return DoorOpen(bot, GO_CHAMBER_ILLUSION_DOORS) || DoorOpen(bot, GO_ICECROWN_ILLUSION_DOORS) ||
                   DoorOpen(bot, GO_STORMWIND_ILLUSION_DOORS);
        case YOGG_SARON_ROOM_STORMWIND:
            return DoorOpen(bot, GO_STORMWIND_ILLUSION_DOORS);
        case YOGG_SARON_ROOM_ICECROWN:
            return DoorOpen(bot, GO_ICECROWN_ILLUSION_DOORS);
        case YOGG_SARON_ROOM_CHAMBER:
            return DoorOpen(bot, GO_CHAMBER_ILLUSION_DOORS);
        default:
            return false;
    }
}

YoggSaronRoomState YoggSaronRoomStateOf(Player* bot)
{
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    if (room == YOGG_SARON_ROOM_BRAIN)
        return YOGG_SARON_ROOM_STATE_AT_BRAIN;

    if (!IsIllusionRoom(room))
        return YOGG_SARON_ROOM_STATE_NONE;

    if (YoggSaronTentaclesCleared(bot))
        return YoggSaronBrainRoomApproachable(bot) ? YOGG_SARON_ROOM_STATE_TO_BRAIN : YOGG_SARON_ROOM_STATE_DOOR_SHUT;

    if (YoggSaronReprisalHold(bot))
        return YOGG_SARON_ROOM_STATE_REPRISAL;

    Unit* target = CurrentTargetOf(bot);
    if (target && target->IsAlive() && bot->IsWithinLOSInMap(target))
        return YOGG_SARON_ROOM_STATE_FIGHTING;

    return YoggSaronIllusionStaged(bot) ? YOGG_SARON_ROOM_STATE_STAGED : YOGG_SARON_ROOM_STATE_WALKING_IN;
}

bool IsIllusionMob(Unit const* unit)
{
    return std::ranges::find(ULDUAR_YOGG_SARON_ILLUSION_MOBS, unit->GetEntry()) !=
           ULDUAR_YOGG_SARON_ILLUSION_MOBS.end();
}

std::vector<Unit*> YoggSaronMobsWithin(Player* bot, Position const& around, float radius)
{
    std::vector<Unit*> mobs;
    for (Creature* mob : LivingAround(bot, ULDUAR_YOGG_SARON_ILLUSION_MOBS, bot->GetExactDist2d(around) + radius))
        if (around.GetExactDist2d(mob) <= radius)
            mobs.push_back(mob);

    return mobs;
}

std::vector<Unit*> YoggSaronRoomMobs(Player* bot)
{
    Position const* middle = YoggSaronRoomMiddle(bot);
    std::vector<Unit*> mobs;
    if (middle)
        mobs = YoggSaronMobsWithin(bot, *middle, ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS);

    std::ranges::sort(mobs, {}, [bot](Unit* mob) { return bot->GetExactDist(mob); });
    return mobs;
}

bool YoggSaronTentaclesCleared(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::tentaclesCleared,
                  [bot]
                  {
                      bool const brainRoom = YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN;
                      Position const* middle = YoggSaronRoomMiddle(bot);
                      return YoggSaronMobsWithin(bot, middle ? *middle : bot->GetPosition(),
                                                 ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS +
                                                     (brainRoom ? ULDUAR_YOGG_SARON_BRAIN_ROOM_RADIUS : 0.0f))
                          .empty();
                  });
}

bool YoggSaronReprisalHold(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->reprisalHold.count(bot->GetGUID()) != 0;
}

void YoggSaronTickReprisal(YoggSaronEncounterState& state, Player* bot)
{
    ObjectGuid const guid = bot->GetGUID();
    bool const held = state.reprisalHold.count(guid) != 0;
    bool const inIllusion = IsIllusionRoom(YoggSaronRoomOf(bot));
    float const line = held ? ULDUAR_YOGG_SARON_REPRISAL_RESUME_PCT : ULDUAR_YOGG_SARON_REPRISAL_STOP_PCT;
    bool const tooLow = inIllusion && bot->IsAlive() && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) &&
                        bot->GetHealthPct() < line && !YoggSaronTentaclesCleared(bot) &&
                        !YoggSaronInduceMadnessWithin(bot, ULDUAR_YOGG_SARON_REPRISAL_ALL_IN_MS);
    bool const roomHealer = tooLow && RoomHealer(bot);
    bool const healerComing = tooLow && !roomHealer && YoggSaronHealerOnTheWayDown(bot);
    if (roomHealer || healerComing)
        state.reprisalHold.insert(guid);
    else if (held)
        state.reprisalHold.erase(guid);
}

bool IllusionRoomDue(Player* bot)
{
    if (!YoggSaronEncounterActive(bot) || !IsIllusionRoom(YoggSaronRoomOf(bot)))
        return false;

    YoggSaronRoom const floor = YoggSaronFloorOf(bot);
    if (floor == YOGG_SARON_ROOM_BRAIN)
        return false;

    if (floor == YOGG_SARON_ROOM_NONE || YoggSaronBrainRoomApproachable(bot) || WalksIn(bot))
        return true;

    Position const* stage = StageToTake(bot);
    return stage && YoggSaronWalkMakingProgress(bot, "stage", *stage);
}

bool WorkIllusionRoom(YoggSaronWalker& legs, Player* bot)
{
    YoggSaronRoom& floor = Mine(bot).floor;
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    bool const landed = floor == YOGG_SARON_ROOM_NONE && IsIllusionRoom(room);
    if (landed)
        floor = room;

    bool const approach = floor != YOGG_SARON_ROOM_BRAIN && YoggSaronBrainRoomApproachable(bot);
    if (approach)
        floor = YOGG_SARON_ROOM_BRAIN;

    if (landed || approach || WalkIn(legs, bot))
        return true;

    Position const* stage = StageToTake(bot);
    return stage && legs.GoAnew(*stage);
}

bool HealerStationDue(Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot) || !AiOf(bot)->CanMove())
        return false;

    std::optional<Position> const station = HealerStation(bot);
    return station && bot->GetExactDist2d(*station) > ULDUAR_YOGG_SARON_ILLUSION_HEALER_STATION_RADIUS &&
           YoggSaronEncounterActive(bot) && !YoggSaronTentaclesCleared(bot) && !HeldRaiderToHeal(bot) &&
           YoggSaronWalkMakingProgress(bot, "healer", *station);
}

bool WalkToHealerStation(YoggSaronWalker& legs, Player* bot)
{
    std::optional<Position> const station = HealerStation(bot);
    if (!station)
        return false;

    YoggSaronReleaseStalledWalk(bot);
    return legs.GoTo(*station);
}

bool RegroupDue(Player* bot)
{
    if (!YoggSaronReprisalHold(bot) || !AiOf(bot)->CanMove() || !YoggSaronOnBrainLevel(bot))
        return false;

    Player* healer = RoomHealer(bot);
    return healer && (bot->GetExactDist2d(healer) > ULDUAR_YOGG_SARON_REPRISAL_REGROUP_RANGE ||
                      !healer->IsWithinLOSInMap(bot));
}

bool RegroupOnHealer(YoggSaronWalker& legs, Player* bot)
{
    Player* healer = RoomHealer(bot);
    if (!healer)
        return false;

    bool const seen = healer->IsWithinLOSInMap(bot);
    float const stop = seen ? ULDUAR_YOGG_SARON_REPRISAL_REGROUP_STOP : ULDUAR_YOGG_SARON_REPRISAL_REGROUP_SIGHT_STOP;
    float const angle = healer->GetAngle(bot);
    Position const spot(healer->GetPositionX() + std::cos(angle) * stop,
                        healer->GetPositionY() + std::sin(angle) * stop, healer->GetPositionZ());
    YoggSaronReleaseStalledWalk(bot);
    return legs.GoTo(spot);
}

bool ReprisalHealDue(Player* bot)
{
    Player* held = HeldRaiderToHeal(bot);
    return held && (bot->isMoving() || HealFor(bot, held));
}

bool HealHeldRaider(Player* bot)
{
    Player* held = HeldRaiderToHeal(bot);
    if (held && bot->isMoving())
    {
        bot->StopMoving();
        BookedWalk(bot).clear();
    }

    char const* spell = held ? HealFor(bot, held) : nullptr;
    return spell && AiOf(bot)->CastSpell(spell, held);
}
}
