/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BTTriggers.h"
#include "BTHelpers.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include <algorithm>
#include <cmath>
#include <optional>

using namespace BtHelpers;
using namespace EncounterHelpers;

// Shared

bool BlackTempleNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, MAP_BLACK_TEMPLE);
}

bool BlackTempleClassRolesShouldBeAssignedTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE);
}

// An encounter starts as soon as the boss enters combat with anything, including a pet. Time the
// boss spends on a pet shouldn't use up the main tank's time to build threat before others join in
// (see BT_PULL_HOLDS), so the pull is recorded once the boss targets a player.
bool BlackTempleShouldRecordBossPullTrigger::IsActive()
{
    std::optional<BtPullHold> const hold = GetBtPullHold(bot);
    if (!hold || !IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    if (state && state->bossPullMs)
        return false;

    Unit* boss = GetBtBoss(bot, hold->boss);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    return victim && victim->IsPlayer();
}

bool BlackTempleAssistTankPullHoldIsActiveTrigger::IsActive()
{
    return IsAssistTankPullHoldActive(bot);
}

bool BlackTempleDpsPullHoldIsActiveTrigger::IsActive()
{
    return IsDpsPullHoldActive(bot);
}

// The Illidari Council and Illidan have their own pet holds, so this must stay off for them.
bool BlackTempleShouldManagePetAggressionTrigger::IsActive()
{
    if (!GetBtPullHold(bot) || !HasControllableMinion(bot))
        return false;

    return IsMinionStanceWrongForHold(bot, IsPetPullHoldActive(bot));
}

bool BlackTempleHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* boss = GetEncounterBoss();
    return boss && boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT;
}

// Trash

bool SisterOfPleasureShouldBeMarkedTrigger::IsActive()
{
    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    return !GetSkulledSisterOfPain(bot) && FindLinkedSisterOfPleasure(botAI);
}

bool SisterOfPleasureShouldBeFocusedTrigger::IsActive()
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    return IsSisterOfPainHeld(botAI, FindEngagedSisterOfPain(botAI));
}

// A pet keeps its victim when its owner switches (PetAI::OwnerAttacked), so it has to be commanded
// to stop attacking.
bool SisterOfPainShouldControlPetTrigger::IsActive()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive())
        return false;

    // Also true while the pet is passive, so the action can restore a stance it set.
    return pet->HasReactState(REACT_PASSIVE) || IsSisterOfPainHeld(botAI, pet->GetVictim());
}

// Wands keep shooting once started, so a multiplier alone can't stop wanding.
bool ShadowmoonReaverWandBuildsChargesTrigger::IsActive()
{
    Spell* wand = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    if (!wand || GetChaoticChargeReach(wand->m_spellInfo) == ChaoticChargeReach::None)
        return false;

    return IsShadowmoonReaverUnsafeForMagic(wand->m_targets.GetUnitTarget());
}

// The pet has to be commanded, as in SisterOfPainShouldControlPetTrigger.
bool ShadowmoonReaverShouldControlCasterPetTrigger::IsActive()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!IsChargeBuildingPet(pet))
        return false;

    // Also true while the pet is passive, so the action can restore a stance it set.
    return pet->HasReactState(REACT_PASSIVE) ||
        !context->GetValue<GuidVector>("shadowmoon reavers")->RefGet().empty();
}

// High Warlord Naj'entus

bool HighWarlordNajentusShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot);
}

bool HighWarlordNajentusRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    return GetNearestPlayerInRadius(bot, NAJENTUS_RANGED_SPREAD_DISTANCE);
}

bool HighWarlordNajentusImpaledPlayerNeedsRemoverTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    return FindNajentusUnassignedImpaledPlayer(bot);
}

bool HighWarlordNajentusImpalingSpineOnGroupMemberTrigger::IsActiveInEncounter()
{
    return GetNajentusImpaledPlayerToFree(bot);
}

bool HighWarlordNajentusNeedsSpineThrowerTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    return !GetNajentusSpineThrower(bot);
}

// A thrower with a spine to remove frees the impaled player first.
bool HighWarlordNajentusHasTidalShieldTrigger::IsActiveInEncounter()
{
    if (!IsNajentusSpineThrower(bot) || IsNajentusSpineInFlight(bot) ||
        GetNajentusImpaledPlayerToFree(bot))
    {
        return false;
    }

    Unit* najentus = GetEncounterBoss();
    if (!najentus || !najentus->HasAura(Id(BtSpells::SPELL_TIDAL_SHIELD)))
        return false;

    return bot->HasItemCount(Id(BtItems::ITEM_NAJENTUS_SPINE));
}

