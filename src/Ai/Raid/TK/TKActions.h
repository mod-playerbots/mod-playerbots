/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TKACTIONS_H
#define PLAYERBOTS_TKACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "MovementActions.h"
#include "TKHelpers.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

class LootObject;

// Shared

class TempestKeepResetEncounterStatesAction : public Action
{
public:
    TempestKeepResetEncounterStatesAction(PlayerbotAI* botAI)
        : Action(botAI, "tempest keep reset encounter states") {}
    bool Execute(Event event) override;
};

class TempestKeepClearStaleFallingFlagAction : public Action
{
public:
    TempestKeepClearStaleFallingFlagAction(PlayerbotAI* botAI)
        : Action(botAI, "tempest keep clear stale falling flag") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class TempestKeepAssignClassRolesAction : public Action
{
public:
    TempestKeepAssignClassRolesAction(PlayerbotAI* botAI)
        : Action(botAI, "tempest keep assign class roles") {}
    bool Execute(Event event) override;
};

class TempestKeepSetTremorTotemAction : public Action
{
public:
    TempestKeepSetTremorTotemAction(PlayerbotAI* botAI)
        : Action(botAI, "tempest keep set tremor totem") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// Trash

class CrimsonHandCenturionCastPolymorphAction : public Action
{
public:
    CrimsonHandCenturionCastPolymorphAction(PlayerbotAI* botAI)
        : Action(botAI, "crimson hand centurion cast polymorph") {}
    bool Execute(Event event) override;
};

class BloodwarderMarshalRunAwayFromWhirlwindAction : public MovementAction
{
public:
    BloodwarderMarshalRunAwayFromWhirlwindAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "bloodwarder marshal run away from whirlwind") {}
    bool Execute(Event event) override;
};

// Al'ar <Phoenix God>

class AlarMisdirectBossToMainTankAction : public Action
{
public:
    AlarMisdirectBossToMainTankAction(PlayerbotAI* botAI)
        : Action(botAI, "al'ar misdirect boss to main tank") {}
    bool Execute(Event event) override;
};

class AlarBossTanksMoveBetweenPlatformsAction : public AttackAction
{
public:
    AlarBossTanksMoveBetweenPlatformsAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "al'ar boss tanks move between platforms") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class AlarMeleeDpsMoveBetweenPlatformsAction : public MovementAction
{
public:
    AlarMeleeDpsMoveBetweenPlatformsAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "al'ar melee dps move between platforms") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class AlarRangedAndEmberTankMoveUnderPlatformsAction : public MovementAction
{
public:
    AlarRangedAndEmberTankMoveUnderPlatformsAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "al'ar ranged and ember tank move under platforms") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class AlarAssistTanksPickUpEmbersAction : public AttackAction
{
public:
    AlarAssistTanksPickUpEmbersAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "al'ar assist tanks pick up embers") {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool HandlePhase1Embers(Unit* alar);
    Position GetPhase1EmberPosition(int8 platformIndex, bool isLeftover);
    bool HandlePhase2Embers(Unit* alar, Event const& event);
};

class AlarAssignNonTankTargetAction : public AttackAction
{
public:
    AlarAssignNonTankTargetAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "al'ar assign non-tank target") {}
    bool Execute(Event event) override;
};

class AlarJumpFromPlatformAction : public MovementAction
{
public:
    AlarJumpFromPlatformAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "al'ar jump from platform") {}
    bool Execute(Event event) override;
};

class AlarMoveAwayFromRebirthAction : public MovementAction
{
public:
    AlarMoveAwayFromRebirthAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "al'ar move away from rebirth") {}
    bool Execute(Event event) override;
};

class AlarSwapTanksOnBossAction : public AttackAction
{
public:
    AlarSwapTanksOnBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "al'ar swap tanks on boss") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class AlarAvoidFlamePatchesAndDiveBombsAction : public MovementAction
{
public:
    AlarAvoidFlamePatchesAndDiveBombsAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "al'ar avoid flame patches and dive bombs") {}
    bool Execute(Event event) override;

private:
    bool IsDiveBombSequence(Unit* alar);
    bool IsTankWithoutAggro(Unit* alar);
    bool AvoidFlamePatch();
    Position FindSafestNearbyPosition(
        std::vector<Unit*> const& flamePatches, float hazardRadius);
    bool IsPathSafe(
        Position const& start, Position const& end, std::vector<Unit*> const& flamePatches,
        float hazardRadius);
    bool HandleDiveBomb(Unit* alar);
};

class AlarManagePhaseTrackerAction : public Action
{
public:
    AlarManagePhaseTrackerAction(PlayerbotAI* botAI)
        : Action(botAI, "al'ar manage phase tracker") {}
    bool Execute(Event event) override;
};

// Void Reaver

