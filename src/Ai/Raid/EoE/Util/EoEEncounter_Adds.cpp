/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "EoEEncounter_Adds.h"
#include "AttackersValue.h"
#include "EncounterHelpers.h"
#include "EoEEncounter_SpeedKill.h"
#include "MotionMaster.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "Timer.h"
#include "Vehicle.h"
#include "VehicleActions.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>

using namespace EncounterHelpers;

namespace EyeOfEternity
{
namespace
{
float BubbleShrinkFactor(Unit* bubble)
{
    Aura* aura = bubble->GetAura(SPELL_ARCANE_OVERLOAD_AURA);
    if (!aura)
        return 1.0f;

    uint32 ticks = 0;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (AuraEffect const* effect = aura->GetEffect(i))
            ticks = std::max(ticks, effect->GetTickNumber());

    return std::max(0.0f, 1.0f - BUBBLE_SHRINK_PER_TICK * static_cast<float>(ticks + 1));
}

Unit* SurgeToDodge(Player* bot)
{
    if (bot->GetVehicle() || IsSafelySheltered(bot))
        return nullptr;

    Unit* surge = NearestCreature(bot, NPC_SURGE_OF_POWER, EOE_SURGE_SEARCH_RADIUS);
    bool const inBeam = surge && bot->GetExactDist2d(surge) < SURGE_BEAM_CLEAR_DISTANCE;
    return inBeam && !OwesBubble(bot) && !OwesDisk(bot) ? surge : nullptr;
}

bool WalksThroughBeam(Player* bot, Unit* disk, Point beam)
{
    float const walk = bot->GetDistance2d(disk) - INTERACTION_DISTANCE;
    if (walk <= 0.0f)
        return false;

    Point const from = At(bot);
    float const bearing = Bearing(from, At(disk));
    float const abreast = Distance(from, beam) * std::cos(Bearing(from, beam) - bearing);
    return Distance(Ahead(from, bearing, std::clamp(abreast, 0.0f, walk)), beam) < SURGE_BEAM_CLEAR_DISTANCE;
}

class AvoidSurgeAction : public MovementAction
{
public:
    using MovementAction::MovementAction;

    bool isUseful() override { return SurgeToDodge(bot) != nullptr; }
    bool Execute(Event /*event*/) override
    {
        Unit* surge = SurgeToDodge(bot);
        return surge && MoveAway(surge, SURGE_BEAM_SIDESTEP);
    }
};

Unit* FreeDisk(Player* bot)
{
    auto const apart = [bot](Unit* disk) { return bot->GetExactDist2d(disk); };
    Unit* surge = NearestCreature(bot, NPC_SURGE_OF_POWER, EOE_SURGE_SEARCH_RADIUS);
    return Lowest(
        CreaturesOf(bot, NPC_HOVER_DISK),
        [&](Unit* disk)
        {
            Vehicle* kit = Selectable(disk) ? disk->GetVehicleKit() : nullptr;
            return kit && kit->GetAvailableSeatCount() && apart(disk) < DISK_MAX_WALK_DISTANCE &&
                   !(surge && WalksThroughBeam(bot, disk, At(surge)));
        },
        apart);
}

class BoardDiskAction : public EnterVehicleAction
{
public:
    using EnterVehicleAction::EnterVehicleAction;