// Supremus

bool SupremusShouldBePulledBackByTankTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* supremus = GetEncounterBoss();
    if (!supremus || IsSupremusKitePhase(supremus))
        return false;

    return supremus->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT;
}

bool SupremusRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* supremus = GetEncounterBoss();
    if (!supremus || IsSupremusKitePhase(supremus))
        return false;

    // A healer moves into range of its heal target before it spreads. Otherwise, the spread keeps
    // interrupting that move, and the healer can't catch up to a player running from Molten Flame.
    if (PlayerbotAI::IsHeal(bot))
    {
        Trigger* healTargetOutOfRange =
            context->GetTrigger("party member to heal out of spell range");
        if (healTargetOutOfRange && healTargetOutOfRange->IsActive())
            return false;
    }

    // The spread moves away from the nearest player without checking for fire, so bots don't spread
    // if it could take them into a hazard. FleePosition moves a bot 1 yd farther than the spread
    // distance, but no farther than FleeDistance (5 yd by default).
    float const fleeStep =
        std::min(SUPREMUS_RANGED_SPREAD_DISTANCE + 1.0f, sPlayerbotAIConfig.FleeDistance);
    if (IsInSupremusHazard(
            GetSupremusHazards(botAI), bot->GetPositionX(), bot->GetPositionY(),
            SupremusHazardZone::Safe, fleeStep))
    {
        return false;
    }

    return GetNearestPlayerInRadius(bot, SUPREMUS_RANGED_SPREAD_DISTANCE);
}

bool SupremusFixatedOnBotTrigger::IsActiveInEncounter()
{
    Unit* supremus = GetEncounterBoss();
    if (!supremus || supremus->GetVictim() != bot || !IsSupremusKitePhase(supremus))
        return false;

    if (CanSupremusCatchStandingBot(bot, supremus))
        return true;

    return IsInSupremusHazard(
        GetSupremusHazards(botAI), bot->GetPositionX(), bot->GetPositionY(),
        SupremusHazardZone::Safe);
}

bool SupremusNearFireTrigger::IsActiveInEncounter()
{
    if (bot->isMoving() && CanMoveThroughSupremusFire(bot))
        return false;

    return IsInSupremusHazard(
        GetSupremusHazards(botAI), bot->GetPositionX(), bot->GetPositionY(),
        SupremusHazardZone::Safe);
}

bool SupremusReachBlockedByFireTrigger::IsActiveInEncounter()
{
    return GetSupremusFireBlockedReachTarget(botAI);
}

// Shade of Akama

bool ShadeOfAkamaShouldFocusAttacksOnChannelersAndSorcerersTrigger::IsActiveInEncounter()
{
    // The mechanic tracker is included solely to mark, as its role is indeterminate.
    if (!ShouldFocusShadeOfAkamaAdds(bot) && !IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    return GetShadeOfAkamaKillTarget(botAI);
}

// Teron Gorefiend

bool TeronGorefiendShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot);
}

bool TeronGorefiendRangedShouldPositionOnBalconyTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsRanged(bot);
}

// Feign Death and Vanish cancel the Shadow of Death cast. It is Blizzlike for Ice Block and Divine
// Shield to block the cast, but Shadow of Death pierces their invulnerability in AC.
bool TeronGorefiendCastsShadowOfDeathTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_HUNTER && botClass != CLASS_ROGUE)
        return false;

    Unit* gorefiend = GetEncounterBoss();
    if (!gorefiend)
        return false;

    // Once the bolt is launched, nothing cancels it.
    Spell* shadow = gorefiend->FindCurrentSpellBySpellId(Id(BtSpells::SPELL_SHADOW_OF_DEATH));
    return shadow && shadow->getState() == SPELL_STATE_PREPARING &&
        shadow->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}

bool TeronGorefiendShouldPositionForVengefulSpiritTrigger::IsActiveInEncounter()
{
    Aura const* shadow = bot->GetAura(Id(BtSpells::SPELL_SHADOW_OF_DEATH));
    return shadow && shadow->GetDuration() <= GOREFIEND_SHADOW_OF_DEATH_MOVE_MS;
}

