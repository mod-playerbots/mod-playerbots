/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonPositions.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonStars.h"
#include "AlgalonTanks.h"
#include "AlgalonTargets.h"
#include "Creature.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <cstring>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
struct AlgalonSlot
{
    Position spot;
    char const* kind = "none";
    bool found = true;
};

bool TakesRingSlot(Player* member)
{
    return PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsMainTank(member) &&
           !PlayerbotAI::IsAssistTankOfIndex(member, 0, true);
}

std::optional<AlgalonSlot> MeleeStageSlot(Player* bot, AlgalonEncounterState const& state)
{
    std::vector<ObjectGuid> staged;
    for (Player* member : Bots(bot->GetGroup()))
        if (member->GetMapId() == ULDUAR_MAP_ID && !PlayerbotAI::IsRanged(member) &&
            !state.swapPair.count(member->GetGUID()))
            staged.push_back(member->GetGUID());

    std::sort(staged.begin(), staged.end());
    auto const own = std::find(staged.begin(), staged.end(), bot->GetGUID());
    if (own == staged.end())
        return std::nullopt;

    return AlgalonSlot{ULDUAR_ALGALON_MELEE_STAGE_SLOTS[static_cast<size_t>(own - staged.begin()) %
                                                        ULDUAR_ALGALON_MELEE_STAGE_SPOTS],
                       "stage"};
}

bool OffBoss(Creature* boss, Position const& spot)
{
    return boss->GetExactDist2d(spot) >= ULDUAR_ALGALON_FORMATION_CLEARANCE;
}

std::optional<Position> OwnGround(Player* bot, Creature* boss)
{
    if (!AlgalonSpotInRoom(*bot) || !OffBoss(boss, *bot))
        return std::nullopt;

    return Position(bot->GetPositionX(), bot->GetPositionY(), ULDUAR_ALGALON_FLOOR_Z);
}

std::optional<Position> SpotOffFrom(Creature* boss, Position const& origin, Position const& toward, float distance)
{
    Position const spot = ClampIntoRoom(SpotAt(origin, origin.GetAngle(&toward), distance));
    return OffBoss(boss, spot) ? std::optional<Position>(spot) : std::nullopt;
}

bool InTeamReach(float reach)
{
    return reach >= ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN && reach <= ULDUAR_ALGALON_STAR_TEAM_REACH;
}

std::optional<Position> FarHoleSpot(Player* bot, Creature* boss, AlgalonEncounterState const& state,
                                    Position const& anchor, Position const* star)
{
    ObjectGuid const guid = bot->GetGUID();
    if (state.holes.empty() || state.swapPair.count(guid) || state.handler == guid ||
        state.disperser == guid ||
        (!state.bigBangCasting && !BigBangDueWithin(state, ULDUAR_ALGALON_FAR_HOLE_SECONDS, getMSTime())) ||
        AlgalonStaysOut(bot) || (state.bigBangCasting ? state.nitroRunners.count(guid) > 0 : NitroBoostsReady(bot)))
        return std::nullopt;

    bool const under = !state.underStars.empty();
    float const farYards = under ? ULDUAR_ALGALON_UNDER_HOLE_REACH : ULDUAR_ALGALON_FAR_HOLE_YARDS;
    float const standoff = under ? ULDUAR_ALGALON_UNDER_HOLE_REACH : ULDUAR_ALGALON_NEAR_HOLE_STANDOFF;
    AlgalonScanUnit const* nearest = NearestShelter(state, anchor);
    if (!nearest || nearest->position.GetExactDist2d(anchor) <= farYards)
        return std::nullopt;

    auto const open = [boss](Position const& spot) { return AlgalonSpotInRoom(spot) && OffBoss(boss, spot); };
    std::optional<Position> spot;
    if (star)
    {
        std::vector<Position> spots;
        for (AlgalonScanUnit const& hole : state.holes)
            if (!IsKiteHole(state, hole))
                for (Position const& point : RingAround(hole.position, standoff))
                    spots.push_back(point);

        auto const teamFirst = [&](Position const& point)
        {
            float const reach = star->GetExactDist2d(point);
            bool const inReach = InTeamReach(reach);
            return std::make_pair(!inReach, inReach ? bot->GetExactDist2d(point)
                                                    : std::max(ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN - reach,
                                                               reach - ULDUAR_ALGALON_STAR_TEAM_REACH));
        };
        if (Position const* pick = Cheapest(spots, teamFirst, open))
            spot = *pick;
    }

    if (!spot)
        spot = SpotOffFrom(boss, nearest->position, anchor, standoff);

    if (!spot)
    {
        Ring const ring = RingAround(nearest->position, standoff);
        if (Position const* pick =
                Cheapest(ring, [&anchor](Position const& point) { return anchor.GetExactDist2d(point); }, open))
            spot = *pick;
    }

    bool const leaves = spot && (state.bigBangCasting || PlayerbotAI::IsRanged(bot) ||
                                 MsUntil(state.nextBigBangMs, getMSTime()) <=
                                     RunMs(bot, bot->GetExactDist2d(*spot)) + ULDUAR_ALGALON_MELEE_FAR_HOLE_MARGIN_MS);
    return leaves ? spot : std::nullopt;
}

