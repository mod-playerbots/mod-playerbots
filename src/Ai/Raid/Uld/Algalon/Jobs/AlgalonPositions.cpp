/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonPositions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonStars.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool MeleeStageSpot(Player* bot, AlgalonEncounterState const& state, Position& spot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<ObjectGuid> staged;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (IsBot(member) && member->GetMapId() == ULDUAR_MAP_ID && !PlayerbotAI::IsRanged(member) &&
            !state.swapPair.count(member->GetGUID()))
            staged.push_back(member->GetGUID());
    }

    std::sort(staged.begin(), staged.end());
    auto const own = std::find(staged.begin(), staged.end(), bot->GetGUID());
    if (own == staged.end())
        return false;

    spot = ULDUAR_ALGALON_MELEE_STAGE_SLOTS[static_cast<size_t>(own - staged.begin()) %
                                            ULDUAR_ALGALON_MELEE_STAGE_SPOTS];
    return true;
}

bool SpotOffFrom(Unit* boss, Position const& origin, Position const& toward, float distance, Position& spot)
{
    float const angle = origin.GetAngle(&toward);
    float x = origin.GetPositionX() + std::cos(angle) * distance;
    float y = origin.GetPositionY() + std::sin(angle) * distance;
    ClampIntoRoom(x, y);
    if (boss && boss->GetExactDist2d(x, y) < ULDUAR_ALGALON_FORMATION_CLEARANCE)
        return false;

    spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
    return true;
}

bool MeleeLeavesForFarHole(Player* bot, AlgalonEncounterState const& state, Position const& spot)
{
    if (state.bigBangCasting || PlayerbotAI::IsRanged(bot))
        return true;

    float const speed = std::max(1.0f, bot->GetSpeed(MOVE_RUN));
    int32 const walk = static_cast<int32>(bot->GetExactDist2d(spot) / speed * IN_MILLISECONDS);
    return MsUntil(state.nextBigBangMs, getMSTime()) <= walk + ULDUAR_ALGALON_MELEE_FAR_HOLE_MARGIN_MS;
}

bool UnderStarHoleSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position const& star,
                       float standoff, Position& spot)
{
    float best = std::numeric_limits<float>::max();
    bool bestInReach = false;
    for (AlgalonScanUnit const& hole : state.holes)
    {
        if (IsKiteHole(state, hole))
            continue;

        for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
        {
            float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
            float const x = hole.position.GetPositionX() + std::cos(angle) * standoff;
            float const y = hole.position.GetPositionY() + std::sin(angle) * standoff;
            if (!AlgalonSpotInRoom(x, y) ||
                (boss && boss->GetExactDist2d(x, y) < ULDUAR_ALGALON_FORMATION_CLEARANCE))
                continue;

            float const reach = star.GetExactDist2d(x, y);
            bool const inReach = reach >= ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN && reach <= ULDUAR_ALGALON_STAR_TEAM_REACH;
            float const score =
                inReach ? bot->GetExactDist2d(x, y)
                        : std::max(ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN - reach, reach - ULDUAR_ALGALON_STAR_TEAM_REACH);
            if ((inReach && !bestInReach) || (inReach == bestInReach && score < best))
            {
                best = score;
                bestInReach = inReach;
                spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
            }
        }
    }

    return best != std::numeric_limits<float>::max();
}

