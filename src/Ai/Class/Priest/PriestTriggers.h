/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PRIESTTRIGGERS_H
#define PLAYERBOTS_PRIESTTRIGGERS_H

#include "CureTriggers.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include <set>

class PlayerbotAI;

class HolyFireTrigger : public DebuffTrigger
{
public:
    HolyFireTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "holy fire", 1, true) {}
};

class ShadowWordPainTrigger : public DebuffTrigger
{
public:
    ShadowWordPainTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "shadow word: pain", 1, true) {}
};

class ShadowWordPainOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    ShadowWordPainOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "shadow word: pain") {}
};

class VampiricTouchTrigger : public DebuffTrigger
{
public:
    VampiricTouchTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "vampiric touch", 1, true) {}
};

class VampiricTouchOnAttackerTrigger : public DebuffOnAttackerTrigger
{
public:
    VampiricTouchOnAttackerTrigger(PlayerbotAI* botAI) : DebuffOnAttackerTrigger(botAI, "vampiric touch on attacker") {}
};

class VampiricEmbraceTrigger : public BuffTrigger
{
public:
    VampiricEmbraceTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "vampiric embrace") {}
};

class DispelMagicTrigger : public NeedCureTrigger
{
public:
    DispelMagicTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "dispel magic", DISPEL_MAGIC) {}
};

class DispelMagicPartyMemberTrigger : public PartyMemberNeedCureTrigger
{
public:
    DispelMagicPartyMemberTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "dispel magic", DISPEL_MAGIC) {}
};

class CureDiseaseTrigger : public NeedCureTrigger
{
public:
    CureDiseaseTrigger(PlayerbotAI* botAI) : NeedCureTrigger(botAI, "cure disease", DISPEL_DISEASE) {}
};

class PartyMemberCureDiseaseTrigger : public PartyMemberNeedCureTrigger
{
public:
    PartyMemberCureDiseaseTrigger(PlayerbotAI* botAI)
        : PartyMemberNeedCureTrigger(botAI, "cure disease", DISPEL_DISEASE) {}
};

class InnerFireTrigger : public BuffTrigger
{
public:
    InnerFireTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "inner fire") {}

    bool IsActive() override;
};

class ShadowformTrigger : public BuffTrigger
{
public:
    ShadowformTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "shadowform") {}

    bool IsActive() override;
};

class PowerInfusionTrigger : public BoostTrigger
{
public:
    PowerInfusionTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "power infusion") {}
};

class InnerFocusTrigger : public BuffTrigger
{
public:
    InnerFocusTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "inner focus") {}
};

class ShackleUndeadTrigger : public HasCcTargetTrigger
{
public:
    ShackleUndeadTrigger(PlayerbotAI* botAI) : HasCcTargetTrigger(botAI, "shackle undead") {}
};

class SilenceTrigger : public InterruptSpellTrigger
{
public:
    SilenceTrigger(PlayerbotAI* botAI) : InterruptSpellTrigger(botAI, "silence") {}
};

class SilenceEnemyHealerTrigger : public InterruptEnemyHealerTrigger
{
public:
    SilenceEnemyHealerTrigger(PlayerbotAI* botAI) : InterruptEnemyHealerTrigger(botAI, "silence") {}
};

class DevouringPlagueTrigger : public DebuffTrigger
{
public:
    DevouringPlagueTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "devouring plague", 1, true) {}
};

class TouchOfWeaknessTrigger : public BuffTrigger
{
public:
    TouchOfWeaknessTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "touch of weakness") {}
};

class HexOfWeaknessTrigger : public DebuffTrigger
{
public:
    HexOfWeaknessTrigger(PlayerbotAI* botAI) : DebuffTrigger(botAI, "hex of weakness") {}
};

class ShadowguardTrigger : public BuffTrigger
{
public:
    ShadowguardTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "shadowguard") {}
};

class FeedbackTrigger : public DeflectSpellTrigger
{
public:
    FeedbackTrigger(PlayerbotAI* botAI) : DeflectSpellTrigger(botAI, "feedback") {}
};

class ChastiseTrigger : public SnareTargetTrigger
{
public:
    ChastiseTrigger(PlayerbotAI* botAI) : SnareTargetTrigger(botAI, "chastise") {}
};

class ShadowfiendTrigger : public BoostTrigger
{
public:
    ShadowfiendTrigger(PlayerbotAI* botAI) : BoostTrigger(botAI, "shadowfiend") {}

    bool IsActive() override;
};

class ShadowProtectionTrigger : public BuffTrigger
{
public:
    ShadowProtectionTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "shadow protection", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class ShadowProtectionOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    ShadowProtectionOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "shadow protection", 8 * IN_MILLISECONDS) {}
};

class PowerWordFortitudeOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    PowerWordFortitudeOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "power word: fortitude", 8 * IN_MILLISECONDS) {}
};

class PowerWordFortitudeTrigger : public BuffTrigger
{
public:
    PowerWordFortitudeTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "power word: fortitude", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class DivineSpiritOnPartyTrigger : public BuffOnPartyTrigger
{
public:
    DivineSpiritOnPartyTrigger(PlayerbotAI* botAI)
        : BuffOnPartyTrigger(botAI, "divine spirit", 8 * IN_MILLISECONDS) {}
};

class DivineSpiritTrigger : public BuffTrigger
{
public:
    DivineSpiritTrigger(PlayerbotAI* botAI)
        : BuffTrigger(botAI, "divine spirit", 8 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class FearWardOnMainTankTrigger : public BuffOnMainTankTrigger
{
public:
    FearWardOnMainTankTrigger(PlayerbotAI* botAI)
        : BuffOnMainTankTrigger(botAI, "fear ward", false, 2 * IN_MILLISECONDS) {}

    bool IsActive() override;
};

class BindingHealTrigger : public PartyMemberLowHealthTrigger
{
public:
    BindingHealTrigger(PlayerbotAI* botAI);

    bool IsActive() override;
};

class MindSearChannelCheckTrigger : public Trigger
{
public:
    MindSearChannelCheckTrigger(PlayerbotAI* botAI, uint32 minEnemies = 2)
        : Trigger(botAI, "mind sear channel check"), minEnemies(minEnemies) {}

    bool IsActive() override;

protected:
    uint32 minEnemies;
    static const std::set<uint32> MIND_SEAR_SPELL_IDS;
};

#endif
