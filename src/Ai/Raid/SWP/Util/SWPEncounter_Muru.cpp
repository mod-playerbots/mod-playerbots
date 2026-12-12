/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPEncounter_Muru.h"
#include "AiObjectContext.h"
#include "DynamicObject.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPInstanceState.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

using namespace EncounterHelpers;

namespace SwpHelpers
{

namespace
{

GuidVector const& GetMuruUnits(Player* bot)
{
    return GetInstanceObjectList(
        SwpState(bot->GetInstanceId()).muruUnits, MURU_UNIT_CACHE_INTERVAL_MS, bot,
        FindMuruUnitGuids);
}

bool HasMuruUnit(Player* bot, SwpNpcs npc)
{
    return std::ranges::any_of(GetMuruUnits(bot),
        [npc](ObjectGuid const& guid) { return guid.GetEntry() == Id(npc); });
}

Unit* ResolveLivingUnit(PlayerbotAI* botAI, ObjectGuid const& guid)
{
    Unit* unit = botAI->GetUnit(guid);
    return unit && unit->IsAlive() ? unit : nullptr;
}

// Not M'uru once its phase ends (unselectable), nor a Void Spawn a warlock has enslaved (friendly).
Unit* ResolveMuruEncounterTarget(PlayerbotAI* botAI, ObjectGuid const& guid)
{
    Unit* unit = ResolveLivingUnit(botAI, guid);
    return unit && !unit->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
        !unit->IsFriendlyTo(botAI->GetBot()) ? unit : nullptr;
}

bool IsMuruAddInVoidSentinelPulse(Unit* add, std::vector<Unit*> const& voidSentinels)
{
    if (!add)
        return false;

    return std::ranges::any_of(voidSentinels, [add](Unit* voidSentinel)
        { return voidSentinel &&
            add->GetExactDist2d(voidSentinel) < MURU_MELEE_ADD_MIN_DISTANCE_FROM_SENTINEL; });
}

uint32 GetBerserkerStunSpell(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    auto const getSpellId = [&](char const* name)
    { return botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get(); };

    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return getSpellId("bash");
        case CLASS_PALADIN:
            return getSpellId("hammer of justice");
        case CLASS_ROGUE:
            return getSpellId("kidney shot");
        case CLASS_WARLOCK:
            return getSpellId("shadowfury");
        case CLASS_WARRIOR:
            return Id(SwpSpells::SPELL_CONCUSSION_BLOW);
        default:
            return bot->getRace() == RACE_TAUREN ? Id(SwpSpells::SPELL_WAR_STOMP) : 0;
    }
}

Unit* SelectNearestQualifying(
    PlayerbotAI* botAI, Unit* caster, SwpNpcs npc, SpellReach const& reach,
    bool (*qualifies)(Unit*))
{
    Player* bot = botAI->GetBot();
    Unit* currentTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();

    Unit* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();

    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(npc))
            continue;

        Unit* candidate = ResolveMuruEncounterTarget(botAI, guid);
        if (!candidate || !qualifies(candidate) || !IsInSpellReach(caster, candidate, reach))
            continue;

        if (candidate == currentTarget)
            return candidate;

        float const distance = caster->GetExactDist(candidate);
        if (distance < bestDistance)
        {
            best = candidate;
            bestDistance = distance;
        }
    }

    return best;
}

bool IsFlurriedBerserker(Unit* berserker)
{
    return berserker && berserker->HasAura(Id(SwpSpells::SPELL_FLURRY)) &&
        !berserker->HasUnitState(UNIT_STATE_STUNNED);
}