bool TeronGorefiendTransformedIntoVengefulSpiritTrigger::IsActiveInEncounter()
{
    return bot->HasAura(Id(BtSpells::SPELL_SPIRITUAL_VENGEANCE));
}

// Gurtogg Bloodboil

bool GurtoggBloodboilShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* gurtogg = GetEncounterBoss();
    return gurtogg && !gurtogg->HasAura(Id(BtSpells::SPELL_BOSS_FEL_RAGE));
}

bool GurtoggBloodboilShouldPositionForBloodboilTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || IsGurtoggFelRageTarget(bot))
        return false;

    // Bloodboil is not cast during Fel Rage.
    Unit* gurtogg = GetEncounterBoss();
    return gurtogg && !gurtogg->HasAura(Id(BtSpells::SPELL_BOSS_FEL_RAGE));
}

bool GurtoggBloodboilMeleeShouldStayBehindTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || IsGurtoggFelRageTarget(bot))
        return false;

    Unit* gurtogg = GetEncounterBoss();
    if (!gurtogg)
        return false;

    Player* felRageTarget = GetGurtoggFelRageTarget(gurtogg);
    if (!felRageTarget)
        return false;

    return bot->GetExactDist2d(GetGurtoggFelRageMeleePosition(bot, *gurtogg, *felRageTarget)) >
        GURTOGG_FEL_RAGE_MELEE_TOLERANCE;
}

// Melee go behind Gurtogg instead.
bool GurtoggBloodboilRangedShouldAvoidFrontalConeTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsMelee(bot) || IsGurtoggFelRageTarget(bot))
        return false;

    Unit* gurtogg = GetEncounterBoss();
    if (!gurtogg)
        return false;

    Player* felRageTarget = GetGurtoggFelRageTarget(gurtogg);
    if (!felRageTarget || bot->GetExactDist2d(felRageTarget) >= GURTOGG_FEL_RAGE_AVOID_DISTANCE)
        return false;

    // Arcing Smash only hits in front of Gurtogg, but he turns faster than bots can react, so at
    // the start of Fel Rage, everyone near the target moves away.
    Aura const* felRage = gurtogg->GetAura(Id(BtSpells::SPELL_BOSS_FEL_RAGE));
    if (felRage && GetAuraElapsedMs(felRage) < GURTOGG_FEL_RAGE_EARLY_AVOID_MS)
        return true;

    return gurtogg->HasInArc(static_cast<float>(M_PI), bot);
}

bool GurtoggBloodboilFelRageOnBotTrigger::IsActiveInEncounter()
{
    return IsGurtoggFelRageTarget(bot) &&
        bot->GetExactDist2d(GURTOGG_TANK_POSITION) > BT_ARRIVAL_DISTANCE;
}

bool GurtoggBloodboilShouldStopAttackingTrigger::IsActiveInEncounter()
{
    Unit* gurtogg = GetEncounterBoss();
    return gurtogg && IsAttackingTarget(bot, gurtogg) &&
        IsGurtoggThreatHoldActive(botAI, gurtogg);
}

// Reliquary of Souls

bool ReliquaryOfSoulsHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    return GetReliquaryMisdirectTarget(bot);
}

bool ReliquaryOfSoulsShouldPositionForSufferingTrigger::IsActiveInEncounter()
{
    Unit* suffering = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING);
    return IsReliquaryEssenceAttackable(suffering) && GetSufferingMoveDistance(bot, suffering);
}

bool ReliquaryOfSoulsHealersShouldAttackSufferingTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsHeal(bot))
        return false;

    // Aura of Suffering (-100% healing) does not affect Power Word: Shield.
    if (bot->getClass() == CLASS_PRIEST && botAI->HasStrategy("disc", BOT_STATE_COMBAT))
        return false;

    return IsReliquaryEssenceAttackable(
        GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING));
}

bool ReliquaryOfSoulsEssenceOfDesireHasRuneShieldTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_MAGE)
        return false;

    Unit* desire = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_DESIRE);
    return desire && desire->HasAura(Id(BtSpells::SPELL_RUNE_SHIELD));
}

bool ReliquaryOfSoulsEssenceOfDesireCastingDeadenTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARRIOR || !PlayerbotAI::IsTank(bot) ||
        bot->GetSpellHistory()->HasCooldown(Id(BtSpells::SPELL_SPELL_REFLECTION)))
    {
        return false;
    }

    Unit* desire = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_DESIRE);
    if (!desire)
        return false;

    Spell* deaden = desire->FindCurrentSpellBySpellId(Id(BtSpells::SPELL_DEADEN));
    return deaden && deaden->getState() == SPELL_STATE_PREPARING &&
        deaden->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}

