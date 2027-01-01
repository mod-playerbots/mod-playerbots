/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_VALUECONTEXT_H
#define PLAYERBOTS_VALUECONTEXT_H

#include "ActiveSpellValue.h"
#include "AggressiveTargetValue.h"
#include "AlwaysLootListValue.h"
#include "AoeHealValues.h"
#include "AoeValues.h"
#include "AttackerCountValues.h"
#include "AttackerWithoutAuraTargetValue.h"
#include "AttackersValue.h"
#include "AvailableLootValue.h"
#include "BudgetValues.h"
#include "CcTargetValue.h"
#include "ChatValue.h"
#include "CollisionValue.h"
#include "CraftValue.h"
#include "CurrentCcTargetValue.h"
#include "CurrentTargetValue.h"
#include "DistanceValue.h"
#include "DpsTargetValue.h"
#include "DuelTargetValue.h"
#include "EnemyHealerTargetValue.h"
#include "EnemyPlayerValue.h"
#include "EstimatedLifetimeValue.h"
#include "FishValues.h"
#include "Formations.h"
#include "GoTravelValue.h"
#include "GrindTargetValue.h"
#include "GroupLeaderValue.h"
#include "GroupValues.h"
#include "GuildValues.h"
#include "HasAvailableLootValue.h"
#include "HasTotemValue.h"
#include "InvalidTargetValue.h"
#include "IsBehindValue.h"
#include "IsFacingValue.h"
#include "IsMovingValue.h"
#include "ItemCountValue.h"
#include "ItemForSpellValue.h"
#include "ItemUsageValue.h"
#include "LastMovementValue.h"
#include "LastSaidValue.h"
#include "LastSpellCastTimeValue.h"
#include "LastSpellCastValue.h"
#include "LeastHpTargetValue.h"
#include "LfgValues.h"
#include "LineTargetValue.h"
#include "LockpickTargetValue.h"
#include "LogLevelValue.h"
#include "LootStrategyValue.h"
#include "LootValues.h"
#include "MaintenanceValues.h"
#include "NearestCorpsesValue.h"
#include "NearestFriendlyPlayersValue.h"
#include "NearestGameObjects.h"
#include "NearestLootValue.h"
#include "NearestNonBotPlayersValue.h"
#include "NearestNpcsValue.h"
#include "NewPlayerNearbyValue.h"
#include "NewRpgQuestGiverValue.h"
#include "OutfitListValue.h"
#include "PartyMemberSnaredTargetValue.h"
#include "PartyMemberToDispel.h"
#include "PartyMemberToHeal.h"
#include "PartyMemberToResurrect.h"
#include "PartyMemberValue.h"
#include "PartyMemberWithoutAuraValue.h"
#include "PartyMemberWithoutItemValue.h"
#include "PetTargetValue.h"
#include "PositionValue.h"
#include "PossibleRpgTargetsValue.h"
#include "PossibleTargetsValue.h"
#include "PvpValues.h"
#include "QuestValues.h"
#include "RTSCValues.h"
#include "RandomBotUpdateValue.h"
#include "RangeValues.h"
#include "RitualOfSoulsValues.h"
#include "RpgValues.h"
#include "RtiTargetValue.h"
#include "RtiValue.h"
#include "SelfTargetValue.h"
#include "SkipSpellsListValue.h"
#include "SnareTargetValue.h"
#include "SpellCastUsefulValue.h"
#include "SpellIdValue.h"
#include "StatsValues.h"
#include "TankTargetValue.h"
#include "TargetValue.h"
#include "ThreatValues.h"
#include "TradeValues.h"
#include "Value.h"
#include "WaitForAttackTimeValue.h"
#include "WsgRouteState.h"

class PlayerbotAI;

