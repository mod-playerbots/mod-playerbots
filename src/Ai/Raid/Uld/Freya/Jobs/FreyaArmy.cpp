/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaArmy.h"
#include "FreyaHazards.h"
#include "FreyaLashers.h"
#include "FreyaTremor.h"
#include "PetDefines.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_ARMY_CAMP_REACH = 8.0f;
constexpr float ULDUAR_FREYA_ARMY_CAMP_STOP = 5.0f;
constexpr uint32 ULDUAR_FREYA_ARMY_WALK_LATCH_MS = 5000;
constexpr int CAMP_TURNS = 8;

bool ArmyReady(Player* player)
{
    return player->HasSpell(SPELL_ARMY_OF_THE_DEAD) && !player->GetSpellHistory()->HasCooldown(SPELL_ARMY_OF_THE_DEAD);
}

bool GoesBefore(Player* bot, Player* member)
{
    if (member->getClass() != CLASS_DEATH_KNIGHT)
        return false;

    if (!GhoulsOf(member).empty())
        return true;

    return member != bot && (ChannelsArmy(member) || (AiOf(member) && member->IsInCombat() &&
                                                      member->GetGUID() < bot->GetGUID() && ArmyReady(member)));
}

bool HasUncoveredLasher(Player* bot, bool submergedOnly)
{
    FreyaArmyState const* army = ArmyStateOf(bot);
    return std::ranges::any_of(Lashers(bot),
                               [submergedOnly, mark = army ? army->ghoulMark : 0](Unit* lasher)
                               {
                                   return lasher->GetGUID().GetCounter() > mark &&
                                          (!submergedOnly || Submerged(lasher));
                               });
}

bool ArmyPending(Player* bot)
{
    return Once(ViewOf(bot).armyPending,
                [bot]
                {
                    return bot->getClass() == CLASS_DEATH_KNIGHT && ViewOf(bot).freya && !Lashers(bot).empty() &&
                           std::ranges::none_of(LivingRaiders(bot),
                                                [bot](Player* member) { return GoesBefore(bot, member); }) &&
                           HasUncoveredLasher(bot, false);
                });
}

bool CanCastArmy(Player* bot) { return !TremorOf(bot) && AiOf(bot)->CanCastSpell("army of the dead", bot); }

Position CampStop(Player* bot, Player* camp)
{
    Hazards const pools =
        Pools(bot, bot->GetExactDist2d(camp) + ULDUAR_FREYA_ARMY_CAMP_STOP + ULDUAR_FREYA_SUN_BEAM_CLEARANCE);
    auto const stopAt = [camp, bearing = camp->GetAngle(bot)](int turn)
    {
        Point const stop = Ahead(At(camp), bearing + turn * RAID_PI / CAMP_TURNS, ULDUAR_FREYA_ARMY_CAMP_STOP);
        return Position(stop.x, stop.y, camp->GetPositionZ());
    };
    for (int step = 0; step <= CAMP_TURNS; ++step)
        for (int const turn : {step, -step})
            if (Position const stop = stopAt(turn); Clear(stop, pools))
                return stop;

    return stopAt(0);
}
}

std::vector<Unit*> GhoulsOf(Player* owner)
{
    std::vector<Unit*> ghouls;
    std::ranges::copy_if(
        owner->m_Controlled, std::back_inserter(ghouls),
        [](Unit* minion) { return minion && minion->IsAlive() && minion->GetEntry() == NPC_ARMY_OF_THE_DEAD; });
    return ghouls;
}

void UpdateGhoulMark(FreyaArmyState& army, Player* bot)
{
    for (Player* member : LivingRaiders(bot))
        if (member->getClass() == CLASS_DEATH_KNIGHT)
            for (Unit* ghoul : GhoulsOf(member))
                army.ghoulMark = std::max<uint32>(army.ghoulMark, ghoul->GetGUID().GetCounter());

    army.scanMs = getMSTime();
}

bool ReservesArmyRunes(Player* bot) { return ArmyReady(bot) && ArmyPending(bot); }

bool OffArmyCamp(Player* bot)
{
    if (!ArmyPending(bot) || ViewOf(bot).tank || CannotWalk(bot) || !ArmyReady(bot) || !HasUncoveredLasher(bot, true))
        return false;

    Player* camp = CampAnchor(bot);
    return camp && bot->GetExactDist2d(camp) > ULDUAR_FREYA_ARMY_CAMP_REACH;
}

bool WalkToArmyCamp(RaidWalkAction& walk, Player* bot)
{
    if (!OffArmyCamp(bot))
        return false;

    Player* camp = CampAnchor(bot);
    FreyaHop& hop = MemoryOf(bot).army;
    if (Latched(hop, ULDUAR_FREYA_ARMY_WALK_LATCH_MS) &&
        camp->GetExactDist2d(hop.spot) < ULDUAR_FREYA_ARMY_CAMP_REACH && Booked(walk, hop) &&
        bot->GetExactDist2d(hop.spot) > CONTACT_DISTANCE)
        return true;

    Drop(hop);
    Position const stop = CampStop(bot, camp);
    MoveOutcome const outcome = walk.TryMoveTo(bot->GetMapId(), stop.GetPositionX(), stop.GetPositionY(),
                                               stop.GetPositionZ(), false, false, true, false,
                                               MovementPriority::MOVEMENT_COMBAT);
    if (outcome == MoveOutcome::Issued)
    {
        hop.spot = stop;
        hop.sinceMs = getMSTime();
        return true;
    }

    return outcome == MoveOutcome::NoPath && CanCastArmy(bot) && AiOf(bot)->CastSpell("army of the dead", bot);
}

Unit* ArmyToCast(Player* bot) { return ArmyPending(bot) && !OffArmyCamp(bot) && CanCastArmy(bot) ? bot : nullptr; }
}
