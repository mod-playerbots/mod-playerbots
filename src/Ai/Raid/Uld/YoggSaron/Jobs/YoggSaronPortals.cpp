/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPortals.h"
#include "EncounterHelpers.h"
#include "Item.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "Spell.h"
#include "UldHardMode.h"
#include "YoggSaronBrainPace.h"
#include "YoggSaronPortalRun.h"
#include "YoggSaronTentacles.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>

using namespace EncounterHelpers;

namespace UldYoggSaron
{
namespace
{
using YoggSaronPortalRun::NO_SPOT;
using YoggSaronPortalRun::Point;

uint32 SpotCount(Player* bot)
{
    return IsRaid25Man(bot) ? ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN : ULDUAR_YOGG_SARON_PORTAL_SPOTS_10MAN;
}

bool PortalsUp(Player* bot)
{
    return NearestLiving(bot, NPC_DESCEND_INTO_MADNESS, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS) != nullptr;
}

std::vector<Creature*> OpenPortals(Player* around, float radius)
{
    std::vector<Creature*> portals = LivingAround(around, {NPC_DESCEND_INTO_MADNESS}, radius);
    std::erase_if(portals, [](Creature* portal) { return !portal->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK); });
    return portals;
}

uint32 MsUntil(uint32 at)
{
    int32 const remaining = static_cast<int32>(at - getMSTime());
    return remaining > 0 ? static_cast<uint32>(remaining) : 0;
}

bool AtSpot(WorldObject const* object, Position const& spot)
{
    return object->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS;
}

bool HasSlot(YoggSaronEncounterState const& state, Player* player)
{
    return state.portalSlot.count(player->GetGUID()) != 0;
}

void ForgetPhase2(YoggSaronEncounterState& state)
{
    state.phase2StartMs = 0;
    state.lastWaveMs = 0;
    state.nextWaveMs = 0;
    state.slotWave = 0;
    state.returnPlanWave = 0;
    state.pullWaves = 0;
    state.brainLust = false;
}

void ForgetPhase3(YoggSaronEncounterState& state)
{
    state.phase3StartMs = 0;
    state.lastRoarMs = 0;
    state.tankSwap = YoggSaronEncounterState::TankSwap();
    state.tankLohClaims.clear();
    state.kickNudges.clear();
}

void AdvanceWave(YoggSaronEncounterState& state, Player* bot, bool portalsUp)
{
    uint32 const now = getMSTime();
    if (!state.phase2StartMs)
    {
        state.phase2StartMs = now;
        state.nextWaveMs = now + ULDUAR_YOGG_SARON_PORTAL_FIRST_WAVE_MS;
    }

    if (portalsUp &&
        (!state.lastWaveMs || getMSTimeDiff(state.lastWaveMs, now) > ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS))
    {
        state.lastWaveMs = now;
        state.nextWaveMs = now + ULDUAR_YOGG_SARON_PORTAL_WAVE_PERIOD_MS;
        ++state.waveOrdinal;
        // waveOrdinal runs on through a wipe in the same instance.
        ++state.pullWaves;

        Creature* brain = YoggSaronNearestCreature(bot, NPC_BRAIN);
        state.brainLust = brain && YoggSaronBrainPace::LustOnBrain(state.pullWaves, brain->GetHealthPct(),
                                                                   YoggKeepersFreedCount(AiOf(bot)));
    }
    // Signed on purpose: getMSTimeDiff reads a wave still ahead as a timer wrap, ~4.29e9 ms late.
    else if (!portalsUp && state.nextWaveMs &&
             static_cast<int32>(now - state.nextWaveMs) > static_cast<int32>(ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS))
        state.nextWaveMs += ULDUAR_YOGG_SARON_PORTAL_WAVE_PERIOD_MS;
}

bool WieldsValanyr(Player* healer)
{
    Item* mainHand = healer->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return mainHand && mainHand->GetEntry() == ITEM_VALANYR;
}

int MobileRank(Player* healer)
{
    constexpr std::array<uint8, 4> byMobility = {CLASS_PRIEST, CLASS_DRUID, CLASS_SHAMAN, CLASS_PALADIN};
    return static_cast<int>(std::ranges::find(byMobility, healer->getClass()) - byMobility.begin());
}

std::vector<Player*> BrainTeam(Player* bot, YoggSaronEncounterState const& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    Player* master = AiOf(bot)->GetMaster();
    bool const masterTakesOne = master && master->GetGroup() == group && !PlayerbotAI::IsTank(master);
    std::size_t const size = SpotCount(bot) - (masterTakesOne ? 1 : 0);

    std::vector<Player*> team, healers, ranged;
    for (Player* member : Raiders(bot))
        if (member->IsAlive() && !PlayerbotAI::IsTank(member) && !(masterTakesOne && member == master) &&
            !state.benched.count(member->GetGUID()))
            (PlayerbotAI::IsHeal(member)    ? healers
             : PlayerbotAI::IsMelee(member) ? team
                                            : ranged)
                .push_back(member);

    auto const byGuid = [](Player* member) { return member->GetGUID().GetRawValue(); };
    std::ranges::sort(team, {}, byGuid);
    std::ranges::sort(ranged, {}, byGuid);
    std::ranges::sort(healers, {}, [](Player* healer)
                      { return std::make_tuple(!WieldsValanyr(healer), MobileRank(healer), healer->GetGUID()); });

    bool const healerGoes = !healers.empty() && !(masterTakesOne && PlayerbotAI::IsHeal(master));
    if (healerGoes && size && team.size() >= size)
        team.resize(size - 1);

    std::ptrdiff_t const first = healerGoes ? 1 : 0;
    team.insert(team.end(), healers.begin(), healers.begin() + first);
    team.insert(team.end(), ranged.begin(), ranged.end());
    team.insert(team.end(), healers.begin() + first, healers.end());
    if (team.size() > size)
        team.resize(size);

    return team;
}

bool ClaimedByOther(Player* bot, YoggSaronEncounterState const& state, Creature const* portal)
{
    for (auto const& [guid, slot] : state.portalSlot)
        if (guid != bot->GetGUID() && slot < SpotCount(bot) && AtSpot(portal, ULDUAR_YOGG_SARON_PORTAL_SPOTS[slot]))
        {
            Player* owner = ObjectAccessor::GetPlayer(*bot, guid);
            return owner && owner->IsAlive() && !YoggSaronOnBrainLevel(owner);
        }

    return false;
}

void BenchLowSanity(Player* bot, YoggSaronEncounterState& state)
{
    Creature* brain = YoggSaronNearestCreature(bot, NPC_BRAIN);
    bool const lastTrip = brain && brain->GetHealthPct() <= ULDUAR_YOGG_SARON_LAST_TRIP_BRAIN_PCT;
    uint32 const line = lastTrip ? ULDUAR_YOGG_SARON_LAST_TRIP_MIN_SANITY : ULDUAR_YOGG_SARON_BRAIN_TEAM_MIN_SANITY;

    GuidVector low;
    for (Player* member : Raiders(bot))
        if (member->IsAlive() && YoggSaronSanityOf(member) < line)
            low.push_back(member->GetGUID());

    for (ObjectGuid const& guid : GuidVector(state.benched.begin(), state.benched.end()))
        if (std::ranges::find(low, guid) == low.end())
            state.benched.erase(guid);

    for (ObjectGuid const& guid : low)
        state.benched.insert(guid);
}

std::vector<int> PairSpots(std::vector<Player*> const& team, std::unordered_map<ObjectGuid, uint8> const& previous,
                           uint32 spotCount)
{
    std::vector<Point> walkers;
    for (Player* member : team)
        walkers.push_back({member->GetPositionX(), member->GetPositionY()});

    std::vector<Point> spots;
    for (uint32 spot = 0; spot < spotCount; ++spot)
        spots.push_back({ULDUAR_YOGG_SARON_PORTAL_SPOTS[spot].GetPositionX(),
                         ULDUAR_YOGG_SARON_PORTAL_SPOTS[spot].GetPositionY()});

    std::vector<int> slots(team.size(), NO_SPOT);
    std::vector<bool> fixed(team.size(), false);
    std::vector<bool> taken(spotCount, false);
    for (bool const holders : {true, false})
        for (std::size_t i = 0; i < team.size(); ++i)
        {
            auto const held = previous.find(team[i]->GetGUID());
            if (slots[i] != NO_SPOT || held == previous.end() || held->second >= spotCount || taken[held->second])
                continue;

            bool const holding = Distance(walkers[i], spots[held->second]) <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS;
            if (holders && !holding)
                continue;

            slots[i] = held->second;
            fixed[i] = holding;
            taken[held->second] = true;
        }

    while (true)
    {
        std::size_t pick = team.size();
        uint32 pickSlot = spotCount;
        for (std::size_t i = 0; i < team.size(); ++i)
            for (uint32 spot = 0; spot < spotCount; ++spot)
                if (slots[i] == NO_SPOT && !taken[spot] &&
                    (pick == team.size() ||
                     Distance(walkers[i], spots[spot]) < Distance(walkers[pick], spots[pickSlot])))
                {
                    pick = i;
                    pickSlot = spot;
                }

        if (pick == team.size())
            break;

        taken[pickSlot] = true;
        slots[pick] = static_cast<int>(pickSlot);
    }

    YoggSaronPortalRun::Relieve(walkers, fixed, spots, slots);
    return slots;
}

bool TeamBack(YoggSaronEncounterState const& state, Player* bot)
{
    if (!state.lastWaveMs)
        return MsUntil(state.nextWaveMs) <= ULDUAR_YOGG_SARON_PORTAL_FIRST_PLAN_MS;

    Creature* brain = LivingBrain(bot);
    return brain && !brain->FindCurrentSpellBySpellId(SPELL_INDUCE_MADNESS);
}

bool SpreadBegun(YoggSaronMine const& mine, YoggSaronEncounterState const& state)
{
    return mine.spreadWave == state.slotWave && static_cast<int32>(mine.spreadUntilMs - getMSTime()) > 0;
}

YoggSaronPortalIntent IntentOnTheWay(Player* bot, YoggSaronEncounterState const& state, float distance)
{
    float const speed = bot->GetSpeed(MOVE_RUN);
    uint32 lead = ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_FLOOR_MS;
    if (speed > 0.0f)
        lead = std::max(lead, static_cast<uint32>(distance / speed * ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_SAFETY *
                                                  IN_MILLISECONDS));

    YoggSaronMine& mine = Mine(bot);
    if (MsUntil(state.nextWaveMs) <= lead)
    {
        mine.spreadWave = state.slotWave;
        mine.spreadUntilMs = state.nextWaveMs + ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS;
    }

    return SpreadBegun(mine, state) ? YOGG_SARON_PORTAL_SPREADING : YOGG_SARON_PORTAL_WAITING;
}

YoggSaronPortalPlan PlanFor(Player* bot, YoggSaronEncounterState const& state, uint8 slot)
{
    YoggSaronPortalPlan plan;
    plan.spot = ULDUAR_YOGG_SARON_PORTAL_SPOTS[slot];

    bool const portalsUp = PortalsUp(bot);
    if (portalsUp)
    {
        std::vector<Creature*> const portals = OpenPortals(bot, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS);
        if (std::ranges::none_of(portals, [&](Creature* portal) { return AtSpot(portal, plan.spot); }))
            if (Creature* nearest = Lowest(
                    portals, [&](Creature* portal) { return !ClaimedByOther(bot, state, portal); },
                    [bot](Creature* portal) { return bot->GetExactDist2d(portal); }))
                plan.spot = nearest->GetPosition();
    }

    plan.intent = AtSpot(bot, plan.spot) ? YOGG_SARON_PORTAL_HOLDING
                  : portalsUp            ? YOGG_SARON_PORTAL_LATE
                                         : IntentOnTheWay(bot, state, bot->GetExactDist2d(plan.spot));
    return plan;
}

YoggSaronPortalPlan PlanNow(Player* bot)
{
    YoggSaronPortalPlan plan;
    if (YoggSaronPhase(bot) != 2)
        return plan;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (state)
        if (auto const slot = state->portalSlot.find(bot->GetGUID()); slot != state->portalSlot.end())
            plan = PlanFor(bot, *state, slot->second);

    return plan;
}

YoggSaronPortalPlan PlanOf(Player* bot)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(bot);
    if (!reads)
        return PlanNow(bot);