uint32 GetFuryMageInterruptSpell(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            return Id(SwpSpells::SPELL_STRANGULATE);
        case CLASS_HUNTER:
            return Id(SwpSpells::SPELL_SILENCING_SHOT);
        case CLASS_MAGE:
            return Id(SwpSpells::SPELL_COUNTERSPELL);
        case CLASS_PRIEST:
            return Id(SwpSpells::SPELL_SILENCE);
        case CLASS_ROGUE:
            return Id(SwpSpells::SPELL_KICK);
        case CLASS_SHAMAN:
            return Id(SwpSpells::SPELL_WIND_SHEAR);
        case CLASS_WARLOCK:
            return Id(SwpSpells::SPELL_SPELL_LOCK_RANK_1); // Felhunter
        case CLASS_WARRIOR:
            return Id(SwpSpells::SPELL_PUMMEL);
        // Druids and Paladins don't interrupt. Their stuns, Bash and Hammer of Justice, are saved
        // for Berserkers, and a tank Druid's Feral Charge is needed for picking up adds.
        default:
            return 0;
    }
}

bool IsCastingFelFireball(Unit* furyMage)
{
    return furyMage && furyMage->FindCurrentSpellBySpellId(Id(SwpSpells::SPELL_FEL_FIREBALL));
}

bool IsSpellFuryBuffedFuryMage(Unit* furyMage)
{
    return furyMage && furyMage->HasAura(Id(SwpSpells::SPELL_SPELL_FURY));
}

// While a zone has its visual aura (its first 3s), it is about to summon a Dark Fiend at its
// center, so bots keep the fiend's clearance from it.
float GetMuruVoidZoneClearance(Unit* voidZone)
{
    if (!voidZone)
        return 0.0f;

    return voidZone->HasAura(Id(SwpSpells::SPELL_VOID_ZONE_VISUAL)) ?
        DARK_FIEND_CLEARANCE : MURU_VOID_ZONE_CLEARANCE;
}

} // end anonymous namespace

bool IsMuruPhaseActive(Unit* muru)
{
    // DamageTaken caps M'uru at exactly 1 health when phase 2 activates, and from then on M'uru
    // is unselectable (invisible 8s later) but remains on players' threat lists.
    return muru && muru->GetHealth() > 1;
}

// Includes the 3s pre-effect before the Darkness zone lands, so melee leave before it does damage.
bool IsMuruDarknessActive(Unit* muru)
{
    return muru && (muru->HasAura(Id(SwpSpells::SPELL_DARKNESS_PRE_EFFECT)) ||
        muru->GetDynObject(Id(SwpSpells::SPELL_DARKNESS)));
}

// The first MURU_DARKNESS_EARLY_WINDOW_MS from the pre-effect's start.
bool IsMuruDarknessEarlyWindowActive(Unit* muru)
{
    if (!muru)
        return false;

    if (muru->HasAura(Id(SwpSpells::SPELL_DARKNESS_PRE_EFFECT)))
        return true;

    DynamicObject* darkness = muru->GetDynObject(Id(SwpSpells::SPELL_DARKNESS));
    if (!darkness)
        return false;

    int32 const remainingMs =
        std::clamp(darkness->GetDuration(), 0, static_cast<int32>(MURU_DARKNESS_DURATION_MS));
    uint32 const elapsedMs =
        MURU_DARKNESS_PRE_EFFECT_MS + MURU_DARKNESS_DURATION_MS - static_cast<uint32>(remainingMs);

    return elapsedMs < MURU_DARKNESS_EARLY_WINDOW_MS;
}

bool IsMeleeTargetInMuruDarkness(Unit* muru, Unit* target)
{
    return muru && target &&
        muru->GetExactDist2d(target) <= MURU_DARKNESS_MELEE_TARGET_DISTANCE;
}

Position const& GetMuruHoldingPosition(Player* bot)
{
    return PlayerbotAI::IsAssistTankOfIndex(bot, 1, true) ? MURU_ENTRANCE_POSITION :
        MURU_STACK_POSITION;
}

bool IsMuruPhaseChangeHoldActive(PlayerbotAI* botAI, Unit* muru)
{
    if (!IsMuruPhaseActive(muru) || muru->GetHealthPct() >= MURU_PHASE_CHANGE_HOLD_HEALTH_PCT)
        return false;

    DynamicObject* darkness = muru->GetDynObject(Id(SwpSpells::SPELL_DARKNESS));
    if (darkness &&
        darkness->GetDuration() > static_cast<int32>(MURU_PHASE_CHANGE_DARKNESS_LEFT_MS))
    {
        return true;
    }

    return std::ranges::any_of(GetMuruUnits(botAI->GetBot()), [botAI](ObjectGuid const& guid)
        { return guid.GetEntry() == Id(SwpNpcs::NPC_VOID_SENTINEL) &&
            ResolveMuruEncounterTarget(botAI, guid); });
}