class ValueContext : public NamedObjectContext<UntypedValue>
{
public:
    ValueContext()
    {
        Register<ActiveSpellValue>("active spell");
        Register<CraftValue>("craft");
        Register<CollisionValue>("collision");
        Register<SkipSpellsListValue>("skip spells list");
        Register<NearestGameObjects>("nearest game objects");
        Register<NearestGameObjects>(
            "nearest game objects no los", sPlayerbotAIConfig.SightDistance, true);
        Register<NearestGameObjects>("closest game objects", INTERACTION_DISTANCE);
        Register<LockpickTargetValue>("lockpick target");
        Register<NearestNpcsValue>("nearest npcs");
        Register<NearestHostileNpcsValue>("nearest hostile npcs");
        Register<NearestTotemsValue>("nearest totems");
        Register<NearestVehiclesValue>("nearest vehicles");
        Register<NearestVehiclesValue>("nearest vehicles far", 200.0f);
        Register<NearestFriendlyPlayersValue>("nearest friendly players");
        Register<NearestFriendlyPlayersValue>("closest friendly players", INTERACTION_DISTANCE);
        Register<NearestEnemyPlayersValue>("nearest enemy players");
        Register<PossibleTargetsValue>("possible targets");
        Register<PossibleTargetsValue>(
            "possible targets no los", "possible targets", sPlayerbotAIConfig.SightDistance, true);
        Register<PossibleTriggersValue>("possible triggers");
        Register<PossibleAddsValue>("possible adds");
        Register<PrioritizedTargetsValue>("prioritized targets");
        Register<AllTargetsValue>("all targets");
        Register<PossibleRpgTargetsValue>("possible rpg targets");
        Register<PossibleNewRpgTargetsValue>("possible new rpg targets");
        Register<PossibleNewRpgGameObjectsValue>("possible new rpg game objects");
        Register<NewRpgQuestGiverValue>("new rpg quest giver");
        Register<NearestCorpsesValue>("nearest corpses");
        Register<LogLevelValue>("log level");
        Register<PartyMemberWithoutAuraValue>("party member without aura");
        Register<AttackerWithoutAuraTargetValue>("attacker without aura");
        Register<MeleeAttackerWithoutAuraTargetValue>("melee attacker without aura");
        Register<PartyMemberToHeal>("party member to heal");
        Register<PartyMemberToShield>("party member to shield");
        Register<HealerLowMana>("healer low mana");
        Register<PartyMemberToResurrect>("party member to resurrect");
        RegisterNamed<PartyMemberToResurrect>("party member to battle resurrect", true);
        Register<CurrentTargetValue>("current target");
        Register<SelfTargetValue>("self target");
        Register<GroupLeaderValue>("group leader");
        Register<LineTargetValue>("line target");
        Register<TankTargetValue>("tank target");
        Register<DpsTargetValue>("dps target");
        Register<DpsAoeTargetValue>("dps aoe target");
        Register<LeastHpTargetValue>("least hp target");
        Register<EnemyPlayerValue>("enemy player target");
        Register<CcTargetValue>("cc target");
        Register<CurrentCcTargetValue>("current cc target");
        Register<PetTargetValue>("pet target");
        Register<CurrentTargetValue>("old target");
        Register<GrindTargetValue>("grind target");
        Register<AggressiveTargetValue>("aggressive target");
        Register<RtiTargetValue>("rti target");
        Register<RtiCcTargetValue>("rti cc target");
        Register<DuelTargetValue>("duel target");
        Register<PartyMemberToDispel>("party member to dispel");
        Register<PartyMemberToProtect>("party member to protect");
        Register<PartyMemberSnaredTargetValue>("party member snared target");
        Register<HealthValue>("health");
        Register<RageValue>("rage");
        Register<EnergyValue>("energy");
        Register<ManaValue>("mana");
        Register<ComboPointsValue>("combo");
        Register<IsDeadValue>("dead");
        Register<PetIsDeadValue>("pet dead");
        Register<PetIsHappyValue>("pet happy");
        Register<HasManaValue>("has mana");
        Register<AttackerCountValue>("attacker count");
        Register<MyAttackerCountValue>("my attacker count");
        Register<HasAggroValue>("has aggro");
        Register<IsMountedValue>("mounted");
        // Added for custom glyphs
        Register<ManualSetValue<bool>>("custom_glyphs", false, "custom_glyphs");

        Register<CanLootValue>("can loot");
        Register<LootTargetValue>("loot target");
        Register<AvailableLootValue>("available loot");
        Register<HasAvailableLootValue>("has available loot");
        Register<NearestLootValue>("nearest loot");
        Register<AlwaysLootListValue>("always loot list");
        Register<LootStrategyValue>("loot strategy");
        Register<LastMovementValue>("last movement");
        Register<StayTimeValue>("stay time");
        Register<LastMovementValue>("last taxi");
        Register<LastMovementValue>("last area trigger");
        Register<DistanceValue>("distance");
        Register<IsMovingValue>("moving");
        Register<IsSwimmingValue>("swimming");
        Register<IsBehindValue>("behind");
        Register<IsFacingValue>("facing");

        Register<ItemCountValue>("item count");
        Register<InventoryItemValue>("inventory items");
        Register<AmmoToLoadValue>("ammo to load");

        Register<SpellIdValue>("spell id");
        Register<VehicleSpellIdValue>("vehicle spell id");
        Register<ItemForSpellValue>("item for spell");
        Register<MissingBuffReagentNoticeValue>("missing buff reagent notice");
        Register<SpellCastUsefulValue>("spell cast useful");
        Register<LastSpellCastValue>("last spell cast");
        Register<LastSpellCastTimeValue>("last spell cast time");
        Register<ChatValue>("chat");
        Register<HasTotemValue>("has totem");

        Register<AoeHealValue>("aoe heal");

        Register<RtiCcValue>("rti cc");
        Register<RtiValue>("rti");
        Register<PositionValue>("position");
        Register<SinglePositionValue>("pos");
        Register<CurrentPositionValue>("current position");
        Register<ThreatValue>("threat");

        Register<BalancePercentValue>("balance");
        Register<AttackersValue>("attackers");
        Register<InvalidTargetValue>("invalid target");
        Register<IsInCombatValue>("combat");
        Register<LfgProposalValue>("lfg proposal");
        Register<BagSpaceValue>("bag space");
        Register<DurabilityValue>("durability");
        Register<MaxGearRepairCostValue>("max repair cost");
        Register<RepairCostValue>("repair cost");
        Register<TrainCostValue>("train cost");
        Register<EnemyHealerTargetValue>("enemy healer target");
        Register<SnareTargetValue>("snare target");
        Register<FormationValue>("formation");
        Register<ItemUsageValue>("item usage");
        Register<ItemUpgradeValue>("item upgrade");
        Register<SpeedValue>("speed");
        Register<LastSaidValue>("last said");
        Register<LastEmoteValue>("last emote");

        Register<AoeCountValue>("aoe count");
        Register<AoePositionValue>("aoe position");
        Register<OutfitListValue>("outfit list");

        Register<RandomBotUpdateValue>("random bot update");
        Register<NearestNonBotPlayersValue>("nearest non bot players");
        Register<NewPlayerNearbyValue>("new player nearby");
        Register<RitualOfSoulsPortalValue>("ritual of souls portal");
        Register<RitualOfSoulsSoulwellValue>("ritual of souls soulwell");
        Register<AlreadySeenPlayersValue>("already seen players");
        Register<RpgTargetValue>("rpg target");
        Register<IgnoreRpgTargetValue>("ignore rpg target");
        Register<NextRpgActionValue>("next rpg action");
        Register<TravelTargetValue>("travel target");
        Register<GoTravelValue>("go travel");
        Register<TalkTargetValue>("talk target");
        Register<PullTargetValue>("pull target");
        Register<PullStrategyTargetValue>("pull strategy target");
        Register<FocusHealTargetValue>("focus heal targets");
        Register<IsInGroupValue>("group");
        Register<RangeValue>("range");
        Register<InsideTargetValue>("inside target");
        Register<PartyMemberWithoutItemValue>("party member without item");
        Register<PartyMemberWithoutFoodValue>("party member without food");
        Register<PartyMemberWithoutWaterValue>("party member without water");
        Register<DeathCountValue>("death count");

        Register<BgTypeValue>("bg type");
        Register<RpgBgTypeValue>("rpg bg type");
        Register<ArenaTypeValue>("arena type");
        Register<BgRoleValue>("bg role");
        Register<WsgTeamAssignmentValue>("wsg team assignment");
        Register<WsgSupportTargetValue>("wsg support target");
        Register<ManualSetValue<ObjectGuid>>(
            "wsg follow carrier", ObjectGuid::Empty, "wsg follow carrier");
        Register<WsgRouteStateValue>("wsg route");
        Register<BgMasterValue>("bg master");
        Register<FlagCarrierValue>("enemy flag carrier", false, true);
        Register<FlagCarrierValue>("team flag carrier", true, true);

        Register<HomeBindValue>("home bind");
        Register<LastLongMoveValue>("last long move");

        Register<FreeQuestLogSlotValue>("free quest log slots");
        Register<DialogStatusValue>("dialog status");
        Register<DialogStatusQuestValue>("dialog status quest");
        Register<CanAcceptQuestValue>("can accept quest npc");
        Register<CanAcceptQuestLowLevelValue>("can accept quest low level npc");
        Register<CanTurnInQuestValue>("can turn in quest npc");

        Register<MoneyNeededForValue>("money needed for");
        Register<TotalMoneyNeededForValue>("total money needed for");
        Register<FreeMoneyForValue>("free money for");
        Register<ShouldGetMoneyValue>("should get money");

        Register<CanMoveAroundValue>("can move around");
        Register<ShouldHomeBindValue>("should home bind");
        Register<ShouldRepairValue>("should repair");
        Register<CanRepairValue>("can repair");
        Register<ShouldSellValue>("should sell");
        Register<CanSellValue>("can sell");
        Register<CanTrainValue>("can train");
        Register<CanFightEqualValue>("can fight equal");
        Register<CanFightEliteValue>("can fight elite");
        Register<CanFightBossValue>("can fight boss");

        Register<GroupMembersValue>("group members");
        Register<IsFollowingPartyValue>("following party");
        Register<IsNearLeaderValue>("near leader");

        Register<BoolANDValue>("and");
        Register<GroupBoolCountValue>("group count");
        Register<GroupBoolANDValue>("group and");
        Register<GroupBoolORValue>("group or");
        Register<GroupReadyValue>("group ready");

        Register<PetitionSignsValue>("petition signs");

        Register<ExperienceValue>("experience");

        Register<EntryLootUsageValue>("entry loot usage");
        Register<HasUpgradeValue>("has upgrade");
        Register<ItemsUsefulToGiveValue>("items useful to give");

        Register<SeeSpellLocationValue>("see spell location");
        Register<RTSCSelectedValue>("RTSC selected");
        Register<RTSCNextSpellActionValue>("RTSC next spell action");
        Register<RTSCSavedLocationValue>("RTSC saved location");

        Register<HasAreaDebuffValue>("has area debuff");

        Register<PartyMemberMainTankValue>("main tank");
        Register<FindTargetValue>("find target");
        Register<BossTargetValue>("boss target");
        Register<NearestTriggersValue>("nearest triggers");
        Register<NeglectThreatResetValue>("neglect threat");
        Register<EstimatedLifetimeValue>("estimated lifetime");
        Register<EstimatedGroupDpsValue>("estimated group dps");
        Register<AreaDebuffValue>("area debuff");
        Register<NearestTrapWithDamageValue>("nearest trap with damage");
        Register<DisperseDistanceValue>("disperse distance");
        Register<RecentlyFleeInfo>("recently flee info");

        Register<CanFishValue>("can fish");
        Register<CanUseFishingBobberValue>("can use fishing bobber");
        Register<FishingSpotValue>("fishing spot");
        Register<WaitForAttackTimeValue>("wait for attack time");
        Register<CombatStartTimeValue>("combat start time");
    }
};

#endif