    bool Execute(Event /*event*/) override
    {
        Unit* disk = FreeDisk(bot);
        return disk && EnterVehicle(disk, true);
    }
};

void FlyDiskTo(Unit* disk, float x, float y, float z)
{
    MotionMaster* mm = disk->GetMotionMaster();
    mm->Clear(false);
    mm->MovePoint(0, x, y, z, FORCED_MOVEMENT_NONE, 0.0f, 0.0f, /*generatePath*/ false, /*forceDestination*/ true);
    disk->SendMovementFlagUpdate();
}

bool LandDisk(Player* bot, Unit* disk)
{
    bool& descends = MemoryOf(bot).diskDescends;
    if (disk->GetPositionZ() > MALYGOS_PLATFORM_Z + DISK_DISMOUNT_MAX_HEIGHT)
    {
        if (!descends || disk->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE)
            FlyDiskTo(disk, MALYGOS_CENTER_POSITION.x, MALYGOS_CENTER_POSITION.y, MALYGOS_PLATFORM_Z);
        descends = true;
        return true;
    }

    Vehicle* vehicle = bot->GetVehicle();
    VehicleSeatEntry const* seat = vehicle ? vehicle->GetSeatForPassenger(bot) : nullptr;
    if (!seat || !seat->CanEnterOrExit())
        return false;

    WorldPacket packet;
    bot->GetSession()->HandleRequestVehicleExit(packet);
    return true;
}

std::vector<Unit*> const& AttackableAdds(Player* bot)
{
    return Once(ViewOf(bot).adds,
                [bot]
                {
                    std::vector<Unit*> adds = CreaturesOf(bot, NPC_NEXUS_LORD);
                    std::vector<Unit*> const& scions = CreaturesOf(bot, NPC_SCION_OF_ETERNITY);
                    adds.insert(adds.end(), scions.begin(), scions.end());
                    std::erase_if(adds,
                                  [bot](Unit* add)
                                  {
                                      return !bot->IsWithinDistInMap(add, sPlayerbotAIConfig.SightDistance) ||
                                             !AttackersValue::IsPossibleTarget(add, bot);
                                  });
                    return adds;
                });
}

bool InSpellReach(Player* bot, Unit* unit) { return bot->IsWithinCombatRange(unit, sPlayerbotAIConfig.SpellDistance); }

Unit* HastedLord(Player* bot)
{
    if (!bot->IsClass(CLASS_MAGE) || bot->GetVehicle() || !InPhase<MalygosPhase::P2>(bot))
        return nullptr;

    return Lowest(
        AttackableAdds(bot),
        [bot](Unit* unit)
        {
            return unit->GetEntry() == NPC_NEXUS_LORD && unit->IsAlive() && unit->HasAura(SPELL_HASTE) &&
                   InSpellReach(bot, unit);
        },
        [bot](Unit* unit) { return bot->GetExactDist(unit); });
}

Unit* PickAdd(Player* bot, uint32 entry, bool inReach)
{
    return Lowest(
        AttackableAdds(bot),
        [&](Unit* unit) { return unit->GetEntry() == entry && (!inReach || InSpellReach(bot, unit)); },
        [bot](Unit* unit) { return bot->GetExactDist(unit); });
}

bool IsLord(Unit* unit) { return unit && unit->IsAlive() && unit->GetEntry() == NPC_NEXUS_LORD; }

bool IsGroundedLord(Unit* unit)
{
    return IsLord(unit) && unit->GetPositionZ() <= MALYGOS_PLATFORM_Z + NEXUS_LORD_GROUNDED_HEIGHT;
}

void SendPetToLord(Player* bot)
{
    bool& sent = MemoryOf(bot).petOnLord;
    Unit* held = bot->GetGuardianPet()->GetVictim();
    Unit* lord = NearestCreature(bot, NPC_NEXUS_LORD);
    if (IsLord(held) && (IsGroundedLord(held) || !IsGroundedLord(lord)))
        lord = held;
    if (lord)
        CommandPetAttack(AiOf(bot), lord);
    else if (sent)
        StopPet(AiOf(bot));
    sent = lord != nullptr;
}

bool KeepsAdd(Player* bot, Unit* current, Unit* other)
{
    return current && current->IsAlive() && current->GetEntry() == other->GetEntry() &&
           (!PlayerbotAI::IsRanged(bot) || InSpellReach(bot, current) || !InSpellReach(bot, other));
}

char const* LordSummon(Player* bot)
{
    return bot->IsClass(CLASS_DRUID)          ? "force of nature"
           : bot->IsClass(CLASS_DEATH_KNIGHT) ? "army of the dead"
           : bot->IsClass(CLASS_PRIEST)       ? "shadowfiend"
                                              : nullptr;
}

bool OwesSummon(Player* bot)
{
    char const* summon = LordSummon(bot);
    uint32 const spellId = summon ? SpellIdOf(bot, summon) : 0;
    return spellId && bot->HasSpell(spellId) && !bot->GetSpellHistory()->HasCooldown(spellId);
}
}

bool IsSafelySheltered(Player* bot)
{
    if (!bot->HasAura(SPELL_ARCANE_OVERLOAD_PROTECTION))
        return false;

    Unit* bubble = NearestCreature(bot, NPC_ARCANE_OVERLOAD, BUBBLE_SEARCH_RADIUS);
    return bubble && BubbleShrinkFactor(bubble) >= BUBBLE_MIN_USABLE_FACTOR;
}

std::vector<Unit*> OpenBubbles(Player* bot)
{
    std::vector<Unit*> bubbles = CreaturesOf(bot, NPC_ARCANE_OVERLOAD);
    std::erase_if(bubbles,
                  [bot](Unit* bubble)
                  {
                      return bot->GetExactDist2d(bubble) > BUBBLE_SEARCH_RADIUS ||
                             !SpeedKillAllowsBubble(bot, bubble);
                  });
    return bubbles;
}

bool OwesBubble(Player* bot)
{
    if (!InPhase<MalygosPhase::P2>(bot) || bot->GetVehicle() || IsSafelySheltered(bot) ||
        SpeedKillStaysUnsheltered(bot))
        return false;

    bool const melee = !PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot);
    if (melee && (NearestCreature(bot, NPC_NEXUS_LORD, BUBBLE_SEARCH_RADIUS) || OwesDisk(bot)))
        return false;

