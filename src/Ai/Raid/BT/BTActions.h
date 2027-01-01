/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BTACTIONS_H
#define PLAYERBOTS_BTACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "BTHelpers.h"
#include "EncounterHelpers.h"
#include "MovementActions.h"
#include "Unit.h"
#include <ctime>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Shared

class BlackTempleResetEncounterStatesAction : public Action
{
public:
    BlackTempleResetEncounterStatesAction(PlayerbotAI* botAI)
        : Action(botAI, "black temple reset encounter states") {}
    bool Execute(Event event) override;
};

class BlackTempleAssignClassRolesAction : public Action
{
public:
    BlackTempleAssignClassRolesAction(PlayerbotAI* botAI)
        : Action(botAI, "black temple assign class roles") {}
    bool Execute(Event event) override;
};

class BlackTempleRecordBossPullAction : public Action
{
public:
    BlackTempleRecordBossPullAction(PlayerbotAI* botAI)
        : Action(botAI, "black temple record boss pull") {}
    bool Execute(Event event) override;
};

// Used for the assist tank and DPS pull holds.
class BlackTempleSelectTargetForHoldAction : public Action
{
public:
    BlackTempleSelectTargetForHoldAction(PlayerbotAI* botAI)
        : Action(botAI, "black temple select target for hold") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class BlackTempleSetPetStanceAction : public Action
{
public:
    BlackTempleSetPetStanceAction(PlayerbotAI* botAI)
        : Action(botAI, "black temple set pet stance") {}
    bool Execute(Event event) override;
    bool ResetPetStance();

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

// Used for High Warlord Naj'entus, Supremus, Teron Gorefiend, Gurtogg Bloodboil, and Mother
// Shahraz.
class BlackTempleMisdirectToMainTankAction : public Action
{
public:
    BlackTempleMisdirectToMainTankAction(
        PlayerbotAI* botAI, std::string const& name, BtHelpers::BtBosses boss)
        : Action(botAI, name), _boss(boss) {}
    bool Execute(Event event) override;

private:
    BtHelpers::BtBosses const _boss;
};

// Used for High Warlord Naj'entus, Supremus, Teron Gorefiend, and Gurtogg Bloodboil, including his
// Fel Rage target.
class BlackTemplePositionBossAction : public AttackAction
{
public:
    BlackTemplePositionBossAction(
        PlayerbotAI* botAI, std::string const& name, BtHelpers::BtBosses boss,
        Position const& position, bool allTanks = false)
        : AttackAction(botAI, name), _boss(boss), _position(position), _allTanks(allTanks) {}
    bool Execute(Event event) override;

private:
    BtHelpers::BtBosses const _boss;
    Position const _position;
    bool const _allTanks;
};

// Used for High Warlord Naj'entus, Supremus, and the Illidari Council.
class BlackTempleSpreadRangedAction : public MovementAction
{
public:
    BlackTempleSpreadRangedAction(PlayerbotAI* botAI, std::string const& name, float distance)
        : MovementAction(botAI, name), _distance(distance) {}
    bool Execute(Event event) override;

private:
    float const _distance;
};

// Used for Reliquary of Souls and the Illidari Council.
class BlackTempleCastSpellReflectionAction : public Action
{
public:
    BlackTempleCastSpellReflectionAction(PlayerbotAI* botAI, std::string const& name)
        : Action(botAI, name) {}
    bool Execute(Event event) override;
};

// Trash

class SisterOfPleasureMarkWithSkullAction : public Action
{
public:
    SisterOfPleasureMarkWithSkullAction(PlayerbotAI* botAI)
        : Action(botAI, "sister of pleasure mark with skull") {}
    bool Execute(Event event) override;
};

class SisterOfPleasureFocusDpsAction : public AttackAction
{
public:
    SisterOfPleasureFocusDpsAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "sister of pleasure focus dps") {}
    bool Execute(Event event) override;
};

class SisterOfPainControlPetAction : public Action
{
public:
    SisterOfPainControlPetAction(PlayerbotAI* botAI)
        : Action(botAI, "sister of pain control pet") {}
    bool Execute(Event event) override;

private:
    // The Pain a passive pet was taken off. The hold ends once she is no longer held.
    ObjectGuid _heldPain;
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

class ShadowmoonReaverStopWandAction : public Action
{
public:
    ShadowmoonReaverStopWandAction(PlayerbotAI* botAI)
        : Action(botAI, "shadowmoon reaver stop wand") {}
    bool Execute(Event event) override;
};

class ShadowmoonReaverControlCasterPetAction : public Action
{
public:
    ShadowmoonReaverControlCasterPetAction(PlayerbotAI* botAI)
        : Action(botAI, "shadowmoon reaver control caster pet") {}
    bool Execute(Event event) override;

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

// High Warlord Naj'entus

class HighWarlordNajentusAssignSpineRemoverAction : public Action
{
public:
    HighWarlordNajentusAssignSpineRemoverAction(PlayerbotAI* botAI)
        : Action(botAI, "high warlord naj'entus assign spine remover") {}
    bool Execute(Event event) override;
};

class HighWarlordNajentusRemoveImpalingSpineAction : public MovementAction
{
public:
    HighWarlordNajentusRemoveImpalingSpineAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "high warlord naj'entus remove impaling spine") {}
    bool Execute(Event event) override;
    bool ResetEncounterState()
    {
        if (_spineGuid.IsEmpty())
            return false;

        _spineGuid.Clear();
        _reactionStartMs.reset();
        _reactionDelayMs = 0;
        return true;
    }

private:
    ObjectGuid _spineGuid;
    std::optional<uint32> _reactionStartMs;
    uint32 _reactionDelayMs = 0;
};

class HighWarlordNajentusAssignSpineThrowerAction : public Action
{
public:
    HighWarlordNajentusAssignSpineThrowerAction(PlayerbotAI* botAI)
        : Action(botAI, "high warlord naj'entus assign spine thrower") {}
    bool Execute(Event event) override;
};

class HighWarlordNajentusThrowImpalingSpineAction : public MovementAction
{
public:
    HighWarlordNajentusThrowImpalingSpineAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "high warlord naj'entus throw impaling spine") {}
    bool Execute(Event event) override;
    bool ResetEncounterState() { return EncounterHelpers::ResetIfSet(_throwDelayMs); }

private:
    std::optional<uint32> _throwDelayMs;
};

// Supremus

class SupremusKiteBossAction : public MovementAction
{
public:
    SupremusKiteBossAction(PlayerbotAI* botAI) : MovementAction(botAI, "supremus kite boss") {}
    bool Execute(Event event) override;
    bool ResetEncounterState()
    {
        if (!_lastStepMs)
            return false;

        _lastStepMs.reset();
        _lastAngle = 0.0f;
        return true;
    }

private:
    static constexpr float NEVER_CAUGHT = std::numeric_limits<float>::max();

