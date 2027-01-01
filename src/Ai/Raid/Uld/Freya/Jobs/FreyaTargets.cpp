/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTargets.h"
#include "FreyaBurn.h"
#include "FreyaHazards.h"
#include "FreyaKite.h"
#include "FreyaLashers.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_TRIO_HARD_FLOOR_PCT = 10.0f;
constexpr uint32 ULDUAR_FREYA_GIFT_SHARE = 5;
constexpr uint32 ULDUAR_FREYA_GIFT_SHARE_MS = 5000;
constexpr float ULDUAR_FREYA_SNAPLASHER_THREAT_SHED_PCT = 80.0f;
constexpr float ULDUAR_FREYA_SNAPLASHER_THREAT_RETURN_PCT = 60.0f;
constexpr uint32 ULDUAR_FREYA_SNAPLASHER_TANK_LEAD_MS = 5000;
constexpr float LASHER_SWITCH_MARGIN = 10.0f;

struct TrioSeats
{
    Unit* add;
    int32 wanted = 0;
    int32 taken = 0;

    float HealthForOneMore() const { return float(add->GetHealth()) / float(wanted + 1); }
};

Unit* TrioAssignment(Player* bot)
{
    FreyaWave const& wave = WaveOf(bot);
    std::vector<Unit*> candidates = wave.Trio();
    std::erase_if(candidates, [&wave](Unit* member) { return TrioSuppressed(wave, member); });
    if (candidates.empty())
        candidates = wave.Trio();

    if (candidates.empty())
        return nullptr;

    std::vector<TrioSeats> seats;
    for (Unit* member : candidates)
        seats.push_back({member});

    int32 takersAfterBot = 0;
    bool past = false;
    for (Player* member : LivingRaiders(bot))
    {
        if (!PlayerbotAI::IsDps(member))
            continue;

        ++std::ranges::max_element(seats, {}, &TrioSeats::HealthForOneMore)->wanted;
        past |= member == bot;
        auto const taken = std::ranges::find(seats, member->GetTarget(), [](TrioSeats const& seat)
                                             { return seat.add->GetGUID(); });
        if (taken == seats.end())
            continue;

        ++taken->taken;
        takersAfterBot += past && member != bot && IsDutyBot(member) && member->GetTarget() == bot->GetTarget();
    }

    auto const own = std::ranges::find(seats, bot->GetTarget(), [](TrioSeats const& seat)
                                       { return seat.add->GetGUID(); });
    if (own != seats.end() && own->taken - own->wanted <= takersAfterBot)
        return own->add;

    return std::ranges::max_element(seats, {}, [](TrioSeats const& seat) { return seat.wanted - seat.taken; })->add;
}

bool BackLine(Player* player)
{
    return !PlayerbotAI::IsTank(player) && (PlayerbotAI::IsRangedDps(player) || PlayerbotAI::IsHeal(player));
}

Unit* LowLasherOnPlayer(Player* bot, bool backLineOnly)
{
    std::vector<Unit*> low = Lashers(bot);
    std::erase_if(low,
                  [&](Unit* lasher)
                  {
                      Player* victim = HeldBy(lasher);
                      return lasher->GetHealthPct() >= ULDUAR_FREYA_LASHER_BAIL_PCT || !victim ||
                             bot->GetExactDist2d(lasher) > sPlayerbotAIConfig.SpellDistance ||
                             (backLineOnly && !BackLine(victim));
                  });
    return WeakestLasher(bot, low);
}

Unit* LowLasherChasing(Player* bot)
{
    std::vector<Unit*> chasing = Lashers(bot);
    std::erase_if(chasing, [bot](Unit* lasher) { return !ChasedByLow(bot, lasher); });
    return WeakestLasher(bot, chasing);
}

bool LasherTail(Player* bot)
{
    uint64 summed = 0;
    uint32 oneLasher = 0;
    for (Unit* lasher : Lashers(bot))
    {
        summed += lasher->GetHealth();
        oneLasher = std::max(oneLasher, lasher->GetMaxHealth());
    }
    return summed < oneLasher;
}

