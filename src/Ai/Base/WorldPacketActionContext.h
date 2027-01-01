/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WORLDPACKETACTIONCONTEXT_H
#define PLAYERBOTS_WORLDPACKETACTIONCONTEXT_H

#include "AcceptBattlegroundInvitationAction.h"
#include "AcceptDuelAction.h"
#include "AcceptInvitationAction.h"
#include "AcceptQuestAction.h"
#include "AcceptResurrectAction.h"
#include "AreaTriggerAction.h"
#include "ArenaTeamActions.h"
#include "BattleGroundJoinAction.h"
#include "BattleGroundTactics.h"
#include "CheckMountStateAction.h"
#include "EquipAction.h"
#include "GuildAcceptAction.h"
#include "GuildCreateActions.h"
#include "InventoryChangeFailureAction.h"
#include "LeaveGroupAction.h"
#include "LfgActions.h"
#include "LootAction.h"
#include "LootRollAction.h"
#include "NamedObjectContext.h"
#include "PassLeadershipToMasterAction.h"
#include "PetitionSignAction.h"
#include "PetsAction.h"
#include "QuestAction.h"
#include "QuestConfirmAcceptAction.h"
#include "ReadyCheckAction.h"
#include "ReleaseSpiritAction.h"
#include "RememberTaxiAction.h"
#include "ReviveFromCorpseAction.h"
#include "RewardAction.h"
#include "SecurityCheckAction.h"
#include "SeeSpellAction.h"
#include "TalkToQuestGiverAction.h"
#include "TellCastFailedAction.h"
#include "TellMasterAction.h"
#include "TradeStatusAction.h"
#include "TradeStatusExtendedAction.h"
#include "UseMeetingStoneAction.h"

class PlayerbotAI;

class WorldPacketActionContext : public NamedObjectContext<Action>
{
public:
    WorldPacketActionContext()
    {
        Register<AcceptInvitationAction>("accept invitation");
        Register<GiveLeaderAction>(
            "give leader in dungeon", "I don't know this dungeon, lead the way!");
        Register<PassLeadershipToMasterAction>("leader");
        Register<TellMasterAction>("tell not enough money", "Not enough money");
        Register<TellMasterAction>("tell not enough reputation", "Not enough reputation");
        Register<InventoryChangeFailureAction>("tell cannot equip");
        Register<LootRollAction>("loot roll");
        Register<MasterLootRollAction>("master loot roll");
        Register<ReviveFromCorpseAction>("revive from corpse");
        Register<FindCorpseAction>("find corpse");
        Register<AutoReleaseSpiritAction>("auto release");
        Register<AcceptResurrectAction>("accept resurrect");
        Register<UseMeetingStoneAction>("use meeting stone");
        Register<AreaTriggerAction>("area trigger");
        Register<ReachAreaTriggerAction>("reach area trigger");
        Register<CheckMountStateAction>("check mount state");
        Register<RememberTaxiAction>("remember taxi");
        Register<TradeStatusAction>("accept trade");
        Register<TradeStatusExtendedAction>("trade status extended");
        Register<StoreLootAction>("store loot");
        Register<SelfResurrectAction>("self resurrect");
        Register<PetsAction>("pet");
        Register<EquipUpgradesPacketAction>("equip upgrades packet action");

        // quest
        Register<TalkToQuestGiverAction>("talk to quest giver");
        Register<AcceptQuestAction>("accept quest");
        Register<ConfirmQuestAction>("confirm quest");
        Register<AcceptAllQuestsAction>("accept all quests");
        Register<AcceptQuestShareAction>("accept quest share");
        Register<QuestUpdateAddKillAction>("quest update add kill");
        Register<QuestUpdateAddItemAction>("quest update add item");
        Register<QuestUpdateFailedAction>("quest update failed");
        Register<QuestUpdateFailedTimerAction>("quest update failed timer");
        Register<QuestUpdateCompleteAction>("quest update complete");
        Register<TurnInQueryQuestAction>("turn in query quest");
        Register<QuestItemPushResultAction>("quest item push result");

        Register<PartyCommandAction>("party command");
        Register<TellCastFailedAction>("tell cast failed");
        Register<AcceptDuelAction>("accept duel");
        Register<ReadyCheckAction>("ready check");
        Register<FinishReadyCheckAction>("ready check finished");
        Register<ForceRebuffAction>("force rebuff");
        Register<ReadyReplyAction>("ready reply");
        Register<UninviteAction>("uninvite");
        Register<SecurityCheckAction>("security check");
        Register<GuildAcceptAction>("guild accept");
        Register<InventoryChangeFailureAction>("inventory change failure");
        Register<BGStatusCheckAction>("bg status check");
        Register<BGStrategyCheckAction>("bg strategy check");
        Register<BGStatusAction>("bg status");
        Register<BGJoinAction>("bg join");
        Register<BGLeaveAction>("bg leave");
        Register<ArenaTactics>("arena tactics");
        Register<PetitionSignAction>("petition sign");
        Register<LfgJoinAction>("lfg join");
        Register<LfgAcceptAction>("lfg accept");
        Register<LfgRoleCheckAction>("lfg role check");
        Register<LfgLeaveAction>("lfg leave");
        Register<LfgTeleportAction>("lfg teleport");
        Register<SeeSpellAction>("see spell");
        Register<ArenaTeamAcceptAction>("arena team accept");
    }
};

#endif
