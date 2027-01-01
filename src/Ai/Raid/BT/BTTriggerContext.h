/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BTTRIGGERCONTEXT_H
#define PLAYERBOTS_BTTRIGGERCONTEXT_H

#include "BTTriggers.h"
#include "NamedObjectContext.h"

class RaidBlackTempleTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidBlackTempleTriggerContext()
    {
        // Shared
        Register<BlackTempleNoEncounterInProgressTrigger>("black temple no encounter in progress");
        Register<BlackTempleClassRolesShouldBeAssignedTrigger>(
            "black temple class roles should be assigned");
        Register<BlackTempleShouldRecordBossPullTrigger>("black temple should record boss pull");
        Register<BlackTempleAssistTankPullHoldIsActiveTrigger>(
            "black temple assist tank pull hold is active");
        Register<BlackTempleDpsPullHoldIsActiveTrigger>("black temple dps pull hold is active");
        Register<BlackTempleShouldManagePetAggressionTrigger>(
            "black temple should manage pet aggression");

        // Trash
        Register<SisterOfPleasureShouldBeMarkedTrigger>("sister of pleasure should be marked");
        Register<SisterOfPleasureShouldBeFocusedTrigger>("sister of pleasure should be focused");
        Register<SisterOfPainShouldControlPetTrigger>("sister of pain should control pet");
        Register<ShadowmoonReaverWandBuildsChargesTrigger>("shadowmoon reaver wand builds charges");
        Register<ShadowmoonReaverShouldControlCasterPetTrigger>(
            "shadowmoon reaver should control caster pet");

        // High Warlord Naj'entus
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "high warlord naj'entus hunter should misdirect",
            BtHelpers::BtBosses::DATA_HIGH_WARLORD_NAJENTUS);
        Register<HighWarlordNajentusShouldBeTankedTrigger>(
            "high warlord naj'entus should be tanked");
        Register<HighWarlordNajentusRangedShouldSpreadTrigger>(
            "high warlord naj'entus ranged should spread");
        Register<HighWarlordNajentusImpaledPlayerNeedsRemoverTrigger>(
            "high warlord naj'entus impaled player needs remover");
        Register<HighWarlordNajentusImpalingSpineOnGroupMemberTrigger>(
            "high warlord naj'entus impaling spine on group member");
        Register<HighWarlordNajentusNeedsSpineThrowerTrigger>(
            "high warlord naj'entus needs spine thrower");
        Register<HighWarlordNajentusHasTidalShieldTrigger>(
            "high warlord naj'entus has tidal shield");

        // Supremus
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "supremus hunter should misdirect", BtHelpers::BtBosses::DATA_SUPREMUS);
        Register<SupremusShouldBePulledBackByTankTrigger>("supremus should be pulled back by tank");
        Register<SupremusRangedShouldSpreadTrigger>("supremus ranged should spread");
        Register<SupremusFixatedOnBotTrigger>("supremus fixated on bot");
        Register<SupremusNearFireTrigger>("supremus near fire");
        Register<SupremusReachBlockedByFireTrigger>("supremus reach blocked by fire");

        // Shade of Akama
        Register<ShadeOfAkamaShouldFocusAttacksOnChannelersAndSorcerersTrigger>(
            "shade of akama should focus attacks on channelers and sorcerers");

        // Teron Gorefiend
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "teron gorefiend hunter should misdirect", BtHelpers::BtBosses::DATA_TERON_GOREFIEND);
        Register<TeronGorefiendShouldBeTankedTrigger>("teron gorefiend should be tanked");
        Register<TeronGorefiendRangedShouldPositionOnBalconyTrigger>(
            "teron gorefiend ranged should position on balcony");
        Register<TeronGorefiendCastsShadowOfDeathTrigger>("teron gorefiend casts shadow of death");
        Register<TeronGorefiendShouldPositionForVengefulSpiritTrigger>(
            "teron gorefiend should position for vengeful spirit");
        Register<TeronGorefiendTransformedIntoVengefulSpiritTrigger>(
            "teron gorefiend transformed into vengeful spirit");

        // Gurtogg Bloodboil
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "gurtogg bloodboil hunter should misdirect",
            BtHelpers::BtBosses::DATA_GURTOGG_BLOODBOIL);
        Register<GurtoggBloodboilShouldBeTankedTrigger>("gurtogg bloodboil should be tanked");
        Register<GurtoggBloodboilShouldPositionForBloodboilTrigger>(
            "gurtogg bloodboil should position for bloodboil");
        Register<GurtoggBloodboilMeleeShouldStayBehindTrigger>(
            "gurtogg bloodboil melee should stay behind");
        Register<GurtoggBloodboilRangedShouldAvoidFrontalConeTrigger>(
            "gurtogg bloodboil ranged should avoid frontal cone");
        Register<GurtoggBloodboilFelRageOnBotTrigger>("gurtogg bloodboil fel rage on bot");
        Register<GurtoggBloodboilShouldStopAttackingTrigger>(
            "gurtogg bloodboil should stop attacking");

        // Reliquary of Souls
        Register<ReliquaryOfSoulsHunterShouldMisdirectTrigger>(
            "reliquary of souls hunter should misdirect");
        Register<ReliquaryOfSoulsShouldPositionForSufferingTrigger>(
            "reliquary of souls should position for suffering");
        Register<ReliquaryOfSoulsHealersShouldAttackSufferingTrigger>(
            "reliquary of souls healers should attack suffering");
        Register<ReliquaryOfSoulsEssenceOfDesireHasRuneShieldTrigger>(
            "reliquary of souls essence of desire has rune shield");
        Register<ReliquaryOfSoulsEssenceOfDesireCastingDeadenTrigger>(
            "reliquary of souls essence of desire casting deaden");

        // Mother Shahraz
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "mother shahraz hunter should misdirect", BtHelpers::BtBosses::DATA_MOTHER_SHAHRAZ);
        Register<MotherShahrazShouldBeTankedTrigger>("mother shahraz should be tanked");
        Register<MotherShahrazMeleeShouldWaitForPositioningTrigger>(
            "mother shahraz melee should wait for positioning");
        Register<MotherShahrazRangedShouldStandUnderSouthStatueTrigger>(
            "mother shahraz ranged should stand under south statue");
        Register<MotherShahrazMeleeShouldStandUnderNorthStatueTrigger>(
            "mother shahraz melee should stand under north statue");
        Register<MotherShahrazBotHasFatalAttractionTrigger>(
            "mother shahraz bot has fatal attraction");

        // Illidari Council
        RegisterNamed<BlackTempleHunterShouldMisdirectTrigger>(
            "illidari council hunter should misdirect", BtHelpers::BtBosses::DATA_ILLIDARI_COUNCIL);
        Register<IllidariCouncilGathiosShouldBeTankedTrigger>(
            "illidari council gathios should be tanked");
        Register<IllidariCouncilGathiosCastingJudgementOfCommandTrigger>(
            "illidari council gathios casting judgement of command");
        Register<IllidariCouncilMalandeCastingCircleOfHealingTrigger>(
            "illidari council malande casting circle of healing");
        Register<IllidariCouncilMalandeShouldBeTankedTrigger>(
            "illidari council malande should be tanked");
        Register<IllidariCouncilVerasShouldBeTankedTrigger>(
            "illidari council veras should be tanked");
        Register<IllidariCouncilZerevorShouldBeTankedByMageTrigger>(
            "illidari council zerevor should be tanked by mage");
        Register<IllidariCouncilMageTankHealerShouldRepositionTrigger>(
            "illidari council mage tank healer should reposition");
        Register<IllidariCouncilMageTankShouldBeHealedTrigger>(
            "illidari council mage tank should be healed");
        Register<IllidariCouncilRangedInterrupterShouldRepositionTrigger>(
            "illidari council ranged interrupter should reposition");
        Register<IllidariCouncilNonTanksShouldAvoidZerevorTrigger>(
            "illidari council non-tanks should avoid zerevor");
        Register<IllidariCouncilZerevorIsInTheWayTrigger>("illidari council zerevor is in the way");
        Register<IllidariCouncilRangedShouldSpreadTrigger>("illidari council ranged should spread");
        Register<IllidariCouncilShouldManagePetAggressionTrigger>(
            "illidari council should manage pet aggression");
        Register<IllidariCouncilPetShouldSwitchTargetTrigger>(
            "illidari council pet should switch target");
        Register<IllidariCouncilShouldAssignDpsPriorityTrigger>(
            "illidari council should assign dps priority");
        Register<IllidariCouncilShouldManageDpsTimerTrigger>(
            "illidari council should manage dps timer");

        // Illidan Stormrage <The Betrayer>
        Register<IllidanStormrageShouldPositionForPullTrigger>(
            "illidan stormrage should position for pull");
        Register<IllidanStormrageHunterShouldMisdirectTrigger>(
            "illidan stormrage hunter should misdirect");
        Register<IllidanStormrageShouldBeTankedTrigger>("illidan stormrage should be tanked");
        Register<IllidanStormrageParasiticShadowfiendOnGroupMemberTrigger>(
            "illidan stormrage parasitic shadowfiend on group member");
        Register<IllidanStormrageShouldTrackInfectionsTrigger>(
            "illidan stormrage should track infections");
        Register<IllidanStormrageFlamesOfAzzinothShouldBeTankedTrigger>(
            "illidan stormrage flames of azzinoth should be tanked");
        Register<IllidanStormrageShouldManagePetAggressionTrigger>(
            "illidan stormrage should manage pet aggression");
        Register<IllidanStormragePetShouldAttackShadowfiendTrigger>(
            "illidan stormrage pet should attack shadowfiend");
        Register<IllidanStormragePetShouldAttackShadowDemonTrigger>(
            "illidan stormrage pet should attack shadow demon");
        Register<IllidanStormrageShouldPositionAboveGrateTrigger>(
            "illidan stormrage should position above grate");
        Register<IllidanStormrageImmunityCanClearDebuffTrigger>(
            "illidan stormrage immunity can clear debuff");
        Register<IllidanStormrageImmunityNoLongerNeededTrigger>(
            "illidan stormrage immunity no longer needed");
        Register<IllidanStormrageShamanHasTotemsBeforeTanksHaveAggroTrigger>(
            "illidan stormrage shaman has totems before tanks have aggro");
        Register<IllidanStormrageShouldPositionForLandingTrigger>(
            "illidan stormrage should position for landing");
        Register<IllidanStormrageShouldStopAttackingTrigger>(
            "illidan stormrage should stop attacking");
        Register<IllidanStormrageRangedShouldSpreadTrigger>(
            "illidan stormrage ranged should spread");
        Register<IllidanStormrageRangedShouldReachShadowDemonTrigger>(
            "illidan stormrage ranged should reach shadow demon");
        Register<IllidanStormrageMeleeShouldStayAwayFromDemonFormTrigger>(
            "illidan stormrage melee should stay away from demon form");
        Register<IllidanStormrageWarlockShouldTankDemonFormTrigger>(
            "illidan stormrage warlock should tank demon form");
        Register<IllidanStormrageWarlockShouldSeedShadowDemonsTrigger>(
            "illidan stormrage warlock should seed shadow demons");
        Register<IllidanStormrageShouldAssignTargetPriorityTrigger>(
            "illidan stormrage should assign target priority");
        Register<IllidanStormrageShouldTrackPhasesTrigger>("illidan stormrage should track phases");
        Register<IllidanStormrageShouldClearHazardsBeforeLandingTrigger>(
            "illidan stormrage should clear hazards before landing");
    }
};

#endif