std::optional<AlgalonSlot> StarTeamSlot(Player* bot, Creature* boss, AlgalonScanUnit const& star,
                                        Position const& anchor)
{
    if (InTeamReach(bot->GetExactDist2d(star.position)) && !IsAlgalonPhased(bot))
        if (std::optional<Position> const own = OwnGround(bot, boss))
            return AlgalonSlot{*own, "starhold"};

    if (star.position.GetExactDist2d(anchor) > ULDUAR_ALGALON_STAR_TEAM_REACH)
        if (std::optional<Position> const off =
                SpotOffFrom(boss, star.position, anchor, ULDUAR_ALGALON_STAR_TEAM_STANDOFF))
            return AlgalonSlot{*off, "star"};

    return std::nullopt;
}

std::optional<Position> RebirthSpot(Player* bot, Creature* boss, AlgalonEncounterState const& state,
                                    Position const& anchor)
{
    if (bot->getClass() != CLASS_DRUID || state.phase != AlgalonPhase::One || state.bigBangCasting ||
        BigBangDueWithin(state, ULDUAR_ALGALON_REBIRTH_CLEAR_SECONDS, getMSTime()) || IsAlgalonTankHealer(bot) ||
        IsAlgalonPhased(bot))
        return std::nullopt;

    uint32 const spellId = SpellIdOf(bot, "rebirth");
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->GetSpellHistory()->HasCooldown(spellId) || !CanPay(bot, info))
        return std::nullopt;

    Unit* corpse = AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("party member to resurrect")->Get();
    if (!corpse)
        return std::nullopt;

    return bot->GetExactDist2d(corpse) > ULDUAR_ALGALON_REBIRTH_REACH
               ? SpotOffFrom(boss, *corpse, anchor, ULDUAR_ALGALON_REBIRTH_STANDOFF)
               : OwnGround(bot, boss);
}

std::optional<Position> MeleeHoleSpot(Player* bot, Creature* boss, AlgalonEncounterState const& state)
{
    float const reach = bot->GetMeleeRange(boss);
    if (state.holes.empty() || PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot) || IsAlgalonPhased(bot) ||
        CurrentTargetOf(bot) != boss || bot->GetExactDist2d(boss) <= reach ||
        !AlgalonWalkEntersField(bot, SpotAt(*boss, boss->GetAngle(bot), reach)))
        return std::nullopt;

    Ring const ring = RingAround(*boss, reach - ULDUAR_ALGALON_MELEE_SPOT_INSET);
    Position const* pick = Cheapest(
        ring, [&](Position const& spot)
        { return std::make_pair(HoleAcrossPath(state, *bot, spot, false) != nullptr, bot->GetExactDist2d(spot)); },
        [&state](Position const& spot) { return AlgalonSpotInRoom(spot) && ClearOfHoles(state, spot); });
    return pick ? std::optional<Position>(*pick) : std::nullopt;
}

std::optional<Position> StepOutSpot(Player* bot, Creature* boss, AlgalonEncounterState const& state)
{
    float const bearing = boss->GetAngle(bot);
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const turn = static_cast<float>((step + 1) / 2) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        Position const spot = SpotAt(*boss, bearing + (step % 2 ? turn : -turn), ULDUAR_ALGALON_UNREACH_STEP);
        if (AlgalonSpotInRoom(spot) && ClearOfHoles(state, spot) && ClearOfMarkers(state, spot) &&
            !DyingStarNear(state, spot, ULDUAR_ALGALON_STAR_DYING_RADIUS) &&
            !HoleAcrossPath(state, *bot, spot, false))
            return spot;
    }

    return std::nullopt;
}