// Mother Shahraz

bool MotherShahrazShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    return !bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION));
}

bool MotherShahrazMeleeShouldWaitForPositioningTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || !PlayerbotAI::IsDps(bot) ||
        bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION)))
    {
        return false;
    }

    Unit* shahraz = GetEncounterBoss();
    return shahraz && IsShahrazBeingPositioned(shahraz);
}

bool MotherShahrazRangedShouldStandUnderSouthStatueTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    return !bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION));
}

// Melee DPS go under the north statue only if they can reach Shahraz from there and it's behind
// her, where Saber Lash can't hit them. Neither may be true if a human tanks her somewhere else.
bool MotherShahrazMeleeShouldStandUnderNorthStatueTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || !PlayerbotAI::IsDps(bot) ||
        bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION)))
    {
        return false;
    }

    Unit* shahraz = GetEncounterBoss();
    if (!shahraz || IsShahrazBeingPositioned(shahraz))
        return false;

    Position const& position = SHAHRAZ_NORTH_STATUE_POSITION;
    float const maxDistance = bot->GetMeleeRange(shahraz) - SHAHRAZ_NORTH_STATUE_POSITION_TOLERANCE;
    return shahraz->GetExactDist2d(position) <= maxDistance &&
        !shahraz->HasInArc(static_cast<float>(M_PI), &position);
}

bool MotherShahrazBotHasFatalAttractionTrigger::IsActiveInEncounter()
{
    return bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION));
}

// Illidari Council

bool IllidariCouncilGathiosShouldBeTankedTrigger::IsActiveInEncounter()
{
    return IsGathiosTank(bot) && GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);
}

bool IllidariCouncilGathiosCastingJudgementOfCommandTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARRIOR || !IsGathiosTank(bot) ||
        bot->GetSpellHistory()->HasCooldown(Id(BtSpells::SPELL_SPELL_REFLECTION)))
    {
        return false;
    }

    Unit* gathios = GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);
    if (!gathios || !gathios->HasAura(Id(BtSpells::SPELL_GATHIOS_SEAL_OF_COMMAND)))
        return false;

    Spell* judgement = gathios->FindCurrentSpellBySpellId(Id(BtSpells::SPELL_GATHIOS_JUDGEMENT));
    return judgement && judgement->getState() == SPELL_STATE_PREPARING &&
        judgement->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}

bool IllidariCouncilMalandeCastingCircleOfHealingTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass == CLASS_DRUID || botClass == CLASS_HUNTER || botClass == CLASS_PALADIN ||
        botClass == CLASS_PRIEST)
    {
        return false;
    }

    if (PlayerbotAI::IsHeal(bot) || IsZerevorMageTank(bot))
        return false;

    Unit* malande = GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
    if (!CanInterruptCircleOfHealing(malande))
        return false;

    if (!PlayerbotAI::IsRanged(bot))
        return true;

    return ShouldRangedInterruptCircleOfHealing(
        malande, GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER),
        GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR));
}

bool IllidariCouncilMalandeShouldBeTankedTrigger::IsActiveInEncounter()
{
    return IsMalandeTank(bot) && GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
}

bool IllidariCouncilVerasShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!IsVerasTank(bot))
        return false;

    Unit* veras = GetIllidariCouncilMember(bot, BtNpcs::NPC_VERAS_DARKSHADOW);
    return veras && !IsVerasVanished(veras);
}

bool IllidariCouncilZerevorShouldBeTankedByMageTrigger::IsActiveInEncounter()
{
    return IsZerevorMageTank(bot) &&
        GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
}

bool IllidariCouncilMageTankHealerShouldRepositionTrigger::IsActiveInEncounter()
{
    if (!IsMageTankHealer(bot))
        return false;

    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!IsZerevorOnMageTank(bot, zerevor))
        return false;

    Player* mageTank = GetZerevorMageTank(bot);
    return !IsMageTankHealerPositionSafe(bot->GetPosition(), mageTank, zerevor) ||
        !bot->IsWithinLOSInMap(mageTank);
}