// M'uru is held for everyone during the phase change hold, and always for the second assist tank,
// which guards the entrance when no adds are up.
bool IsMuruHeldForBot(PlayerbotAI* botAI, Unit* muru)
{
    return IsMuruPhaseChangeHoldActive(botAI, muru) || (IsMuruPhaseActive(muru) &&
        PlayerbotAI::IsAssistTankOfIndex(botAI->GetBot(), 1, true));
}

// The phase change hold, then from the end of M'uru's phase until the Entropius DPS hold ends.
bool ShouldMuruPetsBePassive(PlayerbotAI* botAI, Unit* muru)
{
    if (!muru)
        return false;

    return IsMuruPhaseActive(muru) ? IsMuruPhaseChangeHoldActive(botAI, muru) :
        IsEntropiusDpsHoldActive(botAI->GetBot());
}

// The owner's current target, but never a Dark Fiend (which would be targeted by a bot only to
// dispel), and never M'uru or Entropius while pets should be in passive stance.
Unit* GetMuruPetTarget(PlayerbotAI* botAI, Creature* pet, Unit* muru)
{
    if (!pet)
        return nullptr;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || target->GetEntry() == Id(SwpNpcs::NPC_DARK_FIEND))
        return nullptr;

    bool const isBoss = target == muru || target->GetEntry() == Id(SwpNpcs::NPC_ENTROPIUS);
    if (isBoss && ShouldMuruPetsBePassive(botAI, muru))
        return nullptr;

    return pet->IsValidAttackTarget(target) ? target : nullptr;
}

bool IsSpellFuryReservedForMages(Unit* furyMage)
{
    if (!furyMage)
        return false;

    Aura const* spellFury = furyMage->GetAura(Id(SwpSpells::SPELL_SPELL_FURY));
    if (!spellFury)
        return false;

    int32 const elapsedMs = spellFury->GetMaxDuration() - spellFury->GetDuration();
    return elapsedMs < static_cast<int32>(SPELL_FURY_MAGE_PRIORITY_MS);
}

// As is standard, the hold is active until its clock is started by the mechanic tracker.
bool IsEntropiusDpsHoldActive(Player* bot)
{
    MuruEncounterState const* state = FindMuruState(bot->GetInstanceId());
    if (!state || !state->entropiusDpsHoldStartMs)
        return true;

    return getMSTimeDiff(*state->entropiusDpsHoldStartMs, getMSTime()) < ENTROPIUS_DPS_HOLD_MS;
}

GuidVector FindMuruUnitGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, MURU_CENTER_POSITION, MURU_ROOM_SEARCH_RADIUS, {
            Id(SwpNpcs::NPC_MURU),
            Id(SwpNpcs::NPC_ENTROPIUS),
            Id(SwpNpcs::NPC_VOID_SENTINEL),
            Id(SwpNpcs::NPC_VOID_SPAWN),
            Id(SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE),
            Id(SwpNpcs::NPC_SHADOWSWORD_BERSERKER),
            Id(SwpNpcs::NPC_DARKNESS),
            Id(SwpNpcs::NPC_DARK_FIEND),
            Id(SwpNpcs::NPC_SINGULARITY),
        });
}

