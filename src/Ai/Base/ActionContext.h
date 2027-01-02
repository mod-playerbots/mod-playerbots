/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ACTIONCONTEXT_H
#define PLAYERBOTS_ACTIONCONTEXT_H

#include "AddLootAction.h"
#include "AttackAction.h"
#include "AutoMaintenanceOnLevelupAction.h"
#include "BattleGroundJoinAction.h"
#include "BattleGroundTactics.h"
#include "BotStateActions.h"
#include "BuyAction.h"
#include "CancelChannelAction.h"
#include "CastCustomSpellAction.h"
#include "ChangeStrategyAction.h"
#include "ChangeTalentsAction.h"
#include "CheckMailAction.h"
#include "CheckValuesAction.h"
#include "ChooseRpgTargetAction.h"
#include "ChooseTargetActions.h"
#include "DelayAction.h"
#include "DestroyItemAction.h"
#include "DropQuestAction.h"
#include "EmoteAction.h"
#include "EquipAction.h"
#include "FishingAction.h"
#include "FollowActions.h"
#include "FoodActions.h"
#include "GenericSpellActions.h"
#include "GiveItemAction.h"
#include "GreetAction.h"
#include "GuildAcceptAction.h"
#include "GuildCreateActions.h"
#include "GuildManagementActions.h"
#include "ImbueAction.h"
#include "InviteToGroupAction.h"
#include "LeaveGroupAction.h"
#include "LootAction.h"
#include "LootRollAction.h"
#include "MoveToRpgTargetAction.h"
#include "MovementActions.h"
#include "NewRpgAction.h"
#include "NewRpgDoGather.h"
#include "NewRpgDoQuest.h"
#include "NewRpgGoCamp.h"
#include "NewRpgGoGrind.h"
#include "NewRpgOutdoorPvP.h"
#include "NewRpgTravelFlight.h"
#include "NewRpgWanderNpc.h"
#include "NewRpgWanderRandom.h"
#include "OutfitAction.h"
#include "PetsAction.h"
#include "PositionAction.h"
#include "PullActions.h"
#include "RandomBotUpdateAction.h"
#include "ReachTargetActions.h"
#include "ReleaseSpiritAction.h"
#include "RemoveAuraAction.h"
#include "ResetInstancesAction.h"
#include "RevealGatheringItemAction.h"
#include "RitualOfSoulsActions.h"
#include "RitualSummonActions.h"
#include "RpgAction.h"
#include "RpgSubActions.h"
#include "RtiAction.h"
#include "SayAction.h"
#include "ShareQuestAction.h"
#include "StayActions.h"
#include "SuggestWhatToDoAction.h"
#include "TravelAction.h"
#include "UseItemAction.h"
#include "VehicleActions.h"
#include "WaitForAttackAction.h"
#include "WorldBuffAction.h"
#include "XpGainAction.h"

class PlayerbotAI;

