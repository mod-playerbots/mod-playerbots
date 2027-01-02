/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BTHelpers.h"
#include "CellImpl.h"
#include "DynamicObject.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "ThreatHelpers.h"
#include "ThreatManager.h"
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <list>
#include <mutex>
#include <string_view>
#include <tuple>

using namespace EncounterHelpers;

namespace BtHelpers
{

// Shared

namespace
{

std::mutex btStateMutex;
std::unordered_map<uint32, BtInstanceState> btStates;

constexpr std::string_view BossName(BtBosses boss)
{
    switch (boss)
    {
        case BtBosses::DATA_HIGH_WARLORD_NAJENTUS:
            return "high warlord naj'entus";
        case BtBosses::DATA_SUPREMUS:
            return "supremus";
        case BtBosses::DATA_SHADE_OF_AKAMA:
            return "shade of akama";
        case BtBosses::DATA_TERON_GOREFIEND:
            return "teron gorefiend";
        case BtBosses::DATA_GURTOGG_BLOODBOIL:
            return "gurtogg bloodboil";
        case BtBosses::DATA_RELIQUARY_OF_SOULS:
            return "reliquary of the lost";
        case BtBosses::DATA_MOTHER_SHAHRAZ:
            return "mother shahraz";
        // The Illidari Council is absent because its boss AI is a controller that is never on a
        // threat list. GetBtBoss resolves Gathios for it instead.
        case BtBosses::DATA_ILLIDAN_STORMRAGE:
            return "illidan stormrage";
        default:
            return {};
    }
}

// True until holdMs after the pull is recorded, so also before it is.
bool IsPullHoldWindowActive(Player* bot, uint32 holdMs)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    return !state || !state->bossPullMs || GetMSTimeDiffToNow(*state->bossPullMs) < holdMs;
}

} // end anonymous namespace (Shared)

Unit* GetBtBoss(Player* bot, BtBosses boss)
{
    if (!IsBossInProgress(bot, MAP_BLACK_TEMPLE, Id(boss)))
        return nullptr;

    // The Council has no single boss unit, and Empyreal Balance shares the members' health, so
    // Gathios's health percentage is used to represent the Council's as a whole.
    if (boss == BtBosses::DATA_ILLIDARI_COUNCIL)
        return GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);

    return FindThreatTarget(bot, BossName(boss));
}

// The pull hold times for the boss in progress, if it has any.
std::optional<BtPullHold> GetBtPullHold(Player* bot)
{
    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_BLACK_TEMPLE);
    if (!bossId)
        return std::nullopt;

    auto const it = std::ranges::find(
        BT_PULL_HOLDS, static_cast<BtBosses>(*bossId), &BtPullHold::boss);
    if (it == BT_PULL_HOLDS.end())
        return std::nullopt;

    return *it;
}

bool IsAssistTankPullHoldActive(Player* bot)
{
    std::optional<BtPullHold> const hold = GetBtPullHold(bot);
    return hold && hold->assistTankMs && PlayerbotAI::IsAssistTank(bot) &&
        IsPullHoldWindowActive(bot, hold->assistTankMs);
}

bool IsDpsPullHoldActive(Player* bot)
{
    return IsPetPullHoldActive(bot) && !PlayerbotAI::IsTank(bot);
}

// This covers every bot's pets, including a tank's.
bool IsPetPullHoldActive(Player* bot)
{
    std::optional<BtPullHold> const hold = GetBtPullHold(bot);
    return hold && IsPullHoldWindowActive(bot, hold->dpsMs);
}

// The hunter bot's place in group order among the living hunter bots (0 = first, 1 = second, etc.)
uint8 GetHunterBotIndex(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    uint8 index = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot)
            break;

        if (member && member->IsAlive() && bot->IsInMap(member) &&
            member->getClass() == CLASS_HUNTER && GET_PLAYERBOT_AI(member))
        {
            ++index;
        }
    }

    return index;
}

uint32 GetAuraElapsedMs(Aura const* aura)
{
    return aura ? static_cast<uint32>(aura->GetMaxDuration() - aura->GetDuration()) : 0;
}

// Turn the bot to the unit unless the unit is already in a 90° arc in front of the bot.
void FaceUnit(Player* bot, Unit* unit)
{
    if (unit && !bot->HasInArc(static_cast<float>(M_PI) / 2.0f, unit))
        bot->SetFacingTo(bot->GetAngle(unit));
}

// Trash

namespace
{

// When each Reaver's last Spell Absorption began, by instance. This is not in BtInstanceState,
// because BtResetInstance runs every second outside encounters.
std::unordered_map<uint32, std::unordered_map<ObjectGuid, uint32>> reaverAbsorptionStartMs;

bool IsMagicDamageSpell(SpellInfo const* spellInfo)
{
    return (spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) &&
        (spellInfo->DmgClass == SPELL_DAMAGE_CLASS_MAGIC ||
         spellInfo->DmgClass == SPELL_DAMAGE_CLASS_NONE);
}

// Check a spell and the spells it triggers. Spell Absorption's charge proc ignores DoT ticks and
// triggered spells without NOT_A_PROC. A dummy effect that can hit an enemy counts, because a
// script casts the real spell after it (e.g., Holy Shock, which heals or damages by target).
bool CanBuildChaoticCharge(SpellInfo const* spellInfo, bool triggered, uint8 depth, bool& area)
{
    constexpr uint8 maxDepth = 3;
    if (!spellInfo || depth > maxDepth)
        return false;

    bool const canProc = !triggered || spellInfo->HasAttribute(SPELL_ATTR3_NOT_A_PROC);
    bool builds = false;
    for (SpellEffectInfo const& effect : spellInfo->Effects)
    {
        uint32 triggerSpell = 0;
        switch (effect.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_HEALTH_LEECH:
            case SPELL_EFFECT_POWER_BURN:
            {
                if (canProc && IsMagicDamageSpell(spellInfo))
                {
                    builds = true;
                    area |= effect.IsTargetingArea() || effect.ChainTarget > 1;
                }
                break;
            }
            // Wands: magic class, with the school taken from the wand.
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            {
                if (canProc && spellInfo->DmgClass == SPELL_DAMAGE_CLASS_MAGIC)
                    builds = true;
                break;
            }
            case SPELL_EFFECT_DUMMY:
            {
                if (!IsMagicDamageSpell(spellInfo))
                    break;

                if (effect.IsTargetingArea())
                {
                    builds = true;
                    area = true;
                }
                else if (effect.TargetA.GetTarget() == TARGET_UNIT_TARGET_ENEMY ||
                    effect.TargetA.GetTarget() == TARGET_UNIT_TARGET_ANY)
                {
                    builds = true;
                }
                break;
            }
            case SPELL_EFFECT_TRIGGER_SPELL:
            case SPELL_EFFECT_TRIGGER_MISSILE:
            {
                triggerSpell = effect.TriggerSpell;
                break;
            }
            case SPELL_EFFECT_APPLY_AURA:
            case SPELL_EFFECT_PERSISTENT_AREA_AURA:
            {
                if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_TRIGGER_SPELL ||
                    effect.ApplyAuraName == SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE)
                {
                    triggerSpell = effect.TriggerSpell;
                }
                break;
            }
            default:
                break;
        }

        bool triggeredArea = false;
        if (triggerSpell && CanBuildChaoticCharge(
                sSpellMgr->GetSpellInfo(triggerSpell), true, depth + 1, triggeredArea))
        {
            builds = true;
            area |= triggeredArea;
        }
    }

    return builds;
}

} // end anonymous namespace (Trash)

// Grid search instead of attackers, which has a line of sight check. Sisters are often up stairs or
// around corners, which could delay the skull's application through attackers.
GuidVector FindSisterOfPleasureGuids(Player* bot)
{
    std::list<Creature*> sisters;
    bot->GetCreatureListWithEntryInGrid(
        sisters, Id(BtNpcs::NPC_SISTER_OF_PLEASURE), SISTER_OF_PLEASURE_SEARCH_RADIUS);

    GuidVector sisterGuids;
    for (Creature* sister : sisters)
        sisterGuids.push_back(sister->GetGUID());

    return sisterGuids;
}

Unit* GetLinkedSisterOfPain(Unit* pleasure)
{
    if (!pleasure || pleasure->GetEntry() != Id(BtNpcs::NPC_SISTER_OF_PLEASURE) ||
        !pleasure->IsAlive())
    {
        return nullptr;
    }

    Aura const* bonds = pleasure->GetAura(Id(BtSpells::SPELL_SHARED_BONDS));
    Unit* pain = bonds ? bonds->GetCaster() : nullptr;
    return pain && pain->IsAlive() ? pain : nullptr;
}

// Find a Sister of Pleasure that still has a living linked Sister of Pain. If a specific Sister of
// Pain is given, find only the Sister of Pleasure linked to her.
Unit* FindLinkedSisterOfPleasure(PlayerbotAI* botAI, Unit* pain)
{
    for (ObjectGuid const& sisterGuid :
         botAI->GetAiObjectContext()->GetValue<GuidVector>("sisters of pleasure")->RefGet())
    {
        Unit* sister = botAI->GetUnit(sisterGuid);
        Unit* linkedPain = GetLinkedSisterOfPain(sister);
        if (linkedPain && (!pain || linkedPain == pain))
            return sister;
    }

    return nullptr;
}

Unit* GetSkulledSisterOfPain(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    return GetLinkedSisterOfPain(
        ObjectAccessor::GetUnit(*bot, group->GetTargetIcon(RtiTargetValue::skullIndex)));
}

Unit* FindEngagedSisterOfPain(PlayerbotAI* botAI)
{
    Unit* currentTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    for (Unit* target : { botAI->GetBot()->GetVictim(), currentTarget })
    {
        if (target && target->GetEntry() == Id(BtNpcs::NPC_SISTER_OF_PAIN))
            return target;
    }

    return nullptr;
}

// Non-tanks leave a Sister of Pain alone while Shell of Pain is up, or while her linked Sister of
// Pleasure is alive and in the bot's line of sight ("attackers" has only enemies in sight).
bool IsSisterOfPainHeld(PlayerbotAI* botAI, Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->GetEntry() != Id(BtNpcs::NPC_SISTER_OF_PAIN))
        return false;

    if (unit->HasAura(Id(BtSpells::SPELL_SHELL_OF_PAIN)))
        return true;

    for (ObjectGuid const& guid :
         botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() == Id(BtNpcs::NPC_SISTER_OF_PLEASURE) &&
            GetLinkedSisterOfPain(botAI->GetUnit(guid)) == unit)
        {
            return true;
        }
    }

    return false;
}

// Where a pet on a held Sister of Pain goes: the Pleasure linked to her, else the owner's DPS
// target unless it is a held Pain too. Null if neither, and the pet waits passive.
Unit* GetSisterOfPainPetTarget(PlayerbotAI* botAI, Unit* pain, Creature* pet)
{
    if (!pet)
        return nullptr;

    Unit* target = FindLinkedSisterOfPleasure(botAI, pain);
    if (!target)
        target = botAI->GetAiObjectContext()->GetValue<Unit*>("dps target")->Get();

    if (!target || IsSisterOfPainHeld(botAI, target) || !pet->IsValidAttackTarget(target))
        return nullptr;

    return target;
}

GuidVector FindShadowmoonReaverGuids(PlayerbotAI* botAI)
{
    GuidVector reaverGuids;
    for (ObjectGuid const& attackerGuid :
         botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (attackerGuid.GetEntry() != Id(BtNpcs::NPC_SHADOWMOON_REAVER))
            continue;

        Unit* reaver = botAI->GetUnit(attackerGuid);
        if (reaver && reaver->IsAlive())
            reaverGuids.push_back(attackerGuid);
    }

    return reaverGuids;
}

// True while magic would risk building a Chaotic Charge: (1) during Spell Absorption, (2) before
// the first Spell Absorption is cast, and (3) in the margin before the earliest possible recast.
bool IsShadowmoonReaverUnsafeForMagic(Unit* unit)
{
    if (!unit || unit->GetEntry() != Id(BtNpcs::NPC_SHADOWMOON_REAVER) || !unit->IsAlive())
        return false;

    ObjectGuid const unitGuid = unit->GetGUID();
    uint32 const instanceId = unit->GetInstanceId();
    std::lock_guard lock(btStateMutex);
    if (Aura const* absorption = unit->GetAura(Id(BtSpells::SPELL_SPELL_ABSORPTION)))
    {
        // Multipliers call this too, so they can record the start. That is safe because the time is
        // read from the aura, so every bot records the same one.
        reaverAbsorptionStartMs[instanceId][unitGuid] = getMSTime() - GetAuraElapsedMs(absorption);
        return true;
    }

    auto const instanceIt = reaverAbsorptionStartMs.find(instanceId);
    if (instanceIt == reaverAbsorptionStartMs.end())
        return true;

    auto const it = instanceIt->second.find(unitGuid);
    if (it == instanceIt->second.end())
        return true;

    uint32 const sinceStartMs = GetMSTimeDiffToNow(it->second);
    return sinceStartMs < REAVER_ABSORPTION_DURATION_MS ||
        sinceStartMs >= REAVER_ABSORPTION_MIN_RECAST_MS - REAVER_MAGIC_MARGIN_MS;
}

bool IsAnyShadowmoonReaverUnsafeForMagic(PlayerbotAI* botAI)
{
    auto const& reavers =
        botAI->GetAiObjectContext()->GetValue<GuidVector>("shadowmoon reavers")->RefGet();
    for (ObjectGuid const& reaverGuid : reavers)
    {
        if (IsShadowmoonReaverUnsafeForMagic(botAI->GetUnit(reaverGuid)))
            return true;
    }

    return false;
}

// Erase the Spell Absorption timing of Reavers that are dead or despawned.
bool PruneShadowmoonReaverAbsorptionStarts(Player* bot)
{
    std::lock_guard lock(btStateMutex);
    auto const reaversIt = reaverAbsorptionStartMs.find(bot->GetInstanceId());
    if (reaversIt == reaverAbsorptionStartMs.end())
        return false;

    bool const pruned = std::erase_if(
        reaversIt->second,
        [bot](auto const& entry)
        {
            Unit* reaver = ObjectAccessor::GetUnit(*bot, entry.first);
            return !reaver || !reaver->IsAlive();
        }) > 0;

    if (reaversIt->second.empty())
        reaverAbsorptionStartMs.erase(reaversIt);

    return pruned;
}

ChaoticChargeReach GetChaoticChargeReach(SpellInfo const* spellInfo)
{
    bool area = false;
    if (!CanBuildChaoticCharge(spellInfo, false, 0, area))
        return ChaoticChargeReach::None;

    return area ? ChaoticChargeReach::Area : ChaoticChargeReach::Target;
}