    // A direction the bot could run in and how long it could go before Supremus catches it.
    struct KiteHeading
    {
        float angle;
        float runDistance;
        float fireExitDistance;
        float turn;
        float timeUntilCaught;
    };
    float GetBoundaryDistance(float angle);
    float GetCollisionFreeDistance(float angle, float maxDistance);
    void GetFireDistances(
        std::vector<BtHelpers::SupremusHazard> const& hazards, float angle, float& entryDistance,
        float& exitDistance);
    float SimulateChase(
        Unit& supremus, float timeRemaining, float catchDistance, float angle, float runDistance);
    float _lastAngle = 0.0f;
    std::optional<uint32> _lastStepMs;
};

class SupremusMoveAwayFromFireAction : public MovementAction
{
public:
    SupremusMoveAwayFromFireAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "supremus move away from fire") {}
    bool Execute(Event event) override;
    bool isUseful() override;
    bool ResetEncounterState() { return EncounterHelpers::ResetIfSet(_lastFailedSearchMs); }

private:
    bool FindSafestNearbyPosition(
        std::vector<BtHelpers::SupremusHazard> const& hazards, bool isBurning,
        Position& destination);
    std::vector<Position> GetHealersToStayNear(Unit* supremus);
    bool CanRunStraightTo(Position const& destination);

    std::optional<uint32> _lastFailedSearchMs;
};

class SupremusReachAroundFireAction : public MovementAction
{
public:
    SupremusReachAroundFireAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "supremus reach around fire") {}
    bool Execute(Event event) override;
    bool ResetEncounterState()
    {
        if (!_lastStepMs)
            return false;

        _lastStepMs.reset();
        _lastSide = 1;
        return true;
    }

