/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTanks.h"
#include "Creature.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SartharionRealm.h"
#include "SartharionStands.h"
#include "SartharionState.h"
#include "SartharionWaves.h"
#include "SharedDefines.h"
#include "Strategy.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>

namespace OsSartharion
{
namespace
{
constexpr float DRAG_TOLERANCE = 2.0f;
constexpr uint32 DRAG_DWELL_MS = 5000;
constexpr uint32 DRAG_TIMEOUT_MS = 45000;

constexpr float TANK_LANE_SLACK_X = 3.0f;
constexpr float TANK_LANE_SLACK_Y = 1.0f;
constexpr float BOSS_TAUNT_RANGE = 30.0f;
constexpr float REGAIN_WALK_SLACK = 3.0f;
constexpr uint32 PULL_LOOSE_GRACE_MS = 3000;

constexpr Point TENEBRON_TANK_SPOT = {3266.0000f, 561.00000f};
constexpr Point SHADRON_PICKUP_SPOT = {3259.0000f, 551.50000f};
constexpr float SHADRON_PICKUP_RIGHT_X = 3263.5f;
constexpr Point OFFTANK_IDLE_SPOT = {3249.8467f, 563.38010f};

constexpr float ADD_TAUNT_SEARCH_RANGE = 40.0f;
constexpr uint32 LOOSE_DRAKE_MS = 1000;
constexpr uint32 REGAINED_DRAKE_MS = 4000;

bool MainTankMustRegain(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    return PlayerbotAI::IsMainTank(bot) && SartharionStateOf(bot).fightStartMs &&
           EncounterElapsedMs(bot) < PULL_FALLBACK_MS && boss && boss->GetVictim() && boss->GetVictim() != bot &&
           !HumanTankOn(boss);
}

bool RegainBoss(RaidTankAction& act, Player* bot, Unit* boss)
{
    float const reach = BOSS_TAUNT_RANGE + bot->GetCombatReach() + boss->GetCombatReach() - REGAIN_WALK_SLACK;
    return act.Go(Walk(Ahead(At(boss), Bearing(At(boss), At(bot)), reach), 0.0f));
}

bool DragBossToCorner(RaidTankAction& act, Player* bot, Unit* boss)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    uint32 const now = getMSTime();
    float const left = Distance(At(bot), DRAG_CORNER);
    bool const onPoint = left <= DRAG_TOLERANCE;
    uint32 const startedMs = state.mainTankDragStartedMs ? state.mainTankDragStartedMs : now;
    uint32 const heldSinceMs = state.mainTankDragArrivedMs ? state.mainTankDragArrivedMs : now;
    uint32 const arrivedMs = onPoint ? heldSinceMs : 0;
    SartharionNoteDrag(bot, startedMs, arrivedMs);

    bool const settled = arrivedMs && getMSTimeDiff(arrivedMs, now) >= DRAG_DWELL_MS && !boss->isMoving() &&
                         boss->GetExactDist2d(bot) <= bot->GetMeleeRange(boss);
    bool const timedOut = getMSTimeDiff(startedMs, now) > DRAG_TIMEOUT_MS;

    if (!settled && !timedOut)
        return act.Go({DRAG_CORNER, DRAG_TOLERANCE, false, std::nullopt});

    if (!settled)
        LOG_WARN("playerbots",
                 "Obsidian Sanctum: main tank gave up the pull drag at ({:.1f}, {:.1f}), "
                 "{:.1f}yd short of the corner",
                 bot->GetPositionX(), bot->GetPositionY(), left);

