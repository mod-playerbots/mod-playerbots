/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARRIORACTIONS_H
#define PLAYERBOTS_WARRIORACTIONS_H

#include "AiObject.h"
#include "GenericSpellActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "ReachTargetActions.h"

// stances
class CastBattleStanceAction : public CastBuffSpellAction
{
public:
    CastBattleStanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "battle stance") {}
};

class CastDefensiveStanceAction : public CastBuffSpellAction
{
public:
    CastDefensiveStanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "defensive stance") {}
};

class CastBerserkerStanceAction : public CastBuffSpellAction
{
public:
    CastBerserkerStanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "berserker stance") {}
};

// shouts
class CastBattleShoutAction : public CastBuffSpellAction
{
public:
    CastBattleShoutAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "battle shout") {}

    static bool CanApply(PlayerbotAI* botAI);
    bool isUseful() override;
};

class CastDemoralizingShoutAction : public CastMeleeDebuffSpellAction
{
public:
    CastDemoralizingShoutAction(PlayerbotAI* botAI) : CastMeleeDebuffSpellAction(botAI, "demoralizing shout") {}
};

class CastDemoralizingShoutWithoutLifeTimeCheckAction : public CastMeleeDebuffSpellAction
{
public:
    CastDemoralizingShoutWithoutLifeTimeCheckAction(PlayerbotAI* botAI)
        : CastMeleeDebuffSpellAction(botAI, "demoralizing shout", false, 0.0f)
    {
    }
};

class CastChallengingShoutAction : public CastMeleeSpellAction
{
public:
    CastChallengingShoutAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "challenging shout") {}
};

class CastIntimidatingShoutAction : public CastDebuffSpellAction
{
public:
    CastIntimidatingShoutAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "intimidating shout")
    {
        range = 8.0f;
    }
};

// shouts 2.4.3
class CastCommandingShoutAction : public CastBuffSpellAction
{
public:
    CastCommandingShoutAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "commanding shout") {}
};

// arms
class CastHeroicStrikeAction : public CastMeleeSpellAction
{
public:
    CastHeroicStrikeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "heroic strike") {}
};

class CastChargeAction : public CastReachTargetSpellAction
{
public:
    CastChargeAction(PlayerbotAI* botAI) : CastReachTargetSpellAction(botAI, "charge", 8.0f) {}
};

class CastRendAction : public CastDebuffSpellAction
{
public:
    CastRendAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "rend", true) {}
};

class CastRendOnAttackerAction : public CastDebuffSpellOnMeleeAttackerAction
{
public:
    CastRendOnAttackerAction(PlayerbotAI* botAI) : CastDebuffSpellOnMeleeAttackerAction(botAI, "rend") {}
};

class CastThunderClapAction : public CastMeleeSpellAction
{
public:
    CastThunderClapAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "thunder clap") {}
};

class CastThunderClapSnareAction : public CastSnareSpellAction
{
public:
    CastThunderClapSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "thunder clap") {}
};

class CastHamstringAction : public CastSnareSpellAction
{
public:
    CastHamstringAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "hamstring") {}
};

class CastOverpowerAction : public CastMeleeSpellAction
{
public:
    CastOverpowerAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "overpower") {}
};

class CastMockingBlowAction : public CastMeleeSpellAction
{
public:
    CastMockingBlowAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "mocking blow") {}
};

// arms 3.3.5
class CastHeroicThrowAction : public CastSpellAction
{
public:
    CastHeroicThrowAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "heroic throw") {}
};

class CastHeroicThrowSnareAction : public CastSnareSpellAction
{
public:
    CastHeroicThrowSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "heroic throw") {}
};

// arms talents
class CastMortalStrikeAction : public CastMeleeSpellAction
{
public:
    CastMortalStrikeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "mortal strike") {}
};

class CastSweepingStrikesAction : public CastBuffSpellAction
{
public:
    CastSweepingStrikesAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "sweeping strikes") {}
};

// arms talents 3.3.5
class CastBladestormAction : public CastMeleeSpellAction
{
public:
    CastBladestormAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "bladestorm") {}
};

// fury
class CastCleaveAction : public CastMeleeSpellAction
{
public:
    CastCleaveAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "cleave") {}
};

class CastExecuteAction : public CastMeleeSpellAction
{
public:
    CastExecuteAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "execute") {}
};

class CastInterceptAction : public CastReachTargetSpellAction
{
public:
    CastInterceptAction(PlayerbotAI* botAI) : CastReachTargetSpellAction(botAI, "intercept", 8.0f) {}
};

class CastInterceptOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastInterceptOnEnemyHealerAction(PlayerbotAI* botAI) : CastSpellOnEnemyHealerAction(botAI, "intercept") {}
};

class CastInterceptOnSnareTargetAction : public CastSnareSpellAction
{
public:
    CastInterceptOnSnareTargetAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "intercept") {}
};

class CastSlamAction : public CastMeleeSpellAction
{
public:
    CastSlamAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "slam") {}
};