// Imps, water elementals, succubi, and felhunters, whose attacks build Chaotic Charge.
bool IsChargeBuildingPet(Unit* unit)
{
    if (!unit)
        return false;

    switch (unit->GetEntry())
    {
        case NPC_IMP:
        case NPC_FELHUNTER:
        case NPC_SUCCUBUS:
        case NPC_WATER_ELEMENTAL_TEMP:
        case NPC_WATER_ELEMENTAL_PERM:
            return true;
        default:
            return false;
    }
}

Unit* FindPetTargetOtherThanReaver(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    auto const isAllowed = [bot](Unit* unit)
    {
        return unit && unit->IsAlive() && unit->GetEntry() != Id(BtNpcs::NPC_SHADOWMOON_REAVER) &&
            bot->IsValidAttackTarget(unit);
    };

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    if (isAllowed(currentTarget))
        return currentTarget;

    for (ObjectGuid const& attackerGuid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        Unit* unit = botAI->GetUnit(attackerGuid);
        if (isAllowed(unit))
            return unit;
    }

    return nullptr;
}

// High Warlord Naj'entus

namespace
{

bool IsValidSpineRemover(Player* bot, ObjectGuid remover)
{
    Player* player = ObjectAccessor::GetPlayer(*bot, remover);
    return player && player->IsAlive() && !IsNajentusImpaled(player);
}

bool CanThrowNajentusSpine(Player* player)
{
    return player && player->IsAlive() && !IsNajentusImpaled(player) &&
        player->HasItemCount(Id(BtItems::ITEM_NAJENTUS_SPINE));
}

std::vector<NajentusSpineAssignment> const* FindNajentusSpineAssignments(uint32 instanceId)
{
    BtInstanceState const* state = FindBtState(instanceId);
    return state && state->najentusSpineAssignments ? &*state->najentusSpineAssignments : nullptr;
}

} // end anonymous namespace (High Warlord Naj'entus)

bool IsNajentusImpaled(Player* player)
{
    return player && player->IsAlive() && player->HasAura(Id(BtSpells::SPELL_IMPALING_SPINE));
}

Player* FindNajentusUnassignedImpaledPlayer(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    auto const* assignments = FindNajentusSpineAssignments(bot->GetInstanceId());
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !IsNajentusImpaled(member))
            continue;

        bool const isAssigned = assignments && std::ranges::any_of(
            *assignments, [bot, member](NajentusSpineAssignment const& assignment)
            {
                return assignment.impaled == member->GetGUID() &&
                    IsValidSpineRemover(bot, assignment.remover);
            });
        if (!isAssigned)
            return member;
    }

    return nullptr;
}

Player* FindNajentusSpineRemover(Player* bot, Player* impaled)
{
    Group* group = bot->GetGroup();
    if (!group || !impaled)
        return nullptr;

    auto const* assignments = FindNajentusSpineAssignments(bot->GetInstanceId());

    Player* remover = nullptr;
    float closestDist = std::numeric_limits<float>::max();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == impaled || !member->IsAlive() || !bot->IsInMap(member) ||
            !GET_PLAYERBOT_AI(member) || PlayerbotAI::IsTank(member) || IsNajentusImpaled(member))
        {
            continue;
        }

        bool const isAlreadyRemover = assignments && std::ranges::any_of(
            *assignments, [member](NajentusSpineAssignment const& assignment)
            { return assignment.remover == member->GetGUID(); });
        if (isAlreadyRemover)
            continue;

        float const dist = member->GetExactDist2d(impaled);
        if (dist < closestDist)
        {
            closestDist = dist;
            remover = member;
        }
    }

    return remover;
}

Player* GetNajentusImpaledPlayerToFree(Player* bot)
{
    auto const* assignments = FindNajentusSpineAssignments(bot->GetInstanceId());
    if (!assignments)
        return nullptr;

    for (NajentusSpineAssignment const& assignment : *assignments)
    {
        if (assignment.remover != bot->GetGUID())
            continue;

        Player* impaled = ObjectAccessor::GetPlayer(*bot, assignment.impaled);
        return IsNajentusImpaled(impaled) ? impaled : nullptr;
    }

    return nullptr;
}

bool IsNajentusSpineThrower(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    return state && state->najentusSpineThrower == bot->GetGUID();
}

Player* GetNajentusSpineThrower(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    if (!state || !state->najentusSpineThrower)
        return nullptr;

    Player* thrower = ObjectAccessor::GetPlayer(*bot, *state->najentusSpineThrower);
    return CanThrowNajentusSpine(thrower) ? thrower : nullptr;
}

Player* FindNajentusSpineThrower(Player* bot, Unit* najentus)
{
    Group* group = bot->GetGroup();
    if (!group || !najentus)
        return nullptr;

    Player* thrower = nullptr;
    float closestDist = std::numeric_limits<float>::max();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member) ||
            !CanThrowNajentusSpine(member))
        {
            continue;
        }

        float const dist = member->GetExactDist2d(najentus);
        if (dist < closestDist)
        {
            closestDist = dist;
            thrower = member;
        }
    }

    return thrower;
}

bool IsNajentusSpineInFlight(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    return state && state->najentusSpineThrowMs &&
        GetMSTimeDiffToNow(*state->najentusSpineThrowMs) < NAJENTUS_HURL_SPINE_FLIGHT_MS;
}

// Supremus

namespace
{

float GetSupremusHazardRadius(SupremusHazard const& hazard, SupremusHazardZone zone)
{
    return zone == SupremusHazardZone::Damage ? hazard.damageRadius : hazard.safeRadius;
}

} // end anonymous namespace (Supremus)

bool IsSupremusKitePhase(Unit* supremus)
{
    return supremus && supremus->HasAura(Id(BtSpells::SPELL_SNARE_SELF));
}

// Get the seconds left before Supremus fixates again, counted from the start of the kite phase.
// Nothing records the fixate itself, so the 10s schedule is measured from the phase change marked
// by Snare Self. Its apply time is epoch seconds, so it is compared with GameTime::GetGameTime(),
// not getMSTime (counts from server start) or GetAuraElapsedMs (needs a duration, and Snare Self is
// permanent). The extra second covers the whole-second reading and errs toward caution.
float GetSupremusFixateTimeRemaining(Unit* supremus)
{
    if (!supremus)
        return 0.0f;

    Aura const* snareSelf = supremus->GetAura(Id(BtSpells::SPELL_SNARE_SELF));
    if (!snareSelf)
        return 0.0f;

    int64 const elapsedSeconds =
        GameTime::GetGameTime().count() - static_cast<int64>(snareSelf->GetApplyTime());
    int64 const remaining = std::min(
        SUPREMUS_FIXATE_INTERVAL_SECONDS,
        SUPREMUS_FIXATE_INTERVAL_SECONDS + 1 - elapsedSeconds % SUPREMUS_FIXATE_INTERVAL_SECONDS);

    return static_cast<float>(remaining);
}

float GetSupremusCatchDistance(Player* bot, Unit& supremus)
{
    return supremus.GetMeleeRange(bot) + SUPREMUS_KITE_SAFETY_MARGIN;
}

bool CanSupremusCatchStandingBot(Player* bot, Unit* supremus)
{
    if (!supremus)
        return false;

    float const closing = supremus->GetSpeed(MOVE_RUN) * GetSupremusFixateTimeRemaining(supremus);
    return supremus->GetExactDist2d(bot) - closing < GetSupremusCatchDistance(bot, *supremus);
}

// The volcano is visible for 30s, but its eruption deals damage for only the first 18s.
bool IsSupremusVolcanoErupting(Unit* volcano)
{
    return volcano && volcano->IsAlive() && volcano->HasAura(Id(BtSpells::SPELL_VOLCANIC_GEYSER));
}

std::vector<SupremusHazard> FindSupremusHazards(Player* bot)
{
    std::vector<SupremusHazard> hazards;

    std::list<Creature*> volcanoes;
    bot->GetCreatureListWithEntryInGrid(
        volcanoes, Id(BtNpcs::NPC_SUPREMUS_VOLCANO), SUPREMUS_HAZARD_SEARCH_RADIUS);
    for (Creature* volcano : volcanoes)
    {
        if (IsSupremusVolcanoErupting(volcano))
        {
            hazards.push_back({
                volcano->GetPosition(), SUPREMUS_VOLCANO_HAZARD_RADIUS,
                SUPREMUS_VOLCANO_CLEARANCE, true });
        }
    }

    for (Position const& patch : GetDynamicObjectPositions(
             bot, SUPREMUS_HAZARD_SEARCH_RADIUS, Id(BtSpells::SPELL_MOLTEN_FLAME_PATCH)))
    {
        hazards.push_back(
            { patch, SUPREMUS_MOLTEN_FLAME_HAZARD_RADIUS, SUPREMUS_MOLTEN_FLAME_CLEARANCE,
              false });
    }

    return hazards;
}

std::vector<SupremusHazard> const& GetSupremusHazards(PlayerbotAI* botAI)
{
    return botAI->GetAiObjectContext()
        ->GetValue<std::vector<SupremusHazard>>("supremus hazards")->RefGet();
}

bool IsInSupremusHazard(
    std::vector<SupremusHazard> const& hazards, float x, float y, SupremusHazardZone zone,
    float margin)
{
    for (SupremusHazard const& hazard : hazards)
    {
        if (hazard.position.GetExactDist2d(x, y) < GetSupremusHazardRadius(hazard, zone) + margin)
            return true;
    }

    return false;
}

// Get where a straight line from a position enters and exits a hazard, in yd along the line.
// (dx, dy) is the line's direction, 1 yd long. A distance is negative if that point is behind the
// position. Return false if the line misses the hazard.
bool GetSupremusHazardCrossing(
    SupremusHazard const& hazard, SupremusHazardZone zone, Position const& from, float dx,
    float dy, float& entryDistance, float& exitDistance)
{
    float const radius = GetSupremusHazardRadius(hazard, zone);
    float const offsetX = from.GetPositionX() - hazard.position.GetPositionX();
    float const offsetY = from.GetPositionY() - hazard.position.GetPositionY();
    float const along = offsetX * dx + offsetY * dy;
    float const outside = offsetX * offsetX + offsetY * offsetY - radius * radius;
    float const discriminant = along * along - outside;
    if (discriminant <= 0.0f)
        return false;

    float const root = std::sqrt(discriminant);
    entryDistance = -along - root;
    exitDistance = -along + root;
    return true;
}

float GetLineLengthInSupremusHazards(
    std::vector<SupremusHazard> const& hazards, Position const& from, Position const& to,
    SupremusHazardZone zone)
{
    float const length = from.GetExactDist2d(to);
    if (length <= 0.0f)
        return 0.0f;

    float const dx = (to.GetPositionX() - from.GetPositionX()) / length;
    float const dy = (to.GetPositionY() - from.GetPositionY()) / length;
    float total = 0.0f;
    for (SupremusHazard const& hazard : hazards)
    {
        float entryDistance;
        float exitDistance;
        if (!GetSupremusHazardCrossing(hazard, zone, from, dx, dy, entryDistance, exitDistance))
            continue;

        float const enter = std::max(0.0f, entryDistance);
        float const exit = std::min(length, exitDistance);
        if (exit > enter)
            total += exit - enter;
    }

    return total;
}

// With Divine Shield or Dispersion up, a bot may move through fire but not stop in it.
bool CanMoveThroughSupremusFire(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_PALADIN:
            return bot->HasAura(Id(BtSpells::SPELL_DIVINE_SHIELD));
        case CLASS_PRIEST:
            return bot->HasAura(Id(BtSpells::SPELL_DISPERSION));
        default:
            return false;
    }
}

bool IsSupremusReachBlockedByFire(PlayerbotAI* botAI, Unit* target, float range)
{
    Player* bot = botAI->GetBot();
    // Standard reach doesn't break channels, so the reach around fire doesn't either.
    if (CanMoveThroughSupremusFire(bot) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return false;

    if (!target || !target->IsAlive() || bot->IsWithinCombatRange(target, range))
        return false;

    // Check for fire on the straight line toward the target, up to 1 yd inside range. Standard
    // reach would stop just before that.
    constexpr float rangeInset = 1.0f;
    float const stopDistance =
        range + bot->GetCombatReach() + target->GetCombatReach() - rangeInset;
    float const distance = bot->GetExactDist2d(target);
    if (distance <= stopDistance)
        return false;

    float const ratio = stopDistance / distance;
    Position const stop(
        target->GetPositionX() + (bot->GetPositionX() - target->GetPositionX()) * ratio,
        target->GetPositionY() + (bot->GetPositionY() - target->GetPositionY()) * ratio,
        bot->GetPositionZ());

    float const underFire = GetLineLengthInSupremusHazards(
        GetSupremusHazards(botAI), bot->GetPosition(), stop, SupremusHazardZone::Safe);
    return underFire > 0.0f;
}

// The target of SupremusReachAroundFireAction, which is the "party member to heal" for a healer and
// the current target for other bots.
Unit* GetSupremusFireBlockedReachTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const isHealer = PlayerbotAI::IsHeal(bot);
    Unit* target = botAI->GetAiObjectContext()
        ->GetValue<Unit*>(isHealer ? "party member to heal" : "current target")->Get();
    float range;
    if (isHealer)
        range = botAI->GetRange("heal");
    else if (PlayerbotAI::IsRanged(bot))
        range = GetStandardSpellRange(botAI);
    else
        range = sPlayerbotAIConfig.MeleeDistance;

    return IsSupremusReachBlockedByFire(botAI, target, range) ? target : nullptr;
}

// Shade of Akama

// Only the adds that must be prioritized to complete the encounter: Channelers, then Sorcerers.
GuidVector FindShadeOfAkamaAddGuids(Player* bot)
{
    GuidVector guids = FindCreatureGuidsAround(
        bot, SHADE_OF_AKAMA_SPAWN_POSITION, SHADE_OF_AKAMA_ADD_SEARCH_RADIUS,
        { Id(BtNpcs::NPC_ASHTONGUE_CHANNELER), Id(BtNpcs::NPC_ASHTONGUE_SORCERER) });

    std::ranges::sort(guids, [](ObjectGuid const& first, ObjectGuid const& second)
    {
        bool const isFirstChanneler = first.GetEntry() == Id(BtNpcs::NPC_ASHTONGUE_CHANNELER);
        bool const isSecondChanneler = second.GetEntry() == Id(BtNpcs::NPC_ASHTONGUE_CHANNELER);
        return isFirstChanneler != isSecondChanneler ? isFirstChanneler : first < second;
    });

    return guids;
}

