/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "PetDefines.h"
#include "Playerbots.h"
#include "SWPEncounter_Muru.h"
#include "SWPShared.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool MuruMisdirectEnemyToTankAction::Execute(Event /*event*/)
{
    Unit* enemy = nullptr;
    Player* tank = nullptr;

    if (Unit* voidSentinel = FindThreatTarget(bot, "void sentinel");
        voidSentinel && voidSentinel->GetHealthPct() > MURU_MISDIRECT_MIN_TARGET_HEALTH_PCT)
    {
        enemy = voidSentinel;
        tank = GetGroupAssistTank(bot, 0);
    }
    else if (Unit* entropius = FindThreatTarget(bot, "entropius");
        entropius && entropius->GetHealthPct() > MURU_MISDIRECT_MIN_TARGET_HEALTH_PCT)
    {
        enemy = entropius;
        tank = GetGroupMainTank(bot);
    }

    if (!enemy || !tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, enemy, tank);
}

bool MuruMainTankPickUpEntropiusAction::Execute(Event /*event*/)
{
    Unit* entropius = FindThreatTarget(bot, "entropius");
    return entropius && Attack(entropius);
}

// Target exclusions keep tanks from initiating an attack on a held M'uru, but not from attacking it
// when it is already their target.
bool MuruTankStopAttackingMuruAction::Execute(Event /*event*/)
{
    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    return muru && StopAttackingTarget(bot, muru);
}

bool MuruTankSelectMuruAction::Execute(Event /*event*/)
{
    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    return muru && SelectTarget(botAI, muru);
}

bool MuruPositionRangedByPhaseAction::Execute(Event /*event*/)
{
    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    if (IsMuruPhaseActive(muru))
    {
        _entropiusRangedPositionReached = false;
        return StepToPosition(MURU_STACK_POSITION);
    }

    if (IsMuruDarknessActive(muru))
        return false;

    MuruEncounterTargets targets;
    GatherMuruEncounterTargets(botAI, targets);

    bool const hasActiveAdds =
        !targets.voidSentinels.empty() || !targets.furyMages.empty() || !targets.berserkers.empty();
    if (hasActiveAdds)
        return false;

    if (!_entropiusRangedPositionReached)
    {
        Position position;
        if (!TryGetEntropiusInitialRangedPosition(position))
            return false;

        if (bot->GetExactDist2d(position) <= SWP_ARRIVAL_DISTANCE)
        {
            _entropiusRangedPositionReached = true;
            return false;
        }

        return StepToPosition(position);
    }

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, ENTROPIUS_RANGED_SPACING);
    return nearestPlayer && FleePosition(nearestPlayer->GetPosition(), ENTROPIUS_RANGED_SPACING);
}

bool MuruPositionRangedByPhaseAction::TryGetEntropiusInitialRangedPosition(Position& position)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> rangedMembers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member))
            continue;

        if (GET_PLAYERBOT_AI(member) && PlayerbotAI::IsRanged(member))
            rangedMembers.push_back(member);
    }

    auto const it = std::ranges::find(rangedMembers, bot);
    if (it == rangedMembers.end())
        return false;

    size_t const slotIndex = std::distance(rangedMembers.begin(), it);

    float const anchorAngle = std::atan2(
        MURU_STACK_POSITION.GetPositionY() - MURU_CENTER_POSITION.GetPositionY(),
        MURU_STACK_POSITION.GetPositionX() - MURU_CENTER_POSITION.GetPositionX());
    float const angleStep =
        2.0f * static_cast<float>(M_PI) / static_cast<float>(rangedMembers.size());
    float const angle = Position::NormalizeOrientation(anchorAngle + angleStep * slotIndex);

    position = Position(
        MURU_CENTER_POSITION.GetPositionX() + std::cos(angle) * ENTROPIUS_RANGED_SPREAD_RADIUS,
        MURU_CENTER_POSITION.GetPositionY() + std::sin(angle) * ENTROPIUS_RANGED_SPREAD_RADIUS,
        MURU_CENTER_POSITION.GetPositionZ());
    return true;
}