class VoidReaverTanksPositionBossAction : public AttackAction
{
public:
    VoidReaverTanksPositionBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "void reaver tanks position boss") {}
    bool Execute(Event event) override;
};

class VoidReaverUseAggroDumpAbilityAction : public Action
{
public:
    VoidReaverUseAggroDumpAbilityAction(PlayerbotAI* botAI)
        : Action(botAI, "void reaver use aggro dump ability") {}
    bool Execute(Event event) override;
};

class VoidReaverRangedBackOffAndSpreadAction : public MovementAction
{
public:
    VoidReaverRangedBackOffAndSpreadAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "void reaver ranged back off and spread") {}
    bool Execute(Event event) override;
};

class VoidReaverAvoidArcaneOrbAction : public MovementAction
{
public:
    VoidReaverAvoidArcaneOrbAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "void reaver avoid arcane orb") {}
    bool Execute(Event event) override;
};

// High Astromancer Solarian

class HighAstromancerSolarianMainTankPickUpBossAction : public AttackAction
{
public:
    HighAstromancerSolarianMainTankPickUpBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "high astromancer solarian main tank pick up boss") {}
    bool Execute(Event event) override;
};

class HighAstromancerSolarianMoveAwayFromGroupAction : public MovementAction
{
public:
    HighAstromancerSolarianMoveAwayFromGroupAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "high astromancer solarian move away from group") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class HighAstromancerSolarianTargetSolariumPriestsAction : public AttackAction
{
public:
    HighAstromancerSolarianTargetSolariumPriestsAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "high astromancer solarian target solarium priests") {}
    bool Execute(Event event) override;

private:
    std::vector<Player*> GetMeleeBots();
    Unit* AssignSolariumPriestsToMeleeBots(
        std::pair<Unit*, Unit*> const& priestsPair, std::vector<Player*> const& meleeMembers);
};

// Kael'thas Sunstrider <Lord of the Blood Elves>

