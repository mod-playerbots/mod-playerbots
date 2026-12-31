/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPTriggers.h"
#include "EncounterHelpers.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SWPEncounter_Brut.h"
#include "SWPEncounter_Felmyst.h"
#include "SWPEncounter_Kalec.h"
#include "SWPEncounter_KJ.h"
#include "SWPEncounter_Muru.h"
#include "SWPEncounter_Twins.h"
#include "SWPShared.h"
#include "ThreatHelpers.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

// Shared

bool SunwellNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, MAP_THE_SUNWELL);
}

bool SunwellClassRolesShouldBeAssignedTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool SunwellAuraToRemoveTrigger::IsActive()
{
    if (IsEncounterInProgress(bot, MAP_THE_SUNWELL))
        return GetCancelableSelfImmunity(bot) != 0;

    return HasBrutallusBurnInDeadScar(bot) || HasKiljaedenFireBloomNearSunwell(bot);
}

bool SunwellHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* boss = GetEncounterBoss();
    return boss && boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT;
}

// Trash

bool VolatileFiendSelfDestructsWhenNearTrigger::IsActive()
{
    if (IsEncounterInProgress(bot, MAP_THE_SUNWELL))
        return false;

    return GetNearestVolatileFiend(botAI);
}

bool ApocalypseGuardProtectedByInfernalDefenseTrigger::IsActive()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_PALADIN && botClass != CLASS_PRIEST)
        return false;

    return !IsEncounterInProgress(bot, MAP_THE_SUNWELL) && GetInfernalDefenseGuard(botAI);
}

// Kalecgos

bool KalecgosShouldCommunicateBossHealthTrigger::IsActiveInEncounter()
{
    return GetDueKalecgosCall(bot) != KalecgosCall::None;
}

bool KalecgosRequiresTankRotationTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot) || IsInSpectralRealm(bot))
        return false;

    Unit* kalecgos = GetEncounterBoss();
    return kalecgos && !kalecgos->IsFriendlyTo(bot);
}

bool KalecgosSpectralRiftIsOpenTrigger::IsActiveInEncounter()
{
    if (!ShouldEnterKalecgosRift(bot))
        return false;

    Unit* kalecgos = GetEncounterBoss();
    if (!kalecgos || kalecgos->IsFriendlyTo(bot))
        return false;

    return botAI->GetGameObject(AI_VALUE(ObjectGuid, "kalecgos spectral rift"));
}

bool KalecgosRangedShouldSpreadOnSurfaceTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || IsInSpectralRealm(bot))
        return false;

    Unit* kalecgos = GetEncounterBoss();
    if (!kalecgos || kalecgos->IsFriendlyTo(bot) || kalecgos->GetVictim() == bot)
        return false;

    return !ShouldEnterKalecgosRift(bot);
}

bool KalecgosTooManyArcaneBuffetStacksTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_ROGUE && botClass != CLASS_MAGE && botClass != CLASS_PALADIN)
        return false;

    if (PlayerbotAI::IsTank(bot) || IsInSpectralRealm(bot))
        return false;

    Aura const* arcaneBuffet = bot->GetAura(Id(SwpSpells::SPELL_ARCANE_BUFFET));
    if (!arcaneBuffet || arcaneBuffet->GetStackAmount() < KALECGOS_ARCANE_BUFFET_CLEAR_STACKS)
        return false;

    Unit* kalecgos = GetEncounterBoss();
    return kalecgos && !kalecgos->IsFriendlyTo(bot);
}

bool KalecgosTankInSpectralRealmTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot) && IsInSpectralRealm(bot);
}

bool KalecgosShouldManageRaidAssignmentsTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool KalecgosDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    return GetKalecgosDpsHold(bot) != KalecgosDpsHold::None;
}

bool KalecgosAssistTankPullHoldIsActiveTrigger::IsActiveInEncounter()
{
    return IsKalecgosAssistTankPullHoldActive(bot);
}

bool KalecgosShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    if (!state || (state->healthCall == KalecgosHealthCall::None && !state->endHoldCalled))
        return false;

    return IsMinionStanceWrongForHold(bot, IsKalecgosPetHoldActive(bot));
}

// Brutallus

bool BrutallusShouldBeTankedByTwoTrigger::IsActiveInEncounter()
{
    return IsBrutallusTank(bot);
}

bool BrutallusMeleeShouldStandInPlaceTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || IsBrutallusTank(bot))
        return false;

    Unit* brutallus = GetEncounterBoss();
    return brutallus && brutallus->GetVictim() != bot;
}

bool BrutallusRangedShouldSoakMeteorSlashTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || HasBrutallusBurn(bot))
        return false;

    Unit* brutallus = GetEncounterBoss();
    return brutallus && brutallus->GetVictim() != bot;
}

bool BrutallusBurnOnNonTankTrigger::IsActiveInEncounter()
{
    return HasBrutallusBurn(bot) && !IsBrutallusTank(bot);
}

bool BrutallusIsEnragedTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_ROGUE)
        return false;

    Unit* brutallus = GetEncounterBoss();
    return brutallus && brutallus->HasAura(Id(SwpSpells::SPELL_BERSERK));
}

// Felmyst

bool FelmystHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return false;

    if (felmyst->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
        return true;

    if (felmyst->IsFlying())
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    return mainTank && felmyst->GetVictim() != mainTank;
}

bool FelmystGroundPhaseShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || felmyst->IsFlying())
        return false;

    // An assist tank that pulls aggro on Felmyst holds position until the main tank takes her back.
    if (felmyst->GetVictim() != bot && !PlayerbotAI::IsMainTank(bot))
        return false;

    return !HasFelmystEarlyMoveStarted(botAI);
}

bool FelmystRangedShouldPositionToDispelAndFleeTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || HasFelmystEarlyMoveStarted(botAI))
        return false;

    Unit* felmyst = GetEncounterBoss();
    return felmyst && ShouldPositionInFelmystGroundStack(bot, felmyst);
}

bool FelmystMeleeShouldStayTogetherTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || HasFelmystEarlyMoveStarted(botAI))
        return false;

    Unit* felmyst = GetEncounterBoss();
    return felmyst && ShouldPositionInFelmystGroundStack(bot, felmyst);
}

bool FelmystEncapsulateOnMageOrPaladinTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    bool const isMage = botClass == CLASS_MAGE;
    if (!isMage && botClass != CLASS_PALADIN)
        return false;

    if (!bot->HasAura(Id(SwpSpells::SPELL_ENCAPSULATE)))
        return false;

    if (isMage || !PlayerbotAI::IsTank(bot))
        return true;

    // A Paladin should not bubble if it is actively tanking, or assigned to tank, Felmyst.
    Unit* felmyst = GetEncounterBoss();
    return felmyst && felmyst->GetVictim() != bot && !PlayerbotAI::IsMainTank(bot);
}

// Vanish interrupts Encapsulate during its 1s cast.
bool FelmystEncapsulateTargetingRogueTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_ROGUE || bot->HasAura(Id(SwpSpells::SPELL_ENCAPSULATE)) ||
        bot->GetSpellHistory()->HasCooldown(Id(SwpSpells::SPELL_VANISH_RANK_1)))
    {
        return false;
    }

    return GetFelmystEncapsulateTarget(bot) == bot;
}

bool FelmystNearEncapsulatedPlayerTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || felmyst->IsFlying())
        return false;

    return ShouldMoveAwayFromFelmystEncapsulateTarget(
        bot, felmyst, GetFelmystEncapsulateTarget(bot));
}

bool FelmystPlayerHasGasNovaTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_PRIEST)
        return false;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || felmyst->IsFlying())
        return false;

    return GetFelmystGasNovaDispelTarget(bot);
}

// The early move ends at takeoff, which clears the touchdown time it started under.
bool FelmystTakeoffIsNearTrigger::HasEarlyMoveStarted() const
{
    FelmystEncounterState const* state = FindFelmystState(bot->GetInstanceId());
    return _earlyMoveTouchdownMs && state && state->touchdownMs == _earlyMoveTouchdownMs;
}

bool FelmystTakeoffIsNearTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return false;

    AdvanceFelmystEncounterState(felmyst);

    // Once started, the early move stays on until takeoff. Otherwise it would switch off as the bot
    // nears G0, and its ground position action would take it back to its stack.
    if (HasEarlyMoveStarted())
        return true;

    FelmystEncounterState const* state = FindFelmystState(bot->GetInstanceId());
    if (!state || !IsFelmystEarlyMoveDue(bot, felmyst))
        return false;

    _earlyMoveTouchdownMs = state->touchdownMs;
    return true;
}