bool FarHoleSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position const& anchor,
                 Position const* star, Position& spot)
{
    if (state.holes.empty() || state.swapPair.count(bot->GetGUID()) || state.handler == bot->GetGUID() ||
        state.disperser == bot->GetGUID())
        return false;

    if (!state.bigBangCasting && !BigBangDueWithin(state, ULDUAR_ALGALON_FAR_HOLE_SECONDS, getMSTime()))
        return false;

    if (AlgalonStaysOut(bot))
        return false;

    if (state.bigBangCasting ? state.nitroRunners.count(bot->GetGUID()) > 0 : NitroBoostsReady(bot))
        return false;

    bool const under = !state.underStars.empty();
    float const farYards = under ? ULDUAR_ALGALON_UNDER_HOLE_REACH : ULDUAR_ALGALON_FAR_HOLE_YARDS;
    float const standoff = under ? ULDUAR_ALGALON_UNDER_HOLE_REACH : ULDUAR_ALGALON_NEAR_HOLE_STANDOFF;
    AlgalonScanUnit const* nearest = NearestShelter(state, anchor);
    if (!nearest || nearest->position.GetExactDist2d(anchor) <= farYards)
        return false;

    if (star && UnderStarHoleSpot(bot, boss, state, *star, standoff, spot))
        return MeleeLeavesForFarHole(bot, state, spot);

    if (SpotOffFrom(boss, nearest->position, anchor, standoff, spot))
        return MeleeLeavesForFarHole(bot, state, spot);

    float closest = std::numeric_limits<float>::max();
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        float const x = nearest->position.GetPositionX() + std::cos(angle) * standoff;
        float const y = nearest->position.GetPositionY() + std::sin(angle) * standoff;
        float const distance = anchor.GetExactDist2d(x, y);
        if (distance >= closest || !AlgalonSpotInRoom(x, y) ||
            (boss && boss->GetExactDist2d(x, y) < ULDUAR_ALGALON_FORMATION_CLEARANCE))
            continue;

        closest = distance;
        spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
    }

    return closest != std::numeric_limits<float>::max() && MeleeLeavesForFarHole(bot, state, spot);
}

char const* StarTeamSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position const& anchor,
                         Position& spot)
{
    if (!IsAlgalonStarTeam(bot))
        return nullptr;

    AlgalonScanUnit const* star = FindScanned(state.stars, StarFocusOf(state, bot->GetGUID()));
    if (!star)
        return nullptr;

    float const reach = bot->GetExactDist2d(star->position);
    bool const inReach = reach >= ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN && reach <= ULDUAR_ALGALON_STAR_TEAM_REACH;
    if (inReach && !IsAlgalonPhased(bot) && AlgalonSpotInRoom(bot->GetPositionX(), bot->GetPositionY()) &&
        (!boss || boss->GetExactDist2d(bot) >= ULDUAR_ALGALON_FORMATION_CLEARANCE))
    {
        spot = Position(bot->GetPositionX(), bot->GetPositionY(), ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
        return "starhold";
    }

    if (star->position.GetExactDist2d(anchor) > ULDUAR_ALGALON_STAR_TEAM_REACH &&
        SpotOffFrom(boss, star->position, anchor, ULDUAR_ALGALON_STAR_TEAM_STANDOFF, spot))
        return "star";

    return nullptr;
}

Unit* RebirthCorpse(Player* bot, AlgalonEncounterState const& state)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || state.bigBangCasting || IsAlgalonPhased(bot))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", "rebirth")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->GetSpellHistory()->HasCooldown(spellId) || !CanPay(bot, info))
        return nullptr;

    return context->GetValue<Unit*>("party member to resurrect")->Get();
}

bool RebirthSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position const& anchor, Position& spot)
{
    if (bot->getClass() != CLASS_DRUID || state.phase != AlgalonPhase::One ||
        BigBangDueWithin(state, ULDUAR_ALGALON_REBIRTH_CLEAR_SECONDS, getMSTime()) || IsAlgalonTankHealer(bot))
        return false;

    Unit* corpse = RebirthCorpse(bot, state);
    if (!corpse)
        return false;

    if (bot->GetExactDist2d(corpse) > ULDUAR_ALGALON_REBIRTH_REACH)
        return SpotOffFrom(boss, corpse->GetPosition(), anchor, ULDUAR_ALGALON_REBIRTH_STANDOFF, spot);

    if (!AlgalonSpotInRoom(bot->GetPositionX(), bot->GetPositionY()) ||
        boss->GetExactDist2d(bot) < ULDUAR_ALGALON_FORMATION_CLEARANCE)
        return false;

    spot = Position(bot->GetPositionX(), bot->GetPositionY(), ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
    return true;
}

bool MeleeHoleSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position& spot)
{
    if (state.holes.empty() || PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot) || IsAlgalonPhased(bot))
        return false;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != boss)
        return false;

    float const reach = bot->GetMeleeRange(boss);
    if (bot->GetExactDist2d(boss) <= reach)
        return false;

    float const bearing = boss->GetAngle(bot);
    if (!AlgalonWalkEntersField(bot, boss->GetPositionX() + std::cos(bearing) * reach,
                                boss->GetPositionY() + std::sin(bearing) * reach))
        return false;

    float const radius = reach - ULDUAR_ALGALON_MELEE_SPOT_INSET;
    float closest = std::numeric_limits<float>::max();
    bool closestClear = false;
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        float const x = boss->GetPositionX() + std::cos(angle) * radius;
        float const y = boss->GetPositionY() + std::sin(angle) * radius;
        if (!AlgalonSpotInRoom(x, y) || !ClearOfHoles(state, x, y))
            continue;

        bool const clear = !HoleAcrossPath(state, bot->GetPosition(), x, y, false);
        float const distance = bot->GetExactDist2d(x, y);
        if ((clear && !closestClear) || (clear == closestClear && distance < closest))
        {
            closest = distance;
            closestClear = clear;
            spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
        }
    }

    return closest != std::numeric_limits<float>::max();
}

