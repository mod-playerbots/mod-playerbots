/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TRIGGERCONTEXT_H
#define PLAYERBOTS_TRIGGERCONTEXT_H

#include "BotStateTriggers.h"
#include "CureTriggers.h"
#include "FishingTriggers.h"
#include "GenericTriggers.h"
#include "GuildTriggers.h"
#include "HealthTriggers.h"
#include "LfgTriggers.h"
#include "LootTriggers.h"
#include "NamedObjectContext.h"
#include "NewRpgStrategy.h"
#include "NewRpgTriggers.h"
#include "PullTriggers.h"
#include "PvpTriggers.h"
#include "RangeTriggers.h"
#include "RitualOfSoulsTriggers.h"
#include "RitualSummonTriggers.h"
#include "RpgTriggers.h"
#include "RtiTriggers.h"
#include "StuckTriggers.h"
#include "TravelTriggers.h"
#include "WaitForAttackTriggers.h"

class PlayerbotAI;

class TriggerContext : public NamedObjectContext<Trigger>
{
public:
    TriggerContext()
    {
        Register<ReturnTrigger>("return");
        Register<SitTrigger>("sit");
        Register<ReturnToStayPositionTrigger>("return to stay position");
        Register<CollisionTrigger>("collision");
        Register<RitualChannelTrigger>("ritual channel");
        Register<RitualStoneTrigger>("ritual stone");
        Register<RitualPortalTrigger>("ritual portal");
        Register<DarkWaterTrigger>("dark water");

        Register<TimerTrigger>("timer");
        Register<TimerBGTrigger>("timer bg");
        RegisterNamed<RandomTrigger>("random", 20);
        RegisterNamed<RandomTrigger>("seldom", 300);
        RegisterNamed<RandomTrigger>("often", 5);
        Register<RandomTrigger>("very often", "often", 3);

        Register<ForceRebuffPendingTrigger>("force rebuff pending");

        Register<TargetCriticalHealthTrigger>("target critical health");

        Register<CriticalHealthTrigger>("critical health");
        Register<LowHealthTrigger>("low health");
        Register<MediumHealthTrigger>("medium health");
        Register<AlmostFullHealthTrigger>("almost full health");

        Register<LowManaTrigger>("low mana");
        Register<MediumManaTrigger>("medium mana");
        Register<LowEnergyTrigger>("low energy");
        Register<HighManaTrigger>("high mana");
        Register<AlmostFullManaTrigger>("almost full mana");
        Register<EnoughManaTrigger>("enough mana");

        Register<PartyMemberCriticalHealthTrigger>("party member critical health");
        Register<PartyMemberLowHealthTrigger>("party member low health");
        Register<PartyMemberMediumHealthTrigger>("party member medium health");
        Register<PartyMemberAlmostFullHealthTrigger>("party member almost full health");
        Register<HealerLowManaTrigger>("healer low mana");

        Register<GenericBoostTrigger>("generic boost");
        Register<LossOfControlTrigger>("loss of control");
        Register<FearCharmSleepTrigger>("fear charm sleep");
        Register<FearSleepSapTrigger>("fear sleep sap");
        Register<PoisonDiseaseBleedTrigger>("poison disease bleed");
        Register<MovementImpairedTrigger>("movement impaired");

        Register<ProtectPartyMemberTrigger>("protect party member");

        Register<LightRageAvailableTrigger>("light rage available");
        Register<MediumRageAvailableTrigger>("medium rage available");
        Register<HighRageAvailableTrigger>("high rage available");

        Register<LightEnergyAvailableTrigger>("light energy available");
        Register<MediumEnergyAvailableTrigger>("medium energy available");
        Register<HighEnergyAvailableTrigger>("high energy available");
        Register<EnergyAvailable>("almost full energy available", 90);

        Register<LootAvailableTrigger>("loot available");
        Register<NoAttackersTrigger>("no attackers");
        Register<NoTargetTrigger>("no target");
        Register<TargetInSightTrigger>("target in sight");
        Register<NotDpsTargetActiveTrigger>("not dps target active");
        Register<NotDpsAoeTargetActiveTrigger>("not dps aoe target active");
        Register<EnemyPlayerNear>("enemy player near");

        Register<TankAssistTrigger>("tank assist");
        Register<LoseAggroTrigger>("lose aggro");
        Register<HasAggroTrigger>("has aggro");

        Register<LightAoeTrigger>("light aoe");
        Register<MediumAoeTrigger>("medium aoe");
        Register<HighAoeTrigger>("high aoe");

        Register<HealerShouldAttackTrigger>("healer should attack");
        Register<TwoTriggers>(
            "medium aoe and healer should attack", "medium aoe", "healer should attack");

        Register<HasAreaDebuffTrigger>("has area debuff");

        Register<CombatStartTrigger>("combat start");

        Register<EnemyOutOfMeleeTrigger>("enemy out of melee");
        Register<EnemyOutOfSpellRangeTrigger>("enemy out of spell");
        Register<EnemyTooCloseForSpellTrigger>("enemy too close for spell");
        Register<EnemyTooCloseForShootTrigger>("enemy too close for shoot");
        Register<EnemyTooCloseForAutoShotTrigger>("enemy too close for auto shot");
        Register<EnemyTooCloseForMeleeTrigger>("enemy too close for melee");
        Register<EnemyIsCloseTrigger>("enemy is close");
        Register<EnemyWithinMeleeTrigger>("enemy within melee");
        Register<PartyMemberToHealOutOfSpellRangeTrigger>(
            "party member to heal out of spell range");

        Register<ComboPointsAvailableTrigger>("combo points 5 available", 5);
        Register<ComboPointsAvailableTrigger>("combo points 4 available", 4);
        Register<ComboPointsAvailableTrigger>("combo points 3 available", 3);
        Register<TargetWithComboPointsLowerHealTrigger>(
            "target with combo points almost dead", 3, 3.0f);
        Register<ComboPointsNotFullTrigger>("combo points not full");
        Register<TwoTriggers>(
            "combo points not full and high energy", "combo points not full",
            "high energy available");

        Register<BeingAttackedTrigger>("being attacked");
        Register<MediumThreatTrigger>("medium threat");
        Register<LowTankThreatTrigger>("low tank threat");

        Register<DeadTrigger>("dead");
        Register<CorpseNearTrigger>("corpse near");
        Register<PartyMemberDeadTrigger>("party member dead");
        Register<CombatPartyMemberDeadTrigger>("combat party member dead");
        Register<NoPetTrigger>("no pet");
        Register<HasPetTrigger>("has pet");
        Register<PetAttackTrigger>("pet attack");

        Register<HasAttackersTrigger>("has attackers");
        Register<NoPossibleTargetsTrigger>("no possible targets");
        Register<PossibleAddsTrigger>("possible adds");
        Register<PullStartTrigger>("pull start");
        Register<PullEndTrigger>("pull end");
        Register<ReturnToPullPositionTrigger>("return to pull position");

        Register<NoDrinkTrigger>("no drink");
        Register<NoFoodTrigger>("no food");
        Register<NoAmmoTrigger>("no ammo");

        Register<IsBehindTargetTrigger>("behind target");
        Register<IsNotBehindTargetTrigger>("not behind target");
        Register<IsNotFacingTargetTrigger>("not facing target");
        Register<FarFromMasterTrigger>("far from master");
        Register<FarFromCurrentLootTrigger>("far from loot target");
        Register<CanLootTrigger>("can loot");
        Register<IsSwimmingTrigger>("swimming");
        Register<TargetChangedTrigger>("target changed");

        RegisterNamed<AoeHealTrigger>("critical aoe heal", "critical", 2);
        RegisterNamed<AoeHealTrigger>("low aoe heal", "low", 2);
        RegisterNamed<AoeHealTrigger>("medium aoe heal", "medium", 2);
        RegisterNamed<AoeHealTrigger>("almost full aoe heal", "almost full", 2);

        RegisterNamed<AoeInGroupTrigger>("group heal setting", "almost full");
        RegisterNamed<AoeInGroupTrigger>("medium group heal setting", "medium");
        Register<InvalidTargetTrigger>("invalid target");
        Register<LfgProposalActiveTrigger>("lfg proposal active");

        Register<UnknownDungeonTrigger>("unknown dungeon");

        Register<RandomBotUpdateTrigger>("random bot update");
        Register<NoNonBotPlayersAroundTrigger>("no non bot players around");
        Register<NewPlayerNearbyTrigger>("new player nearby");
        Register<NoRpgTargetTrigger>("no rpg target");
        Register<HasRpgTargetTrigger>("has rpg target");
        Register<FarFromRpgTargetTrigger>("far from rpg target");
        Register<NearRpgTargetTrigger>("near rpg target");
        Register<GoTravelActiveTrigger>("go travel active");
        Register<GoTravelFinishedTrigger>("go travel finished");
        Register<NoRtiTrigger>("no rti target");

        Register<GiveFoodTrigger>("give food");
        Register<GiveWaterTrigger>("give water");

        Register<BgWaitingTrigger>("bg waiting");
        Register<BgActiveTrigger>("bg active");
        Register<BgInviteActiveTrigger>("bg invite active");
        Register<InsideBGTrigger>("inside bg");
        Register<PlayerHasNoFlag>("player has no flag");
        Register<PlayerHasFlag>("player has flag");
        Register<TeamHasFlag>("team has flag");
        Register<EnemyTeamHasFlag>("enemy team has flag");
        Register<EnemyFlagCarrierNear>("enemy flagcarrier near");
        Register<WsgFlagStateChanged>("wsg flag state changed");
        Register<WsgSupportThreat>("wsg support threat");
        Register<WsgEscortSeparated>("wsg escort separated");
        Register<PlayerIsInBattleground>("in Battleground");
        Register<PlayerIsInBattlegroundWithoutFlag>("in Battleground without flag");
        Register<PlayerWantsInBattlegroundTrigger>("wants in bg");

        Register<IsMountedTrigger>("mounted");

        // move to/enter dark portal if near
        Register<NearDarkPortalTrigger>("near dark portal");
        Register<AtDarkPortalAzerothTrigger>("at dark portal azeroth");
        Register<AtDarkPortalOutlandTrigger>("at dark portal outland");

        Register<VehicleNearTrigger>("vehicle near");
        Register<InVehicleTrigger>("in vehicle");

        Register<NeedWorldBuffTrigger>("need world buff");
        Register<IsFallingTrigger>("falling");
        Register<IsFallingFarTrigger>("falling far");
        Register<MoveStuckTrigger>("move stuck");
        Register<MoveLongStuckTrigger>("move long stuck");
        Register<CombatStuckTrigger>("combat stuck");
        Register<CombatLongStuckTrigger>("combat long stuck");

        Register<PetitionTurnInTrigger>("petition signed");
        Register<BuyTabardTrigger>("buy tabard");
        Register<LeaveLargeGuildTrigger>("leave large guild");

        Register<RpgTrigger>("rpg");
        Register<RpgTaxiTrigger>("rpg taxi");
        Register<RpgDiscoverTrigger>("rpg discover");
        Register<RpgStartQuestTrigger>("rpg start quest");
        Register<RpgEndQuestTrigger>("rpg end quest");
        Register<RpgBuyTrigger>("rpg buy");
        Register<RpgSellTrigger>("rpg sell");
        Register<RpgRepairTrigger>("rpg repair");
        Register<RpgTrainTrigger>("rpg train");
        Register<RpgHealTrigger>("rpg heal");
        Register<RpgHomeBindTrigger>("rpg home bind");
        Register<RpgQueueBGTrigger>("rpg queue bg");
        Register<RpgBuyPetitionTrigger>("rpg buy petition");
        Register<RpgUseTrigger>("rpg use");
        Register<RpgUseTrigger>("rpg spell");
        Register<RpgCraftTrigger>("rpg craft");
        Register<RpgTradeUsefulTrigger>("rpg trade useful");
        Register<RpgDuelTrigger>("rpg duel");
        Register<NewRpgStatusTrigger>("go grind status", RPG_GO_GRIND);
        Register<NewRpgStatusTrigger>("go camp status", RPG_GO_CAMP);
        Register<NewRpgStatusTrigger>("wander random status", RPG_WANDER_RANDOM);
        Register<NewRpgStatusTrigger>("wander npc status", RPG_WANDER_NPC);
        Register<NewRpgStatusTrigger>("do quest status", RPG_DO_QUEST);
        Register<NewRpgStatusTrigger>("travel flight status", RPG_TRAVEL_FLIGHT);
        Register<NewRpgStatusTrigger>("outdoor pvp status", RPG_OUTDOOR_PVP);
        Register<NewRpgStatusTrigger>("do gather status", RPG_DO_GATHER);
        Register<SelfResurrectTrigger>("can self resurrect");
        Register<ResurrectPendingTrigger>("resurrect request pending");
        Register<CanFishTrigger>("can fish");
        Register<CanUseFishingBobberTrigger>("can use fishing bobber");
        Register<NewPetTrigger>("new pet");
        Register<WaitForAttackSafeDistanceTrigger>("wait for attack safe distance");
        Register<RitualPortalNearbyTrigger>("ritual of souls portal nearby");
        Register<SoulwellNearbyTrigger>("soulwell nearby");
    }
};

#endif