    SartharionNoteDragDone(bot);
    return false;
}

bool TauntWorks(Unit* unit, DiminishingLevels below) { return unit->GetDiminishing(DIMINISHING_TAUNT) < below; }

bool InTauntRange(Player* bot, Unit* unit)
{
    return SartharionStateOf(bot).loneOffTank ? bot->IsWithinCombatRange(unit, BLAZE_TAUNT_RANGE)
                                              : bot->GetExactDist2d(unit) <= BLAZE_TAUNT_RANGE;
}

Creature* PileAdd(Player* bot)
{
    auto const free = [bot](Creature* add)
    {
        Player* holder = HeldBy(add);
        return !holder || holder == bot || !PlayerbotAI::IsAssistTank(holder);
    };
    return Lowest(TargetsNear(bot, OFFTANK_PICKUP_ENTRIES, BLAZE_TAUNT_RANGE), free, [bot](Creature* add)
                  { return std::make_pair(add->GetVictim() == bot, bot->GetExactDist2d(add)); });
}

Creature* AddBesideDrakes(Player* bot)
{
    FightView const& view = ViewOf(bot);
    bool const holdsAll = !view.landed.empty() && std::all_of(view.landed.begin(), view.landed.end(), [bot](Unit* drake)
                                                              { return drake->GetVictim() == bot; });
    if (view.inbound || !holdsAll || !SartharionStateOf(bot).loneOffTank)
        return nullptr;

    auto const taunts = [bot](Creature* add)
    {
        Player* victim = HeldBy(add);
        return victim && InTauntRange(bot, add) && (PlayerbotAI::IsHeal(victim) || PlatformDealer(victim));
    };
    return Lowest(TargetsNear(bot, OFFTANK_PICKUP_ENTRIES, ADD_TAUNT_SEARCH_RANGE), taunts, [bot](Creature* add)
                  { return std::make_pair(!PlayerbotAI::IsHeal(HeldBy(add)), bot->GetExactDist2d(add)); });
}

bool TauntForOffTank(Player* bot)
{
    Unit* stray = NearestTo(bot, ViewOf(bot).landed, [bot](Unit* drake)
                            { return drake->GetVictim() != bot && InTauntRange(bot, drake); });
    if (stray)
        return TauntWorks(stray, DIMINISHING_LEVEL_3) && OsTaunt(bot, stray);

    Creature* add = OffTankAtPile(bot) ? PileAdd(bot) : AddBesideDrakes(bot);
    return add && add->GetVictim() != bot && TauntWorks(add, DIMINISHING_LEVEL_TAUNT_IMMUNE) && OsTaunt(bot, add);
}

Unit* OffTankCharge(Player* bot)
{
    if (!ViewOf(bot).landed.empty())
        return ViewOf(bot).landed.front();

    return OffTankAtPile(bot) ? PileAdd(bot) : NearestTarget(bot, OFFTANK_PICKUP_ENTRIES, BLAZE_TAUNT_RANGE);
}

std::optional<Point> ChaseStand(Player* bot, Unit* drake, Point anchor)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    if (!state.offTankChase || state.offTankDrake != drake->GetGUID() || HoldsDrakeBesides(bot, drake))
        return std::nullopt;

    Point const stand =
        bot->IsWithinMeleeRange(drake)
            ? Clamped(At(bot))
            : Settled(bot, Ahead(At(drake), Bearing(At(drake), anchor), MeleeStandReach(bot, drake)));
    return InSartharionCone(ViewOf(bot).boss, stand) ? std::nullopt : std::optional<Point>(stand);
}

Unit* DrakeToWatch(Player* bot)
{
    FightView const& view = ViewOf(bot);
    return OnThePlatform(bot) && !view.landed.empty() ? view.landed.front() : nullptr;
}
}

bool PullDragOpen(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    return ViewOf(bot).active && state.fightStartMs && !state.mainTankDragged &&
           EncounterElapsedMs(bot) < PULL_FALLBACK_MS;
}

bool MainTankAwaitsBoss(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    bool const inLane = std::abs(bot->GetPositionX() - TANK_LEFT_X) <= TANK_LANE_SLACK_X &&
                        bot->GetPositionY() <= TANK_LEFT_Y + TANK_LANE_SLACK_Y;
    if (!boss || !inLane || !PlayerbotAI::IsMainTank(bot) || !SartharionStateOf(bot).mainTankDragged ||
        !bot->IsWithinCombatRange(boss, BOSS_TAUNT_RANGE))
        return false;

    if (boss->GetVictim() == bot)
        return boss->isMoving() || !bot->IsWithinMeleeRange(boss);

    Player* holder = HeldBy(boss);
    return !holder || !PlayerbotAI::IsTank(holder);
}

bool MainTankOnBoss(Player* bot)
{
    FightView const& view = ViewOf(bot);
    return view.active && (bot->IsWithinMeleeRange(view.boss) || !SartharionStateOf(bot).mainTankDragged ||
                           MainTankAwaitsBoss(bot) || MainTankMustRegain(bot));
}