    // keyed on the ms too: the wave clock decides when the spread starts
    uint32 const now = getMSTime();
    if (!reads->portalPlan || reads->portalPlan->ms != now)
    {
        reads->portalPlan = PlanNow(bot);
        reads->portalPlan->ms = now;
    }

    return *reads->portalPlan;
}

Creature* PortalUnderFoot(Player* bot)
{
    if (YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA)
        return nullptr;

    YoggSaronPortalPlan const plan = PlanOf(bot);
    if (plan.intent != YOGG_SARON_PORTAL_HOLDING)
        return nullptr;

    std::vector<Creature*> const portals = OpenPortals(bot, ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS * 2.0f);
    auto const at = std::ranges::find_if(portals, [&](Creature* portal) { return AtSpot(portal, plan.spot); });
    return at == portals.end() ? nullptr : *at;
}

std::optional<Position> SideLeg(Player* bot, Position const& destination)
{
    YoggSaronMine& mine = Mine(bot);
    uint32 const now = getMSTime();

    std::vector<Position> const wedges =
        GetYoggSaronCrushWedges(bot, ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH + ULDUAR_YOGG_SARON_CRUSH_RANGE);
    std::vector<Position> const reaches = GetYoggSaronCrusherReaches(
        bot, ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH + ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS);

    auto const open = [&](Position const& leg)
    {
        float const x = leg.GetPositionX();
        float const y = leg.GetPositionY();
        return ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(leg) <= ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE &&
               YoggSaronRouteClearOfBody(bot, x, y) && !YoggSaronWalkMeetsDeathRay(bot, x, y) &&
               !InYoggSaronCrushWedge(wedges, x, y, ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC) &&
               std::ranges::all_of(reaches, [&](Position const& reach) {
                   return reach.GetExactDist2d(leg) >= ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS;
               });
    };

    if (mine.portalLeg && getMSTimeDiff(mine.portalLegMs, now) < ULDUAR_YOGG_SARON_PORTAL_LEG_HOLD_MS &&
        !AtSpot(bot, *mine.portalLeg) && open(*mine.portalLeg))
        return mine.portalLeg;

    mine.portalLeg.reset();
    float const bearing = bot->GetAngle(&destination);
    for (uint32 step = 1; step <= ULDUAR_YOGG_SARON_PORTAL_LEG_STEPS; ++step)
        for (float const side : {1.0f, -1.0f})
        {
            float const heading = bearing + side * step * ULDUAR_YOGG_SARON_PORTAL_LEG_TURN;
            Position const leg(bot->GetPositionX() + std::cos(heading) * ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH,
                               bot->GetPositionY() + std::sin(heading) * ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH,
                               bot->GetPositionZ());
            if (open(leg))
            {
                mine.portalLeg = leg;
                mine.portalLegMs = now;
                return leg;
            }
        }

    return std::nullopt;
}