Unit* LasherToTake(Player* bot)
{
    Unit* current = CurrentTargetOf(bot);
    if (!ViewOf(bot).rangedDps)
        return LocalLasher(bot, current, ULDUAR_FREYA_MELEE_LASHER_RANGE);

    Unit* lasher = LowLasherOnPlayer(bot, false);
    if (!lasher)
        lasher = RangedLasherAim(bot);

    return lasher && bot->GetExactDist2d(lasher) <= sPlayerbotAIConfig.SpellDistance
               ? lasher
               : LocalLasher(bot, current, sPlayerbotAIConfig.SpellDistance);
}

bool FillsGift(Player* bot, Unit* gift)
{
    if (!ViewOf(bot).dps)
        return false;

    float const ownDistance = bot->GetExactDist2d(gift);
    uint32 takers = 0;
    for (Player* member : LivingRaiders(bot))
    {
        if (member == bot)
            continue;

        float const distance = member->GetExactDist2d(gift);
        if (PlayerbotAI::IsRangedDps(member) ||
            (AiOf(member) && PlayerbotAI::IsDps(member) &&
             (distance < ownDistance || (distance == ownDistance && member->GetGUID() < bot->GetGUID()))))
            ++takers;
    }
    return takers < ULDUAR_FREYA_GIFT_SHARE;
}

uint32 RangedDpsRank(Player* bot)
{
    return std::ranges::count_if(LivingRaiders(bot),
                                 [bot](Player* member)
                                 {
                                     return AiOf(member) && PlayerbotAI::IsRangedDps(member) &&
                                            member->GetGUID() < bot->GetGUID();
                                 });
}

bool TakesGift(Player* bot)
{
    FreyaScan& memory = MemoryOf(bot);
    Unit* gift = WaveOf(bot).gift;
    if (!gift)
    {
        memory.seenGift.Clear();
        return false;
    }

    if (!ViewOf(bot).rangedDps)
    {
        if (memory.filledGift != gift->GetGUID() && FillsGift(bot, gift))
            memory.filledGift = gift->GetGUID();

        return memory.filledGift == gift->GetGUID();
    }

    if (Lashers(bot).empty())
        return true;

    if (memory.seenGift != gift->GetGUID())
    {
        memory.seenGift = gift->GetGUID();
        memory.giftSeenMs = getMSTime();
    }

    return GetMSTimeDiffToNow(memory.giftSeenMs) >= ULDUAR_FREYA_GIFT_SHARE_MS ||
           RangedDpsRank(bot) < ULDUAR_FREYA_GIFT_SHARE;
}

void CutWalkAwayFrom(Player* bot, Unit* gift)
{
    FreyaScan& memory = MemoryOf(bot);
    if (memory.walkCutGift == gift->GetGUID())
        return;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    LastMovement& last = AI_VALUE(LastMovement&, "last movement");
    if (!last.msTime || last.priority > MovementPriority::MOVEMENT_COMBAT || !bot->isMoving())
        return;

    if (gift->GetExactDist2d(last.lastMoveShort) <= bot->GetExactDist2d(gift))
        return;

    memory.walkCutGift = gift->GetGUID();
    bot->GetMotionMaster()->Clear();
    bot->StopMoving();
    last.clear();
}

bool ShedsThreat(Player* bot, Unit* snaplasher, FreyaScan const& memory)
{
    if (GetMSTimeDiffToNow(memory.snaplasherSeenMs) < ULDUAR_FREYA_SNAPLASHER_TANK_LEAD_MS)
        return true;

    Player* addTank = EncounterHelpers::GetGroupAssistTank(bot, 0);
    float const tankThreat = addTank ? snaplasher->GetThreatMgr().GetThreat(addTank) : 0.0f;
    return tankThreat > 0.0f && snaplasher->GetThreatMgr().GetThreat(bot) * 100.0f / tankThreat >=
                                    (memory.snaplasherShed ? ULDUAR_FREYA_SNAPLASHER_THREAT_RETURN_PCT
                                                           : ULDUAR_FREYA_SNAPLASHER_THREAT_SHED_PCT);
}

