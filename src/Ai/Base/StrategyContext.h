/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_STRATEGYCONTEXT_H
#define PLAYERBOTS_STRATEGYCONTEXT_H

#include "AggressiveStrategy.h"
#include "AttackEnemyPlayersStrategy.h"
#include "BattlegroundStrategy.h"
#include "CastTimeStrategy.h"
#include "ChatCommandHandlerStrategy.h"
#include "CombatStrategy.h"
#include "ConserveManaStrategy.h"
#include "CustomStrategy.h"
#include "DeadStrategy.h"
#include "DebugStrategy.h"
#include "DpsAssistStrategy.h"
#include "DuelStrategy.h"
#include "EmoteStrategy.h"
#include "FocusTargetStrategy.h"
#include "FollowMasterStrategy.h"
#include "ForceRebuff.h"
#include "GrindingStrategy.h"
#include "GroupStrategy.h"
#include "GuardStrategy.h"
#include "GuildStrategy.h"
#include "KiteStrategy.h"
#include "LfgStrategy.h"
#include "LootNonCombatStrategy.h"
#include "MaintenanceStrategy.h"
#include "MarkRtiStrategy.h"
#include "MeleeCombatStrategy.h"
#include "MoveFromGroupStrategy.h"
#include "NamedObjectContext.h"
#include "NewRpgStrategy.h"
#include "NonCombatStrategy.h"
#include "OffensivePotionsStrategy.h"
#include "PassiveStrategy.h"
#include "PullStrategy.h"
#include "QuestStrategies.h"
#include "RTSCStrategy.h"
#include "RangedCombatStrategy.h"
#include "ReactionStrategy.h"
#include "ReturnStrategy.h"
#include "RitualOfSoulsStrategy.h"
#include "RpgStrategy.h"
#include "RunawayStrategy.h"
#include "StayStrategy.h"
#include "TankAssistStrategy.h"
#include "TellTargetStrategy.h"
#include "ThreatStrategy.h"
#include "TravelStrategy.h"
#include "UseFoodStrategy.h"
#include "UsePotionsStrategy.h"
#include "WaitForAttackStrategy.h"
#include "WorldPacketHandlerStrategy.h"

class StrategyContext : public NamedObjectContext<Strategy>
{
public:
    StrategyContext()
    {
        Register<LootNonCombatStrategy>("loot");
        Register<GatherStrategy>("gather");
        Register<EmoteStrategy>("emote");
        Register<PassiveStrategy>("passive");
        Register<AggressiveStrategy>("aggressive");
        Register<HealerAutoSaveManaStrategy>("save mana");
        Register<UseFoodStrategy>("food");
        Register<ChatCommandHandlerStrategy>("chat");
        Register<WorldPacketHandlerStrategy>("default");
        Register<ReadyCheckStrategy>("ready check");
        Register<ForceRebuffStrategy>("force rebuff");
        Register<DeadStrategy>("dead");
        Register<DuelStrategy>("duel");
        Register<StartDuelStrategy>("start duel");
        Register<KiteStrategy>("kite");
        Register<ReactionStrategy>("react");
        Register<CastTimeStrategy>("cast time");
        Register<ThreatStrategy>("threat");
        Register<FocusStrategy>("focus");
        Register<TellTargetStrategy>("tell target");
        Register<AttackEnemyPlayersStrategy>("pvp");
        Register<ReturnStrategy>("return");
        Register<LfgStrategy>("lfg");
        Register<CustomStrategy>("custom");
        Register<RevealStrategy>("reveal");
        Register<CollisionStrategy>("collision");
        Register<RpgStrategy>("rpg");
        Register<NewRpgStrategy>("new rpg");
        Register<TravelStrategy>("travel");
        Register<ExploreStrategy>("explore");
        Register<SitStrategy>("sit");
        Register<MarkRtiStrategy>("mark rti");
        Register<PossibleAddsStrategy>("adds");
        Register<PullBackStrategy>("pull back");
        Register<MeleeCombatStrategy>("close");
        Register<RangedCombatStrategy>("ranged");
        Register<SetBehindCombatStrategy>("behind");
        Register<BGStrategy>("bg");
        Register<BattlegroundStrategy>("battleground");
        Register<WarsongStrategy>("warsong");
        Register<AlteracStrategy>("alterac");
        Register<ArathiStrategy>("arathi");
        Register<EyeStrategy>("eye");
        Register<IsleStrategy>("isle");
        Register<ArenaStrategy>("arena");
        Register<MountStrategy>("mount");
        Register<RTSCStrategy>("rtsc");
        Register<AttackTaggedStrategy>("attack tagged");
        Register<DebugStrategy>("debug");
        Register<DebugMoveStrategy>("debug move");
        Register<DebugRpgStrategy>("debug rpg");
        Register<DebugSpellStrategy>("debug spell");
        Register<DebugQuestStrategy>("debug quest");
        Register<MaintenanceStrategy>("maintenance");
        Register<GroupStrategy>("group");
        Register<GuildStrategy>("guild");
        Register<GrindingStrategy>("grind");
        Register<AvoidAoeStrategy>("avoid aoe");
        Register<TankFaceStrategy>("tank face");
        Register<MoveRandomStrategy>("move random");
        Register<CombatFormationStrategy>("formation");
        Register<MoveFromGroupStrategy>("move from group");
        Register<WorldBuffStrategy>("worldbuff");
        Register<RitualOfSoulsStrategy>("ritualofsouls");
        Register<UseBobberStrategy>("use bobber");
        Register<MasterFishingStrategy>("master fishing");
        Register<WaitForAttackStrategy>("wait for attack");
        Register<FocusHealTargetsStrategy>("focus heal targets");
    }
};

class MovementStrategyContext : public NamedObjectContext<Strategy>
{
public:
    MovementStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        Register<FollowMasterStrategy>("follow");
        Register<StayStrategy>("stay");
        Register<RunawayStrategy>("runaway");
        Register<GuardStrategy>("guard");
    }
};

class AssistStrategyContext : public NamedObjectContext<Strategy>
{
public:
    AssistStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        Register<DpsAssistStrategy>("dps assist");
        Register<DpsAoeStrategy>("dps aoe");
        Register<TankAssistStrategy>("tank assist");
    }
};

class PotionStrategyContext : public NamedObjectContext<Strategy>
{
public:
    PotionStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        Register<UsePotionsStrategy>("potions");
        Register<OffensivePotionsStrategy>("offensive potions");
    }
};

class QuestStrategyContext : public NamedObjectContext<Strategy>
{
public:
    QuestStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        Register<DefaultQuestStrategy>("quest");
        Register<AcceptAllQuestsStrategy>("accept all quests");
    }
};

#endif