bool HasFelmystEarlyMoveStarted(PlayerbotAI* botAI)
{
    Trigger* trigger = botAI->GetAiObjectContext()->GetTrigger("felmyst takeoff is near");
    return trigger && static_cast<FelmystTakeoffIsNearTrigger*>(trigger)->HasEarlyMoveStarted();
}

bool FelmystAirPhaseHasStartedTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return false;

    AdvanceFelmystEncounterState(felmyst);
    return IsFelmystAirGroupMoveActive(bot, felmyst);
}

bool FelmystShouldAvoidDemonicVaporTrailsTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return false;

    AdvanceFelmystEncounterState(felmyst);
    if (!felmyst->IsFlying() || GetFelmystOwnDemonicVapor(bot))
        return false;

    return GetFelmystFogLaneToClear(bot, felmyst) == FogLane::None;
}

bool FelmystTargetedByDemonicVaporTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    return felmyst && felmyst->IsFlying() && GetFelmystOwnDemonicVapor(bot);
}

bool FelmystFogOfCorruptionIsActiveTrigger::IsActiveInEncounter()
{
    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return false;

    AdvanceFelmystEncounterState(felmyst);
    if (!felmyst->IsFlying())
        return false;

    return GetFelmystFogLaneToClear(bot, felmyst) != FogLane::None ||
        GetFelmystPostThirdBreathLane(felmyst) != FogLane::None;
}

bool FelmystMeleeCannotReachFlyingBossTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || AI_VALUE(Unit*, "current target") != felmyst)
        return false;

    return IsFelmystAirPhaseTargetSuppressed(felmyst);
}

bool FelmystPlayerIsCharmedByFogTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsDps(bot) && GetFelmystCharmedTarget(botAI);
}

bool FelmystShouldHoldDpsWhileLandingTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool FelmystLandingDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    return IsFelmystLandingDpsHoldActive(bot);
}

bool FelmystShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    return IsMinionStanceWrongForHold(bot, IsFelmystPetHoldActive(bot));
}

// Eredar Twins

bool EredarTwinsShouldLeaveBalconyTrigger::IsActiveInEncounter()
{
    if (bot->GetPositionZ() <= EREDAR_TWINS_BALCONY_Z)
        return false;

    Unit* alythess = FindAlythess(bot);
    Unit* sacrolash = FindSacrolash(bot);
    if (IsEredarTwinsConflagrationTarget(bot, alythess, sacrolash))
        return false;

    if (PlayerbotAI::IsMelee(bot))
        return true;

    // A ranged bot Sacrolash is chasing jumps down so she doesn't run up the ramp to the balcony.
    if (sacrolash)
        return sacrolash->GetVictim() == bot;

    // Healers wait out any Conflagration, since its target may be on the balcony, out of reach from
    // below.
    return !PlayerbotAI::IsHeal(bot) || !IsEredarTwinsConflagrationActive(bot, alythess, nullptr);
}

// Hunters misdirect all through phase 1 and not in phase 2.
bool EredarTwinsHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_HUNTER && CanUseMisdirection(bot) && FindSacrolash(bot);
}

bool EredarTwinsSacrolashShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (bot->GetPositionZ() > EREDAR_TWINS_BALCONY_Z || !IsSacrolashTank(bot))
        return false;

    Unit* sacrolash = FindSacrolash(bot);
    return sacrolash && !IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), sacrolash);
}

bool EredarTwinsAlythessShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (bot->GetPositionZ() > EREDAR_TWINS_BALCONY_Z || !IsAlythessTank(bot))
        return false;

    return !IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), FindSacrolash(bot));
}

bool EredarTwinsRangedShouldStackOnBalconyTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* sacrolash = FindSacrolash(bot);
    if (!sacrolash || sacrolash->GetVictim() == bot)
        return false;

    return !IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), sacrolash);
}

bool EredarTwinsOnlyAlythessRemainsTrigger::IsActiveInEncounter()
{
    if (bot->GetPositionZ() > EREDAR_TWINS_BALCONY_Z)
        return false;

    if (IsAlythessTank(bot) || FindSacrolash(bot))
        return false;

    return !IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), nullptr);
}