// Empty while the bot is outside Shade's evade boundary.
GuidVector const& GetShadeOfAkamaAdds(Player* bot)
{
    static GuidVector const none;
    if (bot->GetPositionX() < SHADE_OF_AKAMA_BOUNDARY_MIN_X ||
        bot->GetPositionX() > SHADE_OF_AKAMA_BOUNDARY_MAX_X ||
        bot->GetPositionY() < SHADE_OF_AKAMA_BOUNDARY_MIN_Y ||
        bot->GetPositionY() > SHADE_OF_AKAMA_BOUNDARY_MAX_Y)
    {
        return none;
    }

    return GetInstanceObjectList(
        BtState(bot->GetInstanceId()).shadeOfAkamaAdds, SHADE_OF_AKAMA_ADD_CACHE_INTERVAL_MS, bot,
        FindShadeOfAkamaAddGuids);
}

Unit* GetShadeOfAkamaKillTarget(PlayerbotAI* botAI)
{
    for (ObjectGuid const& guid : GetShadeOfAkamaAdds(botAI->GetBot()))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive())
            return unit;
    }

    return nullptr;
}

// Melee DPS and DPS priests, shadow or holy, focus on the Channelers and Sorcerers while the rest
// of the raid handles the other adds.
bool ShouldFocusShadeOfAkamaAdds(Player* bot)
{
    return PlayerbotAI::IsDps(bot) &&
        (PlayerbotAI::IsMelee(bot) || bot->getClass() == CLASS_PRIEST);
}

// Teron Gorefiend

// A creature casting from a script records no spell cooldown, and no global cooldown either if the
// cast is triggered (the third argument of CastSpell, passed as true below). Both are therefore
// applied here from the spell data. False if the cast fails.
bool CastVengefulSpiritSpell(Unit* spirit, Unit* target, uint32 spellId)
{
    if (!spirit || !target)
        return false;

    static constexpr std::array spiritSpells = {
        Id(BtSpells::SPELL_SPIRIT_STRIKE),
        Id(BtSpells::SPELL_SPIRIT_LANCE),
        Id(BtSpells::SPELL_SPIRIT_CHAINS),
        Id(BtSpells::SPELL_SPIRIT_VOLLEY),
        Id(BtSpells::SPELL_SPIRIT_SHIELD),
    };

    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo || spirit->GetSpellHistory()->HasCooldown(spellId) ||
        spirit->CastSpell(target, spellId, true) != SPELL_CAST_OK)
    {
        return false;
    }

    if (uint32 const cooldown = std::max(spellInfo->RecoveryTime, spellInfo->CategoryRecoveryTime))
        spirit->GetSpellHistory()->AddCooldown(spellId, 0, Milliseconds(cooldown));

    for (uint32 const spiritSpellId : spiritSpells)
    {
        if (!spirit->GetSpellHistory()->HasCooldown(spiritSpellId))
        {
            spirit->GetSpellHistory()->AddCooldown(
                spiritSpellId, 0, Milliseconds(spellInfo->StartRecoveryTime));
        }
    }

    return true;
}

// The search is around the tank position because a bot that controls a spirit leaves its own body
// in the far corner, out of line of sight of Teron. The standard attackers list is built around the
// bot's body, so it misses Constructs near Teron.
GuidVector FindShadowyConstructGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, GOREFIEND_TANK_POSITION, GOREFIEND_CONSTRUCT_SEARCH_RADIUS,
        { Id(BtNpcs::NPC_SHADOWY_CONSTRUCT) });
}

GuidVector const& GetShadowyConstructGuids(Player* bot)
{
    return GetInstanceObjectList(
        BtState(bot->GetInstanceId()).gorefiendConstructs,
        GOREFIEND_CONSTRUCT_CACHE_INTERVAL_MS, bot, FindShadowyConstructGuids);
}

// Gurtogg Bloodboil

namespace
{

// The Fel Rage target is excluded because Gurtogg's rage ends 2s before the target's aura does, and
// until it does, the target is held at the tank position, too close to be one of the 5 farthest.
std::vector<std::vector<Player*>> GetGurtoggRangedRotationGroups(Player* bot)
{
    std::vector<std::vector<Player*>> groups(GURTOGG_ROTATION_GROUP_COUNT);
    Group* group = bot->GetGroup();
    if (!group)
        return groups;

    size_t count = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            !GET_PLAYERBOT_AI(member) || !PlayerbotAI::IsRanged(member) ||
            IsGurtoggFelRageTarget(member))
        {
            continue;
        }

        groups[count / GURTOGG_ROTATION_GROUP_SIZE].push_back(member);
        if (++count == GURTOGG_ROTATION_GROUP_COUNT * GURTOGG_ROTATION_GROUP_SIZE)
            break;
    }

    return groups;
}

// Next soakers: the group hit longest ago, determined by the lowest mean Bloodboil time left.
std::vector<Player*> FindGurtoggBloodboilSoakers(Player* bot)
{
    std::vector<std::vector<Player*>> const groups = GetGurtoggRangedRotationGroups(bot);
    std::vector<Player*> const* soakers = nullptr;
    float lowestMeanRemaining = 0.0f;
    for (std::vector<Player*> const& group : groups)
    {
        if (group.empty())
            continue;

        int32 totalRemaining = 0;
        for (Player* member : group)
        {
            Aura const* bloodboil = member->GetAura(Id(BtSpells::SPELL_BLOODBOIL));
            if (!bloodboil)
                continue;

            if (GetAuraElapsedMs(bloodboil) >= GURTOGG_ROTATION_DELAY_MS)
                totalRemaining += bloodboil->GetDuration();
        }

        float const meanRemaining = static_cast<float>(totalRemaining) / group.size();
        if (!soakers || meanRemaining < lowestMeanRemaining)
        {
            soakers = &group;
            lowestMeanRemaining = meanRemaining;
        }
    }

    return soakers ? *soakers : std::vector<Player*>{};
}

} // end anonymous namespace (Gurtogg Bloodboil)

Position const& GetGurtoggBloodboilPosition(Player* bot)
{
    std::vector<Player*> const soakers = FindGurtoggBloodboilSoakers(bot);
    bool const isSoaker = std::ranges::find(soakers, bot) != soakers.end();
    return isSoaker ? GURTOGG_SOAKER_POSITION : GURTOGG_RANGED_POSITION;
}

Player* GetGurtoggFelRageTarget(Unit* gurtogg)
{
    if (!gurtogg || !gurtogg->HasAura(Id(BtSpells::SPELL_BOSS_FEL_RAGE)))
        return nullptr;

    Player* victim = gurtogg->GetVictim() ? gurtogg->GetVictim()->ToPlayer() : nullptr;
    return victim && IsGurtoggFelRageTarget(victim) ? victim : nullptr;
}

bool IsGurtoggFelRageTarget(Player* player)
{
    return player && player->HasAura(Id(BtSpells::SPELL_PLAYER_FEL_RAGE));
}

Position GetGurtoggFelRageMeleePosition(Player* bot, Unit& gurtogg, Unit& felRageTarget)
{
    float const axisAngle = gurtogg.GetAngle(&felRageTarget);
    float relativeAngle = Position::NormalizeOrientation(gurtogg.GetAngle(bot) - axisAngle);
    if (relativeAngle > static_cast<float>(M_PI))
        relativeAngle -= 2.0f * static_cast<float>(M_PI);

    float angle = axisAngle + static_cast<float>(M_PI);
    if (std::fabs(relativeAngle) < static_cast<float>(M_PI_2))
    {
        float const side = relativeAngle >= 0.0f ? 1.0f : -1.0f;
        angle = axisAngle + side * GURTOGG_FEL_RAGE_MELEE_SIDE_ANGLE;
    }

    return Position(
        gurtogg.GetPositionX() + GURTOGG_FEL_RAGE_MELEE_DISTANCE * std::cos(angle),
        gurtogg.GetPositionY() + GURTOGG_FEL_RAGE_MELEE_DISTANCE * std::sin(angle),
        bot->GetPositionZ());
}

float FindGurtoggSecondTankThreat(Player* bot)
{
    Unit* gurtogg = GetBtBoss(bot, BtBosses::DATA_GURTOGG_BLOODBOIL);
    if (!gurtogg)
        return 0.0f;

    float highestThreat = 0.0f;
    float secondThreat = 0.0f;
    for (ThreatReference const* ref : gurtogg->GetThreatMgr().GetUnsortedThreatList())
    {
        if (!ref->IsAvailable())
            continue;

        Unit* victim = ref->GetVictim();
        Player* player = victim ? victim->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || !PlayerbotAI::IsTank(player))
            continue;

        float const threat = ref->GetThreat();
        if (threat > highestThreat)
        {
            secondThreat = highestThreat;
            highestThreat = threat;
        }
        else if (threat > secondThreat)
        {
            secondThreat = threat;
        }
    }

    return secondThreat;
}

// Non-tanks other than healers should stay under GURTOGG_THREAT_HOLD_RATIO of the second tank's
// threat, except during Fel Rage, when bots cannot gain threat.
bool IsGurtoggThreatHoldActive(PlayerbotAI* botAI, Unit* gurtogg)
{
    if (!gurtogg)
        return false;

    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) ||
        bot->HasAura(Id(BtSpells::SPELL_INSIGNIFICANCE)))
    {
        return false;
    }

    float const secondTankThreat =
        botAI->GetAiObjectContext()->GetValue<float>("gurtogg bloodboil second tank threat")->Get();
    if (secondTankThreat <= 0.0f)
        return false;

    return gurtogg->GetThreatMgr().GetThreat(bot) >=
        secondTankThreat * GURTOGG_THREAT_HOLD_RATIO;
}

// The rectangle is a space in which bots can be given a randomized (by GUID) position. There are
// two rectangles drawn, one for the 5 Bloodboil soakers and the other for other ranged bots.
bool IsInGurtoggRectangle(Position const& point, Position const& center)
{
    float const angle = center.GetAngle(&GURTOGG_TANK_POSITION);
    float const dX = point.GetPositionX() - center.GetPositionX();
    float const dY = point.GetPositionY() - center.GetPositionY();
    float const depth = dX * std::cos(angle) + dY * std::sin(angle);
    float const width = -dX * std::sin(angle) + dY * std::cos(angle);
    return std::fabs(depth) <= GURTOGG_RANGED_HALF_DEPTH &&
        std::fabs(width) <= GURTOGG_RANGED_HALF_WIDTH;
}

// This function actually assigns the position. The rectangle approach is way overbaked for
// executing the strategy, but the result is intended to create realism by making bot positioning
// seem more random and natural (within required bounds).
Position GetBotPointInGurtoggRectangle(Player* bot, Position const& center)
{
    constexpr float edgeInset = 0.5f;

    uint64 hash = bot->GetGUID().GetRawValue() + 0x9E3779B97F4A7C15ULL;
    hash = (hash ^ (hash >> 30)) * 0xBF58476D1CE4E5B9ULL;
    hash = (hash ^ (hash >> 27)) * 0x94D049BB133111EBULL;
    hash ^= hash >> 31;
    float const widthFraction = static_cast<float>(hash & 0xFFFF) / 0xFFFF * 2.0f - 1.0f;
    float const depthFraction = static_cast<float>((hash >> 32) & 0xFFFF) / 0xFFFF * 2.0f - 1.0f;

    float const angle = center.GetAngle(&GURTOGG_TANK_POSITION);
    float const width = widthFraction * (GURTOGG_RANGED_HALF_WIDTH - edgeInset);
    float const depth = depthFraction * (GURTOGG_RANGED_HALF_DEPTH - edgeInset);
    float x = center.GetPositionX() + depth * std::cos(angle) - width * std::sin(angle);
    float y = center.GetPositionY() + depth * std::sin(angle) + width * std::cos(angle);
    float z = bot->GetPositionZ();

    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(
            bot, center.GetPositionX(), center.GetPositionY(), bot->GetPositionZ(), x, y, z))
    {
        return Position(center.GetPositionX(), center.GetPositionY(), bot->GetPositionZ());
    }

    return Position(x, y, bot->GetPositionZ());
}

// Reliquary of Souls

namespace
{

constexpr std::string_view EssenceName(BtNpcs essence)
{
    switch (essence)
    {
        case BtNpcs::NPC_ESSENCE_OF_SUFFERING:
            return "essence of suffering";
        case BtNpcs::NPC_ESSENCE_OF_DESIRE:
            return "essence of desire";
        case BtNpcs::NPC_ESSENCE_OF_ANGER:
            return "essence of anger";
        default:
            return {};
    }
}

} // end anonymous namespace (Reliquary of Souls)

// Null until the essence is in combat, about 4s after it emerges.
Unit* GetReliquaryEssence(Player* bot, BtNpcs essence)
{
    return FindThreatTarget(bot, EssenceName(essence));
}

// A defeated essence stays on threat lists while it returns to the Reliquary with 1 HP.
bool IsReliquaryEssenceAttackable(Unit* essence)
{
    return essence && !essence->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
}