bool StepOutSpot(Player* bot, Unit* boss, AlgalonEncounterState const& state, Position& spot)
{
    float const bearing = boss->GetAngle(bot);
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const turn = static_cast<float>((step + 1) / 2) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        float const angle = bearing + (step % 2 ? turn : -turn);
        float const x = boss->GetPositionX() + std::cos(angle) * ULDUAR_ALGALON_UNREACH_STEP;
        float const y = boss->GetPositionY() + std::sin(angle) * ULDUAR_ALGALON_UNREACH_STEP;
        Position const point(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
        if (!AlgalonSpotInRoom(x, y) || !ClearOfHoles(state, x, y) || !ClearOfMarkers(state, x, y) ||
            DyingStarNear(state, point, ULDUAR_ALGALON_STAR_DYING_RADIUS) ||
            HoleAcrossPath(state, bot->GetPosition(), x, y, false))
            continue;

        spot = point;
        return true;
    }

    return false;
}

char const* SwapTankSlot(Player* bot, PlayerbotAI* botAI, Position& slot)
{
    Unit* boss = GetAlgalon(botAI);
    bool const selectable = boss && !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && AlgalonEngaged(botAI);
    Player* holder = selectable ? GetAlgalonBossTank(botAI) : nullptr;
    bool const pairHolds = holder && IsAlgalonSwapTank(holder);
    if (pairHolds && holder == bot)
    {
        AlgalonEncounterState const* state = FindState(bot);
        if (state && state->firstHolder == bot->GetGUID() &&
            getMSTimeDiff(state->firstHoldMs, getMSTime()) < ULDUAR_ALGALON_PULL_HOLD_MS)
        {
            slot = ULDUAR_ALGALON_PICKUP_SLOT;
            return "pickup";
        }

        if (state && HolderStepsOut(*state, getMSTime()) && StepOutSpot(bot, boss, *state, slot))
            return "stepout";

        slot = ULDUAR_ALGALON_TANK_SLOT;
        return "tank";
    }

    if (!pairHolds && GetAlgalonPickupTank(botAI) == bot)
    {
        slot = ULDUAR_ALGALON_PICKUP_SLOT;
        return "pickup";
    }

    if (!selectable)
        slot = ULDUAR_ALGALON_PULL_OFFTANK_SLOT;
    else if (!pairHolds || holder->GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT) <= ULDUAR_ALGALON_HOLDER_ON_SPOT_RADIUS)
        slot = ULDUAR_ALGALON_OFFTANK_SLOT;
    else
    {
        float const angle = boss->GetAngle(&ULDUAR_ALGALON_TANK_SLOT);
        slot = Position(boss->GetPositionX() + std::cos(angle) * ULDUAR_ALGALON_OFFTANK_STEP,
                        boss->GetPositionY() + std::sin(angle) * ULDUAR_ALGALON_OFFTANK_STEP,
                        ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
    }

    return "offtank";
}