bool EredarTwinsAlythessTargetsNonTankTrigger::IsActiveInEncounter()
{
    return IsHoldingAlythessAggro(bot, FindAlythess(bot));
}

bool EredarTwinsTooManyFlameTouchedStacksTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_ROGUE && botClass != CLASS_MAGE && botClass != CLASS_PALADIN)
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    Aura const* flameSear = bot->GetAura(Id(SwpSpells::SPELL_FLAME_SEAR));
    if (!flameSear || flameSear->GetDuration() < FLAME_SEAR_MIN_REMAINING_MS)
        return false;

    Aura const* flameTouched = bot->GetAura(Id(SwpSpells::SPELL_FLAME_TOUCHED));
    return flameTouched && flameTouched->GetStackAmount() >= FLAME_TOUCHED_PROTECT_STACKS;
}

bool EredarTwinsShouldHoldDpsAtStartTrigger::IsActiveInEncounter()
{
    EredarTwinsEncounterState const* state = FindEredarTwinsState(bot->GetInstanceId());
    if (state && state->dpsHoldStartMs)
        return false;

    return GetEncounterBoss() && IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool EredarTwinsShouldFocusAttacksTrigger::IsActiveInEncounter()
{
    // Sacrolash tanks are included only to attack Alythess after Sacrolash is dead.
    return !PlayerbotAI::IsTank(bot) || (!IsAlythessTank(bot) && !FindSacrolash(bot));
}

bool EredarTwinsShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    return IsMinionStanceWrongForHold(bot, IsEredarTwinsStartHoldWindowActive(bot));
}

// Vanish interrupts the Conflagration cast, so a rogue that can Vanish does not need to run. In the
// very unlikely event that the rogue cannot Vanish during the cast but does while the missile is
// in-flight, the missile still lands and damages party members in range, but the rogue is not
// damaged or disoriented due to Vanish's SPELL_EFFECT_SANCTUARY, so it is still worth the cooldown.
bool EredarTwinsConflagrationTargetingRogueTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_ROGUE || bot->HasAura(Id(SwpSpells::SPELL_CONFLAGRATION)) ||
        bot->GetSpellHistory()->HasCooldown(Id(SwpSpells::SPELL_VANISH_RANK_1)))
    {
        return false;
    }

    return IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), FindSacrolash(bot));
}

bool EredarTwinsActiveConflagrationTargetTrigger::IsActiveInEncounter()
{
    return IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), FindSacrolash(bot));
}

bool EredarTwinsConflagrationTargetIsStunnedTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_PALADIN && botClass != CLASS_PRIEST)
        return false;

    return FindEredarTwinsStunnedConflagrationTarget(bot);
}

// M'uru

bool MuruHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* voidSentinel = FindThreatTarget(bot, "void sentinel");
    if (voidSentinel && voidSentinel->GetHealthPct() > MURU_MISDIRECT_MIN_TARGET_HEALTH_PCT)
        return true;

    Unit* entropius = FindThreatTarget(bot, "entropius");
    return entropius && entropius->GetHealthPct() > MURU_MISDIRECT_MIN_TARGET_HEALTH_PCT;
}

bool MuruEntropiusShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsMainTank(bot))
        return false;

    Unit* entropius = FindThreatTarget(bot, "entropius");
    return entropius && AI_VALUE(Unit*, "current target") != entropius;
}

bool MuruTankIsAttackingHeldMuruTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* muru = GetEncounterBoss();
    return muru && IsAttackingTarget(bot, muru) && IsMuruHeldForBot(botAI, muru);
}

bool MuruTankHasNothingToTankWhileMuruIsHeldTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && !IsMuruVoidSentinelTankedByOther(bot, target))
        return false;

    Unit* muru = GetEncounterBoss();
    return muru && IsMuruHeldForBot(botAI, muru);
}

bool MuruRangedShouldStackOrSpreadTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsRanged(bot);
}

// The tracker is checked before state because this trigger needs to run through all of phase 1.
bool MuruShouldHoldDpsOnEntropiusTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_THE_SUNWELL))
        return false;

    MuruEncounterState const* state = FindMuruState(bot->GetInstanceId());
    if (state && state->entropiusDpsHoldStartMs)
        return false;

    return FindThreatTarget(bot, "entropius");
}

bool MuruShouldAssignDpsPriorityTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsDps(bot);
}

bool MuruVoidSentinelShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot) && FindThreatTarget(bot, "void sentinel");
}

bool MuruEntranceShouldBeGuardedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 1, true))
        return false;

    Unit* muru = GetEncounterBoss();
    if (!IsMuruPhaseActive(muru))
        return false;

    Unit* voidSentinel = FindThreatTarget(bot, "void sentinel");
    if (voidSentinel && voidSentinel->GetVictim() == bot)
        return false;

    return !FindThreatTarget(bot, "shadowsword fury mage") &&
        !FindThreatTarget(bot, "shadowsword berserker");
}

bool MuruDarkFiendsSpawnedTrigger::IsActiveInEncounter()
{
    uint8 const botClass = bot->getClass();
    if (botClass == CLASS_PRIEST)
        return IsMuruDarkFiendInSpellReach(botAI, Id(SwpSpells::SPELL_DISPEL_MAGIC_RANK_1));

    return botClass == CLASS_SHAMAN &&
        IsMuruDarkFiendInSpellReach(botAI, Id(SwpSpells::SPELL_PURGE_RANK_1));
}

bool MuruDarknessIsActiveTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    Unit* muru = GetEncounterBoss();
    if (!IsMuruDarknessActive(muru))
        return false;

    // Darkness lasts 20s, and Entropius is summoned 9s after M'uru's phase ends, so Darkness cast
    // late in phase 1 can still be up. The main tank must go in anyway to pick up Entropius.
    return IsMuruPhaseActive(muru) || !PlayerbotAI::IsTank(bot) ||
        !PlayerbotAI::IsMainTank(bot) || !FindThreatTarget(bot, "entropius");
}

bool MuruBerserkerHasFlurryTrigger::IsActiveInEncounter()
{
    return FindMuruBerserkerToStun(botAI);
}

bool MuruBerserkerCanBeDisarmedTrigger::IsActiveInEncounter()
{
    return FindMuruBerserkerToDisarm(botAI, GetReadyBerserkerDisarm(bot));
}

bool MuruFuryMageCastingFelFireballTrigger::IsActiveInEncounter()
{
    return FindMuruFuryMageToInterrupt(botAI);
}

bool MuruFuryMageHasSpellFuryTrigger::IsActiveInEncounter()
{
    return FindMuruFuryMageToSpellsteal(botAI);
}

bool MuruVoidSpawnAvailableForEnslaveTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARLOCK || bot->GetCharm())
        return false;

    return FindAvailableVoidSpawnForEnslave(botAI);
}

bool MuruWarlockHasEnslavedVoidSpawnTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_WARLOCK && GetEnslavedVoidSpawn(bot);
}

bool MuruVoidZoneIsNearTrigger::IsActiveInEncounter()
{
    Unit* muru = GetEncounterBoss();
    if (muru && IsMuruPhaseActive(muru))
        return false;

    return IsMuruVoidZoneNear(botAI);
}

// Phase 1 fiends spawn around M'uru, where Mass Dispel kills them before they reach anyone, so
// no one needs to move away from them.
bool MuruDarkFiendIsNearTrigger::IsActiveInEncounter()
{
    Unit* muru = GetEncounterBoss();
    if (muru && IsMuruPhaseActive(muru))
        return false;

    return IsMuruDarkFiendNear(botAI);
}

bool MuruTheSingularityIsNearTrigger::IsActiveInEncounter()
{
    Unit* entropius = FindThreatTarget(bot, "entropius");
    if (!entropius)
        return false;

    Creature* singularity = GetNearestMuruSingularity(bot);
    return singularity && bot->GetExactDist(singularity) < GetSingularityClearance(bot, entropius);
}

// An enslaved Void Spawn is commanded by its own action, so its stance isn't managed here.
bool MuruShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot) || GetEnslavedVoidSpawn(bot))
        return false;

    Unit* muru = GetEncounterBoss();
    bool const shouldBePassive = muru && ShouldMuruPetsBePassive(botAI, muru);
    return IsMinionStanceWrongForHold(bot, shouldBePassive);
}

bool MuruPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive())
        return false;

    Unit* muru = GetEncounterBoss();
    bool const shouldBePassive = ShouldMuruPetsBePassive(botAI, muru);
    if (pet->HasReactState(REACT_PASSIVE) && !shouldBePassive)
        return false;

    if (Unit* target = GetMuruPetTarget(botAI, pet, muru))
        return pet->GetVictim() != target;

    return shouldBePassive && muru && pet->GetVictim() == muru;
}

