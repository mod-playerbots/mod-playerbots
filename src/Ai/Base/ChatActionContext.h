/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_CHATACTIONCONTEXT_H
#define PLAYERBOTS_CHATACTIONCONTEXT_H

#include "AddLootAction.h"
#include "AttackAction.h"
#include "BankAction.h"
#include "BuffAction.h"
#include "BuyAction.h"
#include "CastCustomSpellAction.h"
#include "ChangeChatAction.h"
#include "ChangeStrategyAction.h"
#include "ChangeTalentsAction.h"
#include "ChatShortcutActions.h"
#include "CheatAction.h"
#include "ChooseTargetActions.h"
#include "CustomStrategyEditAction.h"
#include "DebugAction.h"
#include "DestroyItemAction.h"
#include "DropQuestAction.h"
#include "EquipAction.h"
#include "EquipGlyphsAction.h"
#include "FlagAction.h"
#include "Formations.h"
#include "GoAction.h"
#include "GossipHelloAction.h"
#include "GuildBankAction.h"
#include "GuildManagementActions.h"
#include "HelpAction.h"
#include "HireAction.h"
#include "InviteToGroupAction.h"
#include "LeaveGroupAction.h"
#include "ListQuestsActions.h"
#include "ListSpellsAction.h"
#include "LockpickAction.h"
#include "LogLevelAction.h"
#include "LootRollAction.h"
#include "LootStrategyAction.h"
#include "MailAction.h"
#include "NamedObjectContext.h"
#include "NewRpgAction.h"
#include "OpenItemAction.h"
#include "PassLeadershipToMasterAction.h"
#include "PetsAction.h"
#include "PositionAction.h"
#include "PullActions.h"
#include "QueryItemUsageAction.h"
#include "QueryQuestAction.h"
#include "RangeAction.h"
#include "ReleaseSpiritAction.h"
#include "RepairAllAction.h"
#include "ResetAiAction.h"
#include "ReviveFromCorpseAction.h"
#include "RewardAction.h"
#include "RitualSummonActions.h"
#include "RtiAction.h"
#include "RtscAction.h"
#include "SellAction.h"
#include "SendMailAction.h"
#include "SetCraftAction.h"
#include "SetFocusHealTargetsAction.h"
#include "SetHomeAction.h"
#include "ShareQuestAction.h"
#include "SkipSpellsListAction.h"
#include "StatsAction.h"
#include "TameAction.h"
#include "TaxiAction.h"
#include "TeleportAction.h"
#include "TellCastFailedAction.h"
#include "TellEmblemsAction.h"
#include "TellGlyphsAction.h"
#include "TellItemCountAction.h"
#include "TellLosAction.h"
#include "TellPvpStatsAction.h"
#include "TellReputationAction.h"
#include "TellTargetAction.h"
#include "TradeAction.h"
#include "TrainerAction.h"
#include "UnequipAction.h"
#include "UnlockItemAction.h"
#include "UnlockTradedItemAction.h"
#include "UseItemAction.h"
#include "UseMeetingStoneAction.h"
#include "WaitForAttackAction.h"
#include "WhoAction.h"
#include "WipeAction.h"
#include "WtsAction.h"