bool MainTankKeepsTarget(Player* bot)
{
    return SartharionStateOf(bot).loneOffTank && OnThePlatform(bot) && DamageImmune(bot);
}

bool MainTankHolds(Player* bot) { return PlayerbotAI::IsMainTank(bot) && Fighting(bot); }

bool HoldMainTank(RaidTankAction& act, Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!boss)
        return false;

    act.Face(boss);
    if (MainTankMustRegain(bot))
    {
        bool const inReach = bot->IsWithinCombatRange(boss, BOSS_TAUNT_RANGE);
        if (inReach && OsTaunt(bot, boss))
            return true;

        if (EncounterElapsedMs(bot) >= PULL_LOOSE_GRACE_MS)
            return inReach ? act.StandStill() : RegainBoss(act, bot, boss);
    }

    if (!SartharionStateOf(bot).mainTankDragged)
        return DragBossToCorner(act, bot, boss);

    if (MainTankAwaitsBoss(bot))
        return act.StandStill();

    Stand const hold = Walk(CorridorFor(bot), CorridorTolerance(bot));
    return !FissureBlocks(bot, hold.at) && act.Go(hold);
}

bool TankShapeshiftDue(Player* bot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    return bot->getClass() == CLASS_DRUID && PlayerbotAI::IsTank(bot) && Fighting(bot) &&
           (botAI->CanCastSpell("dire bear form", bot) || botAI->CanCastSpell("bear form", bot)) &&
           !botAI->HasAnyAuraOf(bot, "dire bear form", "bear form", nullptr);
}

bool ShiftTankForm(Player* bot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    for (char const* form : {"dire bear form", "bear form"})
        if (botAI->CanCastSpell(form, bot) && botAI->CastSpell(form, bot))
            return true;

    return false;
}

Unit* DemoralizeTarget(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    bool const due = bot->getClass() == CLASS_WARRIOR && MainTankHolds(bot) && !PullDragOpen(bot) &&
                     boss->GetVictim() == bot && bot->IsWithinMeleeRange(boss) &&
                     boss->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_ATTACK_POWER) >= 0;
    return due && GET_PLAYERBOT_AI(bot)->CanCastSpell("demoralizing shout", boss) ? boss : nullptr;
}

bool OffTankAtPile(Player* bot)
{
    return PlayerbotAI::IsAssistTank(bot) && OnThePlatform(bot) && SartharionStateOf(bot).drakesGone;
}

bool LeavesDrakesToOffTank(Player* bot)
{
    if (!SartharionStateOf(bot).fightStartMs || !OnThePlatform(bot) || !PlayerbotAI::IsAssistTank(bot) ||
        IsOffTank(bot))
        return false;

    Player* offTank = OffTankOf(bot);
    return offTank && offTank != bot && OnThePlatform(offTank);
}

bool HoldsDrakeBesides(Player* tank, Unit const* except)
{
    std::vector<Unit*> const& drakes = ViewOf(tank).landed;
    return std::any_of(drakes.begin(), drakes.end(),
                       [=](Unit* drake) { return drake != except && drake->GetVictim() == tank; });
}

Point OffTankSpot(Player* bot, Unit* drake, bool inbound)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    uint32 const entry = drake ? drake->GetEntry() : 0;
    bool const mine = drake && drake->GetVictim() == bot;
    bool const hauls = !inbound && mine && state.offTankHaul && IsOffTank(bot);
    bool const picksUp = entry == NpcId::Shadron && state.loneOffTank && (inbound || !mine);

    Point spot = OFFTANK_IDLE_SPOT;
    if (hauls || picksUp)
        spot = SHADRON_PICKUP_SPOT;
    else if (entry == NpcId::Tenebron)
        spot = TENEBRON_TANK_SPOT;
    else if (entry == NpcId::Shadron)
        spot = SartharionTacticsOf(state).shadronTankSpot;
    else if (entry == NpcId::Vesperon)
        spot = VESPERON_TANK_SPOT;

    if (WaveClears(spot.y, ViewOf(bot).wave))
        return spot;

    return {hauls || picksUp ? SHADRON_PICKUP_RIGHT_X : spot.x, CorridorFor(bot).y};
}