// Essence of Suffering ignores threat, so hunters misdirect only Desire and Anger.
Unit* GetReliquaryMisdirectTarget(Player* bot)
{
    for (BtNpcs entry : { BtNpcs::NPC_ESSENCE_OF_DESIRE, BtNpcs::NPC_ESSENCE_OF_ANGER })
    {
        Unit* essence = GetReliquaryEssence(bot, entry);
        if (essence && essence->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
            return essence;
    }

    return nullptr;
}

// The distance from Suffering that the bot should move to, or nothing if it is already in position.
std::optional<float> GetSufferingMoveDistance(Player* bot, Unit* suffering)
{
    if (!suffering)
        return std::nullopt;

    float const distance = bot->GetExactDist2d(suffering);
    if (PlayerbotAI::IsTank(bot) && bot->GetHealthPct() > SUFFERING_TANK_MIN_HEALTH_PCT)
    {
        if (distance > SUFFERING_TANK_MAX_DISTANCE)
            return SUFFERING_TANK_DISTANCE;
    }
    else if (PlayerbotAI::IsMelee(bot))
    {
        if (distance < SUFFERING_MELEE_MIN_DISTANCE)
            return SUFFERING_MELEE_DISTANCE;
    }
    else if (distance < SUFFERING_RANGED_DISTANCE)
    {
        return SUFFERING_RANGED_DISTANCE;
    }

    return std::nullopt;
}

// Mother Shahraz

// Melee DPS wait under the south statue while this is true.
bool IsShahrazBeingPositioned(Unit* shahraz)
{
    if (!shahraz || shahraz->GetHealthPct() < SHAHRAZ_MELEE_ENGAGE_HEALTH_PCT)
        return false;

    Unit* victim = shahraz->GetVictim();
    return !victim || victim->GetExactDist2d(SHAHRAZ_TANK_POSITION) > SHAHRAZ_POSITIONED_DISTANCE;
}

// Illidari Council

namespace
{

constexpr std::string_view CouncilMemberName(BtNpcs member)
{
    switch (member)
    {
        case BtNpcs::NPC_GATHIOS_THE_SHATTERER:
            return "gathios the shatterer";
        case BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR:
            return "high nethermancer zerevor";
        case BtNpcs::NPC_LADY_MALANDE:
            return "lady malande";
        case BtNpcs::NPC_VERAS_DARKSHADOW:
            return "veras darkshadow";
        default:
            return {};
    }
}

// If an obstacle or a ledge is in the way, CheckCollisionAndGetValidCoords can still return true,
// with the point moved back to it. That could leave the point in a patch, so a point that moved is
// rejected.
bool CanMoveStraightTo(Player* bot, Position const& point)
{
    constexpr float clampTolerance = 0.5f;
    float x = point.GetPositionX();
    float y = point.GetPositionY();
    float z = point.GetPositionZ();

    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(
            bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z))
    {
        return false;
    }

    return point.GetExactDist2d(x, y) <= clampTolerance;
}

// Search rings of 16 points each around the center for the safe point closest to the bot. The bot
// must also be able to move straight to it.
template <typename SafetyCheck>
bool FindRingPosition(
    Player* bot, Position const& center, std::initializer_list<float> radii,
    SafetyCheck const& isSafe, Position& destination)
{
    constexpr uint8 pointsPerRing = 16;

    std::vector<Position> points;
    for (float radius : radii)
    {
        for (uint8 i = 0; i < pointsPerRing; ++i)
        {
            float const angle = 2.0f * static_cast<float>(M_PI) * i / pointsPerRing;
            points.emplace_back(
                center.GetPositionX() + radius * std::cos(angle),
                center.GetPositionY() + radius * std::sin(angle), bot->GetPositionZ());
        }
    }

    std::ranges::sort(points, {}, [bot](Position const& point)
    {
        return bot->GetExactDist2d(point);
    });

    auto const it = std::ranges::find_if(points, [&](Position const& point)
    {
        return isSafe(point) && CanMoveStraightTo(bot, point);
    });
    if (it == points.end())
        return false;

    destination = *it;
    return true;
}

bool IsGroupMemberNear(Player* bot, Position const& point, float radius)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && bot->IsInMap(member) &&
            member->GetExactDist2d(point) < radius)
        {
            return true;
        }
    }

    return false;
}

float GetCircleInterruptRange(Player* bot)
{
    return bot->getClass() == CLASS_MAGE ? COUNTERSPELL_RANGE : WIND_SHEAR_RANGE;
}

float GetMalandeInterruptRingRadius(Player* bot, Unit& malande)
{
    return GetCircleInterruptRange(bot) + bot->GetCombatReach() + malande.GetCombatReach() -
        CIRCLE_INTERRUPTER_RANGE_MARGIN;
}

float GetMalandeInterrupterTargetRange(PlayerbotAI* botAI)
{
    float const range = botAI->GetRange("spell");
    return botAI->GetBot()->getClass() == CLASS_SHAMAN ?
        range + ELEMENTAL_REACH_BONUS_RANGE : range;
}

Position GetMalandeInterruptRingPoint(Player* bot, Unit& malande, float angle)
{
    float const radius = GetMalandeInterruptRingRadius(bot, malande);
    return Position(
        malande.GetPositionX() + radius * std::cos(angle),
        malande.GetPositionY() + radius * std::sin(angle), bot->GetPositionZ());
}

// Whether a straight move toward the goal, ending stopDistance short of it, passes too close to
// Zerevor. A move that only leads away from him doesn't count, even if it starts close to him.
bool IsZerevorInTheWay(
    Unit* zerevor, Position const& start, Position const& goal, float stopDistance)
{
    if (!zerevor)
        return false;

    float const goalDistance = start.GetExactDist2d(goal);
    float const moveDistance = goalDistance - stopDistance;
    if (moveDistance <= 0.0f)
        return false;

    float const directionX = (goal.GetPositionX() - start.GetPositionX()) / goalDistance;
    float const directionY = (goal.GetPositionY() - start.GetPositionY()) / goalDistance;
    float const distanceToClosestPoint =
        (zerevor->GetPositionX() - start.GetPositionX()) * directionX +
        (zerevor->GetPositionY() - start.GetPositionY()) * directionY;
    if (distanceToClosestPoint <= 0.0f)
        return false;

    float const distance = std::min(distanceToClosestPoint, moveDistance);
    return zerevor->GetExactDist2d(
        start.GetPositionX() + directionX * distance,
        start.GetPositionY() + directionY * distance) < ZEREVOR_DETOUR_DISTANCE;
}

// Find what the bot has to move toward to do what it's trying to do, and how close it has to get.
// Return false if the bot is already in range or if another rule keeps it from moving there.
bool FindCouncilMoveGoal(PlayerbotAI* botAI, Unit* malande, Position& goal, float& stopDistance)
{
    Player* bot = botAI->GetBot();
    AiObjectContext* context = botAI->GetAiObjectContext();
    bool const isHealer = PlayerbotAI::IsHeal(bot);
    Unit* target = isHealer ?
        AI_VALUE(Unit*, "party member to heal") : AI_VALUE(Unit*, "current target");

    if (malande && IsCircleRangedInterrupter(bot))
    {
        if (IsInMalandeInterruptPosition(botAI, malande))
            return false;

        goal = GetMalandeInterruptRingPoint(
            bot, *malande, malande->GetAngle(target ? target : bot));
        stopDistance = 0.0f;
        return true;
    }

    if (!target)
        return false;

    if (PlayerbotAI::IsMelee(bot))
    {
        if (bot->IsWithinMeleeRange(target))
            return false;

        stopDistance = bot->GetMeleeRange(target);
    }
    else
    {
        // Only the mage tank's healer moves to heal the mage tank.
        if (isHealer && target == GetZerevorMageTank(bot) && !IsMageTankHealer(bot))
            return false;

        float const range = botAI->GetRange(isHealer ? "heal" : "spell");
        if (bot->IsWithinCombatRange(target, range + CONTACT_DISTANCE))
            return false;

        stopDistance = range + bot->GetCombatReach() + target->GetCombatReach();
    }

    goal = target->GetPosition();
    return true;
}

} // end anonymous namespace (Illidari Council)

// The Council members add the raid to their threat lists only at the pull, not every 5s like most
// bosses. So a resurrected bot can't find a member through its own threat list until it attacks or
// is attacked by that member, or casts on an ally in the fight. Being blind to some members can
// cause undesired behaviors (e.g., a bot attacks the wrong member because it doesn't see its
// assigned one). To solve this, on a miss for any member, we check groupmates' threat lists for it.
//
// This approach is cheap here only because the members share a health pool and die together. So if
// one is on a bot's threat list, all four are present, and the first living groupmate is likely to
// have all members on its list. In other council fights, where members die separately, misses are
// normal, and this approach would result in frequent inefficient full-raid scans.
Unit* GetIllidariCouncilMember(Player* bot, BtNpcs member)
{
    std::string_view const name = CouncilMemberName(member);
    if (Unit* unit = FindThreatTarget(bot, name))
        return unit;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* player = ref->GetSource();
        if (!player || player == bot || !player->IsAlive() || !bot->IsInMap(player))
            continue;

        if (Unit* unit = FindThreatTarget(player, name))
            return unit;
    }

    return nullptr;
}

IllidariCouncilMembers GetIllidariCouncilMembers(Player* bot)
{
    return {
        GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER),
        GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE),
        GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR),
        GetIllidariCouncilMember(bot, BtNpcs::NPC_VERAS_DARKSHADOW),
    };
}

bool IsVerasVanished(Unit* veras)
{
    return veras && veras->HasAura(Id(BtSpells::SPELL_VERAS_VANISH));
}

bool UpdateIllidariCouncilClassRoleAnnouncement(PlayerbotAI* botAI)
{
    BtInstanceState& state = BtState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAnnouncement(
        botAI, Id(BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR), ZEREVOR_SPAWN_POSITION,
        COUNCIL_CLASS_ROLE_ANNOUNCE_DISTANCE, COUNCIL_CLASS_ROLE_REARM_DISTANCE, {
            { ZEREVOR_MAGE_TANK_ROLE, state.zerevorMageTank },
        }, COUNCIL_CLASS_ROLE_ANNOUNCE_MIN_Z);
}

Player* GetZerevorMageTank(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    return state ? GetClassRolePlayer(bot, state->zerevorMageTank) : nullptr;
}

bool IsZerevorMageTank(Player* player)
{
    if (!player || player->getClass() != CLASS_MAGE)
        return false;

    BtInstanceState const* state = FindBtState(player->GetInstanceId());
    return state && IsClassRolePlayer(player, state->zerevorMageTank);
}

bool IsZerevorOnMageTank(Player* bot, Unit* zerevor)
{
    if (!zerevor)
        return false;

    Player* mageTank = GetZerevorMageTank(bot);
    return mageTank && zerevor->GetVictim() == mageTank;
}

int32 GetSpellCost(Player* bot, uint32 spellId)
{
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    return spellInfo ? spellInfo->CalcPowerCost(bot, spellInfo->GetSchoolMask()) : 0;
}

bool WouldSpendSpellstealReserve(Player* bot, uint32 spellId)
{
    int32 const cost = GetSpellCost(bot, spellId);
    if (cost <= 0)
        return false;

    int32 const reserve =
        SPELLSTEAL_RESERVE_CASTS * GetSpellCost(bot, Id(BtSpells::SPELL_SPELLSTEAL));
    return static_cast<int32>(bot->GetPower(POWER_MANA)) - cost < reserve;
}

bool IsMageTankHealer(Player* player)
{
    return player && PlayerbotAI::IsAssistHealOfIndex(player, 0, true);
}

bool IsGathiosTank(Player* player)
{
    return player && PlayerbotAI::IsTank(player) && PlayerbotAI::IsMainTank(player);
}

bool IsMalandeTank(Player* player)
{
    return player && PlayerbotAI::IsAssistTankOfIndex(player, 0, false);
}

bool IsVerasTank(Player* player)
{
    return player && PlayerbotAI::IsAssistTankOfIndex(player, 1, false);
}

bool IsIllidariCouncilDpsHoldActive(Player* bot)
{
    if (!IsIllidariCouncilPetHoldActive(bot))
        return false;

    return !IsGathiosTank(bot) && !IsMalandeTank(bot) && !IsVerasTank(bot) &&
        !IsZerevorMageTank(bot);
}

// The hold starts with the encounter and ends COUNCIL_DPS_WAIT_MS after the mechanic tracker
// records the pull. It covers every bot's pets, including the Zerevor mage tank's.
bool IsIllidariCouncilPetHoldActive(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    return !state || !state->councilDpsWaitStartMs ||
        GetMSTimeDiffToNow(*state->councilDpsWaitStartMs) < COUNCIL_DPS_WAIT_MS;
}

// Whether a council member the bot isn't attacking is within range of the bot or the target.
// Avenger's Shield and Death and Decay are centered on the target, which can be 30 yd from the bot.
bool IsAnotherCouncilMemberWithin(PlayerbotAI* botAI, Unit* target, float range)
{
    Player* bot = botAI->GetBot();
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* ownTarget = AI_VALUE(Unit*, "current target");
    IllidariCouncilMembers const members = GetIllidariCouncilMembers(bot);
    for (Unit* member : { members.gathios, members.malande, members.zerevor, members.veras })
    {
        if (!member || member == ownTarget)
            continue;

        if (bot->GetDistance(member) < range || (target && target->GetDistance(member) < range))
            return true;
    }

    return false;
}

// Melee can't approach the target if any part of its melee ring (plus padding) is in Arcane
// Explosion range.
bool IsTooCloseToZerevorForMelee(Player* bot, Unit* target, Unit* zerevor)
{
    if (!target || !zerevor)
        return false;

    float const clearance = ZEREVOR_ARCANE_EXPLOSION_CLEARANCE + bot->GetMeleeRange(target);
    return zerevor->GetExactDist2d(target) < clearance;
}

// Whether the bot is taking damage from a patch right now. For anything else, such as Malande or a
// point the bot could move to, use IsInCouncilPatch.
bool HasDangerousCouncilAura(Player* bot)
{
    static constexpr std::array dangerousAuras = {
        Id(BtSpells::SPELL_GATHIOS_CONSECRATION),
        Id(BtSpells::SPELL_ZEREVOR_BLIZZARD),
        Id(BtSpells::SPELL_ZEREVOR_FLAMESTRIKE),
    };

    for (uint32 aura : dangerousAuras)
    {
        if (bot->HasAura(aura))
            return true;
    }

    return false;
}

// Blizzard and Flamestrike are each on a 40s timer, 20s apart, and a patch lasts 12s, so only one
// of them is ever down at a time.
bool IsInZerevorPatch(Unit* zerevor, Position const& point, float margin)
{
    if (!zerevor)
        return false;

    static constexpr std::array patchSpells = {
        Id(BtSpells::SPELL_ZEREVOR_BLIZZARD),
        Id(BtSpells::SPELL_ZEREVOR_FLAMESTRIKE),
    };

    for (uint32 spellId : patchSpells)
    {
        DynamicObject* patch = zerevor->GetDynObject(spellId);
        if (patch && patch->GetExactDist2d(point) < patch->GetRadius() + margin)
            return true;
    }

    return false;
}

bool IsInCouncilPatch(Position const& point, Unit* gathios, Unit* zerevor, float margin)
{
    DynamicObject* consecration = gathios ?
        gathios->GetDynObject(Id(BtSpells::SPELL_GATHIOS_CONSECRATION)) : nullptr;
    if (consecration && consecration->GetExactDist2d(point) < consecration->GetRadius() + margin)
        return true;

    return IsInZerevorPatch(zerevor, point, margin);
}

// Whether Malande is too close to Zerevor or in a patch, so all melee DPS leave her.
bool IsMalandeUnsafeForMelee(Unit* malande, Unit* gathios, Unit* zerevor)
{
    if (!malande)
        return false;

    if (zerevor && zerevor->GetExactDist2d(malande) < MALANDE_ZEREVOR_CLEARANCE)
        return true;

    return IsInCouncilPatch(*malande, gathios, zerevor);
}

bool FindZerevorAvoidPosition(Player* bot, Unit* gathios, Unit* zerevor, Position& destination)
{
    if (!zerevor)
        return false;

    auto const isSafe = [&](Position const& point)
    {
        return !IsInCouncilPatch(point, gathios, zerevor, COUNCIL_PATCH_MARGIN);
    };

    return FindRingPosition(bot, *zerevor, { ZEREVOR_AVOID_DISTANCE }, isSafe, destination);
}

