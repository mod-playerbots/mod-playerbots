/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTanks.h"
#include "FreyaBurn.h"
#include "FreyaSpores.h"
#include "FreyaTargets.h"
#include "FreyaWays.h"
#include "Playerbots.h"
#include "UldScripts.h"
#include <algorithm>

using namespace EncounterHelpers;

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_TANK_TRIO_SWITCH_PCT = 5.0f;
constexpr float ULDUAR_FREYA_LASHER_TAUNT_RANGE = 30.0f;
constexpr float ULDUAR_FREYA_RIGHTEOUS_DEFENSE_RANGE = 40.0f;
constexpr float ULDUAR_FREYA_LASHER_SHOUT_RADIUS = 10.0f;

Unit* TrioToTank(Player* bot)
{
    FreyaWave const& wave = WaveOf(bot);
    std::vector<Unit*> trio = wave.Trio();
    std::erase_if(trio, [&wave](Unit* member) { return TrioSuppressed(wave, member); });
    Unit* healthiest = Lowest(
        trio, [](Unit*) { return true; }, [](Unit* member) { return -member->GetHealthPct(); });
    Unit* current = CurrentTargetOf(bot);
    return std::ranges::count(trio, current) &&
                   healthiest->GetHealthPct() - current->GetHealthPct() < ULDUAR_FREYA_TANK_TRIO_SWITCH_PCT
               ? current
               : healthiest;
}

Unit* UnitToTank(Player* bot)
{
    FreyaWave const& wave = WaveOf(bot);
    if (PlayerbotAI::IsMainTank(bot))
    {
        Unit* storm = wave.stormLasher;
        return storm && !TrioSuppressed(wave, storm) && bot->IsWithinMeleeRange(storm) ? storm
                                                                                       : Hostile(bot, NPC_FREYA);
    }

    for (Unit* add : {wave.snaplasher, wave.conservator, TrioToTank(bot),
                      LocalLasher(bot, CurrentTargetOf(bot), ULDUAR_FREYA_MELEE_LASHER_RANGE)})
        if (add)
            return add;

    return Hostile(bot, NPC_FREYA);
}

bool PickUpLashers(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    std::vector<Unit*> loose = Lashers(bot);
    std::erase_if(loose, [](Unit* lasher) { return !HeldBy(lasher) || PlayerbotAI::IsTank(HeldBy(lasher)); });
    if (loose.empty())
        return false;

    Unit* freya = Hostile(bot, NPC_FREYA);
    std::ranges::stable_sort(loose, std::ranges::greater(), [loose](Unit* lasher)
                             { return std::ranges::count(loose, HeldBy(lasher), &HeldBy); });
    auto const onMostHit = std::ranges::find_if(
        loose,
        [&](Unit* lasher)
        {
            Player* victim = HeldBy(lasher);
            return (!freya || freya->GetVictim() != victim) &&
                   bot->GetExactDist2d(victim) <= ULDUAR_FREYA_RIGHTEOUS_DEFENSE_RANGE &&
                   bot->IsWithinLOSInMap(victim);
        });
    if (onMostHit != loose.end() && botAI->CanCastSpell("righteous defense", HeldBy(*onMostHit)))
        return botAI->CastSpell("righteous defense", HeldBy(*onMostHit));

    auto const distance = [bot](Unit* lasher) { return bot->GetExactDist2d(lasher); };
    std::ranges::stable_sort(loose, {}, distance);
    if ((!freya || distance(freya) > ULDUAR_FREYA_LASHER_SHOUT_RADIUS + freya->GetCombatReach()) &&
        loose.size() >= 2 && distance(loose[1]) <= ULDUAR_FREYA_LASHER_SHOUT_RADIUS && CastAreaShout(botAI))
        return true;

    if (!ClassTauntReady(botAI))
        return false;

    auto const nearest = std::ranges::find_if(
        loose, [&](Unit* lasher)
        { return distance(lasher) <= ULDUAR_FREYA_LASHER_TAUNT_RANGE && bot->IsWithinLOSInMap(lasher); });
    return nearest != loose.end() && CastClassTaunt(botAI, *nearest);
}

class FreyaTankAction : public AttackAction
{
public:
    using AttackAction::AttackAction;

    bool Execute(Event /*event*/) override
    {
        Unit* target = HoldsAdds(bot) ? UnitToTank(bot) : nullptr;
        if (!target)
            return false;

        FreyaWave const& wave = WaveOf(bot);
        if (PlayerbotAI::IsMainTank(bot) && Taunts(wave.stormLasher))
            return true;

        if ((target == wave.snaplasher || target == wave.conservator) && Taunts(target))
            return true;

        if ((target->GetEntry() == NPC_DETONATING_LASHER || target->GetEntry() == NPC_FREYA) &&
            PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && PickUpLashers(bot))
            return true;

        if (CurrentTargetOf(bot) != target)
            return Attack(target);

        Position const spore = BurnSpore(bot);
        if (spore != Position())
            return HoldOnBurnSpore(target, spore);

        return target == wave.conservator && ParkConservator(target);
    }

private:
    bool Taunts(Unit* add) { return add && add->GetVictim() != bot && CastClassTaunt(botAI, add); }