bool MuruPositionRangedByPhaseAction::StepToPosition(Position const& position)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, SWP_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool MuruStartEntropiusDpsHoldTimerAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(MuruState(bot->GetInstanceId()).entropiusDpsHoldStartMs, getMSTime());
}

bool MuruAssignDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    Unit* target = ResolveMuruDpsTarget(currentTarget);
    if (!target)
        return false;

    bool const isHeld =
        (target->GetEntry() == Id(SwpNpcs::NPC_ENTROPIUS) && IsEntropiusDpsHoldActive(bot)) ||
        (target->GetEntry() == Id(SwpNpcs::NPC_MURU) && IsMuruPhaseChangeHoldActive(botAI, target));
    if (isHeld)
    {
        return IsAttackingTarget(bot, target) ? StopAttackingTarget(bot, target) :
            SelectTarget(botAI, target);
    }

    return currentTarget != target && Attack(target);
}

Unit* MuruAssignDpsPriorityAction::ResolveMuruDpsTarget(Unit* currentTarget)
{
    MuruTargetFacts facts;
    GatherMuruEncounterTargets(botAI, facts.targets);
    Unit* muru = facts.targets.muru;
    Unit* entropius = facts.targets.entropius;

    if (!muru && !entropius)
        return nullptr;

    if (muru && currentTarget == muru)
        context->GetValue<bool>("neglect threat")->Set(true);

    facts.isMuruPhase = IsMuruPhaseActive(muru);
    facts.darknessActive = IsMuruDarknessActive(muru);
    facts.isMelee = PlayerbotAI::IsMelee(bot);
    facts.isMuruHeld = IsMuruPhaseChangeHoldActive(botAI, muru);
    // Shadow Priests stay on M'uru in phase 1, except during the phase change hold, when they take
    // the same target priority as other ranged.
    facts.isShadowPriest = !facts.isMuruHeld && bot->getClass() == CLASS_PRIEST &&
        botAI->HasStrategy("shadow", BOT_STATE_COMBAT);
    facts.isOtherRanged = !facts.isMelee && !facts.isShadowPriest;
    facts.holdsStack = !facts.isMelee && facts.isMuruPhase;
    facts.standardSpellRange = GetStandardSpellRange(botAI);

    std::vector<SwpNpcs> const& priority = GetMuruTargetPriority(facts);

    size_t currentTier = priority.size();
    for (size_t i = 0; currentTarget && i < priority.size(); ++i)
    {
        if (currentTarget->GetEntry() != Id(priority[i]))
            continue;

        if (IsMuruTargetAllowed(bot, facts, currentTarget))
            currentTier = i;
        break;
    }

    for (size_t i = 0; i < currentTier; ++i)
    {
        if (Unit* candidate = GetBestMuruTarget(bot, facts, priority[i]))
            return candidate;
    }

    if (currentTier < priority.size())
        return currentTarget;

    if (facts.isMuruPhase)
        return muru;

    return facts.isMelee ? nullptr : AI_VALUE(Unit*, "dps target");
}

bool MuruTanksMoveSentinelToSafePositionAction::Execute(Event /*event*/)
{
    Unit* voidSentinel = FindThreatTarget(bot, "void sentinel");
    if (!voidSentinel)
        return false;

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) &&
        AI_VALUE(Unit*, "current target") != voidSentinel)
    {
        return Attack(voidSentinel);
    }

    if (voidSentinel->GetVictim() != bot || !bot->IsWithinMeleeRange(voidSentinel))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GetAssignedVoidSentinelTankPosition(voidSentinel), SWP_ARRIVAL_DISTANCE,
            voidSentinel, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool MuruSecondAssistTankGuardRangedAction::Execute(Event /*event*/)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, MURU_ENTRANCE_POSITION, SWP_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool MuruSecondAssistTankGuardRangedAction::isUseful()
{
    return bot->GetExactDist2d(MURU_ENTRANCE_POSITION) > SWP_ARRIVAL_DISTANCE;
}