AlgalonSlot SwapTankSlot(Player* bot, AlgalonEncounterState const& state)
{
    Creature* boss = EngagedAlgalon(bot);
    if (boss && !Selectable(boss))
        boss = nullptr;

    Player* holder = BossHolder(boss);
    bool const pairHolds = holder && IsAlgalonSwapTank(holder);
    uint32 const now = getMSTime();
    if (pairHolds && holder == bot)
    {
        if (state.firstHolder == bot->GetGUID() &&
            getMSTimeDiff(state.firstHoldMs, now) < ULDUAR_ALGALON_PULL_HOLD_MS)
            return {ULDUAR_ALGALON_PICKUP_SLOT, "pickup"};

        if (HolderStepsOut(state, now))
            if (std::optional<Position> const out = StepOutSpot(bot, boss, state))
                return {*out, "stepout"};

        return {ULDUAR_ALGALON_TANK_SLOT, "tank"};
    }

    if (!pairHolds && GetAlgalonPickupTank(bot) == bot)
        return {ULDUAR_ALGALON_PICKUP_SLOT, "pickup"};

    if (!boss)
        return {ULDUAR_ALGALON_PULL_OFFTANK_SLOT, "offtank"};

    if (!pairHolds || holder->GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT) <= ULDUAR_ALGALON_HOLDER_ON_SPOT_RADIUS)
        return {ULDUAR_ALGALON_OFFTANK_SLOT, "offtank"};

    return {SpotAt(*boss, boss->GetAngle(&ULDUAR_ALGALON_TANK_SLOT), ULDUAR_ALGALON_OFFTANK_STEP), "offtank"};
}

std::optional<AlgalonSlot> RawSlot(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return std::nullopt;

    if (IsAlgalonSwapTank(bot))
        return SwapTankSlot(bot, *state);

    Creature* boss = FindAlgalon(bot);
    std::optional<AlgalonSlot> own;
    if (AlgalonMeleeStaged(bot))
        own = MeleeStageSlot(bot, *state);
    else if (TakesRingSlot(bot))
    {
        auto const assigned = state->slotAssignments.find(bot->GetGUID());
        if (assigned != state->slotAssignments.end() && assigned->second < ULDUAR_ALGALON_TOTAL_SLOTS)
            own = AlgalonSlot{ULDUAR_ALGALON_RING_SLOTS[assigned->second], "slot"};
    }

    if (!state->engaged || !boss)
        return own;

    Position const anchor = own ? own->spot : boss->GetPosition();
    AlgalonScanUnit const* star = own && PlayerbotAI::IsRanged(bot) && IsAlgalonStarTeam(bot)
                                      ? FindScanned(state->stars, StarFocusOf(*state, bot->GetGUID()))
                                      : nullptr;
    std::optional<AlgalonSlot> const team = star ? StarTeamSlot(bot, boss, *star, anchor) : std::nullopt;
    bool const working = star && star->under;
    if (std::optional<Position> const hole = FarHoleSpot(bot, boss, *state, team && working ? team->spot : anchor,
                                                         working ? &star->position : nullptr))
        return AlgalonSlot{*hole, "nearhole"};

    if (team)
        return team;

    if (std::optional<Position> const spot =
            own ? RebirthSpot(bot, boss, *state, anchor) : MeleeHoleSpot(bot, boss, *state))
        return AlgalonSlot{*spot, own ? "rebirth" : "melee"};

    return own;
}

float CastReach(Player* bot, Unit* target, char const* range)
{
    return AiOf(bot)->GetRange(range) + bot->GetCombatReach() + target->GetCombatReach();
}

std::optional<Position> SpotInCastReach(Player* bot, Position const& slot)
{
    Creature* boss = EngagedAlgalon(bot);
    if (!boss || IsAlgalonPhased(bot))
        return std::nullopt;

    bool const heals = PlayerbotAI::IsHeal(bot);
    Unit* target = heals ? AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get()
                         : CurrentTargetOf(bot);
    if (!target || target == bot || !target->InSamePhase(bot) || (!heals && !AlgalonMayDamage(bot, target)))
        return std::nullopt;

    if (heals && IsAlgalonTankHealer(bot) && !(target->ToPlayer() && IsAlgalonSwapTank(target->ToPlayer())))
        return std::nullopt;

    float const reach = CastReach(bot, target, heals ? "heal" : "spell");
    if (target->GetExactDist2d(slot) <= reach)
        return std::nullopt;

    return SpotOffFrom(boss, *target, slot, reach - ULDUAR_ALGALON_CAST_REACH_INSET);
}