class ChatActionContext : public NamedObjectContext<Action>
{
public:
    ChatActionContext()
    {
        Register<OpenItemAction>("open items");
        Register<UnlockItemAction>("unlock items");
        Register<UnlockTradedItemAction>("unlock traded item");
        Register<LockpickAction>("lockpick");
        Register<RangeAction>("range");
        Register<StatsAction>("stats");
        Register<ListQuestsAction>("quests");
        Register<LeaveGroupAction>("leave");
        Register<TellReputationAction>("reputation");
        Register<TellPvpStatsAction>("tell pvp stats");
        Register<LogLevelAction>("log");
        Register<TellLosAction>("los");
        Register<TellRpgStatusAction>("rpg status");
        Register<StartRpgDoQuestAction>("rpg do quest");
        Register<TellAuraAction>("aura");
        Register<DropQuestAction>("drop");
        Register<CleanQuestLogAction>("clean quest log");
        Register<ShareQuestAction>("share");
        Register<QueryQuestAction>("query quest");
        Register<QueryItemUsageAction>("query item usage");
        Register<LootStrategyAction>("ll");
        Register<SkipSpellsListAction>("ss");
        Register<AddAllLootAction>("add all loot");
        Register<ReleaseSpiritAction>("release");
        Register<RepopAction>("repop");
        Register<TeleportAction>("teleport");
        Register<TaxiAction>("taxi");
        Register<RepairAllAction>("repair");
        Register<TellEmblemsAction>("emblems");
        Register<UseItemAction>("use");
        Register<TellItemCountAction>("item count");
        Register<EquipAction>("equip");
        Register<UnequipAction>("unequip");
        Register<SellAction>("sell");
        Register<BuyAction>("buy");
        Register<RewardAction>("reward");
        Register<TradeAction>("trade");
        Register<ChangeTalentsAction>("talents");
        Register<ListSpellsAction>("spells");
        Register<ChangeCombatStrategyAction>("co");
        Register<ChangeNonCombatStrategyAction>("nc");
        Register<ChangeDeadStrategyAction>("de");
        Register<TrainerAction>("trainer");
        Register<MaintenanceAction>("maintenance");
        Register<RemoveGlyphAction>("remove glyph");
        Register<AutoGearAction>("autogear");
        Register<BisGearAction>("autogear bis");
        Register<EquipUpgradeAction>("equip upgrade");
        Register<AttackMyTargetAction>("attack my target");
        Register<PullMyTargetAction>("pull my target");
        Register<PullRtiTargetAction>("pull rti target");
        Register<ChangeChatAction>("chat");
        Register<SetHomeAction>("home");
        Register<DestroyItemAction>("destroy");
        Register<ResetAiAction>("reset botAI");
        Register<BuffAction>("buff");
        Register<HelpAction>("help");
        Register<GuildBankAction>("gb");
        Register<BankAction>("bank");
        Register<FollowChatShortcutAction>("follow chat shortcut");
        Register<StayChatShortcutAction>("stay chat shortcut");
        Register<FleeChatShortcutAction>("flee chat shortcut");
        Register<GoawayChatShortcutAction>("runaway chat shortcut");
        Register<MoveFromGroupChatShortcutAction>("move from group chat shortcut");
        Register<GrindChatShortcutAction>("grind chat shortcut");
        Register<TankAttackChatShortcutAction>("tank attack chat shortcut");
        Register<GossipHelloAction>("gossip hello");
        Register<CastCustomSpellAction>("cast custom spell");
        Register<CastCustomNcSpellAction>("cast custom nc spell");
        Register<InviteToGroupAction>("invite");
        Register<TellSpellAction>("spell");
        Register<RtiAction>("rti");
        Register<SpiritHealerAction>("spirit healer");
        Register<PositionAction>("position");
        Register<TellTargetAction>("tell target");
        Register<TargetRequesterAction>("target me");
        Register<SummonAction>("summon");
        Register<RitualSummonAction>("ritual");
        Register<WhoAction>("who");
        Register<MaxDpsChatShortcutAction>("max dps chat shortcut");
        Register<TellAttackersAction>("tell attackers");
        Register<SetFormationAction>("formation");
        Register<SendMailAction>("sendmail");
        Register<MailAction>("mail");
        Register<GoAction>("go");
        Register<DebugAction>("debug");
        Register<DebugAction>("cdebug");
        Register<CustomStrategyEditAction>("cs");
        Register<WtsAction>("wts");
        Register<HireAction>("hire");
        Register<SetCraftAction>("craft");
        Register<FlagAction>("flag");
        Register<GiveLeaderAction>("give leader");
        Register<CheatAction>("cheat");
        Register<GuildInviteAction>("ginvite");
        Register<GuildPromoteAction>("guild promote");
        Register<GuildDemoteAction>("guild demote");
        Register<GuildRemoveAction>("guild remove");
        Register<GuildLeaveAction>("guild leave");
        Register<RTSCAction>("rtsc");
        Register<BwlChatShortcutAction>("bwl chat shortcut");
        Register<NaxxChatShortcutAction>("naxx chat shortcut");
        Register<TellEstimatedDpsAction>("tell estimated dps");
        Register<JoinGroupAction>("join");
        Register<LfgAction>("lfg");
        Register<TellCalculateItemAction>("calc");
        Register<WipeAction>("wipe");
        Register<TameAction>("tame");
        Register<TellGlyphsAction>("glyphs");  // Added for custom Glyphs
        Register<EquipGlyphsAction>("glyph equip");  // Added for custom Glyphs
        Register<PetsAction>("pet");
        Register<PetsAction>("pet attack", "attack");
        Register<RollAction>("roll");
        Register<SetWaitForAttackTimeAction>("wait for attack time");
        Register<SetFocusHealTargetsAction>("focus heal targets");
    }
};

#endif