char const* RawSlot(Player* bot, Position& slot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    AlgalonEncounterState const* state = FindState(bot);
    if (!botAI || !state)
        return nullptr;

    if (IsAlgalonSwapTank(bot))
        return SwapTankSlot(bot, botAI, slot);

    Unit* boss = GetAlgalon(botAI);
    char const* kind = nullptr;
    if (AlgalonMeleeStaged(bot))
        kind = MeleeStageSpot(bot, *state, slot) ? "stage" : nullptr;
    else if (AlgalonTakesRingSlot(bot))
    {
        auto const assignment = state->slotAssignments.find(bot->GetGUID());
        if (assignment != state->slotAssignments.end() && TryGetAlgalonSlotPosition(assignment->second, slot))
            kind = "slot";
    }

    if (!state->engaged || !boss)
        return kind;

    Position const anchor = kind ? slot : boss->GetPosition();
    bool const rangedTeam = kind && PlayerbotAI::IsRanged(bot) && IsAlgalonStarTeam(bot);
    Position teamSpot;
    char const* const team = rangedTeam ? StarTeamSpot(bot, boss, *state, anchor, teamSpot) : nullptr;
    AlgalonScanUnit const* worked =
        rangedTeam ? FindScanned(state->stars, StarFocusOf(*state, bot->GetGUID())) : nullptr;
    if (worked && !worked->under)
        worked = nullptr;

    Position spot;
    if (FarHoleSpot(bot, boss, *state, team && worked ? teamSpot : anchor, worked ? &worked->position : nullptr,
                    spot))
    {
        slot = spot;
        return "nearhole";
    }

    if (team)
    {
        slot = teamSpot;
        return team;
    }

    if (kind && RebirthSpot(bot, boss, *state, anchor, spot))
    {
        slot = spot;
        return "rebirth";
    }

    if (!kind && MeleeHoleSpot(bot, boss, *state, spot))
    {
        slot = spot;
        return "melee";
    }

    return kind;
}

bool DisplaceFromHoles(Player* bot, AlgalonEncounterState const& state, Position const& slot, Position& position)
{
    for (float radius = ULDUAR_ALGALON_SWEEP_STEP; radius <= ULDUAR_ALGALON_SLOT_DISPLACE_RADIUS;
         radius += ULDUAR_ALGALON_SWEEP_STEP)
    {
        for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
        {
            float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
            float const x = slot.GetPositionX() + std::cos(angle) * radius;
            float const y = slot.GetPositionY() + std::sin(angle) * radius;
            if (!ClearOfHoles(state, x, y) || !ClearOfMarkers(state, x, y) || !AlgalonSpotInRoom(x, y) ||
                DyingStarNear(state, Position(x, y, slot.GetPositionZ()), ULDUAR_ALGALON_STAR_DYING_RADIUS))
                continue;

            position = ValidateFloorPoint(bot, Position(x, y, slot.GetPositionZ()));
            return true;
        }
    }

    return false;
}

char const* DeriveSlot(Player* bot, Position& position, bool& found)
{
    found = false;
    Position slot;
    char const* const kind = RawSlot(bot, slot);
    if (!kind)
        return "none";

    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return "none";

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (AlgalonCosmicSmashMarkerNear(botAI, slot, ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE) ||
        DyingStarNear(*state, slot, ULDUAR_ALGALON_STAR_DYING_RADIUS))
        return "smash";

    char const* branch = kind;
    position = slot;
    if (!ClearOfHoles(*state, slot.GetPositionX(), slot.GetPositionY()))
    {
        if (!DisplaceFromHoles(bot, *state, slot, position))
            return "none";

        branch = "buried";
    }

    if (bot->GetExactDist2d(position) > ULDUAR_ALGALON_SLOT_TOLERANCE)
    {
        if (AlgalonScanUnit const* hole = HoleAcrossPath(*state, bot->GetPosition(), position.GetPositionX(),
                                                         position.GetPositionY(), IsAlgalonPhased(bot)))
        {
            Position waypoint;
            found = FindHoleDetour(bot, *state, *hole, position, waypoint);
            position = waypoint;
            return "blocked";
        }
    }

    found = true;
    return branch;
}
}

void ReleaseMelee(Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    if (state.meleeReleased || !state.introEndMs)
        return;

    uint32 const sinceIntro = getMSTimeDiff(state.introEndMs, now);
    Player* holder = BossHolder(boss);
    bool const held = holder && state.swapPair.count(holder->GetGUID());
    bool const onSpot =
        held && holder->GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT) <= ULDUAR_ALGALON_HOLDER_ON_SPOT_RADIUS;
    if (onSpot || (held && sinceIntro >= ULDUAR_ALGALON_MELEE_RELEASE_MS) ||
        sinceIntro >= ULDUAR_ALGALON_MELEE_RELEASE_ANYWAY_MS)
        state.meleeReleased = true;
}