Unit* OffSnaplasher(Player* bot, Unit* assigned)
{
    FreyaScan& memory = MemoryOf(bot);
    FreyaWave const& wave = WaveOf(bot);
    ObjectGuid const seen = wave.snaplasher ? wave.snaplasher->GetGUID() : ObjectGuid::Empty;
    if (memory.seenSnaplasher != seen)
    {
        memory.seenSnaplasher = seen;
        memory.snaplasherSeenMs = getMSTime();
        memory.snaplasherShed = false;
    }

    if (!assigned || assigned != wave.snaplasher)
        return assigned;

    std::vector<Unit*> siblings = wave.Trio();
    std::erase_if(siblings, [&](Unit* member) { return member == assigned || TrioSuppressed(wave, member); });
    Unit* current = CurrentTargetOf(bot);
    Unit* sibling = std::ranges::count(siblings, current)
                        ? current
                        : Lowest(
                              siblings, [](Unit*) { return true; },
                              [](Unit* member) { return -int64(member->GetHealth()); });
    if (ViewOf(bot).melee && KitedSnaplasher(bot) == assigned)
        return sibling;

    if (!sibling)
        return assigned;

    memory.snaplasherShed = ShedsThreat(bot, assigned, memory);
    return memory.snaplasherShed ? sibling : assigned;
}

Unit* PriorityTarget(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    FreyaWave const& wave = WaveOf(bot);
    bool const locked = wave.TrioLocked();
    bool const takesGift = TakesGift(bot) && !wave.TrioReleased();
    Unit* const trio = OffSnaplasher(bot, TrioAssignment(bot));
    if (Unit* chasing = view.rangedDps ? nullptr : LowLasherChasing(bot))
        return chasing;

    if (takesGift)
    {
        Unit* low = view.rangedDps && !locked ? LowLasherOnPlayer(bot, true) : nullptr;
        return low ? low : wave.gift;
    }

    if (wave.conservator && !locked && !TakesFreyaInBurn(bot))
        return wave.conservator;

    bool const tail = trio && view.rangedDps && !locked && LasherTail(bot);
    if (trio && !tail)
        return trio;

    if (Unit* lasher = locked ? wave.conservator : LasherToTake(bot))
        return lasher;

    return trio ? trio : view.freya;
}
}

bool TrioSuppressed(FreyaWave const& wave, Unit* target)
{
    std::vector<Unit*> const living = wave.Trio();
    return living.size() == 3 && std::ranges::count(living, target) &&
           target->GetHealthPct() <= ULDUAR_FREYA_TRIO_HARD_FLOOR_PCT &&
           std::ranges::any_of(living,
                               [target](Unit* member)
                               {
                                   return member != target &&
                                          member->GetHealthPct() > ULDUAR_FREYA_TRIO_FLOOR_RELEASE_PCT;
                               });
}

Unit* LocalLasher(Player* bot, Unit* current, float range)
{
    bool const keeps = current && current->IsAlive() && current->GetEntry() == NPC_DETONATING_LASHER &&
                       bot->GetExactDist2d(current) <= range;
    Unit* selected = keeps ? current : nullptr;
    for (Unit* lasher : Lashers(bot))
    {
        float const distance = bot->GetExactDist2d(lasher);
        if (distance <= range && (!selected || distance + LASHER_SWITCH_MARGIN < bot->GetExactDist2d(selected)))
            selected = lasher;
    }
    return selected;
}

bool PicksTargets(Player* bot) { return ViewOf(bot).freya && ViewOf(bot).dps; }

bool AttackPriority(RaidTankAction& act, Player* bot)
{
    Unit* target = PicksTargets(bot) ? PriorityTarget(bot) : nullptr;
    if (!target)
        return false;

    if (target->GetEntry() == NPC_EONARS_GIFT)
        CutWalkAwayFrom(bot, target);

    EncounterHelpers::CommandPetAttack(AiOf(bot), target);
    bool const swings = !ViewOf(bot).melee || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
    return (CurrentTargetOf(bot) != target || !swings) && act.Attack(target);
}
}