bool WalkEndsNear(Player* bot, Position const& spot)
{
    LastMovement const& last = Booking(bot);
    return bot->isMoving() && last.msTime && spot.GetExactDist2d(last.lastMoveShort) <= ULDUAR_ALGALON_SLOT_TOLERANCE;
}

std::optional<Position> DisplaceFromHoles(Player* bot, AlgalonEncounterState const& state, Position const& slot)
{
    for (float radius = ULDUAR_ALGALON_SWEEP_STEP; radius <= ULDUAR_ALGALON_SLOT_DISPLACE_RADIUS;
         radius += ULDUAR_ALGALON_SWEEP_STEP)
        for (Position const& spot : RingAround(slot, radius, slot.GetPositionZ()))
            if (ClearOfHoles(state, spot) && ClearOfMarkers(state, spot) && AlgalonSpotInRoom(spot) &&
                !DyingStarNear(state, spot, ULDUAR_ALGALON_STAR_DYING_RADIUS))
                return ValidateFloorPoint(bot, spot);

    return std::nullopt;
}

AlgalonSlot WalkableSlot(Player* bot)
{
    AlgalonSlot const none{Position(), "none", false};
    AlgalonEncounterState const* state = FindState(bot);
    std::optional<AlgalonSlot> slot = RawSlot(bot);
    if (!state || !slot)
        return none;

    if (!std::strcmp(slot->kind, "slot"))
        if (std::optional<Position> const nearer = SpotInCastReach(bot, slot->spot))
            slot = AlgalonSlot{*nearer, "reach"};

    if (AlgalonCosmicSmashMarkerNear(bot, slot->spot, ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE) ||
        DyingStarNear(*state, slot->spot, ULDUAR_ALGALON_STAR_DYING_RADIUS))
        return {Position(), "smash", false};

    if (!ClearOfHoles(*state, slot->spot))
    {
        std::optional<Position> const beside = DisplaceFromHoles(bot, *state, slot->spot);
        if (!beside)
            return none;

        slot = AlgalonSlot{*beside, "buried"};
    }

    AlgalonScanUnit const* hole = bot->GetExactDist2d(slot->spot) > ULDUAR_ALGALON_SLOT_TOLERANCE
                                      ? HoleAcrossPath(*state, *bot, slot->spot, IsAlgalonPhased(bot))
                                      : nullptr;
    if (!hole)
        return *slot;

    Position waypoint;
    bool const found = FindHoleDetour(bot, *state, *hole, slot->spot, waypoint);
    return {waypoint, "blocked", found};
}
}

void ReleaseMelee(Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    if (state.meleeReleased || !state.introEndMs)
        return;

    uint32 const sinceIntro = getMSTimeDiff(state.introEndMs, now);
    Player* holder = BossHolder(boss);
    bool const held = holder && state.swapPair.count(holder->GetGUID());
    state.meleeReleased =
        sinceIntro >= ULDUAR_ALGALON_MELEE_RELEASE_ANYWAY_MS ||
        (held && (sinceIntro >= ULDUAR_ALGALON_MELEE_RELEASE_MS ||
                  holder->GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT) <= ULDUAR_ALGALON_HOLDER_ON_SPOT_RADIUS));
}