bool MuruKillDarkFiendsWithDispelAction::Execute(Event /*event*/)
{
    std::vector<Creature*> darkFiends = GetMuruDarkFiends(botAI);
    std::ranges::sort(darkFiends, {}, [this](Creature* darkFiend)
        { return bot->GetExactDist(darkFiend); });

    // CanCastSpell passes fiends out of range, where the cast would fail, so only fiends in reach
    // are tried, nearest first.
    auto const castOnFiend = [&](uint32 spellId)
    {
        SpellReach const reach = GetSpellReach(bot, spellId);
        return std::ranges::any_of(darkFiends, [&](Creature* darkFiend)
            { return IsInSpellReach(bot, darkFiend, reach) &&
                botAI->CanCastSpell(spellId, darkFiend) && botAI->CastSpell(spellId, darkFiend); });
    };

    if (bot->getClass() != CLASS_PRIEST)
        return castOnFiend(Id(SwpSpells::SPELL_PURGE_RANK_1));

    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    if (muru && IsMuruPhaseActive(muru))
    {
        bool const isFiendNearMuru = std::ranges::any_of(darkFiends, [&](Creature* darkFiend)
            { return darkFiend->GetExactDist(muru) <
                MURU_MASS_DISPEL_RADIUS + darkFiend->GetCombatReach(); });

        uint32 const massDispel = Id(SwpSpells::SPELL_MASS_DISPEL);
        if (isFiendNearMuru && IsInSpellReach(bot, muru, massDispel) &&
            botAI->CanCastSpell(massDispel, muru) && botAI->CastSpell(massDispel, muru))
        {
            return true;
        }

        if (castOnFiend(massDispel))
            return true;
    }

    return castOnFiend(Id(SwpSpells::SPELL_DISPEL_MAGIC_RANK_1));
}

bool MuruMeleeFleeTheDarknessAction::Execute(Event /*event*/)
{
    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    if (!muru)
        return false;

    Position const& holdingPosition = GetMuruHoldingPosition(bot);
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    if (currentTarget && !IsMeleeTargetInMuruDarkness(muru, currentTarget) &&
        currentTarget->GetExactDist2d(holdingPosition) <= MURU_HOLDING_POSITION_RADIUS)
    {
        return false;
    }

    if (PlayerbotAI::IsTank(bot))
    {
        if (IsTankingMuruVoidSentinel(botAI))
            return false;

        if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) &&
            IsMuruDarknessEarlyWindowActive(muru))
        {
            return StepToPosition(holdingPosition);
        }

        if (bot->GetExactDist2d(muru) > MURU_DARKNESS_CLEARANCE)
            return false;

        constexpr uint32 minInterval = 0;
        return FleePosition(muru->GetPosition(), MURU_DARKNESS_CLEARANCE, minInterval);
    }

    return StepToPosition(MURU_STACK_POSITION);
}