bool IsZerevorInBotsWay(PlayerbotAI* botAI, Unit* malande, Unit* zerevor)
{
    Position goal;
    float stopDistance = 0.0f;
    return zerevor && FindCouncilMoveGoal(botAI, malande, goal, stopDistance) &&
        IsZerevorInTheWay(zerevor, botAI->GetBot()->GetPosition(), goal, stopDistance);
}

// Find the first point on the shorter way around Zerevor that isn't blocked by a patch. Bots use
// this if he is between them and their destination. If they moved straight toward it, they would
// be sent back out of Arcane Explosion range over and over.
bool FindWayAroundZerevor(
    PlayerbotAI* botAI, IllidariCouncilMembers const& members, Position& destination)
{
    Unit* zerevor = members.zerevor;
    Position goal;
    float stopDistance = 0.0f;
    if (!zerevor || !FindCouncilMoveGoal(botAI, members.malande, goal, stopDistance))
        return false;

    constexpr uint8 pointsPerRing = 16;

    Player* bot = botAI->GetBot();
    float const startAngle = zerevor->GetAngle(bot);
    uint8 fewestPoints = pointsPerRing;
    for (float direction : { 1.0f, -1.0f })
    {
        Position firstPoint;
        for (uint8 i = 1; i < fewestPoints; ++i)
        {
            float const angle =
                startAngle + direction * 2.0f * static_cast<float>(M_PI) * i / pointsPerRing;
            Position const point(
                zerevor->GetPositionX() + ZEREVOR_AVOID_DISTANCE * std::cos(angle),
                zerevor->GetPositionY() + ZEREVOR_AVOID_DISTANCE * std::sin(angle),
                bot->GetPositionZ());

            if (IsInCouncilPatch(point, members.gathios, zerevor, COUNCIL_PATCH_MARGIN))
                break;

            if (i == 1)
            {
                if (!CanMoveStraightTo(bot, point))
                    break;

                firstPoint = point;
            }

            if (!IsZerevorInTheWay(zerevor, point, goal, stopDistance))
            {
                destination = firstPoint;
                fewestPoints = i;
                break;
            }
        }
    }

    return fewestPoints < pointsPerRing;
}

// In healing range of the mage tank but out of reach of a Blizzard centered on it, out of Arcane
// Explosion range, and not standing in a patch.
bool IsMageTankHealerPositionSafe(Position const& point, Player* mageTank, Unit* zerevor)
{
    if (!mageTank || !zerevor)
        return false;

    float const toMageTank = mageTank->GetExactDist2d(point);
    if (toMageTank > MAGE_TANK_HEALER_MAX_DISTANCE || toMageTank < MAGE_TANK_HEALER_MIN_DISTANCE)
        return false;

    return zerevor->GetExactDist2d(point) >= ZEREVOR_ARCANE_EXPLOSION_CLEARANCE &&
        !IsInZerevorPatch(zerevor, point, COUNCIL_PATCH_MARGIN);
}

bool FindMageTankHealerPosition(
    Player* bot, Player* mageTank, Unit* zerevor, Position& destination)
{
    if (!mageTank || !zerevor)
        return false;

    auto const isSafe = [&](Position const& point)
    {
        return IsMageTankHealerPositionSafe(point, mageTank, zerevor) &&
            mageTank->IsWithinLOS(
                point.GetPositionX(), point.GetPositionY(), point.GetPositionZ());
    };

    // Both rings are inside the healer's minimum and maximum distances from the mage tank.
    return FindRingPosition(bot, *mageTank, { 16.0f, 24.0f }, isSafe, destination);
}

bool FindMalandeTankPosition(
    Player* bot, Unit* malande, Unit* gathios, Unit* zerevor, Position& destination)
{
    if (!malande)
        return false;

    auto const isSafe = [&](Position const& point)
    {
        return !IsInCouncilPatch(point, gathios, zerevor, COUNCIL_PATCH_MARGIN);
    };

    float const meleeRange = bot->GetMeleeRange(malande);
    return FindRingPosition(
        bot, *malande, { 0.5f * meleeRange, 0.85f * meleeRange }, isSafe, destination);
}

bool CanInterruptCircleOfHealing(Unit* malande)
{
    if (!malande)
        return false;

    Spell* circle =
        malande->FindCurrentSpellBySpellId(Id(BtSpells::SPELL_MALANDE_CIRCLE_OF_HEALING));
    return circle && circle->getState() == SPELL_STATE_PREPARING &&
        circle->GetCastTime() - circle->GetCastTimeRemaining() >= CIRCLE_OF_HEALING_REACTION_MS;
}

// Ranged interrupt only when melee is unable to (when Malande is under Blessing of Protection,
// is standing in a hazard patch, or is too close to Zerevor), and never when she is under Blessing
// of Spell Warding, which makes her immune to their interrupts.
bool ShouldRangedInterruptCircleOfHealing(Unit* malande, Unit* gathios, Unit* zerevor)
{
    if (!malande || malande->HasAura(Id(BtSpells::SPELL_GATHIOS_SPELL_WARDING)))
        return false;

    return malande->HasAura(Id(BtSpells::SPELL_GATHIOS_BLESSING_OF_PROTECTION)) ||
        IsMalandeUnsafeForMelee(malande, gathios, zerevor);
}

// Warlocks also interrupt but do so with felhunters, so they do not need special positioning.
bool IsCircleRangedInterrupter(Player* bot)
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_MAGE && botClass != CLASS_SHAMAN)
        return false;

    return PlayerbotAI::IsRangedDps(bot) && !IsZerevorMageTank(bot);
}

bool IsInMalandeInterruptPosition(PlayerbotAI* botAI, Unit* malande)
{
    if (!malande)
        return false;

    Player* bot = botAI->GetBot();
    if (!bot->IsWithinCombatRange(malande, GetCircleInterruptRange(bot)))
        return false;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = AI_VALUE(Unit*, "current target");
    float const targetRange = GetMalandeInterrupterTargetRange(botAI);
    if (!target || bot->IsWithinCombatRange(target, targetRange + CONTACT_DISTANCE))
        return true;

    // If no point is in range of both Malande and the bot's target, prefer Malande for interrupts.
    float const targetRadius = targetRange + bot->GetCombatReach() + target->GetCombatReach();
    return target->GetExactDist2d(malande) >=
        GetMalandeInterruptRingRadius(bot, *malande) + targetRadius;
}

bool FindMalandeInterruptPosition(
    PlayerbotAI* botAI, IllidariCouncilMembers const& members, Position& destination)
{
    Unit* malande = members.malande;
    if (!malande)
        return false;

    constexpr uint8 pointCount = 64;

    Player* bot = botAI->GetBot();
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = AI_VALUE(Unit*, "current target");
    float const targetRadius = target ?
        GetMalandeInterrupterTargetRange(botAI) + bot->GetCombatReach() + target->GetCombatReach() :
        0.0f;
    float const axisAngle = malande->GetAngle(target ? target : bot);

    auto const isClearOfHazards = [&](Position const& point)
    {
        return !IsInCouncilPatch(point, members.gathios, members.zerevor, COUNCIL_PATCH_MARGIN) &&
            (!members.zerevor || members.zerevor->GetExactDist2d(point) >= ZEREVOR_AVOID_DISTANCE);
    };

    std::vector<Position> candidates;
    for (uint8 i = 0; i < pointCount; ++i)
    {
        Position const point = GetMalandeInterruptRingPoint(
            bot, *malande, axisAngle + 2.0f * static_cast<float>(M_PI) * i / pointCount);
        if (isClearOfHazards(point) && (!target || target->GetExactDist(point) <= targetRadius))
            candidates.push_back(point);
    }

    std::ranges::sort(candidates, {}, [bot](Position const& point)
    {
        return bot->GetExactDist2d(point);
    });

    for (Position const& candidate : candidates)
    {
        if (IsZerevorInTheWay(members.zerevor, bot->GetPosition(), candidate, 0.0f) ||
            IsGroupMemberNear(bot, candidate, COUNCIL_RANGED_SPREAD_DISTANCE) ||
            !CanMoveStraightTo(bot, candidate) ||
            !malande->IsWithinLOS(
                candidate.GetPositionX(), candidate.GetPositionY(), candidate.GetPositionZ()))
        {
            continue;
        }

        destination = candidate;
        return true;
    }

    // If no point works, take the one closest to the bot's target, even if a groupmate is near it.
    Position const fallback = GetMalandeInterruptRingPoint(bot, *malande, axisAngle);
    if (!isClearOfHazards(fallback))
        return false;

    destination = fallback;
    return true;
}

// CanCastSpell accepts any spell a pet knows without checking range or cooldown, so check manually.
uint32 GetReadySpellLock(Creature* pet, Unit* target)
{
    if (!pet || !target || !pet->IsAlive() || pet->GetEntry() != NPC_FELHUNTER)
        return 0;

    static constexpr std::array spellLockRanks = {
        Id(BtSpells::SPELL_SPELL_LOCK_2),
        Id(BtSpells::SPELL_SPELL_LOCK_1),
    };

    for (uint32 spellLock : spellLockRanks)
    {
        if (!pet->HasSpell(spellLock))
            continue;

        if (pet->GetSpellHistory()->HasCooldown(spellLock) ||
            !IsInSpellReach(pet, target, spellLock) || !pet->IsWithinLOSInMap(target))
        {
            return 0;
        }

        return spellLock;
    }

    return 0;
}

// Felhunters stay on Malande for Spell Lock; other pets attack their master's target, or Gathios
// when the master has no target the pet can attack. Nothing during the pull hold.
Unit* GetCouncilPetTarget(PlayerbotAI* botAI, Creature* pet)
{
    Player* bot = botAI->GetBot();
    if (!pet || IsIllidariCouncilPetHoldActive(bot))
        return nullptr;

    if (pet->GetEntry() == NPC_FELHUNTER)
    {
        Unit* malande = GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
        return malande && pet->IsValidAttackTarget(malande) ? malande : nullptr;
    }

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* ownerTarget = AI_VALUE(Unit*, "current target");
    if (ownerTarget && ownerTarget->IsAlive() && pet->IsValidAttackTarget(ownerTarget))
        return ownerTarget;

    Unit* gathios = GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);
    return gathios && pet->IsValidAttackTarget(gathios) ? gathios : nullptr;
}

// Illidan Stormrage <The Betrayer>

namespace
{

// A point `distance` yd from Illidan and `angle` off the line from him through the grate center,
// positive toward the warlock tank's side.
Position GetDemonFormPoint(Position const& illidan, float distance, float angle)
{
    float const bearing = illidan.GetAngle(&ILLIDAN_GRATE_CENTER) - angle;
    return Position(
        illidan.GetPositionX() + distance * std::cos(bearing),
        illidan.GetPositionY() + distance * std::sin(bearing), illidan.GetPositionZ());
}

// One row of Demon Form positions, from highAngle down, each with its angle. They are 6 yd apart
// because Flame Burst burns everybody within 5 yd of each player. All are clear of Shadow Blast on
// the warlock tank. The limit of 36 yd from the grate center keeps them on the floor if Illidan is
// rooted near the center (the floor's closest edge is 37.7 yd away, due south).
std::vector<std::pair<float, Position>> GetDemonFormRow(
    Position const& illidan, Position const& warlockTankPosition, float distance, float highAngle,
    float lowAngle, bool halfStepIn)
{
    constexpr float slotSpacing = 6.0f;
    constexpr float maxCenterDistance = 36.0f;

    float const step = slotSpacing / distance;
    float const firstAngle = halfStepIn ? highAngle - step / 2.0f : highAngle;
    int32 const count = static_cast<int32>(std::floor((firstAngle - lowAngle) / step)) + 1;

    std::vector<std::pair<float, Position>> row;
    for (int32 i = 0; i < count; ++i)
    {
        float const angle = firstAngle - i * step;
        Position const point = GetDemonFormPoint(illidan, distance, angle);
        if (point.GetExactDist2d(warlockTankPosition) >= ILLIDAN_SHADOW_BLAST_CLEARANCE &&
            ILLIDAN_GRATE_CENTER.GetExactDist2d(point) <= maxCenterDistance)
        {
            row.emplace_back(angle, point);
        }
    }

    return row;
}

// Each list is in GUID order, with the first ahead of the second. The index wraps round slotCount,
// so in the unlikely event that there are more bots than available slots, they start stacking up.
int32 GetIllidanRosterIndex(
    std::vector<ObjectGuid> first, std::vector<ObjectGuid> second, ObjectGuid guid,
    size_t slotCount)
{
    std::ranges::sort(first, std::less{});
    std::ranges::sort(second, std::less{});
    first.insert(first.end(), second.begin(), second.end());

    auto const it = std::ranges::find(first, guid);
    if (it == first.end())
        return -1;

    size_t const index = static_cast<size_t>(std::distance(first.begin(), it));
    return static_cast<int32>(index % slotCount);
}

Player* FindFlameOfAzzinothTank(Player* bot, bool isEast)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member &&
            (isEast ? IsEastFlameOfAzzinothTank(member) : IsWestFlameOfAzzinothTank(member)))
        {
            return member;
        }
    }

    return nullptr;
}

} // end anonymous namespace (Illidan Stormrage)

// Illidan spawns right above the Illidari Council, so no announcement is made until the raid is on
// the stairs to the summit.
bool UpdateIllidanClassRoleAnnouncement(PlayerbotAI* botAI)
{
    BtInstanceState& state = BtState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAnnouncement(
        botAI, Id(BtNpcs::NPC_ILLIDAN_STORMRAGE), ILLIDAN_SPEECH_POSITION,
        ILLIDAN_CLASS_ROLE_ANNOUNCE_DISTANCE, ILLIDAN_CLASS_ROLE_REARM_DISTANCE, {
            { ILLIDAN_WARLOCK_TANK_ROLE, state.illidanWarlockTank },
        }, ILLIDAN_STAIRWELL_Z);
}

ObjectGuid GetIllidanWarlockTankGuid(Player* player)
{
    if (!player)
        return ObjectGuid::Empty;

    BtInstanceState const* state = FindBtState(player->GetInstanceId());
    return state ? GetClassRolePlayerGuid(state->illidanWarlockTank) : ObjectGuid::Empty;
}

Player* GetIllidanWarlockTank(Player* player)
{
    if (!player)
        return nullptr;

    BtInstanceState const* state = FindBtState(player->GetInstanceId());
    return state ? GetClassRolePlayer(player, state->illidanWarlockTank) : nullptr;
}

