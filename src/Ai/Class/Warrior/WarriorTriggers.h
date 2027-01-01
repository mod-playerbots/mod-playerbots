/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WARRIORTRIGGERS_H
#define PLAYERBOTS_WARRIORTRIGGERS_H

#include "GenericTriggers.h"
#include "PlayerbotAI.h"

class BattleShoutTrigger : public BuffTrigger
{
public:
    BattleShoutTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "battle shout") {}
    bool IsActive() override;
};

class BattleStanceTrigger : public BuffTrigger
{
public:
    BattleStanceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "battle stance") {}
};

class DefensiveStanceTrigger : public BuffTrigger
{
public:
    DefensiveStanceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "defensive stance") {}
};

class BerserkerStanceTrigger : public BuffTrigger
{
public:
    BerserkerStanceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "berserker stance") {}
};

class ShieldBlockTrigger : public BuffTrigger
{
public:
    ShieldBlockTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "shield block") {}
};

class CommandingShoutTrigger : public BuffTrigger
{
public:
    CommandingShoutTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "commanding shout") {}
};

class DisarmDebuffTrigger : public DebuffTrigger
{
public:
    DisarmDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "disarm") {}
};

class SunderArmorDebuffTrigger : public DebuffTrigger
{
public:
    SunderArmorDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "sunder armor") {}
};

class MortalStrikeDebuffTrigger : public DebuffTrigger
{
public:
    MortalStrikeDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "mortal strike") {}
};

class RendDebuffOnAttackerTrigger : public DebuffOnMeleeAttackerTrigger
{
public:
    RendDebuffOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnMeleeAttackerTrigger(botAI, "rend") {}
};

class RevengeAvailableTrigger : public SpellCanBeCastTrigger
{
public:
    RevengeAvailableTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "revenge") {}
};

class OverpowerAvailableTrigger : public SpellCanBeCastTrigger
{
public:
    OverpowerAvailableTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "overpower") {}
};

class RampageAvailableTrigger : public BuffTrigger
{
public:
    RampageAvailableTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "rampage") {}
};

class BloodrageBuffTrigger : public BuffTrigger
{
public:
    BloodrageBuffTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "bloodrage") {}

    bool IsActive() override;
};

class VictoryRushTrigger : public SpellCanBeCastTrigger
{
public:
    VictoryRushTrigger(PlayerbotAI* botAI) : SpellCanBeCastTrigger(botAI, "victory rush") {}
};

class SwordAndBoardTrigger : public HasAuraTrigger
{
public:
    SwordAndBoardTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "sword and board") {}
};

class ConcussionBlowTrigger : public SnareTargetTrigger
{
public:
    ConcussionBlowTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "concussion blow") {}
};

class HamstringTrigger : public SnareTargetTrigger
{
public:
    HamstringTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "hamstring") {}
};

class MockingBlowTrigger : public SnareTargetTrigger
{
public:
    MockingBlowTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "mocking blow") {}
};

class ThunderClapSnareTrigger : public SnareTargetTrigger
{
public:
    ThunderClapSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "thunder clap") {}
};

class ThunderClapTrigger : public DebuffTrigger
{
public:
    ThunderClapTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "thunder clap") {}
};

class TauntSnareTrigger : public SnareTargetTrigger
{
public:
    TauntSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "taunt") {}
};

class InterceptSnareTrigger : public SnareTargetTrigger
{
public:
    InterceptSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "intercept") {}
};

class InterceptCanCastTrigger : public SpellNoCooldownTrigger
{
public:
    InterceptCanCastTrigger(PlayerbotAI* botAI) : SpellNoCooldownTrigger(botAI, "intercept") {}
};

class ShockwaveSnareTrigger : public SnareTargetTrigger
{
public:
    ShockwaveSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "shockwave") {}
};

class ShockwaveTrigger : public DebuffTrigger
{
public:
    ShockwaveTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "shockwave") {}
};

class DeathWishTrigger : public BoostTrigger
{
public:
    DeathWishTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "death wish") {}
};

class RecklessnessTrigger : public BoostTrigger
{
public:
    RecklessnessTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "recklessness") {}
};

class BloodthirstBuffTrigger : public BuffTrigger
{
public:
    BloodthirstBuffTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "bloodthirst") {}
};

class WhirlwindTrigger : public BuffTrigger
{
public:
    WhirlwindTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "whirlwind") {}
};

class BerserkerRageBuffTrigger : public BuffTrigger
{
public:
    BerserkerRageBuffTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "berserker rage") {}
};

class ShieldBashInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    ShieldBashInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI)
        : InterruptEnemyHealerTrigger(botAI, "shield bash") {}
};

class ShieldBashInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    ShieldBashInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "shield bash") {}
};

class PummelInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    PummelInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "pummel") {}
};

class PummelInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    PummelInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "pummel") {}
};

class InterceptInterruptEnemyHealerSpellTrigger : public InterruptEnemyHealerTrigger
{
public:
    InterceptInterruptEnemyHealerSpellTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "intercept") {}
};

class InterceptInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    InterceptInterruptSpellTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "intercept") {}
};

class SpellReflectionTrigger : public DeflectSpellTrigger
{
public:
    SpellReflectionTrigger(PlayerbotAI* botAI) : DeflectSpellTrigger(botAI, "spell reflection") {}
};

class SuddenDeathTrigger : public HasAuraTrigger
{
public:
    SuddenDeathTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "sudden death") {}
};

class SlamInstantTrigger : public HasAuraTrigger
{
public:
    SlamInstantTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "slam!") {}
};

class TasteForBloodTrigger : public HasAuraTrigger
{
public:
    TasteForBloodTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "taste for blood") {}
};

class RendDebuffTrigger : public DebuffTrigger
{
public:
    RendDebuffTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "rend", 1, true) {}
};

class VigilanceTrigger : public BuffTrigger
{
public:
    VigilanceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "vigilance", 5 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ShatteringThrowTrigger : public Trigger
{
public:
    ShatteringThrowTrigger(PlayerbotAI* botAI) : Trigger(botAI, "shattering throw trigger") {}

    bool IsActive() override;
};

// class SlamTrigger : public HasAuraTrigger
// {
// public:
//     SlamTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "slam!") {}
// };

#endif