// The "party member to heal" value can pick a badly hurt party member out of the healer's reach,
// and the healer doesn't move to reach that player while Zerevor is on the mage tank. Healers don't
// pick another target if they can't reach the first, so the healer might not heal anyone. In that
// case, make it heal the mage tank (provided that the mage tank could use a heal).
bool IllidariCouncilMageTankShouldBeHealedTrigger::IsActiveInEncounter()
{
    if (!IsMageTankHealer(bot))
        return false;

    Player* mageTank = GetZerevorMageTank(bot);
    if (!mageTank || mageTank->GetHealthPct() >= MAGE_TANK_HEAL_PCT)
        return false;

    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    return IsZerevorOnMageTank(bot, zerevor);
}

bool IllidariCouncilRangedInterrupterShouldRepositionTrigger::IsActiveInEncounter()
{
    if (!IsCircleRangedInterrupter(bot) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return false;

    Unit* malande = GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
    return malande && !IsInMalandeInterruptPosition(botAI, malande);
}

bool IllidariCouncilNonTanksShouldAvoidZerevorTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot) || IsZerevorMageTank(bot))
        return false;

    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!zerevor || bot->GetExactDist2d(zerevor) >= ZEREVOR_ARCANE_EXPLOSION_CLEARANCE)
        return false;

    if (!GetZerevorMageTank(bot))
        return false;

    // The mage tank's healer has its own positioning action while Zerevor is on the mage tank.
    return !IsMageTankHealer(bot) || !IsZerevorOnMageTank(bot, zerevor);
}

bool IllidariCouncilZerevorIsInTheWayTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return false;

    // As with avoiding Zerevor, this needs a mage tank.
    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!zerevor || IsZerevorMageTank(bot) || !GetZerevorMageTank(bot))
        return false;

    // The mage tank's healer has its own positioning action while Zerevor is on the mage tank.
    if (IsMageTankHealer(bot) && IsZerevorOnMageTank(bot, zerevor))
        return false;

    // Melee aren't allowed to approach a target this close to Zerevor.
    if (PlayerbotAI::IsMelee(bot) &&
        IsTooCloseToZerevorForMelee(bot, AI_VALUE(Unit*, "current target"), zerevor))
    {
        return false;
    }

    return IsZerevorInBotsWay(
        botAI, GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE), zerevor);
}

bool IllidariCouncilRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    if (!GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR))
        return false;

    if (IsZerevorMageTank(bot) || IsMageTankHealer(bot))
        return false;

    return !HasDangerousCouncilAura(bot) &&
        GetNearestPlayerInRadius(bot, COUNCIL_RANGED_SPREAD_DISTANCE);
}

bool IllidariCouncilShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    return IsMinionStanceWrongForHold(bot, IsIllidariCouncilPetHoldActive(bot));
}

bool IllidariCouncilPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() || pet->HasReactState(REACT_PASSIVE))
        return false;

    Unit* target = GetCouncilPetTarget(botAI, pet);
    return target && pet->GetVictim() != target;
}

bool IllidariCouncilShouldAssignDpsPriorityTrigger::IsActiveInEncounter()
{
    if (!GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER))
        return false;

    if (IsGathiosTank(bot) || IsMalandeTank(bot) || IsZerevorMageTank(bot))
        return false;

    // The Veras tank is included in the DPS assignment action when Veras is vanished.
    if (!IsVerasTank(bot))
        return true;

    Unit* veras = GetIllidariCouncilMember(bot, BtNpcs::NPC_VERAS_DARKSHADOW);
    return !veras || IsVerasVanished(veras);
}

bool IllidariCouncilShouldManageDpsTimerTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    BtInstanceState const* state = FindBtState(bot->GetInstanceId());
    if (state && state->councilDpsWaitStartMs)
        return false;

    return GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);
}

// Illidan Stormrage <The Betrayer>

// Not gated on the encounter, which starts as the speech ends.
bool IllidanStormrageShouldPositionForPullTrigger::IsActive()
{
    // You are not prepared!
    return IsIllidanSpeechInProgress(bot);
}

bool IllidanStormrageHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (IsIllidanHumanoid(phase))
        return IsIllidanPhaseStartWithin(*illidan, phase, ILLIDAN_MAIN_TANK_PICKUP_MS);

    if (phase == IllidanPhase::Demon)
        return !IsIllidanDemonFormEnding(illidan, ILLIDAN_SAVE_MISDIRECTION_MS);

    return phase == IllidanPhase::Flying;
}