class ActionContext : public NamedObjectContext<Action>
{
public:
    ActionContext()
    {
        Register<MarkRtiAction>("mark rti");
        Register<SetReturnPositionAction>("set return position");
        Register<RpgAction>("rpg");
        Register<CRpgAction>("crpg");
        Register<ChooseRpgTargetAction>("choose rpg target");
        Register<MoveToRpgTargetAction>("move to rpg target");
        Register<MoveToGoTravelDestinationAction>("move to go travel destination");
        Register<EndGoTravelAction>("end go travel");
        Register<MoveOutOfCollisionAction>("move out of collision");
        Register<UseRitualStoneAction>("use ritual stone");
        Register<UseRitualPortalAction>("use ritual portal");
        Register<HoldRitualChannelAction>("hold ritual channel");
        Register<MoveOutOfDarkWaterAction>("move out of dark water");
        Register<RelocateOutOfDarkWaterAction>("relocate out of dark water");
        Register<MoveRandomAction>("move random");
        Register<MeleeAction>("attack");
        Register<MeleeAction>("melee");
        Register<ReachSpellAction>("reach spell");
        Register<ReachMeleeAction>("reach melee");
        Register<ReachPartyMemberToHealAction>("reach party member to heal");
        Register<ReachPartyMemberToResurrectAction>("reach party member to resurrect");
        Register<FleeAction>("flee");
        Register<FleeWithPetAction>("flee with pet");
        Register<AvoidAoeAction>("avoid aoe");
        Register<WakeOnCombatStartAction>("wake on combat start");
        Register<CombatFormationMoveAction>("combat formation move");
        Register<TankFaceAction>("tank face");
        Register<RearFlankAction>("rear flank");
        Register<DisperseSetAction>("disperse set");
        Register<CastGiftOfTheNaaruAction>("gift of the naaru");
        Register<CastShootAction>("shoot");
        Register<CastLifeBloodAction>("lifeblood");
        Register<CastArcaneTorrentAction>("arcane torrent");
        Register<PullMyTargetAction>("pull my target");
        Register<PullRtiTargetAction>("pull rti target");
        Register<PullStartAction>("pull start");
        Register<PullAction>("pull action");
        Register<PullEndAction>("pull end");
        Register<ReturnToPullPositionAction>("return to pull position");
        Register<ReachPullAction>("reach pull");
        Register<ChangeCombatStrategyAction>("end pull", "-pull");
        RegisterNamed<UseItemAction>("healthstone");
        Register<UseHealingPotion>("healing potion");
        Register<UseManaPotion>("mana potion");
        Register<EatAction>("eat");
        Register<DrinkAction>("drink");
        Register<LoadAmmoAction>("load ammo");
        Register<TankAssistAction>("tank assist");
        Register<DpsAssistAction>("dps assist");
        Register<DpsAoeAction>("dps aoe");
        Register<AttackRtiTargetAction>("attack rti target");
        Register<LootAction>("loot");
        Register<AddLootAction>("add loot");
        Register<AddGatheringLootAction>("add gathering loot");
        Register<AddAllLootAction>("add all loot");
        Register<ReleaseLootAction>("release loot");
        Register<FollowAction>("follow");
        Register<MoveFromGroupAction>("move from group");
        Register<RunAwayAction>("runaway");
        Register<StayAction>("stay");
        Register<SitAction>("sit");
        Register<AggressiveTargetAction>("aggressive target");
        Register<AttackAnythingAction>("attack anything");
        Register<AttackLeastHpTargetAction>("attack least hp target");
        Register<AttackEnemyPlayerAction>("attack enemy player");
        Register<EmoteAction>("emote");
        Register<TalkAction>("talk");
        Register<SuggestWhatToDoAction>("suggest what to do");
        Register<SuggestTradeAction>("suggest trade");
        Register<SuggestDungeonAction>("suggest dungeon");
        Register<ReturnAction>("return");
        Register<MoveToLootAction>("move to loot");
        Register<OpenLootAction>("open loot");
        Register<GuardAction>("guard");
        Register<ReturnToStayPositionAction>("return to stay position");
        Register<MoveOutOfEnemyContactAction>("move out of enemy contact");
        Register<SetFacingTargetAction>("set facing");
        Register<SetBehindTargetAction>("set behind");
        Register<AttackDuelOpponentAction>("attack duel opponent");
        Register<DropTargetAction>("drop target");
        Register<CheckMailAction>("check mail");
        Register<SayAction>("say");
        Register<RevealGatheringItemAction>("reveal gathering item");
        Register<OutfitAction>("outfit");
        Register<RandomBotUpdateAction>("random bot update");
        Register<DelayAction>("delay");
        Register<GreetAction>("greet");
        Register<CheckValuesAction>("check values");
        Register<RemoveAuraAction>("ra");
        Register<ImbueWithPoisonAction>("apply poison");
        Register<ImbueWithStoneAction>("apply stone");
        Register<ImbueWithOilAction>("apply oil");
        Register<TryEmergencyAction>("try emergency");
        Register<GiveFoodAction>("give food");
        Register<GiveWaterAction>("give water");
        RegisterNamed<CastSpellAction>("mount");
        Register<CastWarStompAction>("war stomp");
        Register<CastBloodFuryAction>("blood fury");
        Register<CastBerserkingAction>("berserking");
        Register<CastEveryManForHimselfAction>("every man for himself");
        Register<CastWillOfTheForsakenAction>("will of the forsaken");
        Register<CastStoneformAction>("stoneform");
        Register<CastEscapeArtistAction>("escape artist");
        Register<UseTrinketAction>("use trinket");
        Register<AutoSetTalentsAction>("auto talents");
        Register<AutoShareQuestAction>("auto share quest");
        Register<AutoMaintenanceOnLevelupAction>("auto maintenance on levelup");
        Register<XpGainAction>("xp gain");
        Register<InviteNearbyToGroupAction>("invite nearby");
        Register<InviteGuildToGroupAction>("invite guild");
        Register<LeaveFarAwayAction>("leave far away");
        Register<MoveToDarkPortalAction>("move to dark portal");
        Register<MoveFromDarkPortalAction>("move from dark portal");
        Register<DarkPortalAzerothAction>("use dark portal azeroth");
        Register<WorldBuffAction>("world buff");
        Register<UseHearthStone>("hearthstone");
        Register<CastRandomSpellAction>("cast random spell");
        Register<FreeBGJoinAction>("free bg join");
        Register<UseRandomRecipe>("use random recipe");
        Register<UseStartQuestItem>("use start quest item");
        Register<CraftRandomItemAction>("craft random item");
        Register<SmartDestroyItemAction>("smart destroy item");
        Register<DisEnchantRandomItemAction>("disenchant random item");
        Register<EnchantRandomItemAction>("enchant random item");
        Register<ResetInstancesAction>("reset instances");
        Register<BuyPetitionAction>("buy petition");
        Register<PetitionOfferAction>("offer petition");
        Register<PetitionOfferNearbyAction>("offer petition nearby");
        Register<PetitionTurnInAction>("turn in petition");
        Register<BuyTabardAction>("buy tabard");
        Register<GuildManageNearbyAction>("guild manage nearby");
        Register<CleanQuestLogAction>("clean quest log");
        Register<MoveNearWaterAction>("move near water");
        Register<FishingAction>("go fishing");
        Register<UseBobberAction>("use fishing bobber");
        Register<EndMasterFishingAction>("end master fishing");
        Register<RemoveBobberStrategyAction>("remove bobber strategy");
        Register<RollAction>("roll");
        Register<CancelChannelAction>("cancel channel");

        // BG Tactics
        Register<BGTactics>("bg tactics");
        Register<BGTactics>("bg move to start", "move to start");
        Register<BGTactics>("bg reset objective force", "reset objective force");
        Register<BGTactics>("bg move to objective", "move to objective");
        Register<BGTactics>("bg select objective", "select objective");
        Register<BGTactics>("bg check objective", "check objective");
        Register<WsgObjectiveRefreshAction>("bg refresh wsg objective");
        Register<WsgObjectiveRouteAction>("bg wsg route");
        Register<WsgObjectiveApproachAction>("bg wsg approach");
        Register<WsgObjectiveCorridorAction>("bg wsg corridor");
        Register<WsgObjectiveDirectAction>("bg wsg direct");
        Register<WsgSupportAttackAction>("attack wsg support");
        Register<WsgRegroupAction>("wsg regroup");
        Register<BGTactics>("bg attack fc", "attack fc");
        Register<WsgEscortFollowAction>("bg protect fc");
        Register<BGTactics>("bg use buff", "use buff");
        Register<AttackEnemyFlagCarrierAction>("attack enemy flag carrier");
        Register<BGTactics>("bg check flag", "check flag");

        // Vehicles
        Register<EnterVehicleAction>("enter vehicle");
        Register<LeaveVehicleAction>("leave vehicle");
        Register<CastHurlBoulderAction>("hurl boulder");
        Register<CastRamAction>("ram");
        Register<CastSteamRushAction>("steam rush");
        Register<CastSteamBlastAction>("steam blast");
        Register<CastNapalmAction>("napalm");
        Register<CastFireCannonAction>("fire cannon");
        Register<CastIncendiaryRocketAction>("incendiary rocket");
        Register<CastRocketBlastAction>("rocket blast");
        Register<CastBladeSalvoAction>("blade salvo");
        Register<CastGlaiveThrowAction>("glaive throw");

        //Rpg
        Register<RpgStayAction>("rpg stay");
        Register<RpgWorkAction>("rpg work");
        Register<RpgEmoteAction>("rpg emote");
        Register<RpgCancelAction>("rpg cancel");
        Register<RpgTaxiAction>("rpg taxi");
        Register<RpgDiscoverAction>("rpg discover");
        Register<RpgStartQuestAction>("rpg start quest");
        Register<RpgEndQuestAction>("rpg end quest");
        Register<RpgBuyAction>("rpg buy");
        Register<RpgSellAction>("rpg sell");
        Register<RpgRepairAction>("rpg repair");
        Register<RpgTrainAction>("rpg train");
        Register<RpgHealAction>("rpg heal");
        Register<RpgHomeBindAction>("rpg home bind");
        Register<RpgQueueBgAction>("rpg queue bg");
        Register<RpgBuyPetitionAction>("rpg buy petition");
        Register<RpgUseAction>("rpg use");
        Register<RpgSpellAction>("rpg spell");
        Register<RpgCraftAction>("rpg craft");
        Register<RpgTradeUsefulAction>("rpg trade useful");
        Register<RpgDuelAction>("rpg duel");
        Register<RpgMountAnimAction>("rpg mount anim");

        Register<TogglePetSpellAutoCastAction>("toggle pet spell");
        Register<PetAttackAction>("pet attack");
        Register<SetPetStanceAction>("set pet stance");

        Register<NewRpgStatusUpdateAction>("new rpg status update");
        Register<NewRpgGoGrindAction>("new rpg go grind");
        Register<NewRpgGoCampAction>("new rpg go camp");
        Register<NewRpgWanderRandomAction>("new rpg wander random");
        Register<NewRpgWanderNpcAction>("new rpg wander npc");
        Register<NewRpgDoQuestAction>("new rpg do quest");
        Register<NewRpgTravelFlightAction>("new rpg travel flight");
        Register<NewRpgOutdoorPvpAction>("new rpg outdoor pvp");
        Register<NewRpgDoGatherAction>("new rpg do gather");
        Register<WaitForAttackKeepSafeDistanceAction>("wait for attack keep safe distance");
        Register<JoinRitualOfSoulsAction>("join ritual of souls");
        Register<UseSoulwellAction>("use soulwell");
    }
};

#endif
