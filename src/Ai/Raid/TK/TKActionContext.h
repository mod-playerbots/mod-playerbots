/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TKACTIONCONTEXT_H
#define PLAYERBOTS_TKACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "TKActions.h"

class RaidTempestKeepActionContext : public NamedObjectContext<Action>
{
public:
    RaidTempestKeepActionContext()
    {
        // Shared
        Register<TempestKeepResetEncounterStatesAction>("tempest keep reset encounter states");
        Register<TempestKeepClearStaleFallingFlagAction>("tempest keep clear stale falling flag");
        Register<TempestKeepAssignClassRolesAction>("tempest keep assign class roles");
        Register<TempestKeepSetTremorTotemAction>("tempest keep set tremor totem");

        // Trash
        Register<CrimsonHandCenturionCastPolymorphAction>("crimson hand centurion cast polymorph");
        Register<BloodwarderMarshalRunAwayFromWhirlwindAction>(
            "bloodwarder marshal run away from whirlwind");

        // Al'ar <Phoenix God>
        Register<AlarMisdirectBossToMainTankAction>("al'ar misdirect boss to main tank");
        Register<AlarBossTanksMoveBetweenPlatformsAction>(
            "al'ar boss tanks move between platforms");
        Register<AlarMeleeDpsMoveBetweenPlatformsAction>("al'ar melee dps move between platforms");
        Register<AlarRangedAndEmberTankMoveUnderPlatformsAction>(
            "al'ar ranged and ember tank move under platforms");
        Register<AlarAssistTanksPickUpEmbersAction>("al'ar assist tanks pick up embers");
        Register<AlarAssignNonTankTargetAction>("al'ar assign non-tank target");
        Register<AlarJumpFromPlatformAction>("al'ar jump from platform");
        Register<AlarMoveAwayFromRebirthAction>("al'ar move away from rebirth");
        Register<AlarSwapTanksOnBossAction>("al'ar swap tanks on boss");
        Register<AlarAvoidFlamePatchesAndDiveBombsAction>(
            "al'ar avoid flame patches and dive bombs");
        Register<AlarManagePhaseTrackerAction>("al'ar manage phase tracker");

        // Void Reaver
        Register<VoidReaverTanksPositionBossAction>("void reaver tanks position boss");
        Register<VoidReaverUseAggroDumpAbilityAction>("void reaver use aggro dump ability");
        Register<VoidReaverRangedBackOffAndSpreadAction>("void reaver ranged back off and spread");
        Register<VoidReaverAvoidArcaneOrbAction>("void reaver avoid arcane orb");

        // High Astromancer Solarian
        Register<HighAstromancerSolarianMainTankPickUpBossAction>(
            "high astromancer solarian main tank pick up boss");
        Register<HighAstromancerSolarianMoveAwayFromGroupAction>(
            "high astromancer solarian move away from group");
        Register<HighAstromancerSolarianTargetSolariumPriestsAction>(
            "high astromancer solarian target solarium priests");

        // Kael'thas Sunstrider <Lord of the Blood Elves>
        Register<KaelthasSunstriderMoveToApproachWaitingPositionAction>(
            "kael'thas sunstrider move to approach waiting position");
        Register<KaelthasSunstriderMoveToNextEnemyWaitingPositionAction>(
            "kael'thas sunstrider move to next enemy waiting position");
        Register<KaelthasSunstriderMoveToRevivalWaitingPositionAction>(
            "kael'thas sunstrider move to revival waiting position");
        Register<KaelthasSunstriderKiteThaladredAction>("kael'thas sunstrider kite thaladred");
        Register<KaelthasSunstriderUseSpeedBoostAction>("kael'thas sunstrider use speed boost");
        Register<KaelthasSunstriderRangedMoveAwayFromThaladredAction>(
            "kael'thas sunstrider ranged move away from thaladred");
        Register<KaelthasSunstriderMeleeTanksPositionAdvisorsAction>(
            "kael'thas sunstrider melee tanks position advisors");
        Register<KaelthasSunstriderWarlockTankPositionCapernianAction>(
            "kael'thas sunstrider warlock tank position capernian");
        Register<KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction>(
            "kael'thas sunstrider spread and move away from capernian");
        Register<KaelthasSunstriderHandleAdvisorRolesInPhase3Action>(
            "kael'thas sunstrider handle advisor roles in phase 3");
        Register<KaelthasSunstriderHealAssignedTankAction>(
            "kael'thas sunstrider heal assigned tank");
        Register<KaelthasSunstriderAssignAdvisorDpsPriorityAction>(
            "kael'thas sunstrider assign advisor dps priority");
        Register<KaelthasSunstriderManageAdvisorDpsTimerAction>(
            "kael'thas sunstrider manage advisor dps timer");
        Register<KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction>(
            "kael'thas sunstrider assign legendary weapon dps priority");
        Register<KaelthasSunstriderMoveDevastationAwayAction>(
            "kael'thas sunstrider move devastation away");
        Register<KaelthasSunstriderLootLegendaryWeaponsAction>(
            "kael'thas sunstrider loot legendary weapons");
        Register<KaelthasSunstriderEquipLegendaryWeaponsAction>(
            "kael'thas sunstrider equip legendary weapons");
        Register<KaelthasSunstriderUseLegendaryWeaponsAction>(
            "kael'thas sunstrider use legendary weapons");
        Register<KaelthasSunstriderReequipGearAction>("kael'thas sunstrider reequip gear");
        Register<KaelthasSunstriderRecordPullAction>("kael'thas sunstrider record pull");
        Register<KaelthasSunstriderAssistTankSelectBossAction>(
            "kael'thas sunstrider assist tank select boss");
        Register<KaelthasSunstriderAvoidFlameStrikeAction>(
            "kael'thas sunstrider avoid flame strike");
        Register<KaelthasSunstriderTanksPositionBossAction>(
            "kael'thas sunstrider tanks position boss");
        Register<KaelthasSunstriderAssignFinalPhaseTargetAction>(
            "kael'thas sunstrider assign final phase target");
        Register<KaelthasSunstriderBreakMindControlAction>(
            "kael'thas sunstrider break mind control");
        Register<KaelthasSunstriderSpreadOutInMidairAction>(
            "kael'thas sunstrider spread out in midair");
        Register<KaelthasSunstriderSetPetStanceAction>("kael'thas sunstrider set pet stance");
        Register<KaelthasSunstriderAnnounceClassRolesAction>(
            "kael'thas sunstrider announce class roles");
    }
};

#endif