bool MuruMeleeFleeTheDarknessAction::StepToPosition(Position const& position)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, SWP_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool MuruCastStunOnBerserkerAction::Execute(Event /*event*/)
{
    Unit* berserker = FindMuruBerserkerToStun(botAI);
    if (!berserker)
        return false;

    auto const getSpellId = [&](char const* name) { return AI_VALUE2(uint32, "spell id", name); };
    auto const castStun = [&](uint32 spellId)
    {
        return IsInSpellReach(bot, berserker, spellId) && botAI->CanCastSpell(spellId, berserker) &&
            botAI->CastSpell(spellId, berserker);
    };

    auto const castClassStun = [&]()
    {
        switch (bot->getClass())
        {
            case CLASS_DRUID:
            {
                return (botAI->HasStrategy("bear", BOT_STATE_COMBAT) &&
                        castStun(getSpellId("bash"))) ||
                    (botAI->HasStrategy("cat", BOT_STATE_COMBAT) &&
                     castStun(getSpellId("maim")));
            }
            case CLASS_PALADIN:
                return castStun(getSpellId("hammer of justice"));
            case CLASS_ROGUE:
                return castStun(getSpellId("kidney shot"));
            case CLASS_WARLOCK:
                return castStun(getSpellId("shadowfury"));
            case CLASS_WARRIOR:
            {
                return castStun(Id(SwpSpells::SPELL_CONCUSSION_BLOW)) ||
                    (bot->isInFront(berserker, SHOCKWAVE_CONE_ARC) &&
                     castStun(getSpellId("shockwave")));
            }
            default:
                return false;
        }
    };

    return castClassStun() ||
        (bot->getRace() == RACE_TAUREN && castStun(Id(SwpSpells::SPELL_WAR_STOMP)));
}

bool MuruDisarmBerserkerAction::Execute(Event /*event*/)
{
    uint32 const disarm = GetReadyBerserkerDisarm(bot);
    Unit* berserker = FindMuruBerserkerToDisarm(botAI, disarm);
    return berserker && botAI->CanCastSpell(disarm, berserker) &&
        botAI->CastSpell(disarm, berserker);
}

bool MuruInterruptFelFireballAction::Execute(Event /*event*/)
{
    Unit* furyMage = FindMuruFuryMageToInterrupt(botAI);
    if (!furyMage)
        return false;

    auto const castInterrupt = [&](uint32 spellId)
    {
        return IsInSpellReach(bot, furyMage, spellId) && botAI->CanCastSpell(spellId, furyMage) &&
            botAI->CastSpell(spellId, furyMage);
    };

    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
        {
            return castInterrupt(Id(SwpSpells::SPELL_MIND_FREEZE)) ||
                castInterrupt(Id(SwpSpells::SPELL_STRANGULATE));
        }
        case CLASS_HUNTER:
            return castInterrupt(Id(SwpSpells::SPELL_SILENCING_SHOT));
        case CLASS_MAGE:
            return castInterrupt(Id(SwpSpells::SPELL_COUNTERSPELL));
        case CLASS_PRIEST:
            return castInterrupt(Id(SwpSpells::SPELL_SILENCE));
        case CLASS_ROGUE:
            return castInterrupt(Id(SwpSpells::SPELL_KICK));
        case CLASS_SHAMAN:
            return castInterrupt(Id(SwpSpells::SPELL_WIND_SHEAR));
        case CLASS_WARLOCK:
        {
            Pet* pet = bot->GetPet();
            uint32 const spellLock = GetReadySpellLock(pet, furyMage);
            return spellLock && pet->CastSpell(furyMage, spellLock, false) == SPELL_CAST_OK;
        }
        case CLASS_WARRIOR:
            return CastWarriorInterrupt(furyMage);
        default:
            return false;
    }
}

// The Spell Lock rank a living Felhunter can cast at the target now, checked because CanCastSpell
// passes any spell the pet knows without checking range or, unlike bots, cooldown.
uint32 MuruInterruptFelFireballAction::GetReadySpellLock(Creature* pet, Unit* furyMage)
{
    if (!pet || !furyMage || !pet->IsAlive() || pet->GetEntry() != NPC_FELHUNTER)
        return 0;

    static constexpr std::array spellLockRanks = {
        Id(SwpSpells::SPELL_SPELL_LOCK_RANK_2),
        Id(SwpSpells::SPELL_SPELL_LOCK_RANK_1),
    };

    for (uint32 spellLock : spellLockRanks)
    {
        if (!pet->HasSpell(spellLock))
            continue;

        if (pet->GetSpellHistory()->HasCooldown(spellLock) ||
            !IsInSpellReach(pet, furyMage, spellLock) || !pet->IsWithinLOSInMap(furyMage))
        {
            return 0;
        }

        return spellLock;
    }

    return 0;
}