    return !OpenBubbles(bot).empty();
}

bool SeekBubble(RaidWalkAction& act, Player* bot)
{
    if (bot->GetVehicle() || IsSafelySheltered(bot))
        return false;

    ObjectGuid& assigned = MemoryOf(bot).bubble;
    std::vector<Unit*> bubbles = OpenBubbles(bot);
    if (bubbles.empty())
    {
        assigned.Clear();
        return false;
    }

    std::ranges::sort(bubbles, {}, [](Unit* bubble) { return bubble->GetGUID().GetRawValue(); });

    Unit* widest = *std::ranges::max_element(bubbles, {}, &BubbleShrinkFactor);
    std::erase_if(bubbles, [](Unit* bubble) { return BubbleShrinkFactor(bubble) < BUBBLE_MIN_USABLE_FACTOR; });
    if (bubbles.empty())
        bubbles.push_back(widest);

    auto const kept = std::ranges::find(bubbles, assigned, [](Unit* bubble) { return bubble->GetGUID(); });
    Unit* target = kept == bubbles.end() ? nullptr : *kept;
    if (!target)
    {
        auto const apart = [bot](Unit* bubble) { return bot->GetExactDist2d(bubble); };
        target = bubbles[std::max(0, AiOf(bot)->GetGroupSlotIndex(bot)) % bubbles.size()];
        if (apart(target) > BUBBLE_SEARCH_RADIUS / 2.0f)
            target = *std::ranges::min_element(bubbles, {}, apart);
        assigned = target->GetGUID();
    }

    return GoTo(act, bot, At(target));
}

bool SurgeUp(Player* bot)
{
    if (!InPhase<MalygosPhase::P2>(bot))
        return false;
    if (NearestCreature(bot, NPC_SURGE_OF_POWER, EOE_SURGE_SEARCH_RADIUS))
        return true;

    Unit* boss = BossOf(bot);
    return boss && boss->FindCurrentSpellBySpellId(SPELL_SURGE_OF_POWER_P2);
}

RowAction AvoidSurge() { return MakeRow<AvoidSurgeAction>(); }

bool OwesDisk(Player* bot)
{
    return InPhase<MalygosPhase::P2>(bot) && !bot->GetVehicle() && !PlayerbotAI::IsTank(bot) &&
           PlayerbotAI::IsDps(bot) && !PlayerbotAI::IsRanged(bot) && !CreaturesOf(bot, NPC_SCION_OF_ETERNITY).empty() &&
           FreeDisk(bot);
}

RowAction BoardDisk() { return MakeRow<BoardDiskAction>(); }