Point OffTankAnchor(Player* bot)
{
    if (OffTankAtPile(bot))
        return OffTankPileStand(bot).value_or(At(bot));

    FightView const& view = ViewOf(bot);
    bool const landing = view.inbound && view.landsInSeconds <= LANDING_WALK_SECONDS;
    Unit* drake = landing ? view.inbound : view.landed.empty() ? nullptr : view.landed.front();
    Point const spot = OffTankSpot(bot, drake, landing);
    return drake && !landing ? ChaseStand(bot, drake, spot).value_or(spot) : spot;
}

bool OffTankHolds(Player* bot) { return (IsOffTank(bot) || OffTankAtPile(bot)) && Fighting(bot) && OffTankOf(bot); }

bool HoldOffTank(RaidTankAction& act, Player* bot)
{
    if (TauntForOffTank(bot))
        return true;

    if (Unit* charge = OffTankCharge(bot))
        act.Face(charge);
    else
        act.Leave(ViewOf(bot).boss);
    ViewOf(bot).corridor.reset();

    Stand const hold = Walk(OffTankAnchor(bot));
    return !FissureBlocks(bot, hold.at) && act.Go(hold);
}

void AppendSartharionTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions, TargetValueExclusionType type)
{
    Player* bot = botAI->GetBot();
    bool const atPile = type == TargetValueExclusionType::TankTarget && OffTankAtPile(bot);
    if (type != TargetValueExclusionType::TankTarget || (!atPile && !LeavesDrakesToOffTank(bot)))
        return;

    if (atPile)
        for (Creature* add : OsCreaturesNear(bot, OFFTANK_PICKUP_ENTRIES, ROOM_SEARCH_RADIUS))
            if (Player* holder = HeldBy(add); holder && holder != bot && PlayerbotAI::IsAssistTank(holder))
                exclusions.insert(add->GetGUID());

    for (Unit* drake : ViewOf(bot).landed)
        exclusions.insert(drake->GetGUID());

    if (Unit* boss = ViewOf(bot).boss)
        exclusions.insert(boss->GetGUID());
}

bool RaidHasSecondOffTank(Player* bot)
{
    std::vector<Player*> const raiders = Raiders(bot);
    return std::any_of(raiders.begin(), raiders.end(),
                       [](Player* member) { return PlayerbotAI::IsAssistTankOfIndex(member, 1); });
}

void UpdateOffTankChase(SartharionEncounterState& state, Player* bot)
{
    if (!IsOffTank(bot))
        return;

    Unit* drake = DrakeToWatch(bot);
    ObjectGuid const guid = drake ? drake->GetGUID() : ObjectGuid::Empty;
    if (guid != state.offTankDrake)
    {
        state.offTankDrake = guid;
        state.offTankChaseFlipMs = 0;
        state.offTankChase = false;
    }

    uint32 const now = getMSTime();
    bool const loose = drake && drake->GetVictim() && drake->GetVictim() != bot;
    if (loose != state.offTankChase)
    {
        if (!state.offTankChaseFlipMs)
            state.offTankChaseFlipMs = now;

        if (getMSTimeDiff(state.offTankChaseFlipMs, now) < (loose ? LOOSE_DRAKE_MS : REGAINED_DRAKE_MS))
            return;
    }

    state.offTankChaseFlipMs = 0;
    state.offTankChase = loose;
}

void UpdateOffTankHaul(SartharionEncounterState& state, Player* bot)
{
    if (!IsOffTank(bot))
        return;

    Unit* drake = DrakeToWatch(bot);
    Unit* boss = ViewOf(bot).boss;
    float const margin = state.offTankHaul ? SARTHARION_CONE_MARGIN_DEGREES : 0.0f;
    state.offTankHaul = drake && boss && drake->GetVictim() == bot && InFrontArc(AtRest(boss), At(drake), margin);
}

void WarnWithoutOffTank(SartharionEncounterState& state, Player* bot)
{
    if (state.offTankWarned || OffTankOf(bot))
        return;

    state.offTankWarned = true;
    LOG_WARN("playerbots", "Obsidian Sanctum: raid has no assist tank, every off-tank behaviour stays inactive");
}
}