void GatherMuruEncounterTargets(PlayerbotAI* botAI, MuruEncounterTargets& targets)
{
    for (ObjectGuid const& guid : GetMuruUnits(botAI->GetBot()))
    {
        uint32 const entry = guid.GetEntry();
        if (entry == Id(SwpNpcs::NPC_DARKNESS) || entry == Id(SwpNpcs::NPC_DARK_FIEND) ||
            entry == Id(SwpNpcs::NPC_SINGULARITY))
        {
            continue;
        }

        Unit* unit = ResolveMuruEncounterTarget(botAI, guid);
        if (!unit)
            continue;

        switch (entry)
        {
            case Id(SwpNpcs::NPC_MURU):
                targets.muru = unit;
                break;
            case Id(SwpNpcs::NPC_ENTROPIUS):
                targets.entropius = unit;
                break;
            case Id(SwpNpcs::NPC_VOID_SENTINEL):
                targets.voidSentinels.push_back(unit);
                break;
            case Id(SwpNpcs::NPC_VOID_SPAWN):
                targets.voidSpawns.push_back(unit);
                break;
            case Id(SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE):
                targets.furyMages.push_back(unit);
                break;
            case Id(SwpNpcs::NPC_SHADOWSWORD_BERSERKER):
                targets.berserkers.push_back(unit);
                break;
            default:
                break;
        }
    }
}

std::vector<SwpNpcs> const& GetMuruTargetPriority(MuruTargetFacts const& facts)
{
    if (facts.isShadowPriest)
        return MURU_SHADOW_PRIEST_TARGET_PRIORITY;

    return facts.isOtherRanged ? MURU_RANGED_TARGET_PRIORITY : MURU_MELEE_TARGET_PRIORITY;
}

// Ranged and the enslaved Void Spawn attack a Void Sentinel only once a tank has it, or to finish
// it off below MURU_VOID_SENTINEL_FINISH_HEALTH_PCT.
bool IsMuruVoidSentinelAttackable(Unit* voidSentinel)
{
    if (voidSentinel->GetHealthPct() < MURU_VOID_SENTINEL_FINISH_HEALTH_PCT)
        return true;

    Unit* victim = voidSentinel->GetVictim();
    Player* player = victim ? victim->ToPlayer() : nullptr;
    return player && PlayerbotAI::IsTank(player);
}

bool IsMuruTargetAllowed(Player* bot, MuruTargetFacts const& facts, Unit* unit)
{
    if (!unit || !unit->IsAlive())
        return false;

    bool const isMuru = unit->GetEntry() == Id(SwpNpcs::NPC_MURU);
    if (!isMuru && facts.holdsStack &&
        !IsWithinStandardSpellRange(bot, unit, facts.standardSpellRange))
        return false;

    if (!isMuru && facts.isMelee && facts.darknessActive &&
        IsMeleeTargetInMuruDarkness(facts.targets.muru, unit))
    {
        return false;
    }

    switch (unit->GetEntry())
    {
        case Id(SwpNpcs::NPC_MURU):
        {
            if (!facts.isMuruPhase || facts.isMuruHeld)
                return false;
            return facts.isOtherRanged || facts.isShadowPriest || !facts.darknessActive;
        }
        case Id(SwpNpcs::NPC_ENTROPIUS):
            return true;
        case Id(SwpNpcs::NPC_VOID_SENTINEL):
        {
            if (!IsMuruVoidSentinelAttackable(unit))
                return false;
            if (facts.isShadowPriest)
                return !facts.isMuruPhase;
            return facts.isOtherRanged;
        }
        case Id(SwpNpcs::NPC_VOID_SPAWN):
            return facts.isOtherRanged;
        case Id(SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE):
        case Id(SwpNpcs::NPC_SHADOWSWORD_BERSERKER):
        {
            if (facts.isMelee && IsMuruAddInVoidSentinelPulse(unit, facts.targets.voidSentinels))
                return false;
            if (facts.isShadowPriest)
                return !facts.isMuruPhase;
            if (facts.isOtherRanged)
                return true;
            return facts.darknessActive || facts.isMuruHeld || !facts.isMuruPhase;
        }
        default:
            return false;
    }
}

