/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimArena.h"
#include "Map.h"
#include "MotionMaster.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "RaidCombatHelpers.h"
#include "RaidDifficulty.h"
#include "ThorimBlizzard.h"
#include "ThorimLightning.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace UldThorim
{
namespace
{
Position const& ARENA = ULDUAR_THORIM_NEAR_ARENA_CENTER;

bool SettleArenaPoint(Player* bot, Position& spot)
{
    float x = spot.GetPositionX();
    float y = spot.GetPositionY();
    float z = bot->GetMapWaterOrGroundLevel(x, y, ARENA.GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = ARENA.GetPositionZ();

    bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                   bot->GetPositionZ(), x, y, z, false);

    spot = Position(x, y, z);
    return spot.GetExactDist2d(ARENA) <= ULDUAR_THORIM_ARENA_LEASH_RADIUS;
}

std::vector<Player*> const& ArenaRing(Player* bot)
{
    ThorimEncounterState& state = WriteThorimState(bot);
    std::vector<Player*>& ring = state.arenaRing;
    if (state.arenaRingTick == WorldTick())
        return ring;

    state.arenaRingTick = WorldTick();
    ring.clear();
    for (Player* member : SlotHolders(bot))
        if (state.squads.count(member->GetGUID()) && SquadOf(state, member) == ThorimSquad::Arena && AiOf(member) &&
            PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsTank(member))
            ring.push_back(member);

    std::sort(ring.begin(), ring.end(),
              [](Player* left, Player* right)
              {
                  bool const leftDps = PlayerbotAI::IsRangedDps(left);
                  return leftDps != PlayerbotAI::IsRangedDps(right) ? leftDps : left->GetGUID() < right->GetGUID();
              });

    return ring;
}

Spot ArenaRingSlot(Player* bot)
{
    std::vector<Player*> const& ring = ArenaRing(bot);
    size_t const total = ring.size();
    size_t const slot = std::find(ring.begin(), ring.end(), bot) - ring.begin();
    if (slot == total)
        return std::nullopt;

    size_t const inner = std::min<size_t>(ULDUAR_THORIM_ARENA_RING_INNER_SLOTS, total);
    bool const outside = slot >= inner;
    float const place = static_cast<float>(outside ? slot - inner : slot);
    float const places = static_cast<float>(outside ? total - inner : inner);
    float const angle =
        BearingTo(ULDUAR_THORIM_NEAR_ENTRANCE_POSITION, ARENA) + 2.0f * static_cast<float>(M_PI) * place / places;

    Position spot = SpotAt(ARENA, Position::NormalizeOrientation(angle),
                           outside ? ULDUAR_THORIM_ARENA_RING_OUTER : ULDUAR_THORIM_ARENA_RING_INNER);
    return SettleArenaPoint(bot, spot) ? spot : ARENA;
}

Spot OutOfOrbField(Player* bot, Position const& from)
{
    Unit* orb = ThorimChargedOrb(bot);
    float const gap = orb ? from.GetExactDist2d(orb) : 0.0f;
    if (!orb || gap > ULDUAR_THORIM_CHARGED_ORB_DANGER)
        return std::nullopt;

    Position spot =
        SpotAt(*orb, BearingTo(*orb, gap > 1.0f ? from : ARENA), ULDUAR_THORIM_CHARGED_ORB_DANGER);
    return SettleArenaPoint(bot, spot) && spot.GetExactDist2d(orb) >= ULDUAR_THORIM_CHARGED_ORB_RADIUS ? spot : ARENA;
}

constexpr float ORB_FIELD_EDGE = ULDUAR_THORIM_CHARGED_ORB_DANGER - 0.1f;

struct OrbFight
{
    Unit* orb = nullptr;
    Unit* target = nullptr;
};

OrbFight OrbFightOf(Player* bot)
{
    ThorimPart const& part = PartOf(bot);
    if (!IsRaid25Man(bot) || part.tank || part.OnRangedSpot() || !ThorimSplitActive(bot) ||
        GetThorimSquad(bot) != ThorimSquad::Arena)
        return {};

    Unit* orb = ThorimChargedOrb(bot);
    Unit* target = orb ? CurrentTargetOf(bot) : nullptr;
    return target && target->IsAlive() && ThorimInArenaBox(target) ? OrbFight{orb, target} : OrbFight();
}

bool WalkCutsOrbField(Unit* orb, Position const& from, Position const& to)
{
    return ThorimSegmentDistance2d(*orb, from, to) < ORB_FIELD_EDGE;
}

float MeleeWalkEnd(Player* bot, Unit* target)
{
    return bot->GetCombatReach() + target->GetCombatReach() + sPlayerbotAIConfig.MeleeDistance;
}

bool HasArenaAnchor(Player* bot)
{
    if (GetThorimSquad(bot) != ThorimSquad::Arena || !ThorimSplitActive(bot))
        return false;

    ThorimPart const& part = PartOf(bot);
    if (part.tank || !part.ranged)
        return part.tank || AiOf(bot)->GetState() != BOT_STATE_COMBAT;

    return bot->GetGroup() && ThorimStateOf(bot)->squads.count(bot->GetGUID());
}

Spot ArenaAnchor(Player* bot)
{
    if (!HasArenaAnchor(bot))
        return std::nullopt;

    Spot const anchor = PartOf(bot).tank || !PartOf(bot).ranged ? Spot(ARENA) : ArenaRingSlot(bot);
    Spot const moved = anchor ? OutOfOrbField(bot, *anchor) : std::nullopt;
    return moved ? moved : anchor;
}

bool AnchorNeedsMove(Player* bot, Position const& spot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    float const distance = bot->GetExactDist2d(spot);
    bool const leashed = spot.GetExactDist2d(ARENA) <= ULDUAR_THORIM_ARENA_LEASH_RADIUS;
    bool const arrived = state && state->arenaAnchorArrived.count(bot->GetGUID());
    float const tolerance = arrived ? ULDUAR_THORIM_RING_REPOSITION_TOLERANCE : ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;
    if (leashed && distance <= tolerance)
    {
        if (!arrived)
            WriteThorimState(bot).arenaAnchorArrived.insert(bot->GetGUID());

        return false;
    }

    if (arrived)
        WriteThorimState(bot).arenaAnchorArrived.erase(bot->GetGUID());

    return true;
}
}

bool ThorimArenaLeashBreached(Player* bot)
{
    if (!ThorimSplitActive(bot) || GetThorimSquad(bot) != ThorimSquad::Arena)
        return false;

    bool const melee = !PartOf(bot).tank && !PartOf(bot).ranged;
    return bot->GetExactDist2d(ARENA) > (melee ? ULDUAR_THORIM_ARENA_MELEE_LEASH : ULDUAR_THORIM_ARENA_LEASH_RADIUS) ||
           !ThorimInArenaBox(bot);
}

bool ThorimArenaAnchorSettled(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->arenaAnchorArrived.count(bot->GetGUID()) && HasArenaAnchor(bot);
}

Spot ThorimArenaWalk(Player* bot)
{
    Spot const anchor = ArenaAnchor(bot);
    return anchor && !ThorimChargedOrbEscape(bot) && !IsThorimSifBlizzardDue(bot) && AnchorNeedsMove(bot, *anchor)
               ? anchor
               : std::nullopt;
}

Spot ThorimChargedOrbEscape(Player* bot)
{
    if (GetThorimSquad(bot) != ThorimSquad::Arena || !ThorimAloft(GetThorim(bot)))
        return std::nullopt;

    return OutOfOrbField(bot, *bot);
}

bool ThorimOrbReachHeld(Player* bot)
{
    OrbFight const fight = OrbFightOf(bot);
    if (!fight.target)
        return false;

    float const walk = bot->GetExactDist2d(fight.target) - MeleeWalkEnd(bot, fight.target);
    return walk > 0.0f && WalkCutsOrbField(fight.orb, *bot, SpotAt(*bot, BearingTo(*bot, *fight.target), walk));
}

bool ThorimOrbBehindHeld(Player* bot)
{
    OrbFight const fight = OrbFightOf(bot);
    if (!fight.target)
        return false;

    float const facing = fight.target->GetOrientation();
    float const side = Position::NormalizeOrientation(BearingTo(*fight.target, *bot) - facing) >
                               static_cast<float>(M_PI)
                           ? -1.0f
                           : 1.0f;
    return WalkCutsOrbField(fight.orb, *bot,
                            SpotAt(*fight.target, facing + side * ULDUAR_THORIM_SET_BEHIND_ANGLE,
                                   GetSetBehindRadius(bot, fight.target)));
}

Spot ThorimOrbEdgeWalk(Player* bot)
{
    OrbFight const fight = OrbFightOf(bot);
    if (!fight.target || bot->GetExactDist2d(fight.orb) < ORB_FIELD_EDGE || bot->IsWithinMeleeRange(fight.target) ||
        !ThorimOrbReachHeld(bot))
        return std::nullopt;

    float const goal = BearingTo(*fight.orb, *fight.target);
    float const deep = fight.orb->GetExactDist2d(fight.target) - MeleeWalkEnd(bot, fight.target);
    Position spot = SpotAt(*fight.orb, goal, std::max(ULDUAR_THORIM_ORB_EDGE, deep));
    if (WalkCutsOrbField(fight.orb, *bot, spot))
    {
        float const from = BearingTo(*fight.orb, *bot);
        float const half = std::remainder(goal - from, 2.0f * static_cast<float>(M_PI)) / 2.0f;
        spot = SpotAt(*fight.orb, from + half, ULDUAR_THORIM_ORB_EDGE / std::cos(half));
    }

    return bot->GetExactDist2d(spot) > ULDUAR_THORIM_ORB_EDGE_ARRIVE &&
                   spot.GetExactDist2d(ARENA) <= ULDUAR_THORIM_ARENA_MELEE_LEASH
               ? Spot(spot)
               : std::nullopt;
}

bool ThorimFleeClimbsRim(Player* bot)
{
    Unit* target = ThorimSplitActive(bot) && !PastThorimPortcullis(bot) ? CurrentTargetOf(bot) : nullptr;
    return target && SpotAt(*bot, target->GetAngle(bot), sPlayerbotAIConfig.FleeDistance).GetExactDist2d(ARENA) >
                         ULDUAR_THORIM_ARENA_FLOOR_RADIUS;
}

Spot ThorimRimDrop(Player* bot)
{
    if (!bot->IsAlive() || !OnThorimArenaRim(bot) || (!ThorimSplitActive(bot) && !ThorimPhase2Active(bot)) ||
        bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != NULL_MOTION_TYPE ||
        ThorimPackSeekTarget(bot))
        return std::nullopt;

    Position const edge = SpotAt(ARENA, BearingTo(ARENA, *bot), ULDUAR_THORIM_ARENA_LEASH_RADIUS);
    Spot const floor = ThorimArenaFloorPoint(bot, edge.GetPositionX(), edge.GetPositionY());
    return floor ? floor : ARENA;
}

bool ThorimFellThroughFloor(Player* bot)
{
    return bot->GetDistance(ARENA) <= ULDUAR_THORIM_FLOOR_RANGE &&
           bot->GetPositionZ() < ULDUAR_THORIM_AXIS_Z_PATHING_ISSUE_DETECT;
}

bool WalkToArenaAnchor(RaidWalkAction& self, Player* bot)
{
    Spot const anchor = ThorimArenaWalk(bot);
    if (!anchor)
        return false;

    StripThorimFollow(bot);
    uint32& leashWalkMs = Mine(bot).leashWalkMs;
    if (leashWalkMs && leashWalkMs == self.Booked().msTime)
        self.Booked().clear();

    leashWalkMs = 0;
    return GoTo(self, *anchor);
}

bool ReturnToArena(RaidWalkAction& self, Player* bot)
{
    if (!ThorimArenaLeashBreached(bot))
        return false;

    StripThorimFollow(bot);
    bool const walks = GoTo(self, ArenaAnchor(bot).value_or(ARENA));
    if (walks && IsRaid25Man(bot))
        Mine(bot).leashWalkMs = self.Booked().msTime;

    return walks;
}

bool LeaveOrbField(RaidWalkAction& self, Player* bot)
{
    Spot const escape = ThorimChargedOrbEscape(bot);
    if (!escape)
        return false;

    ThorimEncounterState& state = WriteThorimState(bot);
    Position const* noted = Known(state.orbEscapes, bot->GetGUID());
    if (!noted || noted->GetExactDist2d(*escape) > 1.0f)
        state.orbEscapes[bot->GetGUID()] = *escape;

    return GoTo(self, *escape);
}

bool WalkToOrbEdge(RaidWalkAction& self, Player* bot)
{
    Spot edge = ThorimOrbEdgeWalk(bot);
    return edge && SettleArenaPoint(bot, *edge) && GoTo(self, *edge);
}

bool DropFromRim(RaidWalkAction& self, Player* bot)
{
    Spot const floor = ThorimRimDrop(bot);
    return floor && self.JumpTo(bot->GetMapId(), floor->GetPositionX(), floor->GetPositionY(), floor->GetPositionZ(),
                                MovementPriority::MOVEMENT_COMBAT);
}

bool ReturnToLeader(Player* bot)
{
    Player* leader = ThorimFellThroughFloor(bot) ? GetRaidLeaderOnInstance(AiOf(bot)) : nullptr;
    if (!leader || leader == bot)
        return false;

    bot->NearTeleportTo(leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(),
                        leader->GetOrientation());
    return true;
}
}