class CastBerserkerRageAction : public CastSpellAction
{
public:
    CastBerserkerRageAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "berserker rage") {}

    std::string const GetTargetName() override { return "self target"; }
    bool isPossible() override;
    bool isUseful() override;
};

class CastWhirlwindAction : public CastMeleeSpellAction
{
public:
    CastWhirlwindAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "whirlwind") {}
};

class CastPummelAction : public CastMeleeSpellAction
{
public:
    CastPummelAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "pummel") {}
};

class CastPummelOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastPummelOnEnemyHealerAction(PlayerbotAI* botAI) : CastSpellOnEnemyHealerAction(botAI, "pummel") {}
};

// fury 2.4.3
class CastVictoryRushAction : public CastMeleeSpellAction
{
public:
    CastVictoryRushAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "victory rush") {}
};

// fury 3.3.5
class CastEnragedRegenerationAction : public CastBuffSpellAction
{
public:
    CastEnragedRegenerationAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "enraged regeneration") {}
};

// fury talents
class CastDeathWishAction : public CastBuffSpellAction
{
public:
    CastDeathWishAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "death wish") {}
    bool isUseful() override;
};

class CastRecklessnessAction : public CastBuffSpellAction
{
public:
    CastRecklessnessAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "recklessness") {}
};

class CastBloodthirstAction : public CastMeleeSpellAction
{
public:
    CastBloodthirstAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "bloodthirst") {}
};

class CastPiercingHowlAction : public CastDebuffSpellAction
{
public:
    CastPiercingHowlAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "piercing howl") { range = 8.0f; }
};

// fury talents 2.4.3
class CastRampageAction : public CastBuffSpellAction
{
public:
    CastRampageAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "rampage") {}
};

// protection
class CastTauntAction : public CastMeleeSpellAction
{
public:
    CastTauntAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "taunt") {}

    bool isUseful() override { return GetTarget() && GetTarget()->GetTarget() != bot->GetGUID(); }
};

class CastTauntOnSnareTargetAction : public CastSnareSpellAction
{
public:
    CastTauntOnSnareTargetAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "taunt") {}
};

class CastBloodrageAction : public CastBuffSpellAction
{
public:
    CastBloodrageAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "bloodrage") {}
};

class CastShieldBashAction : public CastMeleeSpellAction
{
public:
    CastShieldBashAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "shield bash") {}
};

class CastShieldBashOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastShieldBashOnEnemyHealerAction(PlayerbotAI* botAI) : CastSpellOnEnemyHealerAction(botAI, "shield bash") {}
};

class CastRevengeAction : public CastMeleeSpellAction
{
public:
    CastRevengeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "revenge") {}
};

class CastShieldBlockAction : public CastBuffSpellAction
{
public:
    CastShieldBlockAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "shield block") {}
};

class CastDisarmAction : public CastDebuffSpellAction
{
public:
    CastDisarmAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "disarm") {}

    bool isUseful() override
    {
        return GetTarget() && GetTarget()->IsPlayer() ? !PlayerbotAI::IsRanged((Player*)GetTarget())
                                                      : CastDebuffSpellAction::isUseful();
    }
};

class CastShieldWallAction : public CastBuffSpellAction
{
public:
    CastShieldWallAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "shield wall") {}
};

// protection 2.4.3
class CastSpellReflectionAction : public CastBuffSpellAction
{
public:
    CastSpellReflectionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "spell reflection") {}
};

// protection talents
class CastLastStandAction : public CastBuffSpellAction
{
public:
    CastLastStandAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "last stand") {}
};

class CastShieldSlamAction : public CastMeleeSpellAction
{
public:
    CastShieldSlamAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "shield slam") {}
};

class CastConcussionBlowAction : public CastMeleeSpellAction
{
public:
    CastConcussionBlowAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "concussion blow") {}
};

// protection talents 2.4.3
class CastDevastateAction : public CastMeleeSpellAction
{
public:
    CastDevastateAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "devastate") {}
};

// protection talents 3.3.5
class CastShockwaveAction : public CastDebuffSpellAction
{
public:
    CastShockwaveAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "shockwave") { range = 8.0f; }
};

class CastShockwaveSnareAction : public CastSnareSpellAction
{
public:
    CastShockwaveSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "shockwave") {}
};

class CastSunderArmorAction : public CastDebuffSpellAction
{
public:
    CastSunderArmorAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "sunder armor")
    {
        range = ATTACK_DISTANCE;
    }

    bool isUseful() override;
};

class CastVigilanceAction : public CastBuffSpellAction
{
public:
    CastVigilanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "vigilance") {}

    Unit* GetTarget() override;
};

class CastRetaliationAction : public CastBuffSpellAction
{
public:
    CastRetaliationAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "retaliation") {}

    bool isUseful() override;
};

class CastShatteringThrowAction : public CastSpellAction
{
public:
    CastShatteringThrowAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shattering throw") {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool isPossible() override;
    Unit* GetTarget() override;
};

#endif