    bool StandOn(Position const& spot)
    {
        return _standing.Give(bot,
                              [&]
                              {
                                  return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(),
                                                spot.GetPositionZ(), false, false, false, true,
                                                MovementPriority::MOVEMENT_FORCED, true, false);
                              });
    }

    bool HoldOnBurnSpore(Unit* freya, Position const& spore)
    {
        if (freya->GetVictim() != bot || CannotWalk(bot) || BossParked(bot, freya, spore))
            return false;

        FreyaScan& memory = MemoryOf(bot);
        if (memory.burnSpore != spore || (bot->GetExactDist2d(memory.burnStand) <= 1.0f && !freya->isMoving()))
        {
            memory.burnSpore = spore;
            memory.burnStand = BurnTankSpot(bot, freya, spore);
        }

        return BurnTankSpotOpen(bot, memory.burnStand) && StandOn(memory.burnStand);
    }

    bool ParkConservator(Unit* conservator)
    {
        Hazards const pools = WayPools(bot, ULDUAR_FREYA_SPORE_WAY_RANGE);
        ObjectGuid& parked = MemoryOf(bot).parkedSpore;
        Unit* spore = botAI->GetUnit(parked);
        if (!spore || !spore->IsAlive() || !Clear(*spore, pools))
        {
            spore = ConservatorSpore(bot, conservator, pools);
            parked = spore ? spore->GetGUID() : ObjectGuid::Empty;
        }

        if (!spore || conservator->GetExactDist2d(spore) <= ULDUAR_FREYA_SPORE_RADIUS - 1.0f)
            return false;

        std::optional<FreyaWay> const way = WayTo(bot, {spore->GetPosition()}, pools);
        return way && StandOn(way->leg);
    }

    StandingWalk _standing;
};
}

bool HoldsAdds(Player* bot)
{
    return ViewOf(bot).freya && (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0, true));
}

RowAction HoldAdds() { return MakeRow<FreyaTankAction>(); }

bool WaitsForBoss(Player* bot)
{
    Unit* conservator = ViewOf(bot).freya ? WaveOf(bot).conservator : nullptr;
    return FreyaOffAnchor(bot) ||
           (conservator && CurrentTargetOf(bot) == conservator && conservator->GetVictim() == bot &&
            PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && MemoryOf(bot).parkedSpore);
}

bool FreyaOffAnchor(Player* bot)
{
    Unit* freya = ViewOf(bot).freya;
    if (!freya || !PlayerbotAI::IsMainTank(bot) || freya->GetVictim() != bot || Burning(bot) ||
        freya->GetExactDist2d(ULDUAR_FREYA_TANK_ANCHOR) <= ULDUAR_FREYA_TANK_LEASH)
        return false;

    float const range = bot->GetExactDist2d(ULDUAR_FREYA_TANK_ANCHOR) + ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;
    return Clear(ULDUAR_FREYA_TANK_ANCHOR, Bombs(bot, range)) &&
           !WalkCrosses(*bot, ULDUAR_FREYA_TANK_ANCHOR, Bombs(bot, range, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS));
}

bool BringFreyaBack(RaidWalkAction& walk, Player* bot)
{
    if (!FreyaOffAnchor(bot))
        return false;

    FreyaHop& hop = MemoryOf(bot).home;
    if (CannotWalk(bot))
        return Drop(hop);

    return Hopping(bot, hop) || HopTo(walk, bot, hop, ULDUAR_FREYA_TANK_ANCHOR, MovementPriority::MOVEMENT_COMBAT);
}

bool Redirects(Player* bot)
{
    return (bot->getClass() == CLASS_HUNTER || bot->getClass() == CLASS_ROGUE) && ViewOf(bot).freya;
}

bool RedirectThreat(Player* bot)
{
    FreyaWave const& wave = WaveOf(bot);
    Unit* add = wave.snaplasher || TakesFreyaInBurn(bot) ? wave.snaplasher : wave.conservator;
    Unit* freya = Hostile(bot, NPC_FREYA);
    Player* tank = add ? GetGroupAssistTank(bot, 0) : nullptr;
    Unit* dump = tank ? add : freya;
    if (!tank && freya)
    {
        Player* holder = HeldBy(freya);
        if (holder && holder->IsAlive() && holder != bot && PlayerbotAI::IsTank(holder) &&
            std::ranges::count(Raiders(bot), holder))
            tank = holder;
    }

    if (!tank)
        tank = GetGroupMainTank(bot);

    if (!tank || tank == bot)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    bool const rogue = bot->getClass() == CLASS_ROGUE;
    std::string const redirect = rogue ? "tricks of the trade" : "misdirection";
    if (botAI->CanCastSpell(redirect, tank))
        return botAI->CastSpell(redirect, tank);

    return !rogue && dump && bot->HasAura(SPELL_MISDIRECTION) && !TrioSuppressed(wave, dump) &&
           botAI->CanCastSpell("steady shot", dump) && botAI->CastSpell("steady shot", dump);
}
}