// Kil'jaeden <The Deceiver>

bool KiljaedenHandsOfTheDeceiverAreActiveTrigger::IsActiveInEncounter()
{
    return !GetKiljaedenHands(botAI).empty();
}

bool KiljaedenHandsShouldBeTankedSeparatelyTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* hand = GetKiljaedenTankedHand(botAI);
    return hand && AI_VALUE(Unit*, "current target") != hand;
}

bool KiljaedenHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* hand = nullptr;
    Player* tank = nullptr;
    return TryGetKiljaedenMisdirect(botAI, hand, tank) && hand->GetVictim() != tank;
}

bool KiljaedenShouldHoldDpsAtStartTrigger::IsActiveInEncounter()
{
    KiljaedenEncounterState const* state = FindKiljaedenState(bot->GetInstanceId());
    if (state && state->dpsHoldStartMs)
        return false;

    // Kil'jaeden becoming attackable puts the raid on his threat list. Not until then does the
    // tracker start the hold's clock, ensuring no bot attacks Kil'jaeden before it starts.
    return GetEncounterBoss() && IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool KiljaedenDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    return IsKiljaedenStartDpsHoldActive(botAI);
}

bool KiljaedenShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot) && AreKiljaedenPositionsActive(bot);
}

bool KiljaedenMeleeShouldSplitIntoTwoGroupsTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsTank(bot) &&
        AreKiljaedenPositionsActive(bot);
}

bool KiljaedenRangedShouldKeepFormationTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || !AreKiljaedenPositionsActive(bot))
        return false;

    // Allow Demo Locks with Metamorphosis to AoE the Reflections they can reach without entering
    // the Knockback because of their extremely strong AoE damage.
    if (bot->getClass() != CLASS_WARLOCK || !bot->HasAura(Id(SwpSpells::SPELL_METAMORPHOSIS)))
        return true;

    for (ObjectGuid const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->GetEntry() == Id(SwpNpcs::NPC_SINISTER_REFLECTION) &&
            !IsMeleeBlockedByKiljaedenKnockback(*bot, *unit))
        {
            return false;
        }
    }

    return true;
}

bool KiljaedenFireBloomOnImmunityClassTrigger::IsActiveInEncounter()
{
    if (!bot->HasAura(Id(SwpSpells::SPELL_FIRE_BLOOM)))
        return false;

    Unit* kiljaeden = GetEncounterBoss();
    return kiljaeden && CanClearKiljaedenFireBloomWithImmunity(bot, kiljaeden);
}

bool KiljaedenCastingDarknessOfAThousandSoulsTrigger::IsActiveInEncounter()
{
    if (HasKiljaedenDragonAura(bot))
        return false;

    Unit* kiljaeden = GetEncounterBoss();
    return kiljaeden && IsKiljaedenCastingDarknessOfAThousandSouls(kiljaeden);
}

bool KiljaedenDragonOrbIsActiveTrigger::IsActiveInEncounter()
{
    if (GetKiljaedenDragonOrbUser(bot) != bot || HasKiljaedenDragonAura(bot))
        return false;

    Unit* kiljaeden = GetEncounterBoss();
    if (!kiljaeden || kiljaeden->GetHealthPct() > KILJAEDEN_PHASE3_HEALTH_PCT)
        return false;

    for (GameObject* orb : GetKiljaedenDragonOrbs(bot))
    {
        if (!orb->HasGameObjectFlag(GO_FLAG_IN_USE) &&
            !orb->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        {
            return true;
        }
    }

    return false;
}

bool KiljaedenBotControlsDragonTrigger::IsActiveInEncounter()
{
    return HasKiljaedenDragonAura(bot) && GetKiljaedenControlledDragon(bot);
}

// Shield of the Blue stuns the dragon that casts it. The dragon dies on the last tick of its
// second Shield, before the stun expires. The possession ends before the stun is removed,
// so the unroot is applied to the dragon, while the orb user bot is left with the root flag set.
bool KiljaedenStaleRootAfterDragonTrigger::IsActiveInEncounter()
{
    if (!HasUsedKiljaedenDragonOrb(bot) || HasKiljaedenDragonAura(bot))
        return false;

    return HasStaleRootFlag(bot);
}
