/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaLashers.h"
#include "Creature.h"
#include "FreyaArmy.h"
#include "FreyaHealing.h"
#include "FreyaWays.h"
#include "PetDefines.h"
#include "Playerbots.h"
#include <algorithm>
#include <cmath>

namespace UldFreya
{
namespace
{
constexpr float SEARCH = ULDUAR_FREYA_HAZARD_SEARCH_RADIUS;
constexpr float STANDOFF = ULDUAR_FREYA_LASHER_CAMP_STANDOFF;
constexpr float BLAST_EDGE = ULDUAR_FREYA_DETONATE_RADIUS + 1.0f;

constexpr float ULDUAR_FREYA_LASHER_PACK_RADIUS = 8.0f;
constexpr uint32 ULDUAR_FREYA_LASHER_PACK_MIN_COUNT = 3;
constexpr float ULDUAR_FREYA_LASHER_FINISH_PCT = 20.0f;
constexpr float ULDUAR_FREYA_LASHER_KEEP_HEALTH_RATIO = 1.25f;
constexpr uint32 ULDUAR_FREYA_LASHER_KEEP_NEIGHBOURS = 1;
constexpr float ULDUAR_FREYA_RANGED_CAMP_TOLERANCE = 10.0f;
constexpr float ULDUAR_FREYA_HEALER_CAMP_TOLERANCE = 15.0f;
constexpr float ULDUAR_FREYA_RANGED_CAMP_SPACING = 6.0f;
constexpr float ULDUAR_FREYA_RANGED_CAMP_DRIFT = 3.0f;
constexpr int ULDUAR_FREYA_RANGED_CAMP_STANDS = 8;
constexpr float ULDUAR_FREYA_HELD_PACK_REACH_MARGIN = 3.0f;
constexpr float ULDUAR_FREYA_GIFT_WALK_MARGIN = 1.0f;
constexpr float ULDUAR_FREYA_FROST_NOVA_RADIUS = 10.0f;
constexpr uint32 ULDUAR_FREYA_FROST_NOVA_MIN_LASHERS = 2;
constexpr float ULDUAR_FREYA_FROST_TRAP_ARM_RANGE = 20.0f;

uint32 LashersNear(Player* bot, Position const& centre, float radius)
{
    return std::ranges::count_if(Lashers(bot),
                                 [&](Unit* lasher) { return centre.GetExactDist2d(lasher) <= radius; });
}

Unit* PackFocus(Player* bot)
{
    return Once(ViewOf(bot).packFocus,
                [bot]
                {
                    Unit* focus = nullptr;
                    std::pair<int32, uint64> best;
                    for (Unit* lasher : Lashers(bot))
                    {
                        std::pair const rank(-int32(LashersNear(bot, *lasher, ULDUAR_FREYA_LASHER_PACK_RADIUS)),
                                             lasher->GetGUID().GetRawValue());
                        if (focus && rank >= best)
                            continue;

                        focus = lasher;
                        best = rank;
                    }
                    return focus;
                });
}

bool PackFinishing(Player* bot, Unit* focus)
{
    std::vector<Unit*> pack = Lashers(bot);
    std::erase_if(pack, [focus](Unit* lasher)
                  { return focus->GetExactDist2d(lasher) > ULDUAR_FREYA_LASHER_PACK_RADIUS; });
    return pack.size() >= ULDUAR_FREYA_LASHER_PACK_MIN_COUNT &&
           std::ranges::none_of(
               pack, [](Unit* lasher) { return lasher->GetHealthPct() > ULDUAR_FREYA_LASHER_FINISH_PCT; });
}

bool HeldByGhoul(Player* bot, Unit* lasher)
{
    if (!lasher)
        return false;

    if (lasher->GetVictim() && lasher->GetVictim()->GetEntry() == NPC_ARMY_OF_THE_DEAD)
        return true;

    return std::ranges::any_of(Raiders(bot),
                               [lasher](Player* member)
                               {
                                   return member->GetMapId() == lasher->GetMapId() &&
                                          std::ranges::any_of(GhoulsOf(member), [lasher](Unit* ghoul)
                                                              { return ghoul->GetVictim() == lasher; });
                               });
}

bool StepOutOfBlasts(RaidWalkAction& walk, Player* bot, FreyaHop& hop, bool spareChaser, float clearance)
{
    Hazards const edge = LowLashers(bot, SEARCH, BLAST_EDGE, spareChaser);
    if (CannotWalk(bot) || edge.empty())
        return Drop(hop);

    if (Hopping(bot, hop) && Booked(walk, hop) && Clear(hop.spot, edge))
        return true;

    Hazards const wide = LowLashers(bot, SEARCH, clearance, spareChaser);
    Hazards const pools = Pools(bot, SEARCH);
    bool const steps = clearance > BLAST_EDGE;
    FreyaSweep sweep(bot);
    if (!pools.empty())
        sweep.Or(Join(pools, wide));

    if (!pools.empty() && steps)
        sweep.Or(Join(pools, edge));

    sweep.Or(wide);
    if (steps)
        sweep.Or(edge);

    return HopTo(walk, bot, hop, sweep.spot);
}

Hazards SubmergedLashers(Player* bot, float range)
{
    Hazards submerged;
    for (Unit* lasher : Lashers(bot))
        if (Submerged(lasher) && bot->GetExactDist2d(lasher) <= range)
            submerged.emplace_back(lasher->GetPosition(), STANDOFF);

    return submerged;
}
}

bool Submerged(Unit* lasher) { return lasher->ToCreature() && lasher->ToCreature()->HasReactState(REACT_PASSIVE); }

Unit* WeakestLasher(Player* bot, std::vector<Unit*> const& lashers)
{
    Unit* weakest = Lowest(
        lashers, [](Unit*) { return true; },
        [](Unit* lasher) { return std::pair(lasher->GetHealth(), lasher->GetGUID().GetRawValue()); });
    Unit* current = CurrentTargetOf(bot);
    bool const keeps = std::ranges::count(lashers, current) &&
                       current->GetHealth() <= weakest->GetHealth() * ULDUAR_FREYA_LASHER_KEEP_HEALTH_RATIO;
    return keeps ? current : weakest;
}

Unit* RangedLasherAim(Player* bot)
{
    Unit* focus = PackFocus(bot);
    if (focus && PackFinishing(bot, focus))
        return WeakestLasher(bot, Lashers(bot));

    Unit* current = CurrentTargetOf(bot);
    bool const keeps = std::ranges::count(Lashers(bot), current) &&
                       LashersNear(bot, *current, ULDUAR_FREYA_LASHER_PACK_RADIUS) +
                               ULDUAR_FREYA_LASHER_KEEP_NEIGHBOURS >=
                           LashersNear(bot, *focus, ULDUAR_FREYA_LASHER_PACK_RADIUS);
    return keeps ? current : focus;
}

bool FinishingPackNear(Player* bot)
{
    Unit* focus = PackFocus(bot);
    return focus && bot->GetExactDist2d(focus) <= ULDUAR_FREYA_LASHER_PACK_CLEAR && PackFinishing(bot, focus);
}

bool LasherAboutToBlow(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    return view.freya && !view.tank && view.melee &&
           !LowLashers(bot, ULDUAR_FREYA_DETONATE_RADIUS, BLAST_EDGE, true).empty();
}

bool LeaveLasherBlast(RaidWalkAction& walk, Player* bot)
{
    return LasherAboutToBlow(bot) &&
           StepOutOfBlasts(walk, bot, MemoryOf(bot).blast, true, ULDUAR_FREYA_LASHER_PACK_CLEAR);
}

bool OffRangedCamp(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    if (!view.freya || view.tank || !(view.rangedDps || view.heal) || Lashers(bot).empty())
        return false;

    Hazards const blasts = LowLashers(bot, SEARCH, BLAST_EDGE);
    if (!blasts.empty())
        return !LowLashers(bot, ULDUAR_FREYA_DETONATE_RADIUS, BLAST_EDGE).empty();

    if (TankToHeal(bot) ||
        (view.rangedDps && (HeldByGhoul(bot, RangedLasherAim(bot)) || TargetedGift(bot))))
        return false;

    Player* camp = CampAnchor(bot);
    return camp && bot->GetExactDist2d(camp) > (view.heal ? ULDUAR_FREYA_HEALER_CAMP_TOLERANCE
                                                          : ULDUAR_FREYA_RANGED_CAMP_TOLERANCE);
}

bool GatherAtCamp(RaidWalkAction& walk, Player* bot)
{
    if (!OffRangedCamp(bot))
        return false;

    if (!LowLashers(bot, SEARCH, BLAST_EDGE).empty())
        return StepOutOfBlasts(walk, bot, MemoryOf(bot).campBlast, false, STANDOFF);

    Player* camp = CampAnchor(bot);
    float const range = bot->GetExactDist2d(camp) + ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;
    return WalkRound(
        walk, bot, MemoryOf(bot).camp, WayPools(bot, range),
        [camp](Position const& end)
        {
            return std::abs(camp->GetExactDist2d(end) - ULDUAR_FREYA_RANGED_CAMP_SPACING) <=
                   ULDUAR_FREYA_RANGED_CAMP_DRIFT;
        },
        [&]
        {
            return std::vector<Stands>{
                RingRound(*camp, *bot, ULDUAR_FREYA_RANGED_CAMP_SPACING, ULDUAR_FREYA_RANGED_CAMP_STANDS)};
        });
}

Unit* HeldPackOutOfReach(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    if (view.tank || !view.rangedDps || !view.freya || CurrentTargetOf(bot) != view.freya || Lashers(bot).empty() ||
        LashersNear(bot, *bot, sPlayerbotAIConfig.SpellDistance))
        return nullptr;

    Unit* aim = RangedLasherAim(bot);
    return HeldByGhoul(bot, aim) ? aim : nullptr;
}

bool WalkToHeldPack(RaidWalkAction& walk, Player* bot)
{
    Unit* focus = HeldPackOutOfReach(bot);
    if (!focus)
        return false;

    FreyaHop& hop = MemoryOf(bot).heldPack;
    if (CannotWalk(bot) || bot->IsMovementPreventedByCasting())
        return Drop(hop);

    Hazards hazards = Pools(bot, SEARCH);
    for (Unit* lasher : Lashers(bot))
        hazards.emplace_back(lasher->GetPosition(), STANDOFF);

    float const reach = sPlayerbotAIConfig.SpellDistance - ULDUAR_FREYA_HELD_PACK_REACH_MARGIN;
    auto const inReach = [&](float x, float y) { return focus->GetExactDist2d(x, y) <= reach; };
    bool const usable =
        inReach(hop.spot.GetPositionX(), hop.spot.GetPositionY()) && Clear(hop.spot, hazards);
    return WalkOn(walk, bot, hop, usable,
                  [&]
                  {
                      FreyaSweep sweep(bot);
                      sweep.Or(hazards, focus, inReach);
                      return sweep.spot;
                  });
}

Unit* GiftPastLashers(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    Unit* gift = !view.tank && view.rangedDps && view.freya ? TargetedGift(bot) : nullptr;
    if (!gift || bot->IsWithinCombatRange(gift, sPlayerbotAIConfig.SpellDistance) ||
        !LowLashers(bot, ULDUAR_FREYA_DETONATE_RADIUS, BLAST_EDGE).empty())
        return nullptr;

    float const corridor = bot->GetExactDist2d(gift) + STANDOFF;
    return LowLashers(bot, corridor, BLAST_EDGE).empty() && SubmergedLashers(bot, corridor).empty() ? nullptr : gift;
}

bool WalkToGift(RaidWalkAction& walk, Player* bot)
{
    Unit* gift = GiftPastLashers(bot);
    if (!gift)
        return false;

    FreyaHop& hop = MemoryOf(bot).gift;
    if (CannotWalk(bot) || bot->IsMovementPreventedByCasting())
        return Drop(hop);

    float const giftDistance = bot->GetExactDist2d(gift);
    float const corridor = giftDistance + STANDOFF;
    Hazards const blasts = Join(LowLashers(bot, corridor, BLAST_EDGE), SubmergedLashers(bot, corridor));
    Hazards const hazards = Join(Pools(bot, corridor), blasts);
    float const reach = sPlayerbotAIConfig.SpellDistance - ULDUAR_FREYA_GIFT_WALK_MARGIN;
    auto const inReachWalkClear = [&](float x, float y)
    { return gift->GetExactDist2d(x, y) <= reach && WalkKeepsOff(*bot, Position(x, y), blasts); };
    bool const usable = Latched(hop) && Booked(walk, hop) && Clear(hop.spot, hazards) &&
                        inReachWalkClear(hop.spot.GetPositionX(), hop.spot.GetPositionY());
    return WalkOn(walk, bot, hop, usable,
                  [&]
                  {
                      FreyaSweep sweep(bot, giftDistance);
                      sweep.Or(hazards, gift, inReachWalkClear);
                      return sweep.spot;
                  });
}

Unit* LashersToNova(Player* bot)
{
    bool const due = bot->getClass() == CLASS_MAGE && ViewOf(bot).freya &&
                     LashersNear(bot, *bot, ULDUAR_FREYA_FROST_NOVA_RADIUS) >= ULDUAR_FREYA_FROST_NOVA_MIN_LASHERS;
    return due && AiOf(bot)->CanCastSpell("frost nova", bot) ? bot : nullptr;
}

Unit* LashersToTrap(Player* bot)
{
    bool const due = bot->getClass() == CLASS_HUNTER && ViewOf(bot).freya &&
                     LashersNear(bot, *bot, ULDUAR_FREYA_FROST_TRAP_ARM_RANGE);
    return due && AiOf(bot)->CanCastSpell("frost trap", bot) ? bot : nullptr;
}
}