// Pummel requires Berserker Stance. This function makes Arms Warriors stance change, which keeps
// 10 rage from Stance Mastery, Pummel's cost, allowing Pummel to be cast on the next tick.
bool MuruInterruptFelFireballAction::CastWarriorInterrupt(Unit* furyMage)
{
    uint32 const shieldBash = Id(SwpSpells::SPELL_SHIELD_BASH);
    if (IsInSpellReach(bot, furyMage, shieldBash) && botAI->CanCastSpell(shieldBash, furyMage) &&
        botAI->CastSpell(shieldBash, furyMage))
    {
        return true;
    }

    if (PlayerbotAI::IsTank(bot))
        return false;

    uint32 const pummel = Id(SwpSpells::SPELL_PUMMEL);
    if (!IsInSpellReach(bot, furyMage, pummel))
        return false;

    if (bot->GetShapeshiftForm() == FORM_BERSERKERSTANCE)
        return botAI->CanCastSpell(pummel, furyMage) && botAI->CastSpell(pummel, furyMage);

    constexpr uint32 pummelRageCost = 100; // 10 rage
    if (!bot->HasSpell(pummel) || bot->GetSpellHistory()->HasCooldown(pummel) ||
        bot->GetPower(POWER_RAGE) < pummelRageCost)
    {
        return false;
    }

    return botAI->CanCastSpell(Id(SwpSpells::SPELL_BERSERKER_STANCE), bot) &&
        botAI->CastSpell(Id(SwpSpells::SPELL_BERSERKER_STANCE), bot);
}

bool MuruCastSpellstealOnSpellFuryAction::Execute(Event /*event*/)
{
    Unit* furyMage = FindMuruFuryMageToSpellsteal(botAI);
    return furyMage &&
        botAI->CanCastSpell(Id(SwpSpells::SPELL_SPELLSTEAL), furyMage) &&
        botAI->CastSpell(Id(SwpSpells::SPELL_SPELLSTEAL), furyMage);
}

bool MuruWarlockEnslaveVoidSpawnAction::Execute(Event /*event*/)
{
    Creature* voidSpawn = FindAvailableVoidSpawnForEnslave(botAI);
    if (!voidSpawn)
        return false;

    uint32 const enslaveDemon = AI_VALUE2(uint32, "spell id", "enslave demon");
    return botAI->CanCastSpell(enslaveDemon, voidSpawn) &&
        botAI->CastSpell(enslaveDemon, voidSpawn);
}

bool MuruVoidSpawnCastShadowBoltVolleyAction::Execute(Event /*event*/)
{
    Creature* voidSpawn = GetEnslavedVoidSpawn(bot);
    if (!voidSpawn)
        return false;

    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    Unit* target = GetVoidSpawnVolleyPriorityTarget(voidSpawn, muru);
    if (!target)
        return CallOffFromDarknessTarget(voidSpawn, muru);

    bool const commandedAttack = CommandPetAttack(voidSpawn, target);

    float const volleyReach = MURU_SHADOW_BOLT_VOLLEY_RADIUS + target->GetCombatReach();
    if (voidSpawn->GetExactDist(target) > volleyReach)
        return commandedAttack;

    constexpr uint32 volleySpellId = Id(SwpSpells::SPELL_SHADOW_BOLT_VOLLEY);
    if (voidSpawn->GetSpellHistory()->HasCooldown(volleySpellId))
        return commandedAttack;

    voidSpawn->CastSpell(target, volleySpellId, true);
    voidSpawn->GetSpellHistory()->AddCooldown(
        volleySpellId, 0, Milliseconds(GetManualCastCooldown(volleySpellId)));
    return true;
}