bool RideDisk(RaidTankAction& act, Player* bot)
{
    Unit* disk = MountOf(bot, NPC_HOVER_DISK);
    if (!disk)
        return false;

    auto const apart = [disk](Unit* unit) { return disk->GetExactDist(unit); };
    Unit* scion = Lowest(CreaturesOf(bot, NPC_SCION_OF_ETERNITY), [](Unit*) { return true; }, apart);
    if (!scion)
        return LandDisk(bot, disk);

    MemoryOf(bot).diskDescends = false;
    MotionMaster* mm = disk->GetMotionMaster();
    if (apart(scion) > DISK_APPROACH_REACH + DISK_APPROACH_TOLERANCE)
    {
        if (mm->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
            return true;

        Point const to = At(scion);
        float const flat = Distance(to, At(disk));
        bool const above = flat < EOE_DIRECTION_EPSILON;
        float const dx = above ? std::cos(disk->GetOrientation()) : (disk->GetPositionX() - to.x) / flat;
        float const dy = above ? std::sin(disk->GetOrientation()) : (disk->GetPositionY() - to.y) / flat;
        FlyDiskTo(disk, to.x + dx * DISK_APPROACH_REACH, to.y + dy * DISK_APPROACH_REACH, scion->GetPositionZ());
        return true;
    }

    mm->MoveIdle();
    disk->SetFacingToObject(scion);
    return CurrentTargetOf(bot) != scion && act.Attack(scion);
}

bool FightAdds(RaidTankAction& act, Player* bot)
{
    if (bot->GetGuardianPet())
        SendPetToLord(bot);

    if (PlayerbotAI::IsHeal(bot) || bot->GetVehicle())
        return false;

    bool const ranged = PlayerbotAI::IsRanged(bot);
    Unit* current = CurrentTargetOf(bot);
    Unit* lord = PickAdd(bot, NPC_NEXUS_LORD, ranged);
    Unit* scion = PickAdd(bot, NPC_SCION_OF_ETERNITY, ranged);
    if (!lord && !scion)
    {
        if (std::ranges::count(AttackableAdds(bot), current))
            return false;

        lord = PickAdd(bot, NPC_NEXUS_LORD, false);
        scion = PickAdd(bot, NPC_SCION_OF_ETERNITY, false);
    }

    bool const scionFirst = scion && SpeedKillTakesScionFirst(bot) && !(lord && OwesSummon(bot));
    Unit* target = scionFirst || (!lord && PlayerbotAI::IsRangedDps(bot)) ? scion : lord;
    return target && current != target && !KeepsAdd(bot, current, target) && act.Attack(target);
}

bool AimsAtScion(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    Unit* target = InPhase<MalygosPhase::P2>(bot) ? action->GetTarget() : nullptr;
    return target && target->GetEntry() == NPC_SCION_OF_ETERNITY;
}

bool OwesSteal(Player* bot) { return HastedLord(bot) != nullptr; }

bool StealHaste(Player* bot)
{
    Unit* lord = HastedLord(bot);
    PlayerbotAI* botAI = AiOf(bot);
    return lord && botAI->CanCastSpell("spellsteal", lord) && botAI->CastSpell("spellsteal", lord);
}

bool HoldsSummons(Player* bot)
{
    MalygosPhase const phase = ViewOf(bot).phase;
    if (phase != MalygosPhase::P2)
        return phase == MalygosPhase::P1 || phase == MalygosPhase::Transition;

    return std::ranges::none_of(CreaturesOf(bot, NPC_NEXUS_LORD), &IsGroundedLord);
}

char const* SummonForLord(Player* bot)
{
    if (bot->GetVehicle() || !PlayerbotAI::IsDps(bot) || !InPhase<MalygosPhase::P2>(bot))
        return nullptr;

    char const* summon = LordSummon(bot);
    Unit* lord = summon ? CurrentTargetOf(bot) : nullptr;
    if (!IsGroundedLord(lord) || !InSpellReach(bot, lord))
        return nullptr;

    return AiOf(bot)->CanCastSpell(summon, bot->IsClass(CLASS_DEATH_KNIGHT) ? bot : lord) ? summon : nullptr;
}

bool SummonOnLord(Player* bot)
{
    uint32 const now = getMSTime();
    uint32& tried = MemoryOf(bot).summonTriedMs;
    if (tried && getMSTimeDiff(tried, now) < MALYGOS_SUMMON_RETRY_MS)
        return false;

    char const* summon = SummonForLord(bot);
    if (!summon)
        return false;

    tried = now;
    return AiOf(bot)->DoSpecificAction(summon, Event(), true);
}
}