class KaelthasSunstriderMoveToApproachWaitingPositionAction : public MovementAction
{
public:
    KaelthasSunstriderMoveToApproachWaitingPositionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider move to approach waiting position") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderMoveToNextEnemyWaitingPositionAction : public MovementAction
{
public:
    KaelthasSunstriderMoveToNextEnemyWaitingPositionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider move to next enemy waiting position") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class KaelthasSunstriderMoveToRevivalWaitingPositionAction : public MovementAction
{
public:
    KaelthasSunstriderMoveToRevivalWaitingPositionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider move to revival waiting position") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class KaelthasSunstriderKiteThaladredAction : public MovementAction
{
public:
    KaelthasSunstriderKiteThaladredAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider kite thaladred") {}
    bool Execute(Event event) override;
    bool ResetLastStep()
    {
        if (!_lastStepMs)
            return false;

        _lastStepMs.reset();
        _lastAngle = 0.0f;
        return true;
    }

private:
    struct KiteStep
    {
        Position position;
        float angle;
        float closestDistance;
    };
    std::optional<KiteStep> FindKiteStep(
        Unit* thaladred, std::vector<TkHelpers::AdvisorHazard> const& hazards);
    float _lastAngle = 0.0f;
    std::optional<uint32> _lastStepMs;
};

class KaelthasSunstriderUseSpeedBoostAction : public Action
{
public:
    KaelthasSunstriderUseSpeedBoostAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider use speed boost") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderRangedMoveAwayFromThaladredAction : public MovementAction
{
public:
    KaelthasSunstriderRangedMoveAwayFromThaladredAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider ranged move away from thaladred") {}
    bool Execute(Event event) override;

private:
    std::optional<Position> FindStep(
        float preferredAngle, float awayAngle,
        std::vector<TkHelpers::AdvisorHazard> const& hazards);
};

class KaelthasSunstriderMeleeTanksPositionAdvisorsAction : public AttackAction
{
public:
    KaelthasSunstriderMeleeTanksPositionAdvisorsAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider melee tanks position advisors") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderWarlockTankPositionCapernianAction : public AttackAction
{
public:
    KaelthasSunstriderWarlockTankPositionCapernianAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider warlock tank position capernian") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction : public MovementAction
{
public:
    KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider spread and move away from capernian") {}
    bool Execute(Event event) override;

private:
    bool RangedBotsDisperse(uint32 phase, Unit* capernian);
    bool MeleeStayBackFromCapernian(Unit* capernian);
};

class KaelthasSunstriderHandleAdvisorRolesInPhase3Action : public MovementAction
{
public:
    KaelthasSunstriderHandleAdvisorRolesInPhase3Action(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider handle advisor roles in phase 3") {}
    bool Execute(Event event) override;

private:
    bool PositionHealer();
    bool IsInReachOfTank(Position const& position, Player* tank);
    std::optional<Position> FindPositionOutsideHazards(
        std::vector<TkHelpers::AdvisorHazard> const& hazards, Player* tank);
};

class KaelthasSunstriderHealAssignedTankAction : public Action
{
public:
    KaelthasSunstriderHealAssignedTankAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider heal assigned tank") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderAssignAdvisorDpsPriorityAction : public AttackAction
{
public:
    KaelthasSunstriderAssignAdvisorDpsPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider assign advisor dps priority") {}
    bool Execute(Event event) override;

private:
    bool MeleeDpsPositionOutsideBombRange(Unit* telonicus);
};

class KaelthasSunstriderManageAdvisorDpsTimerAction : public Action
{
public:
    KaelthasSunstriderManageAdvisorDpsTimerAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider manage advisor dps timer") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction : public AttackAction
{
public:
    KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider assign legendary weapon dps priority") {}
    bool Execute(Event event) override;

private:
    bool HandleDevastationAvoidance(Unit* axe, bool isTank);
};

class KaelthasSunstriderMoveDevastationAwayAction : public AttackAction
{
public:
    KaelthasSunstriderMoveDevastationAwayAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider move devastation away") {}
    bool Execute(Event event) override;

private:
    std::optional<Position> FindStep(Unit* bow, float leadDistance);
};

class KaelthasSunstriderLootLegendaryWeaponsAction : public MovementAction
{
public:
    KaelthasSunstriderLootLegendaryWeaponsAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider loot legendary weapons") {}
    bool Execute(Event event) override;

private:
    bool LootWeapon(Creature* weapon, LootObject const& loot, uint32 itemId);
};

class KaelthasSunstriderEquipLegendaryWeaponsAction : public Action
{
public:
    KaelthasSunstriderEquipLegendaryWeaponsAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider equip legendary weapons") {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool EquipWeapon(Item* weapon, uint8 slot);
};

class KaelthasSunstriderUseLegendaryWeaponsAction : public Action
{
public:
    KaelthasSunstriderUseLegendaryWeaponsAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider use legendary weapons") {}
    bool Execute(Event event) override;

private:
    bool UseEquippedItem(uint8 slot, TkHelpers::TkItems itemId);
};

class KaelthasSunstriderReequipGearAction : public Action
{
public:
    KaelthasSunstriderReequipGearAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider reequip gear") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderRecordPullAction : public Action
{
public:
    KaelthasSunstriderRecordPullAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider record pull") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderAssistTankSelectBossAction : public Action
{
public:
    KaelthasSunstriderAssistTankSelectBossAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider assist tank select boss") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderAvoidFlameStrikeAction : public MovementAction
{
public:
    KaelthasSunstriderAvoidFlameStrikeAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider avoid flame strike") {}
    bool Execute(Event event) override;

private:
    std::optional<Position> FindMeleeExit(Unit* flameStrike);
};

class KaelthasSunstriderTanksPositionBossAction : public AttackAction
{
public:
    KaelthasSunstriderTanksPositionBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider tanks position boss") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class KaelthasSunstriderAssignFinalPhaseTargetAction : public AttackAction
{
public:
    KaelthasSunstriderAssignFinalPhaseTargetAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider assign final phase target") {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    Unit* GetAssignedPhoenix();
    bool AssistTankPicksUpPhoenix(Unit* phoenix);
    bool NonTanksAssignTargetAndAvoidPhoenixes();
};

class KaelthasSunstriderBreakMindControlAction : public AttackAction
{
public:
    KaelthasSunstriderBreakMindControlAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "kael'thas sunstrider break mind control") {}
    bool Execute(Event event) override;
};

class KaelthasSunstriderSpreadOutInMidairAction : public MovementAction
{
public:
    KaelthasSunstriderSpreadOutInMidairAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kael'thas sunstrider spread out in midair") {}
    bool Execute(Event event) override;

private:
    bool DropToGround();
    bool HoverAndSpread();
    bool GlideDown(
        Unit* kaelthas, float pushX, float pushY, bool isNearVapor, float desiredZ);
    bool MoveInMidair(float x, float y, float z);
    Position GetNearestAnchor(Unit* kaelthas) const;
    bool IsOverRoomFloor(float x, float y, float floorZ, float kaelthasZ) const;

    std::optional<float> _glideHeading;
    float _glideEndHeight = 0.0f;
    float _aimBias = 0.0f;
};

class KaelthasSunstriderSetPetStanceAction : public Action
{
public:
    KaelthasSunstriderSetPetStanceAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider set pet stance") {}
    bool Execute(Event event) override;
    bool ResetPetStance();

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

class KaelthasSunstriderAnnounceClassRolesAction : public Action
{
public:
    KaelthasSunstriderAnnounceClassRolesAction(PlayerbotAI* botAI)
        : Action(botAI, "kael'thas sunstrider announce class roles") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