void EnsureAlgalonSlotAssignments(Player* bot, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    ObjectGuid const mainTank = PlayerbotAI::GetMainTankGuid(group);
    std::vector<Player*> takers;
    for (Player* member : Members(group))
        if (member->GetMapId() == ULDUAR_MAP_ID && PlayerbotAI::IsRanged(member) && member->GetGUID() != mainTank &&
            !PlayerbotAI::IsAssistTankOfIndex(member, 0, true))
            takers.push_back(member);

    for (auto it = state.slotAssignments.begin(); it != state.slotAssignments.end();)
    {
        bool const taken = std::any_of(takers.begin(), takers.end(), [&it](Player* member)
                                       { return member->GetGUID() == it->first; });
        it = taken ? std::next(it) : state.slotAssignments.erase(it);
    }

    std::array<bool, ULDUAR_ALGALON_TOTAL_SLOTS> used = {};
    for (auto const& assignment : state.slotAssignments)
        if (assignment.second < ULDUAR_ALGALON_TOTAL_SLOTS)
            used[assignment.second] = true;

    auto const place = [&](Player* member, bool ownKind)
    {
        for (uint8 slot = 0; slot < ULDUAR_ALGALON_TOTAL_SLOTS; ++slot)
        {
            if (used[slot] || (ownKind && (slot < ULDUAR_ALGALON_HEALER_SLOTS) != PlayerbotAI::IsHeal(member)))
                continue;

            state.slotAssignments[member->GetGUID()] = slot;
            used[slot] = true;
            return true;
        }

        return false;
    };
    for (Player* member : takers)
        if (!state.slotAssignments.count(member->GetGUID()) && !place(member, true))
            place(member, false);
}

bool AlgalonHeadsForFarHole(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    if (!state || state->holes.empty() ||
        (!state->bigBangCasting && !BigBangDueWithin(*state, ULDUAR_ALGALON_FAR_HOLE_SECONDS, getMSTime())))
        return false;

    std::optional<AlgalonSlot> const slot = RawSlot(bot);
    return slot && !std::strcmp(slot->kind, "nearhole");
}

bool AlgalonMeleeStaged(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && !state->meleeReleased && !PlayerbotAI::IsRanged(bot) && !IsAlgalonSwapTank(bot) &&
           AlgalonPresent(bot);
}

bool AlgalonFormationHolds(Player* bot)
{
    return AlgalonPresent(bot) &&
           (TakesRingSlot(bot) ||
            (IsAlgalonSwapTank(bot) && (!AlgalonEngaged(bot) || !AlgalonOffTankWorking(bot))));
}

bool AlgalonWalkEndsInReach(Player* bot)
{
    if (!AlgalonEngaged(bot))
        return false;

    if (IsAlgalonPhased(bot))
        return true;

    Unit* target = CurrentTargetOf(bot);
    LastMovement const& last = Booking(bot);
    return target && bot->isMoving() && last.msTime &&
           target->GetExactDist2d(last.lastMoveShort) <= CastReach(bot, target, "spell");
}

std::optional<Position> GetAlgalonSlotAnchor(Player* bot)
{
    std::optional<AlgalonSlot> const slot = RawSlot(bot);
    return slot ? std::optional<Position>(slot->spot) : std::nullopt;
}

std::optional<Position> GetAlgalonDodgeAnchor(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    if (state && !IsAlgalonPhased(bot) && !AlgalonStaysOut(bot) && SmashLandsInCast(*state, getMSTime()))
        if (AlgalonScanUnit const* hole =
                state->bigBangCasting ? ShelterHole(bot, *state) : NearestShelter(*state, *bot))
            return hole->position;

    return GetAlgalonSlotAnchor(bot);
}

bool IsAlgalonRaidPositionDue(Player* bot)
{
    if (!AlgalonPresent(bot) || AlgalonShouldRunForShelter(bot) || AlgalonOffTankWorking(bot))
        return false;

    Creature* constellation = GetAlgalonHandlerConstellation(bot);
    return !constellation || constellation->GetVictim() != bot || AlgalonTakesBossNow(bot);
}

bool HoldSlot(RaidWalkAction& self, Player* bot, bool& reached)
{
    AlgalonSlot const slot = WalkableSlot(bot);
    bool const waypoint = !std::strcmp(slot.kind, "blocked");
    float const distance = bot->GetExactDist2d(slot.spot);
    bool const there = distance <= ULDUAR_ALGALON_SLOT_TOLERANCE;
    reached = slot.found && !waypoint && (there || (reached && distance <= ULDUAR_ALGALON_SLOT_TOLERANCE * 2.0f));
    if (!slot.found || reached || there || WalkEndsNear(bot, slot.spot))
        return false;

    return self.MoveTo(bot->GetMapId(), slot.spot.GetPositionX(), slot.spot.GetPositionY(), slot.spot.GetPositionZ(),
                       false, false, false, true, MovementPriority::MOVEMENT_COMBAT, true);
}
}