private:
    int8 _lastSide = 1;
    std::optional<uint32> _lastStepMs;
};

// Shade of Akama

class ShadeOfAkamaAttackAndMarkChannelersAndSorcerersAction : public AttackAction
{
public:
    ShadeOfAkamaAttackAndMarkChannelersAndSorcerersAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "shade of akama attack and mark channelers and sorcerers") {}
    bool Execute(Event event) override;
};

// Teron Gorefiend

class TeronGorefiendPositionRangedOnBalconyAction : public MovementAction
{
public:
    TeronGorefiendPositionRangedOnBalconyAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "teron gorefiend position ranged on balcony") {}
    bool Execute(Event event) override;
};

class TeronGorefiendAvoidShadowOfDeathAction : public Action
{
public:
    TeronGorefiendAvoidShadowOfDeathAction(PlayerbotAI* botAI)
        : Action(botAI, "teron gorefiend avoid shadow of death") {}
    bool Execute(Event event) override;
};

class TeronGorefiendMoveToCornerToDieAction : public MovementAction
{
public:
    TeronGorefiendMoveToCornerToDieAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "teron gorefiend move to corner to die") {}
    bool Execute(Event event) override;
};

class TeronGorefiendDestroyShadowyConstructsAction : public Action
{
public:
    TeronGorefiendDestroyShadowyConstructsAction(PlayerbotAI* botAI)
        : Action(botAI, "teron gorefiend destroy shadowy constructs") {}
    bool Execute(Event event) override;

private:
    void MoveSpiritTowards(Unit* spirit, Unit* target, float stopDistance) const;
    std::vector<Unit*> GetConstructs() const;
    Unit* GetLeadConstruct(Unit* gorefiend, std::vector<Unit*> const& constructs) const;
    Unit* GetLanceTarget(Unit* gorefiend, std::vector<Unit*> const& constructs) const;
};

// Gurtogg Bloodboil

class GurtoggBloodboilRotateRangedGroupsAction : public MovementAction
{
public:
    GurtoggBloodboilRotateRangedGroupsAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "gurtogg bloodboil rotate ranged groups") {}
    bool Execute(Event event) override;
};

class GurtoggBloodboilMeleeMoveBehindAction : public MovementAction
{
public:
    GurtoggBloodboilMeleeMoveBehindAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "gurtogg bloodboil melee move behind") {}
    bool Execute(Event event) override;
};

class GurtoggBloodboilRangedMoveOutOfFrontalConeAction : public MovementAction
{
public:
    GurtoggBloodboilRangedMoveOutOfFrontalConeAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "gurtogg bloodboil ranged move out of frontal cone") {}
    bool Execute(Event event) override;
};

class GurtoggBloodboilStopAttackingAction : public Action
{
public:
    GurtoggBloodboilStopAttackingAction(PlayerbotAI* botAI)
        : Action(botAI, "gurtogg bloodboil stop attacking") {}
    bool Execute(Event event) override;
};

// Reliquary of Souls

class ReliquaryOfSoulsMisdirectToMainTankAction : public Action
{
public:
    ReliquaryOfSoulsMisdirectToMainTankAction(PlayerbotAI* botAI)
        : Action(botAI, "reliquary of souls misdirect to main tank") {}
    bool Execute(Event event) override;
};

class ReliquaryOfSoulsAdjustDistanceFromSufferingAction : public MovementAction
{
public:
    ReliquaryOfSoulsAdjustDistanceFromSufferingAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "reliquary of souls adjust distance from suffering") {}
    bool Execute(Event event) override;
};

class ReliquaryOfSoulsHealersDpsSufferingAction : public Action
{
public:
    ReliquaryOfSoulsHealersDpsSufferingAction(PlayerbotAI* botAI)
        : Action(botAI, "reliquary of souls healers dps suffering") {}
    bool Execute(Event event) override;

private:
    bool CastOnSuffering(Unit* suffering, uint32 spellId);
    bool CastOnSuffering(Unit* suffering, char const* spell);
};

class ReliquaryOfSoulsSpellstealRuneShieldAction : public Action
{
public:
    ReliquaryOfSoulsSpellstealRuneShieldAction(PlayerbotAI* botAI)
        : Action(botAI, "reliquary of souls spellsteal rune shield") {}
    bool Execute(Event event) override;
};