Unit* GetBestMuruTarget(Player* bot, MuruTargetFacts const& facts, SwpNpcs npc)
{
    MuruEncounterTargets const& targets = facts.targets;
    std::vector<Unit*> const* adds = nullptr;
    switch (npc)
    {
        case SwpNpcs::NPC_MURU:
            return IsMuruTargetAllowed(bot, facts, targets.muru) ? targets.muru : nullptr;
        case SwpNpcs::NPC_ENTROPIUS:
            return IsMuruTargetAllowed(bot, facts, targets.entropius) ? targets.entropius : nullptr;
        case SwpNpcs::NPC_VOID_SENTINEL:
            adds = &targets.voidSentinels;
            break;
        case SwpNpcs::NPC_VOID_SPAWN:
            adds = &targets.voidSpawns;
            break;
        case SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE:
            adds = &targets.furyMages;
            break;
        case SwpNpcs::NPC_SHADOWSWORD_BERSERKER:
            adds = &targets.berserkers;
            break;
        default:
            return nullptr;
    }

    // Measured from the stack, not the bot, so bots don't wander far from it.
    Unit* best = nullptr;
    for (Unit* add : *adds)
    {
        bool const isNearer = !best ||
            add->GetExactDist2d(MURU_STACK_POSITION) < best->GetExactDist2d(MURU_STACK_POSITION);
        if (isNearer && IsMuruTargetAllowed(bot, facts, add))
            best = add;
    }

    return best;
}

Unit* SelectNearestMuruTarget(
    Unit* currentTarget, std::vector<Unit*> const& candidates, Position const& origin)
{
    Unit* selected = nullptr;
    if (std::ranges::find(candidates, currentTarget) != candidates.end())
        selected = currentTarget;

    for (Unit* candidate : candidates)
    {
        if (!candidate || selected == candidate)
            continue;

        if (!selected)
        {
            selected = candidate;
            continue;
        }

        if (candidate->GetExactDist2d(origin) + MURU_TARGET_SWITCH_MARGIN <
            selected->GetExactDist2d(origin))
        {
            selected = candidate;
        }
    }

    return selected;
}

Unit* FindMuruBerserkerToStun(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!HasMuruUnit(bot, SwpNpcs::NPC_SHADOWSWORD_BERSERKER))
        return nullptr;

    uint32 const spellId = GetBerserkerStunSpell(botAI);
    if (!spellId)
        return nullptr;

    return SelectNearestQualifying(
        botAI, bot, SwpNpcs::NPC_SHADOWSWORD_BERSERKER, GetSpellReach(bot, spellId),
        &IsFlurriedBerserker);
}

Unit* FindMuruFuryMageToInterrupt(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 const spellId = GetFuryMageInterruptSpell(bot);
    Unit* caster = bot->getClass() == CLASS_WARLOCK ? static_cast<Unit*>(bot->GetPet()) : bot;
    if (!spellId || !caster)
        return nullptr;

    return SelectNearestQualifying(
        botAI, caster, SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE, GetSpellReach(caster, spellId),
        &IsCastingFelFireball);
}

Unit* FindMuruFuryMageToSpellsteal(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_MAGE)
        return nullptr;

    return SelectNearestQualifying(
        botAI, bot, SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE,
        GetSpellReach(bot, Id(SwpSpells::SPELL_SPELLSTEAL)), &IsSpellFuryBuffedFuryMage);
}

// Disarm needs Defensive Stance.
uint32 GetReadyBerserkerDisarm(Player* bot)
{
    uint8 const botClass = bot->getClass();
    uint32 spellId = 0;
    if (botClass == CLASS_ROGUE)
        spellId = Id(SwpSpells::SPELL_DISMANTLE);
    else if (botClass == CLASS_WARRIOR && bot->GetShapeshiftForm() == FORM_DEFENSIVESTANCE)
        spellId = Id(SwpSpells::SPELL_DISARM);

    if (!spellId || !bot->HasSpell(spellId) || bot->GetSpellHistory()->HasCooldown(spellId))
        return 0;

    return spellId;
}

Unit* FindMuruBerserkerToDisarm(PlayerbotAI* botAI, uint32 disarm)
{
    if (!disarm)
        return nullptr;

    Player* bot = botAI->GetBot();
    auto const canDisarm = [&](Unit* unit)
    {
        return unit && unit->IsAlive() &&
            unit->GetEntry() == Id(SwpNpcs::NPC_SHADOWSWORD_BERSERKER) &&
            !unit->HasUnitState(UNIT_STATE_STUNNED) && !unit->HasUnitFlag(UNIT_FLAG_DISARMED) &&
            IsInSpellReach(bot, unit, disarm);
    };

    if (!PlayerbotAI::IsTank(bot))
    {
        Unit* currentTarget =
            botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        return canDisarm(currentTarget) ? currentTarget : nullptr;
    }

    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker->GetVictim() == bot && canDisarm(attacker))
            return attacker;
    }

    return nullptr;
}