bool IllidanStormrageShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::Flying || phase == IllidanPhase::Dying)
        return false;

    // In Maiev's arrival, only once the tank is out of Shadow Prison.
    if (phase == IllidanPhase::MaievArrival && bot->HasAura(Id(BtSpells::SPELL_SHADOW_PRISON)))
        return false;

    return IsIllidanTank(bot);
}

// An infected bot runs to the infection position, and so does a trap hunter on duty, to lay its
// Frost Trap.
bool IllidanStormrageParasiticShadowfiendOnGroupMemberTrigger::IsActiveInEncounter()
{
    if (!HasParasiticShadowfiend(bot) && !IsIllidanTrapHunterOnDuty(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::MaievArrival)
        return false;

    if (phase == IllidanPhase::Flying && !IsIllidanInfectionPositionKeptInFlight(bot))
        return false;

    return !IsExemptFromIllidanInfectionRun(illidan, bot);
}

bool IllidanStormrageShouldTrackInfectionsTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE);
}

bool IllidanStormrageFlamesOfAzzinothShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Flying)
        return false;

    return IsFlameOfAzzinothTank(bot) && !IsIllidanInfectionPositionKeptInFlight(bot);
}

bool IllidanStormrageShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    return illidan && IsMinionStanceWrongForHold(bot, ShouldIllidanPetsBePassive(bot, illidan));
}

// Pets are ideal for killing Shadowfiends because they cannot be infected.
bool IllidanStormragePetShouldAttackShadowfiendTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive())
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    // A pet's hit puts its owner on the Shadowfiend's threat list, so when the owner is next to a
    // newly birthed Shadowfiend, the pet needs to be called off to avoid an immediate infection.
    Unit* victim = pet->GetVictim();
    uint32 const victimEntry = victim && victim->IsAlive() ? victim->GetEntry() : 0;
    bool const isNearNewShadowfiend = IsNearNewParasiticShadowfiend(botAI);

    if (victimEntry == Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND))
        return isNearNewShadowfiend;

    if (victimEntry == Id(BtNpcs::NPC_SHADOW_DEMON) || isNearNewShadowfiend)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::Demon)
    {
        if (GetShadowDemonForPetToAttack(botAI, pet))
            return false;
    }
    else if (IsIllidanHumanoid(phase) || phase == IllidanPhase::Flying ||
        phase == IllidanPhase::Dying)
    {
        // During phase 2, pets clean up any residual Shadowfiends but otherwise remain passive to
        // not die to fire.
        uint8 const botClass = bot->getClass();
        if ((botClass != CLASS_HUNTER && botClass != CLASS_WARLOCK) ||
            (phase != IllidanPhase::Flying && pet->HasReactState(REACT_PASSIVE)))
        {
            return false;
        }
    }
    else
    {
        return false;
    }

    return GetNearestParasiticShadowfiend(botAI, pet);
}

bool IllidanStormragePetShouldAttackShadowDemonTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive())
        return false;

    Unit* victim = pet->GetVictim();
    if (victim && victim->IsAlive() && victim->GetEntry() == Id(BtNpcs::NPC_SHADOW_DEMON))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon)
        return false;

    return GetShadowDemonForPetToAttack(botAI, pet);
}

bool IllidanStormrageShouldPositionAboveGrateTrigger::IsActiveInEncounter()
{
    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Flying)
        return false;

    return !IsFlameOfAzzinothTank(bot) && !IsIllidanInfectionPositionKeptInFlight(bot);
}

// Ice Block, Divine Shield, and Cloak of Shadows each clear Dark Barrage and Agonizing Flames.
// Exclude the main tank and Flame tanks since immunity causes them to lose their tank targets.
bool IllidanStormrageImmunityCanClearDebuffTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    bool const isPaladin = botClass == CLASS_PALADIN;
    if (!isPaladin && botClass != CLASS_MAGE && botClass != CLASS_ROGUE)
        return false;

    Aura const* darkBarrage = bot->GetAura(Id(BtSpells::SPELL_DARK_BARRAGE));
    bool const isDarkBarrageDue =
        darkBarrage && GetAuraElapsedMs(darkBarrage) >= ILLIDAN_DARK_BARRAGE_REACTION_MS;
    if (!isDarkBarrageDue && !bot->HasAura(Id(BtSpells::SPELL_AGONIZING_FLAMES)))
        return false;

    if (isPaladin && (IsIllidanTank(bot) || IsFlameOfAzzinothTank(bot)))
        return false;

    return CanCastSelfImmunity(bot);
}