// Mother Shahraz

class MotherShahrazTanksPositionBossAction : public AttackAction
{
public:
    MotherShahrazTanksPositionBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "mother shahraz tanks position boss") {}
    bool Execute(Event event) override;
};

// Used for ranged all fight, and for melee DPS until the tank has Shahraz in position.
class MotherShahrazMoveUnderSouthStatueAction : public MovementAction
{
public:
    MotherShahrazMoveUnderSouthStatueAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "mother shahraz move under south statue") {}
    bool Execute(Event event) override;
};

class MotherShahrazMoveUnderNorthStatueAction : public MovementAction
{
public:
    MotherShahrazMoveUnderNorthStatueAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "mother shahraz move under north statue") {}
    bool Execute(Event event) override;
};

class MotherShahrazBreakFatalAttractionAction : public MovementAction
{
public:
    MotherShahrazBreakFatalAttractionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "mother shahraz break fatal attraction") {}
    bool Execute(Event event) override;
    bool ResetEncounterState() { return EncounterHelpers::ResetIfSet(_debuffStart); }

private:
    std::optional<float> PickRunAngle();
    std::vector<Player*> GetAttractedPlayers();

    // The Fatal Attraction that _runAngle was picked for.
    std::optional<time_t> _debuffStart;
    float _runAngle = 0.0f;
};

// Illidari Council

class IllidariCouncilMisdirectToTanksAction : public Action
{
public:
    IllidariCouncilMisdirectToTanksAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council misdirect to tanks") {}
    bool Execute(Event event) override;
};

class IllidariCouncilMainTankPositionGathiosAction : public AttackAction
{
public:
    IllidariCouncilMainTankPositionGathiosAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidari council main tank position gathios") {}
    bool Execute(Event event) override;
    bool ResetTankStep()
    {
        if (_tankStep == 0)
            return false;

        _tankStep = 0;
        return true;
    }

private:
    uint8 _tankStep = 0;
};

class IllidariCouncilInterruptCircleOfHealingAction : public Action
{
public:
    IllidariCouncilInterruptCircleOfHealingAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council interrupt circle of healing") {}
    bool Execute(Event event) override;

private:
    bool CastInterrupt(Unit* malande, uint32 spellId);
    bool CastWarriorInterrupt(Unit* malande);
};

class IllidariCouncilFirstAssistTankFocusMalandeAction : public AttackAction
{
public:
    IllidariCouncilFirstAssistTankFocusMalandeAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidari council first assist tank focus malande") {}
    bool Execute(Event event) override;
};

class IllidariCouncilSecondAssistTankPositionVerasAction : public AttackAction
{
public:
    IllidariCouncilSecondAssistTankPositionVerasAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidari council second assist tank position veras") {}
    bool Execute(Event event) override;
};

class IllidariCouncilMageTankPositionZerevorAction : public AttackAction
{
public:
    IllidariCouncilMageTankPositionZerevorAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidari council mage tank position zerevor") {}
    bool Execute(Event event) override;
    bool ResetTankStep()
    {
        if (_tankStep == 0)
            return false;

        _tankStep = 0;
        return true;
    }

private:
    uint8 _tankStep = 0;
};

class IllidariCouncilPositionMageTankHealerAction : public MovementAction
{
public:
    IllidariCouncilPositionMageTankHealerAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidari council position mage tank healer") {}
    bool Execute(Event event) override;
};

class IllidariCouncilHealMageTankAction : public Action
{
public:
    IllidariCouncilHealMageTankAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council heal mage tank") {}
    bool Execute(Event event) override;
};

class IllidariCouncilPositionToInterruptMalandeAction : public MovementAction
{
public:
    IllidariCouncilPositionToInterruptMalandeAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidari council position to interrupt malande") {}
    bool Execute(Event event) override;
};

class IllidariCouncilNonTanksAvoidZerevorAction : public MovementAction
{
public:
    IllidariCouncilNonTanksAvoidZerevorAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidari council non-tanks avoid zerevor") {}
    bool Execute(Event event) override;
};

class IllidariCouncilMoveAroundZerevorAction : public MovementAction
{
public:
    IllidariCouncilMoveAroundZerevorAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidari council move around zerevor") {}
    bool Execute(Event event) override;
};