Position const& GetAssignedVoidSentinelTankPosition(Unit* voidSentinel)
{
    ObjectGuid const sentinelGuid = voidSentinel->GetGUID();
    Position const& northPosition = MURU_VOID_SENTINEL_N_TANK_POSITION;
    Position const& eastPosition = MURU_VOID_SENTINEL_E_TANK_POSITION;

    auto& assignments = MuruState(voidSentinel->GetInstanceId()).voidSentinelTankAssignments;
    auto assignmentItr = assignments.find(sentinelGuid);
    if (assignmentItr == assignments.end())
    {
        float const northDistance = voidSentinel->GetExactDist2d(northPosition);
        float const eastDistance = voidSentinel->GetExactDist2d(eastPosition);

        uint8 const assignedIndex = northDistance <= eastDistance ? 0 : 1;
        assignmentItr = assignments.emplace(sentinelGuid, assignedIndex).first;
    }

    return assignmentItr->second == 0 ? northPosition : eastPosition;
}

bool IsTankingMuruVoidSentinel(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_VOID_SENTINEL))
            continue;

        Unit* voidSentinel = ResolveMuruEncounterTarget(botAI, guid);
        if (voidSentinel && voidSentinel->GetVictim() == bot)
            return true;
    }

    return false;
}

Creature* GetNearestMuruSingularity(Player* bot)
{
    Creature* nearest = nullptr;
    float nearestDistance = SINGULARITY_SEARCH_RADIUS;
    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_SINGULARITY))
            continue;

        Creature* singularity = ObjectAccessor::GetCreature(*bot, guid);
        if (!singularity || !singularity->IsAlive())
            continue;

        float const distance = bot->GetExactDist(singularity);
        if (distance <= nearestDistance)
        {
            nearestDistance = distance;
            nearest = singularity;
        }
    }

    return nearest;
}

std::vector<Creature*> GetMuruDarkFiends(PlayerbotAI* botAI)
{
    std::vector<Creature*> darkFiends;
    for (ObjectGuid const& guid : GetMuruUnits(botAI->GetBot()))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_DARK_FIEND))
            continue;

        Unit* unit = ResolveLivingUnit(botAI, guid);
        if (Creature* darkFiend = unit ? unit->ToCreature() : nullptr)
            darkFiends.push_back(darkFiend);
    }

    return darkFiends;
}

bool IsMuruDarkFiendInSpellReach(PlayerbotAI* botAI, uint32 spellId)
{
    Player* bot = botAI->GetBot();
    SpellReach const reach = GetSpellReach(bot, spellId);
    return std::ranges::any_of(GetMuruDarkFiends(botAI), [bot, &reach](Creature* darkFiend)
        { return IsInSpellReach(bot, darkFiend, reach); });
}

bool IsMuruVoidSentinelTankedByOther(Player* bot, Unit* unit)
{
    if (!unit || unit->GetEntry() != Id(SwpNpcs::NPC_VOID_SENTINEL))
        return false;

    Unit* victim = unit->GetVictim();
    Player* player = victim ? victim->ToPlayer() : nullptr;
    return player && player != bot && PlayerbotAI::IsTank(player);
}

bool IsMuruVoidZoneNear(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_DARKNESS))
            continue;

        Unit* voidZone = ResolveLivingUnit(botAI, guid);
        if (voidZone && bot->GetExactDist(voidZone) < GetMuruVoidZoneClearance(voidZone))
            return true;
    }

    return false;
}

bool IsMuruDarkFiendNear(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return std::ranges::any_of(GetMuruDarkFiends(botAI), [bot](Creature* darkFiend)
        { return bot->GetExactDist(darkFiend) < DARK_FIEND_CLEARANCE; });
}

