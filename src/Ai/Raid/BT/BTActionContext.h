/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BTACTIONCONTEXT_H
#define PLAYERBOTS_BTACTIONCONTEXT_H

#include "BTActions.h"
#include "NamedObjectContext.h"

class RaidBlackTempleActionContext : public NamedObjectContext<Action>
{
public:
    RaidBlackTempleActionContext()
    {
        // Shared
        Register<BlackTempleResetEncounterStatesAction>("black temple reset encounter states");
        Register<BlackTempleAssignClassRolesAction>("black temple assign class roles");
        Register<BlackTempleRecordBossPullAction>("black temple record boss pull");
        Register<BlackTempleSelectTargetForHoldAction>("black temple select target for hold");
        Register<BlackTempleSetPetStanceAction>("black temple set pet stance");

        // Trash
        Register<SisterOfPleasureMarkWithSkullAction>("sister of pleasure mark with skull");
        Register<SisterOfPleasureFocusDpsAction>("sister of pleasure focus dps");
        Register<SisterOfPainControlPetAction>("sister of pain control pet");
        Register<ShadowmoonReaverStopWandAction>("shadowmoon reaver stop wand");
        Register<ShadowmoonReaverControlCasterPetAction>("shadowmoon reaver control caster pet");

        // High Warlord Naj'entus
        RegisterNamed<BlackTempleMisdirectToMainTankAction>(
            "high warlord naj'entus misdirect to main tank",
            BtHelpers::BtBosses::DATA_HIGH_WARLORD_NAJENTUS);
        RegisterNamed<BlackTemplePositionBossAction>(
            "high warlord naj'entus tanks position boss",
            BtHelpers::BtBosses::DATA_HIGH_WARLORD_NAJENTUS, BtHelpers::NAJENTUS_TANK_POSITION);
        RegisterNamed<BlackTempleSpreadRangedAction>(
            "high warlord naj'entus spread ranged", BtHelpers::NAJENTUS_RANGED_SPREAD_DISTANCE);
        Register<HighWarlordNajentusAssignSpineRemoverAction>(
            "high warlord naj'entus assign spine remover");
        Register<HighWarlordNajentusRemoveImpalingSpineAction>(
            "high warlord naj'entus remove impaling spine");
        Register<HighWarlordNajentusAssignSpineThrowerAction>(
            "high warlord naj'entus assign spine thrower");
        Register<HighWarlordNajentusThrowImpalingSpineAction>(
            "high warlord naj'entus throw impaling spine");

        // Supremus
        RegisterNamed<BlackTempleMisdirectToMainTankAction>(
            "supremus misdirect to main tank", BtHelpers::BtBosses::DATA_SUPREMUS);
        RegisterNamed<BlackTemplePositionBossAction>(
            "supremus tanks position boss", BtHelpers::BtBosses::DATA_SUPREMUS,
            BtHelpers::SUPREMUS_INITIAL_TANK_POSITION);
        RegisterNamed<BlackTempleSpreadRangedAction>(
            "supremus spread ranged", BtHelpers::SUPREMUS_RANGED_SPREAD_DISTANCE);
        Register<SupremusKiteBossAction>("supremus kite boss");
        Register<SupremusMoveAwayFromFireAction>("supremus move away from fire");
        Register<SupremusReachAroundFireAction>("supremus reach around fire");

        // Shade of Akama
        Register<ShadeOfAkamaAttackAndMarkChannelersAndSorcerersAction>(
            "shade of akama attack and mark channelers and sorcerers");

        // Teron Gorefiend
        RegisterNamed<BlackTempleMisdirectToMainTankAction>(
            "teron gorefiend misdirect to main tank", BtHelpers::BtBosses::DATA_TERON_GOREFIEND);
        RegisterNamed<BlackTemplePositionBossAction>(
            "teron gorefiend tanks position boss", BtHelpers::BtBosses::DATA_TERON_GOREFIEND,
            BtHelpers::GOREFIEND_TANK_POSITION);
        Register<TeronGorefiendPositionRangedOnBalconyAction>(
            "teron gorefiend position ranged on balcony");
        Register<TeronGorefiendAvoidShadowOfDeathAction>("teron gorefiend avoid shadow of death");
        Register<TeronGorefiendMoveToCornerToDieAction>("teron gorefiend move to corner to die");
        Register<TeronGorefiendDestroyShadowyConstructsAction>(
            "teron gorefiend destroy shadowy constructs");

        // Gurtogg Bloodboil
        RegisterNamed<BlackTempleMisdirectToMainTankAction>(
            "gurtogg bloodboil misdirect to main tank",
            BtHelpers::BtBosses::DATA_GURTOGG_BLOODBOIL);
        constexpr bool allTanks = true;
        RegisterNamed<BlackTemplePositionBossAction>(
            "gurtogg bloodboil tanks position boss", BtHelpers::BtBosses::DATA_GURTOGG_BLOODBOIL,
            BtHelpers::GURTOGG_TANK_POSITION, allTanks);
        Register<GurtoggBloodboilRotateRangedGroupsAction>(
            "gurtogg bloodboil rotate ranged groups");
        Register<GurtoggBloodboilMeleeMoveBehindAction>("gurtogg bloodboil melee move behind");
        Register<GurtoggBloodboilRangedMoveOutOfFrontalConeAction>(
            "gurtogg bloodboil ranged move out of frontal cone");
        RegisterNamed<BlackTemplePositionBossAction>(
            "gurtogg bloodboil lead boss to tank position",
            BtHelpers::BtBosses::DATA_GURTOGG_BLOODBOIL, BtHelpers::GURTOGG_TANK_POSITION);
        Register<GurtoggBloodboilStopAttackingAction>("gurtogg bloodboil stop attacking");

        // Reliquary of Souls
        Register<ReliquaryOfSoulsMisdirectToMainTankAction>(
            "reliquary of souls misdirect to main tank");
        Register<ReliquaryOfSoulsAdjustDistanceFromSufferingAction>(
            "reliquary of souls adjust distance from suffering");
        Register<ReliquaryOfSoulsHealersDpsSufferingAction>(
            "reliquary of souls healers dps suffering");
        Register<ReliquaryOfSoulsSpellstealRuneShieldAction>(
            "reliquary of souls spellsteal rune shield");
        RegisterNamed<BlackTempleCastSpellReflectionAction>(
            "reliquary of souls spell reflect deaden");

        // Mother Shahraz
        RegisterNamed<BlackTempleMisdirectToMainTankAction>(
            "mother shahraz misdirect to main tank", BtHelpers::BtBosses::DATA_MOTHER_SHAHRAZ);
        Register<MotherShahrazTanksPositionBossAction>("mother shahraz tanks position boss");
        Register<MotherShahrazMoveUnderSouthStatueAction>("mother shahraz move under south statue");
        Register<MotherShahrazMoveUnderNorthStatueAction>("mother shahraz move under north statue");
        Register<MotherShahrazBreakFatalAttractionAction>("mother shahraz break fatal attraction");

        // Illidari Council
        Register<IllidariCouncilMisdirectToTanksAction>("illidari council misdirect to tanks");
        Register<IllidariCouncilMainTankPositionGathiosAction>(
            "illidari council main tank position gathios");
        RegisterNamed<BlackTempleCastSpellReflectionAction>(
            "illidari council main tank reflect judgement of command");
        Register<IllidariCouncilInterruptCircleOfHealingAction>(
            "illidari council interrupt circle of healing");
        Register<IllidariCouncilFirstAssistTankFocusMalandeAction>(
            "illidari council first assist tank focus malande");
        Register<IllidariCouncilSecondAssistTankPositionVerasAction>(
            "illidari council second assist tank position veras");
        Register<IllidariCouncilMageTankPositionZerevorAction>(
            "illidari council mage tank position zerevor");
        Register<IllidariCouncilPositionMageTankHealerAction>(
            "illidari council position mage tank healer");
        Register<IllidariCouncilHealMageTankAction>("illidari council heal mage tank");
        Register<IllidariCouncilPositionToInterruptMalandeAction>(
            "illidari council position to interrupt malande");
        Register<IllidariCouncilNonTanksAvoidZerevorAction>(
            "illidari council non-tanks avoid zerevor");
        Register<IllidariCouncilMoveAroundZerevorAction>("illidari council move around zerevor");
        RegisterNamed<BlackTempleSpreadRangedAction>(
            "illidari council spread ranged", BtHelpers::COUNCIL_RANGED_SPREAD_DISTANCE);
        Register<IllidariCouncilSetPetStanceAction>("illidari council set pet stance");
        Register<IllidariCouncilCommandPetTargetAction>("illidari council command pet target");
        Register<IllidariCouncilAssignDpsTargetsAction>("illidari council assign dps targets");
        Register<IllidariCouncilManageDpsTimerAction>("illidari council manage dps timer");
        Register<IllidariCouncilAnnounceClassRolesAction>("illidari council announce class roles");

        // Illidan Stormrage <The Betrayer>
        Register<IllidanStormragePositionOnGrateDuringSpeechAction>(
            "illidan stormrage position on grate during speech");
        Register<IllidanStormrageMisdirectToTanksAction>("illidan stormrage misdirect to tanks");
        Register<IllidanStormrageMainTankRepositionBossAction>(
            "illidan stormrage main tank reposition boss");
        Register<IllidanStormrageIsolateBotWithInfectionAction>(
            "illidan stormrage isolate bot with infection");
        Register<IllidanStormrageTrackInfectionsAction>("illidan stormrage track infections");
        Register<IllidanStormrageAssistTanksHandleFlamesAction>(
            "illidan stormrage assist tanks handle flames");
        Register<IllidanStormrageSetPetStanceAction>("illidan stormrage set pet stance");
        Register<IllidanStormrageCommandPetAttackAddAction>(
            "illidan stormrage command pet attack add");
        Register<IllidanStormragePositionAboveGrateAction>(
            "illidan stormrage position above grate");
        Register<IllidanStormrageClearDebuffWithImmunityAction>(
            "illidan stormrage clear debuff with immunity");
        Register<IllidanStormrageCancelImmunityAction>("illidan stormrage cancel immunity");
        Register<IllidanStormrageRecallTotemsAction>("illidan stormrage recall totems");
        Register<IllidanStormragePositionForLandingAction>(
            "illidan stormrage position for landing");
        Register<IllidanStormrageStopAttackingAction>("illidan stormrage stop attacking");
        Register<IllidanStormrageSpreadRangedAction>("illidan stormrage spread ranged");
        Register<IllidanStormrageReachShadowDemonAction>("illidan stormrage reach shadow demon");
        Register<IllidanStormrageMeleeStayAwayFromDemonFormAction>(
            "illidan stormrage melee stay away from demon form");
        Register<IllidanStormrageWarlockTankHandleDemonFormAction>(
            "illidan stormrage warlock tank handle demon form");
        Register<IllidanStormrageSeedShadowDemonsAction>("illidan stormrage seed shadow demons");
        Register<IllidanStormrageAssignTargetPriorityAction>(
            "illidan stormrage assign target priority");
        Register<IllidanStormrageTrackPhasesAction>("illidan stormrage track phases");
        Register<IllidanStormrageClearHazardsAction>("illidan stormrage clear hazards");
        Register<IllidanStormrageAnnounceClassRolesAction>(
            "illidan stormrage announce class roles");
    }
};

#endif