bool IllidanStormrageImmunityNoLongerNeededTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_MAGE && (botClass != CLASS_PALADIN || PlayerbotAI::IsHeal(bot)))
        return false;

    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || !bot->HasAura(spellId))
        return false;

    return bot->GetHealthPct() > ILLIDAN_KEEP_SELF_IMMUNITY_HEALTH_PCT;
}

bool IllidanStormrageShamanHasTotemsBeforeTanksHaveAggroTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_SHAMAN)
        return false;

    bool hasTotem = false;
    for (uint8 slot = SUMMON_SLOT_TOTEM_FIRE; slot < MAX_TOTEM_SLOT; ++slot)
        hasTotem = hasTotem || !bot->m_SummonSlot[slot].IsEmpty();

    if (!hasTotem)
        return false;

    Unit* illidan = GetEncounterBoss();
    return illidan && IsIllidanTankAggroPending(illidan, GetIllidanPhase(illidan));
}

bool IllidanStormrageShouldPositionForLandingTrigger::IsActiveInEncounter()
{
    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Landing)
        return false;

    if (IsIllidanTank(bot))
        return false;

    return !HasParasiticShadowfiend(bot);
}

bool IllidanStormrageShouldStopAttackingTrigger::IsActiveInEncounter()
{
    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    if (IsIllidanPickupChannelHeld(bot, illidan, bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL)))
        return true;

    return IsAttackingTarget(bot, illidan) &&
        GetIllidanDpsHold(bot, illidan) != IllidanDpsHold::None;
}

bool IllidanStormrageRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || HasParasiticShadowfiend(bot))
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase != IllidanPhase::Demon)
        return IsIllidanHumanoid(phase);

    if (IsIllidanWarlockTank(bot))
        return false;

    return PlayerbotAI::IsHeal(bot) || !GetShadowDemonMovingToWarlockTank(botAI);
}

// A Shadow Demon fixated on the warlock tank is a 5-alarm fire so all ranged DPS are freed from
// their assigned positions to move into range to attack it.
bool IllidanStormrageRangedShouldReachShadowDemonTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRangedDps(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon)
        return false;

    if (HasParasiticShadowfiend(bot) || IsIllidanWarlockTank(bot))
        return false;

    Unit* demon = GetShadowDemonMovingToWarlockTank(botAI);
    return demon && !IsWithinStandardSpellRange(botAI, demon);
}

bool IllidanStormrageMeleeShouldStayAwayFromDemonFormTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon || HasParasiticShadowfiend(bot))
        return false;

    if (IsIllidanTank(bot))
        return false;

    return !IsTargetingShadowDemon(botAI);
}

bool IllidanStormrageWarlockShouldTankDemonFormTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARLOCK)
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon)
        return false;

    return IsIllidanWarlockTank(bot);
}

// Every warlock, the tank included, casts Seed of Corruption on the Shadow Demons while two or more
// are alive. The Demons spawn 30s after Illidan finishes transforming and all move toward the raid,
// so a Seed going off on one usually hits others.
bool IllidanStormrageWarlockShouldSeedShadowDemonsTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARLOCK)
        return false;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon || HasParasiticShadowfiend(bot))
        return false;

    if (GetShadowDemons(bot).size() < 2)
        return false;

    return !IsNearNewParasiticShadowfiend(botAI);
}

bool IllidanStormrageShouldAssignTargetPriorityTrigger::IsActiveInEncounter()
{
    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::MaievArrival || phase == IllidanPhase::Dying)
        return false;

    if (!PlayerbotAI::IsTank(bot))
        return true;

    if (IsIllidanTank(bot))
    {
        return phase == IllidanPhase::Demon &&
            !IsIllidanDemonFormEnding(illidan, ILLIDAN_MAIN_TANK_MOVE_IN_MS);
    }

    return IsIllidanHumanoid(phase) || phase == IllidanPhase::Demon;
}

bool IllidanStormrageShouldTrackPhasesTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE);
}

// Destroying hazards after phase 2 is not gated behind CheatMask. The strategy simply cannot work
// without doing this.
bool IllidanStormrageShouldClearHazardsBeforeLandingTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return false;

    Unit* illidan = GetEncounterBoss();
    return illidan && GetIllidanPhase(illidan) == IllidanPhase::Landing;
}