bool FreeForPortal(Player* bot) { return YoggSaronFloorOf(bot) <= YOGG_SARON_ROOM_ARENA; }

Position const* RestorePointOf(YoggSaronRoom floor)
{
    switch (floor)
    {
        case YOGG_SARON_ROOM_ARENA:
            return &ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT;
        case YOGG_SARON_ROOM_STORMWIND:
            return &ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE;
        case YOGG_SARON_ROOM_ICECROWN:
            return &ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE;
        case YOGG_SARON_ROOM_CHAMBER:
            return &ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE;
        default:
            return nullptr;
    }
}
}

void UpdateYoggSaronPortals(YoggSaronEncounterState& state, Player* bot)
{
    if (YoggSaronPhase(bot) != 2)
    {
        ForgetPhase2(state);
        return;
    }

    ForgetPhase3(state);
    bool const portalsUp = PortalsUp(bot);
    AdvanceWave(state, bot, portalsUp);

    uint32 const wave = state.waveOrdinal + (portalsUp ? 0 : 1);
    bool const teamBack = !portalsUp && state.returnPlanWave != wave && TeamBack(state, bot);
    bool const planAnew = state.slotWave != wave || teamBack;
    if (!planAnew && (!portalsUp || state.slotPortalsUp))
        return;

    if (teamBack)
        state.returnPlanWave = wave;

    std::unordered_map<ObjectGuid, uint8> previous;
    if (planAnew)
        BenchLowSanity(bot, state);
    else
        previous = state.portalSlot;

    state.slotWave = wave;
    state.slotPortalsUp = portalsUp;
    state.portalSlot.clear();

    std::vector<Player*> const team = BrainTeam(bot, state);
    std::vector<int> const slots = PairSpots(team, previous, SpotCount(bot));
    for (std::size_t i = 0; i < team.size(); ++i)
        if (slots[i] != NO_SPOT)
            state.portalSlot[team[i]->GetGUID()] = static_cast<uint8>(slots[i]);
}

