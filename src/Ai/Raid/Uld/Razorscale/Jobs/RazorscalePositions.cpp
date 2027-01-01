/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscalePositions.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Playerbots.h"
#include "RazorscaleHazards.h"
#include <algorithm>

using namespace EncounterHelpers;

namespace UldRazorscale
{
namespace
{
constexpr float MAIN_TANK_FOLLOW_DISTANCE = 2.0f;

Player* MainTankOf(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* mainTank = AI_VALUE(Unit*, "main tank");
    return mainTank ? mainTank->ToPlayer() : nullptr;
}

bool LeadsTanks(Player* bot)
{
    Player* mainTank = MainTankOf(bot);
    if (!mainTank || AiOf(mainTank))
        return mainTank == bot;

    for (int i = 0; i < RAZORSCALE_ASSIST_TANK_SLOTS; ++i)
        if (PlayerbotAI::IsAssistTankOfIndex(bot, i))
            return true;

    return false;
}

bool FliesAlone(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    AiObjectContext* context = botAI->GetAiObjectContext();
    return std::ranges::none_of(AI_VALUE(GuidVector, "attackers"),
                                [botAI](ObjectGuid const& guid)
                                {
                                    Unit* unit = botAI->GetUnit(guid);
                                    return unit && (unit->GetEntry() == UNIT_DARK_RUNE_WATCHER ||
                                                    unit->GetEntry() == UNIT_DARK_RUNE_GUARDIAN ||
                                                    unit->GetEntry() == UNIT_DARK_RUNE_SENTINEL);
                                });
}

bool OutsideArena(Player* bot, float margin)
{
    return bot->GetDistance2d(RAZORSCALE_ARENA_CENTER.x, RAZORSCALE_ARENA_CENTER.y) > RAZORSCALE_ARENA_RADIUS + margin;
}

Point InsideArena(Player* bot)
{
    return Ahead(RAZORSCALE_ARENA_CENTER, Bearing(RAZORSCALE_ARENA_CENTER, At(bot)),
                 RAZORSCALE_ARENA_RADIUS - RAZORSCALE_ARENA_RETURN_INSET);
}

std::optional<Stance> LandingStance(Unit* boss)
{
    if (!RazorscaleBossHelper::IsGroundPhaseFor(boss))
        return RAZORSCALE_LANDING;

    return Distance(At(boss), RAZORSCALE_LANDING.at) <= RAZORSCALE_LANDING_TOLERANCE
               ? std::optional<Stance>(StanceOf(boss))
               : std::nullopt;
}

bool OffStand(Player* bot, Unit* boss)
{
    std::optional<Stance> const stance = LandingStance(boss);
    if (!stance)
        return bot->GetDistance2d(RAZORSCALE_ARENA_CENTER.x, RAZORSCALE_ARENA_CENTER.y) >
               RAZORSCALE_RANGED_STACK_RADIUS;

    float const distance = Distance(stance->at, At(bot));
    return distance < RAZORSCALE_STAND_MIN || distance > RAZORSCALE_STAND_MAX ||
           InArc(*stance, At(bot), FLAME_BREATH_CONE_DEG);
}

std::optional<Point> CleanSpot(Player* bot, std::vector<Point> const& spots, bool nearest)
{
    return CheapestStand(
        spots, [&](Point spot) { return nearest ? Distance(At(bot), spot) : 0.0f; },
        [bot](Point spot)
        { return !NearFlame(bot, spot) && !FlameOnTheWay(bot, spot); });
}

std::optional<Point> StandOffHer(Player* bot, Stance const& stance)
{
    std::vector<Point> stands;
    for (int i = 0; i < RAZORSCALE_STANDS; ++i)
        stands.push_back(Ahead(stance.at, stance.facing + RAZORSCALE_STAND_FIRST_BEARING + i * RAZORSCALE_STAND_STEP,
                               RAZORSCALE_STAND_RADIUS));

    return CleanSpot(bot, stands, true);
}

std::optional<Point> StackSlot(Player* bot)
{
    constexpr float TURN = RAID_PI / 12.0f;
    constexpr int TURNS_PER_SIDE = 6;
    std::vector<Player*> const raiders = Raiders(bot);
    float const share = static_cast<float>(std::ranges::find(raiders, bot) - raiders.begin()) /
                        static_cast<float>(bot->GetGroup()->GetMembersCount());
    std::vector<Point> slots;
    for (float bearing : Fan(2.0f * RAID_PI * share, TURN, TURNS_PER_SIDE))
        slots.push_back(Ahead(RAZORSCALE_ARENA_CENTER, bearing, RAZORSCALE_RANGED_STACK_RADIUS));

    return CleanSpot(bot, slots, false);
}
}

bool ArenaHoldDue(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!boss || !IsAirborne(boss) || !bot->GetGroup())
        return false;

    bool const strayed =
        OutsideArena(bot, RAZORSCALE_ARENA_LEASH_MARGIN) ||
        (OutsideArena(bot, -RAZORSCALE_ARENA_RETURN_INSET) && PlayerbotAI::IsTank(bot) && LeadsTanks(bot));
    return strayed && FliesAlone(bot) && !FlameOnTheWay(bot, InsideArena(bot));
}

bool HoldArena(RazorscaleHold& act, Player* bot)
{
    if (!ArenaHoldDue(bot))
        return false;

    Point const to = InsideArena(bot);
    return act.MoveTo(ULDUAR_MAP_ID, to.x, to.y, bot->GetPositionZ(), false, false, false, false,
                      MovementPriority::MOVEMENT_NORMAL);
}

bool GroundedMoveDue(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!boss || IsAirborne(boss) || !bot->GetGroup() || PlayerbotAI::IsMainTank(bot))
        return false;

    if (PlayerbotAI::IsTank(bot))
    {
        std::vector<Player*> const raiders = Raiders(bot);
        auto const mainTank =
            std::ranges::find_if(raiders, [](Player* member) { return PlayerbotAI::IsMainTank(member); });
        return mainTank != raiders.end() && bot->GetDistance2d(*mainTank) > MAIN_TANK_FOLLOW_DISTANCE &&
               !FlameOnTheWay(bot, At(*mainTank));
    }

    return PlayerbotAI::IsRanged(bot) && OffStand(bot, boss);
}

bool TakeGround(RazorscaleHold& act, Player* bot)
{
    if (!GroundedMoveDue(bot))
        return false;

    if (PlayerbotAI::IsRanged(bot))
    {
        Unit* boss = ViewOf(bot).boss;
        std::optional<Stance> const stance = LandingStance(boss);
        std::optional<Point> const spot = stance ? StandOffHer(bot, *stance) : StackSlot(bot);
        float const herZ =
            RazorscaleBossHelper::IsGroundPhaseFor(boss) ? boss->GetPositionZ() : RAZORSCALE_LANDING_Z;
        float const z = stance ? herZ : bot->GetPositionZ();
        return spot && act.MoveTo(ULDUAR_MAP_ID, spot->x, spot->y, z, false, false, false, false,
                                  MovementPriority::MOVEMENT_COMBAT);
    }

    Player* mainTank = MainTankOf(bot);
    return mainTank && act.MoveNear(mainTank, MAIN_TANK_FOLLOW_DISTANCE, MovementPriority::MOVEMENT_COMBAT);
}
}