// The nearest position clear of every void zone and Dark Fiend that the bot can reach in a straight
// line, in 16 directions out to MURU_CLEAR_POSITION_SEARCH_RADIUS.
bool TryGetMuruClearPosition(PlayerbotAI* botAI, Position& destination)
{
    Player* bot = botAI->GetBot();

    std::vector<std::pair<Position, float>> hazards;
    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_DARKNESS))
            continue;

        if (Unit* voidZone = ResolveLivingUnit(botAI, guid))
            hazards.emplace_back(voidZone->GetPosition(), GetMuruVoidZoneClearance(voidZone));
    }

    for (Creature* darkFiend : GetMuruDarkFiends(botAI))
        hazards.emplace_back(darkFiend->GetPosition(), DARK_FIEND_CLEARANCE);

    auto const isClear = [&hazards](float x, float y)
    {
        return std::ranges::none_of(hazards, [x, y](std::pair<Position, float> const& hazard)
            { return hazard.first.GetExactDist2d(x, y) < hazard.second; });
    };

    constexpr uint8 directionCount = 16;
    constexpr float directionStep = 2.0f * static_cast<float>(M_PI) / directionCount;
    constexpr float ringStep = 1.0f;
    constexpr uint8 ringCount = static_cast<uint8>(MURU_CLEAR_POSITION_SEARCH_RADIUS / ringStep);

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();

    for (uint8 ring = 1; ring <= ringCount; ++ring)
    {
        float const distance = ring * ringStep;
        for (uint8 direction = 0; direction < directionCount; ++direction)
        {
            float const angle = direction * directionStep;
            float const x = botX + std::cos(angle) * distance;
            float const y = botY + std::sin(angle) * distance;
            if (!isClear(x, y))
                continue;

            float stepX = 0.0f;
            float stepY = 0.0f;
            float stepZ = 0.0f;
            if (!CanTakeStepTowards(bot, x, y, distance, stepX, stepY, stepZ) ||
                !isClear(stepX, stepY))
            {
                continue;
            }

            destination = Position(stepX, stepY, bot->GetPositionZ());
            return true;
        }
    }

    return false;
}

float GetSingularityClearance(Player* bot, Unit* entropius)
{
    return entropius && entropius->GetVictim() == bot ?
        SINGULARITY_TANK_CLEARANCE : SINGULARITY_CLEARANCE;
}

Creature* FindAvailableVoidSpawnForEnslave(PlayerbotAI* botAI)
{
    uint32 const enslaveDemon =
        botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "enslave demon")->Get();
    if (!enslaveDemon)
        return nullptr;

    Player* bot = botAI->GetBot();
    SpellReach const reach = GetSpellReach(bot, enslaveDemon);

    Creature* bestSpawn = nullptr;
    float closestDistance = std::numeric_limits<float>::max();

    for (ObjectGuid const& guid : GetMuruUnits(bot))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_VOID_SPAWN))
            continue;

        Unit* unit = ResolveMuruEncounterTarget(botAI, guid);
        if (!unit || !IsInSpellReach(bot, unit, reach))
            continue;

        Creature* creature = unit->ToCreature();
        if (!creature)
            continue;

        float const distance = bot->GetExactDist2d(unit);
        if (distance >= closestDistance)
            continue;

        bestSpawn = creature;
        closestDistance = distance;
    }

    return bestSpawn;
}

Creature* GetEnslavedVoidSpawn(Player* bot)
{
    Unit* charm = bot->GetCharm();
    if (!charm || !charm->IsAlive() || charm->GetEntry() != Id(SwpNpcs::NPC_VOID_SPAWN))
        return nullptr;

    return charm->ToCreature();
}

// Shared encounter state

MuruEncounterState& MuruState(uint32 instanceId)
{
    std::optional<MuruEncounterState>& state = SwpState(instanceId).muru;
    if (!state)
        state.emplace();

    return *state;
}

MuruEncounterState* FindMuruState(uint32 instanceId)
{
    SwpInstanceState* state = FindSwpState(instanceId);
    return state && state->muru ? &*state->muru : nullptr;
}

}