std::optional<Position> YoggSaronPortalWalkSpot(Player* bot)
{
    YoggSaronPortalPlan const plan = PlanOf(bot);
    return plan.intent >= YOGG_SARON_PORTAL_SPREADING ? std::optional<Position>(plan.spot) : std::nullopt;
}

bool YoggSaronPortalWalkPending(Player* bot) { return YoggSaronPortalWalkSpot(bot).has_value(); }

bool YoggSaronPortalDash(Player* bot)
{
    if (YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA || !YoggSaronInPhase2(bot) || !PortalsUp(bot))
        return false;

    YoggSaronPortalPlan const plan = PlanOf(bot);
    if ((plan.intent != YOGG_SARON_PORTAL_HOLDING && plan.intent != YOGG_SARON_PORTAL_LATE) ||
        !YoggSaronRouteClearOfBody(bot, plan.spot.GetPositionX(), plan.spot.GetPositionY()))
        return false;

    std::vector<Point> rays;
    for (Creature* ray : LivingAround(bot, {NPC_DEATH_RAY}, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS))
        rays.push_back({ray->GetPositionX(), ray->GetPositionY()});

    return YoggSaronPortalRun::Outruns({bot->GetPositionX(), bot->GetPositionY()},
                                       {plan.spot.GetPositionX(), plan.spot.GetPositionY()}, bot->GetSpeed(MOVE_RUN),
                                       rays);
}