class IllidariCouncilSetPetStanceAction : public Action
{
public:
    IllidariCouncilSetPetStanceAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council set pet stance") {}
    bool Execute(Event event) override;
    bool ResetPetStance();

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

class IllidariCouncilCommandPetTargetAction : public Action
{
public:
    IllidariCouncilCommandPetTargetAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council command pet target") {}
    bool Execute(Event event) override;
};

class IllidariCouncilAssignDpsTargetsAction : public AttackAction
{
public:
    IllidariCouncilAssignDpsTargetsAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidari council assign dps targets") {}
    bool Execute(Event event) override;

private:
    bool ShouldAttackMalande(Unit* malande, Unit* gathios, Unit* zerevor);
};

class IllidariCouncilManageDpsTimerAction : public Action
{
public:
    IllidariCouncilManageDpsTimerAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council manage dps timer") {}
    bool Execute(Event event) override;
};

class IllidariCouncilAnnounceClassRolesAction : public Action
{
public:
    IllidariCouncilAnnounceClassRolesAction(PlayerbotAI* botAI)
        : Action(botAI, "illidari council announce class roles") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// Illidan Stormrage <The Betrayer>

class IllidanStormragePositionOnGrateDuringSpeechAction : public MovementAction
{
public:
    IllidanStormragePositionOnGrateDuringSpeechAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage position on grate during speech") {}
    bool Execute(Event event) override;
};

class IllidanStormrageMisdirectToTanksAction : public Action
{
public:
    IllidanStormrageMisdirectToTanksAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage misdirect to tanks") {}
    bool Execute(Event event) override;

private:
    bool TryMisdirectToFlameTanks();
    bool TryMisdirectToWarlockTank(Unit* illidan);
};

class IllidanStormrageMainTankRepositionBossAction : public AttackAction
{
public:
    IllidanStormrageMainTankRepositionBossAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidan stormrage main tank reposition boss") {}
    bool Execute(Event event) override;
    bool ResetEncounterState()
    {
        if (!_phaseStartMs && _lastFlameCrash.IsEmpty() && _leadPosition == Position() &&
            _lead == BtHelpers::IllidanTankLead::None && !_isOpeningLeadDone)
        {
            return false;
        }

        _phaseStartMs.reset();
        _lastFlameCrash.Clear();
        _leadPosition = Position();
        _lead = BtHelpers::IllidanTankLead::None;
        _isOpeningLeadDone = false;
        return true;
    }

private:
    bool FindDemonFormPosition(Unit* illidan, bool isMoveIn, Position& position);
    bool UpdateRingLead(Unit* illidan, BtHelpers::IllidanPhase phase, Position& position);
    void StartRingLead(Unit* illidan, BtHelpers::IllidanPhase phase);
    bool IsIllidanShortOfLead(Unit& illidan);
    void RouteRoundIllidan(Unit& illidan, Position& position);

    std::optional<uint32> _phaseStartMs;
    ObjectGuid _lastFlameCrash;
    Position _leadPosition;
    BtHelpers::IllidanTankLead _lead = BtHelpers::IllidanTankLead::None;
    bool _isOpeningLeadDone = false;
};

class IllidanStormrageIsolateBotWithInfectionAction : public MovementAction
{
public:
    IllidanStormrageIsolateBotWithInfectionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage isolate bot with infection") {}
    bool Execute(Event event) override;

private:
    bool HunterSetFrostTrap();
};

class IllidanStormrageTrackInfectionsAction : public Action
{
public:
    IllidanStormrageTrackInfectionsAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage track infections") {}
    bool Execute(Event event) override;

private:
    bool FindTrapHunter(
        Player* infected, Position const& infectionPosition,
        std::unordered_map<ObjectGuid, BtHelpers::IllidanInfection> const& infections,
        ObjectGuid& hunterGuid);
};

class IllidanStormrageAssistTanksHandleFlamesAction : public AttackAction
{
public:
    IllidanStormrageAssistTanksHandleFlamesAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidan stormrage assist tanks handle flames") {}
    bool Execute(Event event) override;
    bool ResetEncounterState()
    {
        if (_tankStep == 0 && !_isCrossingBeam)
            return false;

        _tankStep = 0;
        _isCrossingBeam = false;
        return true;
    }

private:
    bool RepositionToAvoidEyeBlast(
        BtHelpers::EyeBlastDangerArea const& dangerArea, bool wasCrossingBeam);
    bool RepositionToAvoidBlaze(Unit* flame, BtHelpers::EyeBlastDangerArea const* dangerArea);
    bool IsNearBlaze();