// Player pets take 90% less damage from creature AoE (Avoidance), but an enslaved Void Spawn
// doesn't, so like melee it skips targets in Darkness.
Unit* MuruVoidSpawnCastShadowBoltVolleyAction::GetVoidSpawnVolleyPriorityTarget(
    Unit* voidSpawn, Unit* muru)
{
    MuruEncounterTargets targets;
    GatherMuruEncounterTargets(botAI, targets);

    bool const darknessActive = IsMuruDarknessActive(muru);
    if (darknessActive)
    {
        auto const isInDarkness = [muru](Unit* unit)
            { return IsMeleeTargetInMuruDarkness(muru, unit); };
        std::erase_if(targets.furyMages, isInDarkness);
        std::erase_if(targets.berserkers, isInDarkness);
        std::erase_if(targets.voidSentinels, isInDarkness);
        std::erase_if(targets.voidSpawns, isInDarkness);
        if (targets.entropius && isInDarkness(targets.entropius))
            targets.entropius = nullptr;
    }

    Position const& origin = voidSpawn->GetPosition();
    Unit* victim = voidSpawn->GetVictim();
    if (Unit* furyMage = SelectNearestMuruTarget(victim, targets.furyMages, origin))
        return furyMage;

    if (Unit* berserker = SelectNearestMuruTarget(victim, targets.berserkers, origin))
        return berserker;

    std::erase_if(targets.voidSentinels, [](Unit* voidSentinel)
        { return !IsMuruVoidSentinelAttackable(voidSentinel); });
    if (Unit* voidSentinel = SelectNearestMuruTarget(victim, targets.voidSentinels, origin))
        return voidSentinel;

    if (Unit* otherVoidSpawn = SelectNearestMuruTarget(victim, targets.voidSpawns, origin))
        return otherVoidSpawn;

    if (!darknessActive && IsMuruPhaseActive(muru) && !IsMuruPhaseChangeHoldActive(botAI, muru))
        return muru;

    Unit* entropius = targets.entropius;
    return entropius && !IsEntropiusDpsHoldActive(bot) ? entropius : nullptr;
}

bool MuruVoidSpawnCastShadowBoltVolleyAction::CallOffFromDarknessTarget(Unit* voidSpawn, Unit* muru)
{
    Unit* victim = voidSpawn->GetVictim();
    if (!victim || !IsMuruDarknessActive(muru) || !IsMeleeTargetInMuruDarkness(muru, victim))
        return false;

    CallBackPets(bot);
    return true;
}

bool MuruMoveClearOfVoidZonesAndFiendsAction::Execute(Event /*event*/)
{
    if (IsLastStepInProgress(bot, _lastStepMs))
        return false;

    Position destination;
    if (!TryGetMuruClearPosition(botAI, destination))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, destination, MURU_CLEAR_POSITION_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (!MoveTo(
            MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false))
    {
        return false;
    }

    _lastStepMs = getMSTime();
    return true;
}

bool MuruEscapeTheSingularityAction::Execute(Event /*event*/)
{
    Unit* entropius = FindThreatTarget(bot, "entropius");
    if (!entropius)
        return false;

    Creature* singularity = GetNearestMuruSingularity(bot);
    if (!singularity)
        return false;

    float const clearance = GetSingularityClearance(bot, entropius);
    if (bot->GetExactDist(singularity) >= clearance)
        return false;

    constexpr uint32 minInterval = 0;
    return FleePosition(singularity->GetPosition(), clearance, minInterval);
}

bool MuruSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    return SetMinionStancesForHold(bot, ShouldMuruPetsBePassive(botAI, muru), _previousReactStates);
}

bool MuruSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool MuruCommandPetTargetAction::Execute(Event /*event*/)
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive())
        return false;

    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    if (Unit* target = GetMuruPetTarget(botAI, pet, muru))
        return CommandPetAttack(pet, target);

    // A pet can still be on M'uru from before it was set to passive stance.
    if (!muru || pet->GetVictim() != muru || !ShouldMuruPetsBePassive(botAI, muru))
        return false;

    CallBackPets(bot);
    return true;
}