bool YoggSaronHealerOnTheWayDown(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    Player* const master = AiOf(bot)->GetMaster();
    return state &&
           std::ranges::any_of(Raiders(bot),
                               [&](Player* member)
                               {
                                   return member != bot && member->IsAlive() && PlayerbotAI::IsHeal(member) &&
                                          YoggSaronRoomOf(member) == YOGG_SARON_ROOM_ARENA &&
                                          (member == master || HasSlot(*state, member)) &&
                                          !OpenPortals(member, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS).empty();
                               });
}

bool YoggSaronOwnsPortalWalk(Player* bot)
{
    YoggSaronEncounterState const* state = OnPlatformLevel(bot) ? YoggSaronStateOf(bot) : nullptr;
    if (!state)
        return false;

    auto const slot = state->portalSlot.find(bot->GetGUID());
    if (slot == state->portalSlot.end())
        return false;

    if (AtSpot(bot, ULDUAR_YOGG_SARON_PORTAL_SPOTS[slot->second]) &&
        PlanOf(bot).intent == YOGG_SARON_PORTAL_HOLDING)
        return true;

    YoggSaronMine const* mine = MineOf(bot);
    bool const open = state->lastWaveMs && getMSTimeDiff(state->lastWaveMs, getMSTime()) <
                                               ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS;
    if (!open && (!mine || !SpreadBegun(*mine, *state)))
        return false;

    YoggSaronPortalPlan const plan = PlanOf(bot);
    return plan.OnTheWay() && !YoggSaronWalkGaveUp(bot, "enter", plan.spot);
}

