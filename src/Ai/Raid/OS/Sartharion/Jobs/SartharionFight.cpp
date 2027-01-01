/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionFight.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "MoveSpline.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include <algorithm>
#include <array>

namespace OsSartharion
{
namespace
{
constexpr float ROOM_MIN_X = 3208.0f;
constexpr float ROOM_MAX_X = 3286.0f;
constexpr float ROOM_MIN_Y = 474.0f;
constexpr float ROOM_MAX_Y = 591.0f;
constexpr float ROOM_MAX_Z = 65.0f;

constexpr float WAVE_SPENT_SCALE = 0.5f;
constexpr float LANDING_PATH_END_YARDS = 2.5f;

struct Landing
{
    uint32 dataId;
    Position at;
};

std::array<Landing, 3> const LANDINGS_NEWEST_FIRST = {{
    {OS_DATA_VESPERON, {3269.713f, 532.791f, 59.5130f, 0.0f}},
    {OS_DATA_SHADRON, {3230.496f, 533.000f, 59.5600f, 0.0f}},
    {OS_DATA_TENEBRON, {3249.750f, 566.952f, 59.4240f, 0.0f}},
}};

RaidTickViews<FightView> tickViews;

Player* PlatformEyes(Player* bot)
{
    if (!HasTwilightShift(bot))
        return bot;

    std::vector<Player*> const raiders = LivingRaiders(bot);
    auto const sees = [](Player* member) { return OnThePlatform(member) && InsideRoom(member); };
    return Lowest(raiders, sees, [](Player* member) { return !PlayerbotAI::IsMainTank(member) && !IsOffTank(member); });
}

Wave WaveAhead(Player* bot)
{
    float const x = bot->GetPositionX();
    for (Creature const* wave : WavesFor(bot))
    {
        Wave const side = WaveOfLane(static_cast<int32>(wave->GetPositionY()));
        bool const passed = side == Wave::Left ? wave->GetPositionX() > x + WAVE_HALF_WIDTH
                                               : wave->GetPositionX() < x - WAVE_HALF_WIDTH;
        if (side != Wave::None && !passed && wave->GetObjectScale() >= WAVE_SPENT_SCALE)
            return side;
    }
    return Wave::None;
}

float SecondsUntilLanding(Unit* drake, Position const& landing)
{
    if (!drake->movespline->Initialized() || drake->movespline->Finalized())
        return -1.0f;

    G3D::Vector3 const end = drake->movespline->FinalDestination();
    return landing.GetExactDist(end.x, end.y, end.z) > LANDING_PATH_END_YARDS
               ? -1.0f
               : drake->movespline->timeElapsed() / 1000.0f;
}

FightView Look(Player* bot)
{
    FightView view;
    Creature* boss = OsBossNear(bot, OS_DATA_SARTHARION, ROOM_SEARCH_RADIUS);
    view.boss = boss && Targetable(boss) ? boss : nullptr;
    view.active = view.boss && view.boss->IsInCombat();
    view.wave = WaveAhead(bot);

    for (Landing const& landing : LANDINGS_NEWEST_FIRST)
    {
        Creature* drake = OsBossNear(bot, landing.dataId, ROOM_SEARCH_RADIUS);
        if (drake && Targetable(drake))
            view.landed.push_back(drake);
        if (!drake || Selectable(drake))
            continue;

        float const eta = SecondsUntilLanding(drake, landing.at);
        if (eta < 0.0f || (view.inbound && eta >= view.landsInSeconds))
            continue;

        view.inbound = drake;
        view.landsInSeconds = eta;
        view.landsAt = {landing.at.GetPositionX(), landing.at.GetPositionY()};
    }
    return view;
}
}

FightView& ViewOf(Player* bot)
{
    if (!OsInstance(bot))
    {
        thread_local FightView none;
        none = FightView();
        return none;
    }

    return tickViews.Of(bot, &Look);
}

void ForgetView(Player* bot) { tickViews.Forget(bot); }

bool OnThePlatform(Player* player) { return player->GetMapId() == OS_MAP_ID && !HasTwilightShift(player); }

bool Fighting(Player* bot) { return OnThePlatform(bot) && ViewOf(bot).active; }

bool InsideRoom(WorldObject const* object)
{
    Point const at = At(object);
    return at.x >= ROOM_MIN_X && at.x <= ROOM_MAX_X && at.y >= ROOM_MIN_Y && at.y <= ROOM_MAX_Y &&
           object->GetPositionZ() <= ROOM_MAX_Z;
}

bool Targetable(Creature const* creature) { return Selectable(creature) && InsideRoom(creature); }

std::vector<Creature*> TargetsNear(Player* bot, std::vector<uint32> const& entries, float range)
{
    std::vector<Creature*> targets = OsCreaturesNear(bot, entries, range);
    std::erase_if(targets, [](Creature* target) { return !Targetable(target); });
    return targets;
}

Creature* NearestTarget(Player* bot, std::vector<uint32> const& entries, float range)
{
    return NearestTo(bot, TargetsNear(bot, entries, range), [](Creature*) { return true; });
}

std::vector<Creature*> WavesFor(Player* bot)
{
    return OsCreaturesNear(PlatformEyes(bot), {NpcId::FlameTsunami}, ROOM_SEARCH_RADIUS);
}

Player* MainTankOf(Player* bot) { return EncounterHelpers::GetGroupMainTank(bot); }

Player* OffTankOf(Player* bot) { return EncounterHelpers::GetGroupAssistTank(bot, 0); }

bool IsOffTank(Player* player) { return PlayerbotAI::IsAssistTankOfIndex(player, 0, true); }

Player* HumanTankOn(Unit* unit)
{
    Player* holder = HeldBy(unit);
    return holder && PlayerbotAI::IsTank(holder) && !IsDutyBot(holder) ? holder : nullptr;
}

bool IsFreeMelee(Player* bot)
{
    return PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsMainTank(bot) && !IsOffTank(bot);
}

bool IsDrake(Unit const* unit)
{
    return unit && std::find(DRAKE_ENTRIES.begin(), DRAKE_ENTRIES.end(), unit->GetEntry()) != DRAKE_ENTRIES.end();
}

Unit* LandedDrake(Player* bot, uint32 entry)
{
    for (Unit* drake : ViewOf(bot).landed)
        if (drake->GetEntry() == entry)
            return drake;

    return nullptr;
}

bool DrakeGone(Player* bot, uint32 dataId) { return OsInstance(bot) && !OsBoss(bot, dataId); }

Stance AtRest(Unit* boss) { return {At(boss), Bearing(At(boss), {TANK_LEFT_X, TANK_LEFT_Y})}; }

bool InSartharionCone(Unit* boss, Point point)
{
    return boss && (InFrontArc(StanceOf(boss), point) || InTailLash(StanceOf(boss), point));
}

bool InFlameBreath(Unit* boss, Point point, float marginDegrees)
{
    return boss && (InFrontArc(StanceOf(boss), point, marginDegrees) || InFrontArc(AtRest(boss), point, marginDegrees));
}

bool DamageImmune(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    return boss && boss->HasAura(SpellId::GiftOfTwilightFire);
}

bool UnderTorment(Player* player)
{
    return player && (player->HasAura(SpellId::TwilightTormentSartharion) ||
                      player->HasAura(SpellId::TwilightTormentVesperon));
}
}