    uint8 _tankStep = 0;
    bool _isCrossingBeam = false;
};

class IllidanStormrageSetPetStanceAction : public Action
{
public:
    IllidanStormrageSetPetStanceAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage set pet stance") {}
    bool Execute(Event event) override;
    bool ResetPetStance();

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

class IllidanStormrageCommandPetAttackAddAction : public Action
{
public:
    IllidanStormrageCommandPetAttackAddAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage command pet attack add") {}
    bool Execute(Event event) override;
};

class IllidanStormragePositionAboveGrateAction : public MovementAction
{
public:
    IllidanStormragePositionAboveGrateAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage position above grate") {}
    bool Execute(Event event) override;
};

class IllidanStormrageClearDebuffWithImmunityAction : public Action
{
public:
    IllidanStormrageClearDebuffWithImmunityAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage clear debuff with immunity") {}
    bool Execute(Event event) override;
};

class IllidanStormrageCancelImmunityAction : public Action
{
public:
    IllidanStormrageCancelImmunityAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage cancel immunity") {}
    bool Execute(Event event) override;
};

class IllidanStormrageRecallTotemsAction : public Action
{
public:
    IllidanStormrageRecallTotemsAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage recall totems") {}
    bool Execute(Event event) override;
};

class IllidanStormragePositionForLandingAction : public MovementAction
{
public:
    IllidanStormragePositionForLandingAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage position for landing") {}
    bool Execute(Event event) override;
};

class IllidanStormrageStopAttackingAction : public Action
{
public:
    IllidanStormrageStopAttackingAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage stop attacking") {}
    bool Execute(Event event) override;
};

class IllidanStormrageSpreadRangedAction : public MovementAction
{
public:
    IllidanStormrageSpreadRangedAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage spread ranged") {}
    bool Execute(Event event) override;

private:
    bool FindDemonFormSlot(Unit* illidan, Position& position);
};

class IllidanStormrageReachShadowDemonAction : public MovementAction
{
public:
    IllidanStormrageReachShadowDemonAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage reach shadow demon") {}
    bool Execute(Event event) override;
};

class IllidanStormrageMeleeStayAwayFromDemonFormAction : public MovementAction
{
public:
    IllidanStormrageMeleeStayAwayFromDemonFormAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage melee stay away from demon form") {}
    bool Execute(Event event) override;
};

class IllidanStormrageWarlockTankHandleDemonFormAction : public MovementAction
{
public:
    IllidanStormrageWarlockTankHandleDemonFormAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "illidan stormrage warlock tank handle demon form") {}
    bool Execute(Event event) override;
};

class IllidanStormrageSeedShadowDemonsAction : public Action
{
public:
    IllidanStormrageSeedShadowDemonsAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage seed shadow demons") {}
    bool Execute(Event event) override;

private:
    Unit* FindSeedTarget(uint32 seed);
};

class IllidanStormrageAssignTargetPriorityAction : public AttackAction
{
public:
    IllidanStormrageAssignTargetPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "illidan stormrage assign target priority") {}
    bool Execute(Event event) override;

private:
    std::vector<Unit*> GetTargetsInPriorityOrder(Unit* illidan, BtHelpers::IllidanPhase phase);
    Unit* FindShadowfiendForMelee();
    Unit* FindShadowfiendForRanged(BtHelpers::IllidanPhase phase);
    void StopChannelForShadowDemon(Unit* target);
};

class IllidanStormrageTrackPhasesAction : public Action
{
public:
    IllidanStormrageTrackPhasesAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage track phases") {}
    bool Execute(Event event) override;
};

class IllidanStormrageClearHazardsAction : public Action
{
public:
    IllidanStormrageClearHazardsAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage clear hazards") {}
    bool Execute(Event event) override;
};

class IllidanStormrageAnnounceClassRolesAction : public Action
{
public:
    IllidanStormrageAnnounceClassRolesAction(PlayerbotAI* botAI)
        : Action(botAI, "illidan stormrage announce class roles") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