bool PortalWalkDue(Player* bot)
{
    return FreeForPortal(bot) && YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_ARENA && PlanOf(bot).OnTheWay();
}

bool WalkToPortal(YoggSaronWalker& legs, Player* bot)
{
    YoggSaronPortalPlan const plan = PlanOf(bot);
    if (!plan.OnTheWay())
        return false;

    Mine(bot).floor = YOGG_SARON_ROOM_NONE;

    Position const straight = YoggSaronBodyRoute(bot, plan.spot);
    bool const blocked = YoggSaronWalkMeetsDeathRay(bot, straight.GetPositionX(), straight.GetPositionY());
    bool const dash = blocked && YoggSaronPortalDash(bot);
    std::optional<Position> const side = blocked && !dash ? SideLeg(bot, straight) : std::nullopt;
    if (blocked && !dash && !side)
        return YoggSaronHoldWalkForDeathRay(bot);

    if (!side && !YoggSaronWalkMakingProgress(bot, "enter", plan.spot))
        return false;

    Position const& destination = side ? *side : straight;
    TakeOverWalk(bot, destination);
    YoggSaronReleaseStalledWalk(bot);
    return legs.GoNear(destination);
}

bool PortalClickDue(Player* bot) { return YoggSaronInPhase2(bot) && FreeForPortal(bot) && PortalUnderFoot(bot); }

bool ClickPortal(Player* bot)
{
    Creature* portal = PortalUnderFoot(bot);
    if (!portal)
        return false;

    Mine(bot).floor = YOGG_SARON_ROOM_NONE;
    YoggSaronCancelAbilityLock(bot);
    return portal->HandleSpellClick(bot);
}

bool FellFromFloor(Player* bot)
{
    if (!YoggSaronEncounterActive(bot))
        return false;

    YoggSaronRoom const floor = YoggSaronFloorOf(bot);
    return RestorePointOf(floor) &&
           bot->GetPositionZ() < (floor == YOGG_SARON_ROOM_ARENA
                                      ? ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT
                                      : ULDUAR_YOGG_SARON_BRAIN_ROOM_AXIS_Z_PATHING_ISSUE_DETECT);
}

bool BackOntoFloor(YoggSaronWalker& /*legs*/, Player* bot)
{
    YoggSaronRoom const floor = YoggSaronFloorOf(bot);
    Position const* spot = RestorePointOf(floor);
    if (!spot)
        return false;

    bot->NearTeleportTo(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(),
                        floor == YOGG_SARON_ROOM_ARENA ? spot->GetOrientation() : bot->GetOrientation());
    return true;
}

bool FollowsInPhase2(Player* bot)
{
    return YoggSaronInPhase2(bot) && AiOf(bot)->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT);
}

bool StopFollowing(Player* bot)
{
    if (!AiOf(bot)->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT))
        return false;

    AiOf(bot)->ChangeStrategy("-follow", BotState::BOT_STATE_NON_COMBAT);
    return true;
}
}