bool IsIllidanWarlockTank(Player* player)
{
    if (!player || player->getClass() != CLASS_WARLOCK)
        return false;

    BtInstanceState const* state = FindBtState(player->GetInstanceId());
    return state && IsClassRolePlayer(player, state->illidanWarlockTank);
}

bool IsIllidanTank(Player* player)
{
    return player && PlayerbotAI::IsTank(player) && PlayerbotAI::IsMainTank(player);
}

// Illidan, the Flames of Azzinoth, Blazes, Parasitic Shadowfiends, and the Eye Blast trigger.
GuidVector FindIllidanUnitGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, ILLIDAN_GRATE_CENTER, ILLIDAN_ADD_SEARCH_RADIUS, {
            Id(BtNpcs::NPC_ILLIDAN_STORMRAGE),
            Id(BtNpcs::NPC_FLAME_OF_AZZINOTH),
            Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND),
            Id(BtNpcs::NPC_ILLIDAN_DB_TARGET),
            Id(BtNpcs::NPC_BLAZE),
        });
}

GuidVector const& GetIllidanUnits(Player* bot)
{
    return GetInstanceObjectList(
        BtState(bot->GetInstanceId()).illidanUnits, ILLIDAN_UNIT_CACHE_INTERVAL_MS, bot,
        FindIllidanUnitGuids);
}

Creature* GetLivingIllidanUnit(Player* bot, BtNpcs npc)
{
    for (ObjectGuid const& guid : GetIllidanUnits(bot))
    {
        if (guid.GetEntry() != Id(npc))
            continue;

        Creature* unit = ObjectAccessor::GetCreature(*bot, guid);
        if (unit && unit->IsAlive())
            return unit;
    }

    return nullptr;
}

// The adds that aren't tanked. The Flames of Azzinoth are, so they don't count.
bool IsIllidanAdd(Unit* unit)
{
    if (!unit)
        return false;

    uint32 const entry = unit->GetEntry();
    return entry == Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND) || entry == Id(BtNpcs::NPC_SHADOW_DEMON);
}

bool IsIllidanSpeechInProgress(Player* bot)
{
    if (IsEncounterInProgress(bot, MAP_BLACK_TEMPLE) ||
        bot->GetExactDist(ILLIDAN_SPEECH_POSITION) > ILLIDAN_SPEECH_GATHER_DISTANCE)
    {
        return false;
    }

    Creature* illidan = GetLivingIllidanUnit(bot, BtNpcs::NPC_ILLIDAN_STORMRAGE);
    return illidan && illidan->getStandState() == UNIT_STAND_STATE_STAND &&
        illidan->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC) && !illidan->IsInCombat();
}

IllidanPhase GetIllidanPhase(Unit* illidan)
{
    if (!illidan)
        return IllidanPhase::None;

    if (illidan->GetHealth() == 1)
        return IllidanPhase::Dying;

    float const healthPct = illidan->GetHealthPct();
    if (illidan->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
    {
        if (healthPct <= ILLIDAN_PHASE_5_HEALTH_PCT)
            return IllidanPhase::MaievArrival;

        constexpr float landingPointTolerance = 0.2f;
        float x;
        float y;
        float z;
        bool const isLanding =
            illidan->GetExactDist2d(ILLIDAN_LANDING_POSITION) < landingPointTolerance ||
            (illidan->GetMotionMaster()->GetDestination(x, y, z) &&
             ILLIDAN_LANDING_POSITION.GetExactDist2d(x, y) < landingPointTolerance);

        return isLanding ? IllidanPhase::Landing : IllidanPhase::Flying;
    }

    if (healthPct > ILLIDAN_PHASE_2_HEALTH_PCT)
    {
        // Above 65% HP is phase 1 only if the tracker has recorded nothing but phase 1. Draw Soul
        // can be cast at liftoff, healing Illidan to over 65% for the duration of phase 2 and
        // causing him to enter phase 3 above 65% HP.
        BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
        bool const isPastInitial = state && state->illidanLastPhase &&
            *state->illidanLastPhase != IllidanPhase::Initial;
        if (!isPastInitial)
            return IllidanPhase::Initial;
    }

    if (illidan->HasAura(Id(BtSpells::SPELL_DEMON_FORM)) ||
        illidan->HasAura(Id(BtSpells::SPELL_DEMON_TRANSFORM_1)) ||
        illidan->HasAura(Id(BtSpells::SPELL_DEMON_TRANSFORM_2)) ||
        illidan->HasAura(Id(BtSpells::SPELL_DEMON_TRANSFORM_3)))
    {
        return IllidanPhase::Demon;
    }

    return healthPct > ILLIDAN_PHASE_5_HEALTH_PCT ? IllidanPhase::Grounded : IllidanPhase::Maiev;
}

// Phases 1, 3, and 5, while Illidan is on the ground, in humanoid form, and attacking.
bool IsIllidanHumanoid(IllidanPhase phase)
{
    return phase == IllidanPhase::Initial || phase == IllidanPhase::Grounded ||
        phase == IllidanPhase::Maiev;
}

// Written by the mechanic tracker, or at the Demon Form transform by a spell listener. True if the
// phase changed.
bool RecordIllidanPhase(uint32 instanceId, IllidanPhase phase)
{
    BtInstanceState& state = BtState(instanceId);
    if (state.illidanLastPhase == phase)
        return false;

    state.illidanPreviousPhase = state.illidanLastPhase.value_or(IllidanPhase::None);
    state.illidanLastPhase = phase;
    if (IsIllidanHumanoid(phase) || phase == IllidanPhase::Demon)
        state.illidanPhaseStartMs = getMSTime();
    else if (phase == IllidanPhase::Flying)
        ResetIfSet(state.illidanPhaseStartMs);

    if (phase != IllidanPhase::Flying)
        ResetIfSet(state.illidanFlamePhaseStartMs);

    ResetIfSet(state.illidanTankAggroPhase);
    return true;
}

// A phase that the mechanic tracker hasn't recorded yet counts as having just started.
bool IsIllidanPhaseStartWithin(Unit& illidan, IllidanPhase phase, uint32 durationMs)
{
    BtInstanceState const* state = FindBtState(illidan.GetInstanceId());
    return !state || state->illidanLastPhase != phase || !state->illidanPhaseStartMs ||
        GetMSTimeDiffToNow(*state->illidanPhaseStartMs) < durationMs;
}

IllidanPhase GetIllidanPhaseBefore(Unit* illidan, IllidanPhase phase)
{
    if (!illidan)
        return IllidanPhase::None;

    BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
    if (!state || !state->illidanLastPhase)
        return IllidanPhase::None;

    if (*state->illidanLastPhase != phase)
        return *state->illidanLastPhase;

    return state->illidanPreviousPhase.value_or(IllidanPhase::None);
}

bool IsIllidanDemonFormEnding(Unit* illidan, uint32 durationMs)
{
    if (!illidan)
        return false;

    BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
    if (!state || state->illidanLastPhase != IllidanPhase::Demon)
        return false;

    return state->illidanPhaseStartMs && GetMSTimeDiffToNow(*state->illidanPhaseStartMs) >=
        ILLIDAN_DEMON_FORM_DURATION_MS - durationMs;
}

IllidanDpsHold GetIllidanHoldWindow(Unit* illidan)
{
    if (!illidan)
        return IllidanDpsHold::None;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::Demon)
    {
        if (IsIllidanDemonFormEnding(illidan, ILLIDAN_DEMON_FORM_END_HOLD_MS))
            return IllidanDpsHold::DemonFormEnd;

        // A phase 5 form is already under 30%, so it gets the usual windows.
        float const healthPct = illidan->GetHealthPct();
        if (healthPct > ILLIDAN_PHASE_5_HEALTH_PCT &&
            healthPct <= ILLIDAN_DEMON_FORM_NO_PUSH_HEALTH_PCT)
        {
            return IllidanDpsHold::DemonFormNoPush;
        }

        return IsIllidanPhaseStartWithin(*illidan, phase, ILLIDAN_DEMON_FORM_DPS_WAIT_MS) ?
            IllidanDpsHold::DemonFormStart : IllidanDpsHold::None;
    }

    return IsIllidanHumanoid(phase) &&
        IsIllidanPhaseStartWithin(*illidan, phase, ILLIDAN_MAIN_TANK_PICKUP_MS) ?
        IllidanDpsHold::AfterReset : IllidanDpsHold::None;
}

IllidanDpsHold GetIllidanDpsHold(Player* bot, Unit* illidan)
{
    if (!illidan)
        return IllidanDpsHold::None;

    IllidanDpsHold const window = GetIllidanHoldWindow(illidan);
    if (window == IllidanDpsHold::DemonFormStart || window == IllidanDpsHold::DemonFormNoPush)
    {
        return IsIllidanWarlockTank(bot) ? IllidanDpsHold::None : window;
    }
    else if (window == IllidanDpsHold::AfterReset)
    {
        return IsIllidanTank(bot) ? IllidanDpsHold::None : window;
    }

    return window;
}

bool IsFlameOfAzzinothDpsHeld(Unit* illidan)
{
    if (!illidan)
        return false;

    BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
    return state && state->illidanFlamePhaseStartMs &&
        GetMSTimeDiffToNow(*state->illidanFlamePhaseStartMs) < ILLIDAN_FLAME_DPS_WAIT_MS;
}

// Each tank that should hold a creature must be its victim, with ILLIDAN_TANK_AGGRO_THREAT on it.
// Illidan: the main tank, or the warlock tank in Demon Form.
// Flame of Azzinoth: its assigned assist tank, or the other Flame's tank if its own is dead.
bool DoIllidanTanksHaveAggro(Player* bot, Unit* illidan, IllidanPhase phase)
{
    if (!illidan)
        return false;

    auto const hasAggro = [](Unit* creature, Player* tank)
    {
        ThreatManager const& threatManager = creature->GetThreatMgr();
        return threatManager.GetLastVictim() == tank &&
            threatManager.GetThreat(tank) >= ILLIDAN_TANK_AGGRO_THREAT;
    };

    switch (phase)
    {
        case IllidanPhase::Flying:
        {
            BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
            if (!state || !state->eastFlameGuid || !state->westFlameGuid)
                return false;

            for (bool const isEast : { true, false })
            {
                Creature* flame = illidan->GetMap()->GetCreature(
                    isEast ? *state->eastFlameGuid : *state->westFlameGuid);
                if (!flame || !flame->IsAlive())
                    continue;

                Player* tank = FindFlameOfAzzinothTank(bot, isEast);
                if (!tank || !tank->IsAlive())
                    tank = FindFlameOfAzzinothTank(bot, !isEast);

                if (tank && tank->IsAlive() && !hasAggro(flame, tank))
                    return false;
            }

            return true;
        }
        case IllidanPhase::Initial:
        case IllidanPhase::Grounded:
        case IllidanPhase::Maiev:
        {
            Player* mainTank = GetGroupMainTank(bot);
            return !mainTank || hasAggro(illidan, mainTank);
        }
        case IllidanPhase::Demon:
        {
            Player* warlockTank = GetIllidanWarlockTank(bot);
            return !warlockTank || hasAggro(illidan, warlockTank);
        }
        default:
            return false;
    }
}

// True from each phase change until the tracker sees the tanks have aggro, and through the landing
// and Maiev's arrival, but never at the pull or in the death scene.
bool IsIllidanTankAggroPending(Unit* illidan, IllidanPhase phase)
{
    if (!illidan)
        return false;

    if (phase == IllidanPhase::Landing || phase == IllidanPhase::MaievArrival)
        return true;

    if (phase == IllidanPhase::Initial || phase == IllidanPhase::Dying)
        return false;

    BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
    return !state || state->illidanTankAggroPhase != phase;
}

bool IsIllidanPickupPending(Player* bot, Unit* illidan)
{
    if (!illidan)
        return false;

    // Illidan lands 3.665s after reaching the landing point, and threat is reset 2.43s later.
    // Spells are not held until the landing, so it is possible for a heal to start right as he
    // lands and resolve right after the reset. I don't believe this is likely to be a problem (by
    // the time Illidan lands, the party should be topped up or close to it such that only fast
    // heals are being cast), but it is worth noting in case that comes up. HoTs are potentially
    // also an issue. If need be, bots can be made to "right-click" them off with aura removal.
    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::Landing)
        return !illidan->IsLevitating();

    if (phase != IllidanPhase::Grounded && phase != IllidanPhase::Maiev)
        return false;

    IllidanPhase const before = GetIllidanPhaseBefore(illidan, phase);
    if ((before != IllidanPhase::Landing && before != IllidanPhase::Demon) ||
        !IsIllidanPhaseStartWithin(*illidan, phase, ILLIDAN_MAIN_TANK_PICKUP_MS))
    {
        return false;
    }

    return !DoIllidanTanksHaveAggro(bot, illidan, phase);
}

// Single-target damage on a Shadowfiend or a Shadow Demon is permitted at all times.
bool IsIllidanPickupExemptTarget(Unit* target, bool isAoe)
{
    return !isAoe && IsIllidanAdd(target);
}

// After a threat reset, a channel cast before the hold continues to build threat. This often
// results in Illidan immediately killing the channeler before the main tank can pick him up. The
// main culprit is Evocation. So everybody other than the main tank should cancel a channel (other
// than single-target damage on an add).
bool IsIllidanPickupChannelHeld(Player* bot, Unit* illidan, Spell* channel)
{
    if (!illidan || !channel || !IsIllidanPickupPending(bot, illidan))
        return false;

    if (IsIllidanTank(bot))
        return false;

    return !IsIllidanPickupExemptTarget(
        channel->m_targets.GetUnitTarget(), channel->GetSpellInfo()->IsAffectingArea());
}

bool ShouldIllidanPetsBePassive(Player* bot, Unit* illidan)
{
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    return phase == IllidanPhase::Flying || phase == IllidanPhase::Demon ||
        (phase == IllidanPhase::Initial &&
         GetIllidanHoldWindow(illidan) == IllidanDpsHold::AfterReset) ||
        IsIllidanPickupPending(bot, illidan);
}

// Return true if a mage, paladin, or rogue can use Ice Block, Divine Shield, or Cloak of Shadows
// now. The global cooldown is left out, because a bot held only by it can cast a moment later.
bool CanCastSelfImmunity(Player* bot)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || !bot->HasSpell(spellId) || bot->GetSpellHistory()->HasCooldown(spellId))
        return false;

    // Forbearance blocks Divine Shield, and Hypothermia Ice Block.
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    return spellInfo &&
        !(spellInfo->ExcludeCasterAuraSpell && bot->HasAura(spellInfo->ExcludeCasterAuraSpell));
}

