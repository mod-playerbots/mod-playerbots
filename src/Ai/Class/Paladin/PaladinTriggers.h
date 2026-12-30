/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINTRIGGERS_H
#define PLAYERBOTS_PALADINTRIGGERS_H

#include "CureTriggers.h"
#include "GenericTriggers.h"
#include "SharedDefines.h"
#include "Unit.h"

class PlayerbotAI;

class HolyShieldTrigger : public BuffTrigger
{
public:
    HolyShieldTrigger(PlayerbotAI* botAI);
};

class RighteousFuryTrigger : public BuffTrigger
{
public:
    RighteousFuryTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "righteous fury") {}
};

class RetributionAuraTrigger : public BuffTrigger
{
public:
    RetributionAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "retribution aura") {}
};

class SanctityAuraTrigger : public BuffTrigger
{
public:
    SanctityAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "sanctity aura") {}
};

class CrusaderAuraTrigger : public BuffTrigger
{
public:
    CrusaderAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "crusader aura") {}

    bool IsActive() override;
};

class SealTrigger : public BuffTrigger
{
public:
    SealTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "seal") {}

    bool IsActive() override;
};

// judgements
class JudgementTrigger : public DebuffTrigger
{
public:
    JudgementTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "judgement") {}
};

class JudgementOfLightTrigger : public DebuffTrigger
{
public:
    JudgementOfLightTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "judgement of light") {}
};

class JudgementOfWisdomTrigger : public DebuffTrigger
{
public:
    JudgementOfWisdomTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "judgement of wisdom") {}
};

class ConsecrationTrigger : public DebuffTrigger
{
public:
    ConsecrationTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "consecration") {}
};

// repentance triggers
class RepentanceOnHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    RepentanceOnHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "repentance on enemy healer") {}
};

class RepentanceSnareTrigger : public SnareTargetTrigger
{
public:
    RepentanceSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "repentance on snare target") {}
};

class RepentanceInterruptTrigger : public InterruptSpellTrigger
{
public:
    RepentanceInterruptTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "repentance") {}
};

class HammerOfJusticeInterruptSpellTrigger : public InterruptSpellTrigger
{
public:
    HammerOfJusticeInterruptSpellTrigger(PlayerbotAI* botAI)
        : InterruptSpellTrigger(botAI, "hammer of justice") {}
};

class HammerOfJusticeSnareTrigger : public SnareTargetTrigger
{
public:
    HammerOfJusticeSnareTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "hammer of justice") {}
};

class ArtOfWarTrigger : public HasAuraTrigger
{
public:
    ArtOfWarTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "the art of war") {}
};

class ShadowResistanceAuraTrigger : public BuffTrigger
{
public:
    ShadowResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "shadow resistance aura") {}
};

class FrostResistanceAuraTrigger : public BuffTrigger
{
public:
    FrostResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "frost resistance aura") {}
};

class FireResistanceAuraTrigger : public BuffTrigger
{
public:
    FireResistanceAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "fire resistance aura") {}
};

class DevotionAuraTrigger : public BuffTrigger
{
public:
    DevotionAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "devotion aura") {}
};

class ConcentrationAuraTrigger : public BuffTrigger
{
public:
    ConcentrationAuraTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "concentration aura") {}
};

class CleanseCureDiseaseTrigger : public NeedCureTrigger
{
public:
    CleanseCureDiseaseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_DISEASE) {}
};

class CleanseCurePartyMemberDiseaseTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberDiseaseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_DISEASE) {}
};

class CleanseCurePoisonTrigger : public NeedCureTrigger
{
public:
    CleanseCurePoisonTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_POISON) {}
};

class CleanseCurePartyMemberPoisonTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberPoisonTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_POISON) {}
};

class CleanseCureMagicTrigger : public NeedCureTrigger
{
public:
    CleanseCureMagicTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cleanse", DISPEL_MAGIC) {}
};

class CleanseCurePartyMemberMagicTrigger : public PartyMemberNeedCureTrigger
{
public:
    CleanseCurePartyMemberMagicTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cleanse", DISPEL_MAGIC) {}
};

class HammerOfJusticeEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    HammerOfJusticeEnemyHealerTrigger(PlayerbotAI* botAI)
        : InterruptEnemyHealerTrigger(botAI, "hammer of justice") {}
};

class DivineFavorTrigger : public BuffTrigger
{
public:
    DivineFavorTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "divine favor") {}
};

class DivineShieldLowHealthTrigger : public Trigger
{
public:
    DivineShieldLowHealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "divine shield low health") {}

    bool IsActive() override;
};

class NotSensingUndeadTrigger : public BuffTrigger
{
public:
    NotSensingUndeadTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "not sensing undead") {}

    bool IsActive() override;
};

class TurnUndeadTrigger : public HasCcTargetTrigger
{
public:
    TurnUndeadTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "turn undead") {}
};

class AvengerShieldTrigger : public DebuffTrigger
{
public:
    AvengerShieldTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "avenger's shield") {}
};

class BeaconOfLightOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    BeaconOfLightOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "beacon of light", true) {}
};

class SacredShieldOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    SacredShieldOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "sacred shield", false) {}
};

class HandOfFreedomOnPartyTrigger : public Trigger
{
public:
    HandOfFreedomOnPartyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "hand of freedom on party", 1) {}

    Unit* GetTarget() override;
    std::string const GetTargetName() override { return "party member snared target"; }
    bool IsActive() override;
};

class AvengingWrathTrigger : public BoostTrigger
{
public:
    AvengingWrathTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "avenging wrath") {}
};

class BlessingNeededTrigger : public Trigger
{
public:
    BlessingNeededTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "blessing needed", 4) {}

    bool IsBuffTrigger() override { return true; }
    bool IsActive() override { return true; }
};

#endif