void EnsureAlgalonSlotAssignments(Player* bot, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    for (auto it = state.slotAssignments.begin(); it != state.slotAssignments.end();)
    {
        Player* holder = FindGroupMember(group, it->first);
        if (!holder || holder->GetMapId() != ULDUAR_MAP_ID || !AlgalonTakesRingSlot(holder))
            it = state.slotAssignments.erase(it);
        else
            ++it;
    }

    std::array<bool, ULDUAR_ALGALON_TOTAL_SLOTS> used = {};
    for (auto const& assignment : state.slotAssignments)
        if (assignment.second < ULDUAR_ALGALON_TOTAL_SLOTS)
            used[assignment.second] = true;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != ULDUAR_MAP_ID || !AlgalonTakesRingSlot(member) ||
            state.slotAssignments.count(member->GetGUID()))
            continue;

        bool const wantsHealerSlot = PlayerbotAI::IsHeal(member);
        bool placed = false;
        for (uint8 pass = 0; pass < 2 && !placed; ++pass)
        {
            for (uint8 slotIndex = 0; slotIndex < ULDUAR_ALGALON_TOTAL_SLOTS; ++slotIndex)
            {
                bool const healerSlot = slotIndex < ULDUAR_ALGALON_HEALER_SLOTS;
                if (used[slotIndex] || (pass == 0 && healerSlot != wantsHealerSlot))
                    continue;

                state.slotAssignments[member->GetGUID()] = slotIndex;
                used[slotIndex] = true;
                placed = true;
                break;
            }
        }
    }
}

bool IsAlgalonRebirthFormDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_DRUID || !bot->HasAura(SPELL_ALGALON_MOONKIN_FORM) || bot->isMoving() ||
        !AlgalonEngaged(botAI))
        return false;

    AlgalonEncounterState const* state = FindState(bot);
    Unit* corpse = state ? RebirthCorpse(bot, *state) : nullptr;
    return corpse && bot->GetExactDist2d(corpse) <= sPlayerbotAIConfig.SpellDistance &&
           bot->IsWithinLOSInMap(corpse);
}

bool AlgalonHeadsForFarHole(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged || state->holes.empty() ||
        (!state->bigBangCasting && !BigBangDueWithin(*state, ULDUAR_ALGALON_FAR_HOLE_SECONDS, getMSTime())))
        return false;

    Position spot;
    char const* kind = RawSlot(bot, spot);
    return kind && std::strcmp(kind, "nearhole") == 0;
}

bool AlgalonTakesRingSlot(Player* bot)
{
    return bot && PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsMainTank(bot) &&
           !PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

bool AlgalonMeleeStaged(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return botAI && state && !state->meleeReleased && !PlayerbotAI::IsRanged(bot) && !IsAlgalonSwapTank(bot) &&
           AlgalonPresent(botAI);
}

bool TryGetAlgalonSlotPosition(uint8 slotIndex, Position& position)
{
    if (slotIndex >= ULDUAR_ALGALON_TOTAL_SLOTS)
        return false;

    position = ULDUAR_ALGALON_RING_SLOTS[slotIndex];
    return true;
}

bool TryGetAlgalonSlot(Player* bot, Position& position, bool* waypoint)
{
    if (!bot)
        return false;

    bool found = false;
    char const* branch = DeriveSlot(bot, position, found);

    if (waypoint)
        *waypoint = std::strcmp(branch, "blocked") == 0;

    return found;
}

bool GetAlgalonSlotAnchor(Player* bot, Position& slot) { return bot && RawSlot(bot, slot); }

bool GetAlgalonDodgeAnchor(Player* bot, Position& anchor)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (state && state->engaged && !IsAlgalonPhased(bot) && !AlgalonStaysOut(bot) &&
        SmashLandsInCast(*state, getMSTime()))
    {
        AlgalonScanUnit const* hole =
            state->bigBangCasting ? ShelterHole(bot, *state) : NearestShelter(*state, bot->GetPosition());
        if (hole)
        {
            anchor = hole->position;
            return true;
        }
    }

    return GetAlgalonSlotAnchor(bot, anchor);
}

bool IsAlgalonRaidPositionDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AlgalonPresent(botAI))
        return false;

    if (AlgalonShouldRunForShelter(bot))
        return false;

    if (AlgalonOffTankWorking(bot))
        return false;

    Unit* constellation = GetAlgalonHandlerConstellation(bot);
    return !constellation || constellation->GetVictim() != bot || AlgalonTakesBossNow(bot);
}
}