bool IsOnlineOnIllidanThreatList(Unit* illidan, Player* bot)
{
    if (illidan) // I prefer an early return, but that produces a Sonar false positive...
    {
        for (ThreatReference const* ref : illidan->GetThreatMgr().GetUnsortedThreatList())
        {
            if (ref->GetVictim() == bot)
                return ref->IsOnline();
        }
    }

    return false;
}

// The point's angle from the grate center: 0 north, increasing counterclockwise.
float GetGrateAngle(Position const& position)
{
    return ILLIDAN_GRATE_CENTER.GetAngle(&position);
}

Position GetRingPoint(float angle, float radius)
{
    return Position(
        ILLIDAN_GRATE_CENTER.GetPositionX() + radius * std::cos(angle),
        ILLIDAN_GRATE_CENTER.GetPositionY() + radius * std::sin(angle),
        ILLIDAN_GRATE_CENTER.GetPositionZ());
}

Position GetIllidanSettlePosition(Unit& illidan)
{
    float const radius = ILLIDAN_GRATE_CENTER.GetExactDist2d(&illidan) + ILLIDAN_TANK_OFFSET;
    return GetRingPoint(GetGrateAngle(illidan), radius);
}

Position GetClosestPointOnSegment(
    Position const& start, Position const& end, Position const& point)
{
    float const dx = end.GetPositionX() - start.GetPositionX();
    float const dy = end.GetPositionY() - start.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;
    if (lengthSq <= 0.0f)
        return start;

    float const along = std::clamp(
        ((point.GetPositionX() - start.GetPositionX()) * dx +
         (point.GetPositionY() - start.GetPositionY()) * dy) / lengthSq, 0.0f, 1.0f);

    return Position(
        start.GetPositionX() + along * dx, start.GetPositionY() + along * dy, start.GetPositionZ());
}

Position GetGrateSlot(size_t slot)
{
    if (slot == 0)
        return ILLIDAN_GRATE_CENTER;

    constexpr float fullCircle = 2.0f * static_cast<float>(M_PI);

    if (slot <= ILLIDAN_GRATE_INNER_SLOT_COUNT)
    {
        float const angle =
            fullCircle * static_cast<float>(slot - 1) / ILLIDAN_GRATE_INNER_SLOT_COUNT;
        return GetRingPoint(angle, ILLIDAN_GRATE_INNER_RADIUS);
    }

    float const angle = fullCircle *
        (static_cast<float>(slot - 1 - ILLIDAN_GRATE_INNER_SLOT_COUNT) + 0.5f) /
        ILLIDAN_GRATE_OUTER_SLOT_COUNT;

    return GetRingPoint(angle, ILLIDAN_GRATE_OUTER_RADIUS);
}

DemonFormLayout GetDemonFormLayout(Unit& illidan)
{
    constexpr float degree = static_cast<float>(M_PI) / 180.0f;
    // Float values for the arrays are exact 2D distances from Illidan.
    // Ranged DPS, in spell reach of him.
    constexpr std::array frontRows = { 25.2f, 31.0f };
    // Healers, then melee, behind the ranged DPS.
    constexpr std::array rearRows = { 36.8f, 42.6f };
    static_assert(frontRows.size() == rearRows.size());
    constexpr float frontHighAngle = 40.0f * degree;
    constexpr float rearHighAngle = 60.0f * degree;
    constexpr float lowAngle = -90.0f * degree;

    DemonFormLayout layout;
    layout.warlockTankPosition = GetDemonFormPoint(
        illidan, ILLIDAN_WARLOCK_POSITION_DISTANCE, ILLIDAN_WARLOCK_POSITION_ANGLE);
    layout.mainTankPickupPosition = GetDemonFormPoint(
        illidan, ILLIDAN_PICKUP_POSITION_DISTANCE, ILLIDAN_PICKUP_POSITION_ANGLE);
    layout.mainTankStepInPosition = GetDemonFormPoint(
        illidan, ILLIDAN_STEP_IN_POSITION_DISTANCE, ILLIDAN_PICKUP_POSITION_ANGLE);

    std::vector<std::pair<float, Position>> front;
    std::vector<std::pair<float, Position>> rear;
    for (size_t i = 0; i < frontRows.size(); ++i)
    {
        std::vector<std::pair<float, Position>> const frontRow = GetDemonFormRow(
            illidan, layout.warlockTankPosition, frontRows[i], frontHighAngle, lowAngle,
            i % 2 == 1);
        front.insert(front.end(), frontRow.begin(), frontRow.end());

        std::vector<std::pair<float, Position>> const rearRow = GetDemonFormRow(
            illidan, layout.warlockTankPosition, rearRows[i], rearHighAngle, lowAngle,
            i % 2 == 1);
        rear.insert(rear.end(), rearRow.begin(), rearRow.end());
    }

    std::ranges::stable_sort(front, std::ranges::greater{}, &std::pair<float, Position>::first);
    if (front.size() > ILLIDAN_DEMON_RANGED_DPS_SLOT_COUNT)
        front.resize(ILLIDAN_DEMON_RANGED_DPS_SLOT_COUNT);

    for (std::pair<float, Position> const& slot : front)
        layout.rangedDpsSlots.push_back(slot.second);

    std::ranges::stable_sort(rear, std::ranges::greater{}, &std::pair<float, Position>::first);
    for (size_t i = 0; i < rear.size(); ++i)
    {
        if (i < ILLIDAN_HEALER_SLOT_COUNT)
            layout.healerSlots.push_back(rear[i].second);
        else if (i < ILLIDAN_HEALER_SLOT_COUNT + ILLIDAN_MELEE_SLOT_COUNT)
            layout.meleeSlots.push_back(rear[i].second);
    }

    return layout;
}

// Phases 3 and 5: healers first, then ranged DPS. Phase 4: ranged DPS other than the warlock tank.
int32 GetIllidanRangedIndex(Player* player, size_t slotCount, bool inDemonForm)
{
    if (!player)
        return -1;

    Group* group = player->GetGroup();
    if (!group || slotCount == 0)
        return -1;

    ObjectGuid const warlockTankGuid =
        inDemonForm ? GetIllidanWarlockTankGuid(player) : ObjectGuid::Empty;

    std::vector<ObjectGuid> healers;
    std::vector<ObjectGuid> rangedDps;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !player->IsInMap(member) || !GET_PLAYERBOT_AI(member))
            continue;

        ObjectGuid const guid = member->GetGUID();
        if (guid == warlockTankGuid)
            continue;

        if (PlayerbotAI::IsHeal(member))
        {
            if (!inDemonForm)
                healers.push_back(guid);
        }
        else if (PlayerbotAI::IsRanged(member))
        {
            rangedDps.push_back(guid);
        }
    }

    return GetIllidanRosterIndex(healers, rangedDps, player->GetGUID(), slotCount);
}

int32 GetIllidanHealerIndex(Player* bot, size_t slotCount)
{
    Group* group = bot->GetGroup();
    if (!group || slotCount == 0)
        return -1;

    std::vector<ObjectGuid> healers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsHeal(member))
        {
            healers.push_back(member->GetGUID());
        }
    }

    return GetIllidanRosterIndex(healers, {}, bot->GetGUID(), slotCount);
}

// Phase 4 melee slots: melee DPS first, then tanks, each in GUID order.
int32 GetIllidanMeleeIndex(Player* bot, size_t slotCount)
{
    Group* group = bot->GetGroup();
    if (!group || slotCount == 0)
        return -1;

    std::vector<ObjectGuid> meleeDps;
    std::vector<ObjectGuid> tanks;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member))
            continue;

        ObjectGuid const guid = member->GetGUID();
        if (PlayerbotAI::IsTank(member))
            tanks.push_back(guid);
        else if (PlayerbotAI::IsMelee(member))
            meleeDps.push_back(guid);
    }

    return GetIllidanRosterIndex(meleeDps, tanks, bot->GetGUID(), slotCount);
}

// Phases 3 and 5: the grate slot by roster, except the bot indexed to the slot that is closest to
// the warlock tank's Demon Form position swaps slots with the warlock tank to facilitate a shorter
// move by the warlock tank to its phase 4 position. That position moves with Illidan, so the
// closest slot can change during the phase.
int32 GetIllidanGrateIndex(Player* bot, Unit* illidan)
{
    if (!illidan)
        return -1;

    constexpr bool inDemonForm = false;
    int32 const index = GetIllidanRangedIndex(bot, ILLIDAN_RANGED_SLOT_COUNT, inDemonForm);
    if (index < 0)
        return index;

    Player* warlockTank = GetIllidanWarlockTank(bot);
    if (!warlockTank)
        return index;

    Position const warlockTankPosition = GetDemonFormPoint(
        *illidan, ILLIDAN_WARLOCK_POSITION_DISTANCE, ILLIDAN_WARLOCK_POSITION_ANGLE);
    int32 warlockSlot = 0;
    float nearestDistance = std::numeric_limits<float>::max();
    for (size_t i = 0; i < ILLIDAN_RANGED_SLOT_COUNT; ++i)
    {
        float const distance = GetGrateSlot(i).GetExactDist2d(warlockTankPosition);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            warlockSlot = static_cast<int32>(i);
        }
    }

    if (warlockTank == bot)
        return warlockSlot;

    if (index != warlockSlot)
        return index;

    int32 const warlockIndex =
        GetIllidanRangedIndex(warlockTank, ILLIDAN_RANGED_SLOT_COUNT, inDemonForm);
    return warlockIndex < 0 ? index : warlockIndex;
}

int32 GetIllidanGrateStackIndex(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return -1;

    std::vector<ObjectGuid> bots;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) && GET_PLAYERBOT_AI(member) &&
            !IsFlameOfAzzinothTank(member))
        {
            bots.push_back(member->GetGUID());
        }
    }

    return GetIllidanRosterIndex(bots, {}, bot->GetGUID(), ILLIDAN_GRATE_POSITIONS.size());
}

Aura const* GetParasiticShadowfiendAura(Player* player)
{
    if (!player)
        return nullptr;

    if (Aura const* aura = player->GetAura(Id(BtSpells::SPELL_PARASITIC_SHADOWFIEND_PRIMARY)))
        return aura;

    return player->GetAura(Id(BtSpells::SPELL_PARASITIC_SHADOWFIEND_SECONDARY));
}

bool HasParasiticShadowfiend(Player* player)
{
    return GetParasiticShadowfiendAura(player);
}

Unit* GetNearestParasiticShadowfiend(PlayerbotAI* botAI, Unit* unit)
{
    if (!unit)
        return nullptr;

    Unit* nearest = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    for (ObjectGuid const& guid : GetIllidanUnits(botAI->GetBot()))
    {
        if (guid.GetEntry() != Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND))
            continue;

        Unit* shadowfiend = botAI->GetUnit(guid);
        if (!shadowfiend || !shadowfiend->IsAlive())
            continue;

        float const distance = unit->GetExactDist2d(shadowfiend);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = shadowfiend;
        }
    }

    return nearest;
}

// Shadowfiends spawn defensive and turn aggressive 2.4s later. Until then, they attack only a unit
// that attacks them.
bool IsNearNewParasiticShadowfiend(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (HasParasiticShadowfiend(bot))
        return false;

    for (ObjectGuid const& guid : GetIllidanUnits(bot))
    {
        if (guid.GetEntry() != Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND))
            continue;

        Unit* shadowfiend = botAI->GetUnit(guid);
        if (shadowfiend && shadowfiend->IsAlive() &&
            bot->GetExactDist2d(shadowfiend) <= ILLIDAN_NEW_SHADOWFIEND_DISTANCE &&
            shadowfiend->GetHealthPct() >= ILLIDAN_SHADOWFIEND_FINISH_HEALTH_PCT)
        {
            return true;
        }
    }

    return false;
}

// Living group members with either Shadowfiend debuff, humans included. Thus, trap hunters will
// trap for humans also. Make sure to follow the hunter to the active infection position!
GuidVector FindInfectedPlayerGuids(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    GuidVector infected;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) &&
            HasParasiticShadowfiend(member))
        {
            infected.push_back(member->GetGUID());
        }
    }

    return infected;
}

std::unordered_map<ObjectGuid, IllidanInfection> const* FindIllidanInfections(uint32 instanceId)
{
    BtInstanceState const* state = FindBtState(instanceId);
    return state && state->illidanInfections ? &*state->illidanInfections : nullptr;
}

Position GetIllidanInfectionPosition(Unit& illidan, IllidanPhase phase)
{
    if (phase == IllidanPhase::Demon)
    {
        return GetDemonFormPoint(
            illidan, ILLIDAN_DEMON_INFECTION_POSITION_DISTANCE,
            ILLIDAN_DEMON_INFECTION_POSITION_ANGLE);
    }

    return GetRingPoint(
        GetGrateAngle(illidan) + ILLIDAN_INFECTION_POSITION_ANGLE,
        ILLIDAN_INFECTION_POSITION_DISTANCE);
}

// Every recorded infection shares one position, fixed when the first was recorded, so an infection
// remaining as of a phase change keeps its position into the new phase. If none are recorded, this
// returns the position an infection would be recorded at now.
Position GetIllidanRecordedInfectionPosition(Player* bot, Unit& illidan, IllidanPhase phase)
{
    auto const* infections = FindIllidanInfections(bot->GetInstanceId());
    if (infections && !infections->empty())
        return infections->begin()->second.position;

    return GetIllidanInfectionPosition(illidan, phase);
}

// The bots that never run to the infection position (so Shadowfiends spawn where they stand):
// Illidan's victim, the main tank, and the warlock tank in Demon Form.
bool IsExemptFromIllidanInfectionRun(Unit* illidan, Player* player)
{
    if (!illidan || !player)
        return false;

    if (illidan->GetVictim() == player || IsIllidanTank(player))
        return true;

    return GetIllidanPhase(illidan) == IllidanPhase::Demon && IsIllidanWarlockTank(player);
}

// A bot infected in phase 1 that still has the debuff when phase 2 starts will stay at the
// infection position until its Shadowfiends spawn, and the trap hunter will still drop the trap.
// Exception: The main tank will wait out the spawn at its position at takeoff since it never
// would have gone to the infection position in the first place.
bool IsIllidanInfectionPositionKeptInFlight(Player* bot)
{
    auto const* infections = FindIllidanInfections(bot->GetInstanceId());
    if (!infections)
        return false;

    if (HasParasiticShadowfiend(bot) && infections->contains(bot->GetGUID()))
        return true;

    return IsIllidanTrapHunterOnDuty(bot);
}

GuidVector FindIllidanTrapHunterGuids(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    GuidVector trapHunters;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) && member->getClass() == CLASS_HUNTER &&
            GET_PLAYERBOT_AI(member))
        {
            trapHunters.push_back(member->GetGUID());
        }
    }

    std::ranges::sort(trapHunters, std::less{});
    return trapHunters;
}

bool IsIllidanTrapHunterReady(Player* hunter)
{
    return hunter && hunter->IsAlive() &&
        !hunter->GetSpellHistory()->HasCooldown(Id(BtSpells::SPELL_FROST_TRAP)) &&
        !HasParasiticShadowfiend(hunter);
}

bool IsIllidanTrapHunterOnDuty(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER || !IsIllidanTrapHunterReady(bot))
        return false;

    auto const* infections = FindIllidanInfections(bot->GetInstanceId());
    if (!infections)
        return false;

    for (auto const& [infected, infection] : *infections)
    {
        if (infection.hunterGuid == bot->GetGUID())
            return true;
    }

    return false;
}

// Return true for a trap that is not yet sprung, or for a sprung one with enough time left.
bool IsFrostTrapAt(Player* bot, Position const& infectionPosition, int32 minDurationMs)
{
    GuidVector const trapGuids = FindGameObjectGuidsAround(
        bot, infectionPosition, ILLIDAN_FROST_TRAP_DISTANCE, { Id(BtObjects::GO_FROST_TRAP) });
    for (ObjectGuid const& guid : trapGuids)
    {
        GameObject* trap = ObjectAccessor::GetGameObject(*bot, guid);
        if (trap && trap->isSpawned())
            return true;
    }

    auto isCoveringPatch = [&](WorldObject* object)
    {
        DynamicObject* patch = object->ToDynObject();
        return patch && patch->GetSpellId() == Id(BtSpells::SPELL_FROST_TRAP_AURA) &&
            patch->GetExactDist2d(infectionPosition) < patch->GetRadius() &&
            patch->GetDuration() >= minDurationMs && bot->InSamePhase(patch);
    };
    std::list<WorldObject*> patches;
    Acore::WorldObjectListSearcher<decltype(isCoveringPatch)> searcher(
        bot, patches, isCoveringPatch, GRID_MAP_TYPE_MASK_DYNAMICOBJECT);
    Cell::VisitObjects(
        infectionPosition.GetPositionX(), infectionPosition.GetPositionY(), bot->GetMap(),
        searcher, ILLIDAN_FROST_TRAP_ICE_SEARCH_RADIUS);

    return !patches.empty();
}

bool IsWestFlameOfAzzinothTank(Player* player)
{
    return player && PlayerbotAI::IsAssistTankOfIndex(player, ILLIDAN_WEST_FLAME_TANK_INDEX);
}

bool IsEastFlameOfAzzinothTank(Player* player)
{
    return player && PlayerbotAI::IsAssistTankOfIndex(player, ILLIDAN_EAST_FLAME_TANK_INDEX);
}

bool IsFlameOfAzzinothTank(Player* player)
{
    return IsEastFlameOfAzzinothTank(player) || IsWestFlameOfAzzinothTank(player);
}

std::pair<Unit*, Unit*> GetFlamesOfAzzinoth(Player* bot)
{
    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    if (!state)
        return { nullptr, nullptr };

    auto const findLivingFlame = [bot](std::optional<ObjectGuid> const& guid) -> Unit*
    {
        Unit* flame = guid ? ObjectAccessor::GetUnit(*bot, *guid) : nullptr;
        return flame && flame->IsAlive() ? flame : nullptr;
    };

    return { findLivingFlame(state->eastFlameGuid), findLivingFlame(state->westFlameGuid) };
}

Unit* GetAssignedFlameOfAzzinoth(Player* bot)
{
    bool const isEastTank = IsEastFlameOfAzzinothTank(bot);
    if (!isEastTank && !IsWestFlameOfAzzinothTank(bot))
        return nullptr;

    auto const [eastFlame, westFlame] = GetFlamesOfAzzinoth(bot);
    Unit* ownFlame = isEastTank ? eastFlame : westFlame;
    if (ownFlame)
        return ownFlame;

    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    bool const isOwnFlameRecorded =
        state && (isEastTank ? state->eastFlameGuid : state->westFlameGuid).has_value();
    Unit* otherFlame = isEastTank ? westFlame : eastFlame;
    if (!otherFlame || !isOwnFlameRecorded)
        return nullptr;

    Player* otherTank = FindFlameOfAzzinothTank(bot, !isEastTank);
    return !otherTank || !otherTank->IsAlive() ? otherFlame : nullptr;
}

EyeBlastDangerArea GetEyeBlastDangerArea(Player* bot)
{
    Creature* eyeBlastTrigger = GetLivingIllidanUnit(bot, BtNpcs::NPC_ILLIDAN_DB_TARGET);
    if (!eyeBlastTrigger)
        return {};

    Position const startPos = eyeBlastTrigger->GetPosition();

    float destX;
    float destY;
    float destZ;
    if (!eyeBlastTrigger->GetMotionMaster()->GetDestination(destX, destY, destZ))
        return {};

    Position const endPos(destX, destY, destZ);

    if (startPos.GetExactDist2d(endPos) < ILLIDAN_MIN_SEGMENT_LENGTH)
        return {};

    return { startPos, endPos, ILLIDAN_EYE_BLAST_CLEARANCE };
}

bool IsPositionInEyeBlastDangerArea(Position const& pos, EyeBlastDangerArea const& area)
{
    if (area.start.GetExactDist2d(area.end) < ILLIDAN_MIN_SEGMENT_LENGTH)
        return false;

    Position const closest = GetClosestPointOnSegment(area.start, area.end, pos);
    return pos.GetExactDist2d(closest) < area.clearance;
}

bool IsPathInEyeBlastDangerArea(
    Position const& from, Position const& to, EyeBlastDangerArea const& area)
{
    constexpr float sampleSpacing = 1.0f;
    float const length = from.GetExactDist2d(to);
    int32 const samples = static_cast<int32>(length / sampleSpacing) + 1;
    for (int32 i = 0; i <= samples; ++i)
    {
        float const fraction = static_cast<float>(i) / samples;
        Position const point(
            from.GetPositionX() + (to.GetPositionX() - from.GetPositionX()) * fraction,
            from.GetPositionY() + (to.GetPositionY() - from.GetPositionY()) * fraction,
            from.GetPositionZ());

        if (IsPositionInEyeBlastDangerArea(point, area))
            return true;
    }

    return false;
}

// A Shadow Demon's only target is the player it has paralyzed.
std::vector<ShadowDemon> FindShadowDemons(Player* bot)
{
    GuidVector const demonGuids = FindCreatureGuidsAround(
        bot, ILLIDAN_GRATE_CENTER, ILLIDAN_ADD_SEARCH_RADIUS, { Id(BtNpcs::NPC_SHADOW_DEMON) });

    std::vector<ShadowDemon> shadowDemons;
    for (ObjectGuid const& guid : demonGuids)
        shadowDemons.push_back({ guid, ObjectGuid::Empty });

    Group* group = bot->GetGroup();
    if (shadowDemons.empty() || !group)
        return shadowDemons;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member))
            continue;

        Aura const* paralyze = member->GetAura(Id(BtSpells::SPELL_PARALYZE));
        if (!paralyze)
            continue;

        for (ShadowDemon& shadowDemon : shadowDemons)
        {
            if (shadowDemon.demonGuid == paralyze->GetCasterGUID())
                shadowDemon.targetGuid = member->GetGUID();
        }
    }

    return shadowDemons;
}

// Refreshed like GetInstanceObjectList.
std::vector<ShadowDemon> const& GetShadowDemons(Player* bot)
{
    ShadowDemonList& list = BtState(bot->GetInstanceId()).illidanShadowDemons;
    uint32 const now = getMSTime();
    if (!list.refreshedAt ||
        getMSTimeDiff(*list.refreshedAt, now) >= ILLIDAN_SHADOW_DEMON_CACHE_INTERVAL_MS)
    {
        list.demons = FindShadowDemons(bot);
        list.refreshedAt = now;
    }

    return list.demons;
}

// Ranged prioritize a Shadow Demon fixated on the warlock tank, then the moving Shadow Demon that
// is closest to its target, and finally any that are idle.
Unit* GetShadowDemonForRangedToAttack(PlayerbotAI* botAI, Unit* from)
{
    if (!from)
        return nullptr;

    // A Shadow Demon moves 4 yd/s, so 1 yd is a quarter second of movement.
    constexpr float targetDistanceStep = 1.0f;

    auto const& shadowDemons = GetShadowDemons(botAI->GetBot());
    ObjectGuid const warlockTank = GetIllidanWarlockTankGuid(botAI->GetBot());

    Unit* best = nullptr;
    std::tuple<ShadowDemonRank, uint32, float> bestKey;
    for (ShadowDemon const& shadowDemon : shadowDemons)
    {
        Unit* demon = botAI->GetUnit(shadowDemon.demonGuid);
        if (!demon || !demon->IsAlive())
            continue;

        Unit* target =
            shadowDemon.targetGuid.IsEmpty() ? nullptr : botAI->GetUnit(shadowDemon.targetGuid);
        ShadowDemonRank rank = ShadowDemonRank::Idle;
        uint32 step = 0;
        if (target && target->IsAlive())
        {
            rank = shadowDemon.targetGuid == warlockTank ?
                ShadowDemonRank::FixatedOnWarlockTank : ShadowDemonRank::Moving;
            step = static_cast<uint32>(demon->GetExactDist2d(target) / targetDistanceStep);
        }

        std::tuple const key = { rank, step, from->GetExactDist2d(demon) };
        if (!best || key < bestKey)
        {
            bestKey = key;
            best = demon;
        }
    }

    return best;
}

Unit* GetShadowDemonMovingToWarlockTank(PlayerbotAI* botAI)
{
    ObjectGuid const warlockTank = GetIllidanWarlockTankGuid(botAI->GetBot());
    if (warlockTank.IsEmpty())
        return nullptr;

    auto const& shadowDemons = GetShadowDemons(botAI->GetBot());
    for (ShadowDemon const& shadowDemon : shadowDemons)
    {
        if (shadowDemon.targetGuid != warlockTank)
            continue;

        Unit* demon = botAI->GetUnit(shadowDemon.demonGuid);
        Unit* target = botAI->GetUnit(shadowDemon.targetGuid);
        if (demon && demon->IsAlive() && target && target->IsAlive())
            return demon;
    }

    return nullptr;
}

// Melee attack the closest Shadow Demon that is moving to a paralyzed target, but never one on the
// warlock tank (it is impossible for melee to attack it without being in the radius of Aura of
// Dread or Shadow Blast).
Unit* GetShadowDemonForMeleeToAttack(PlayerbotAI* botAI, Unit* from)
{
    if (!from)
        return nullptr;

    ObjectGuid const warlockTank = GetIllidanWarlockTankGuid(botAI->GetBot());
    Unit* nearest = nullptr;
    std::pair<bool, float> nearestKey = { true, std::numeric_limits<float>::max() };
    auto const& shadowDemons = GetShadowDemons(botAI->GetBot());
    for (ShadowDemon const& shadowDemon : shadowDemons)
    {
        Unit* demon = botAI->GetUnit(shadowDemon.demonGuid);
        if (!demon || !demon->IsAlive() ||
            (!warlockTank.IsEmpty() && shadowDemon.targetGuid == warlockTank))
        {
            continue;
        }

        Unit* target =
            shadowDemon.targetGuid.IsEmpty() ? nullptr : botAI->GetUnit(shadowDemon.targetGuid);
        bool const isIdle = !target || !target->IsAlive();
        std::pair<bool, float> const key = { isIdle, from->GetExactDist2d(demon) };
        if (key < nearestKey)
        {
            nearestKey = key;
            nearest = demon;
        }
    }

    return nearest;
}

// Imps and water elementals stay at spell range while they have mana to cast, so they pick a Shadow
// Demon the way ranged DPS do.
Unit* GetShadowDemonForPetToAttack(PlayerbotAI* botAI, Creature* pet)
{
    if (!pet)
        return nullptr;

    uint32 const entry = pet->GetEntry();
    if (entry == NPC_IMP || entry == NPC_WATER_ELEMENTAL_TEMP || entry == NPC_WATER_ELEMENTAL_PERM)
        return GetShadowDemonForRangedToAttack(botAI, pet);

    return GetShadowDemonForMeleeToAttack(botAI, pet);
}

bool IsTargetingShadowDemon(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target->GetEntry() == Id(BtNpcs::NPC_SHADOW_DEMON);
}

bool CastIllidanLifeTapIfLow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetPowerPct(POWER_MANA) >= ILLIDAN_LIFE_TAP_MANA_PCT ||
        bot->GetHealthPct() <= ILLIDAN_LIFE_TAP_HEALTH_PCT)
    {
        return false;
    }

    AiObjectContext* context = botAI->GetAiObjectContext();
    uint32 const lifeTap = AI_VALUE2(uint32, "spell id", "life tap");
    return botAI->CanCastSpell(lifeTap, bot) && botAI->CastSpell(lifeTap, bot);
}

// Shared encounter state

bool UpdateBtClassRoles(PlayerbotAI* botAI)
{
    BtInstanceState& state = BtState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAssignments(botAI, MAP_BLACK_TEMPLE, {
        { ZEREVOR_MAGE_TANK_ROLE, state.zerevorMageTank },
        { ILLIDAN_WARLOCK_TANK_ROLE, state.illidanWarlockTank },
    });
}

BtInstanceState& BtState(uint32 instanceId)
{
    std::lock_guard lock(btStateMutex);
    return btStates[instanceId];
}

BtInstanceState* FindBtState(uint32 instanceId)
{
    std::lock_guard lock(btStateMutex);
    auto it = btStates.find(instanceId);
    return it != btStates.end() ? &it->second : nullptr;
}

bool BtResetInstance(uint32 instanceId)
{
    std::lock_guard lock(btStateMutex);
    auto it = btStates.find(instanceId);
    if (it == btStates.end())
        return false;

    BtInstanceState& state = it->second;
    // The creature lists are cleared but not counted. See ResetInstanceObjectList.
    bool const wasSet = state.bossPullMs || state.najentusSpineAssignments ||
        state.najentusSpineThrower || state.najentusSpineThrowMs || state.councilDpsWaitStartMs ||
        state.illidanLastPhase || state.illidanPreviousPhase || state.illidanPhaseStartMs ||
        state.illidanFlamePhaseStartMs || state.eastFlameGuid || state.westFlameGuid ||
        state.illidanTankAggroPhase || state.illidanInfections;

    // Not erased because the class roles outlive encounters. See ClassRoleAssignment.
    BtInstanceState kept;
    kept.zerevorMageTank = state.zerevorMageTank;
    kept.illidanWarlockTank = state.illidanWarlockTank;
    state = std::move(kept);
    return wasSet;
}

}
