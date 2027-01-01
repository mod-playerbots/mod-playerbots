/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PRIESTACTIONS_H
#define PLAYERBOTS_PRIESTACTIONS_H

#include "GenericSpellActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"

class PlayerbotAI;

// disc
class CastPowerWordFortitudeAction : public GroupBuffSpellAction
{
public:
    CastPowerWordFortitudeAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "power word: fortitude") {}
};

class CastPowerWordFortitudeOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastPowerWordFortitudeOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "power word: fortitude") {}
};

class CastPowerWordShieldAction : public CastBuffSpellAction
{
public:
    CastPowerWordShieldAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "power word: shield") {}
};

class CastInnerFireAction : public CastBuffSpellAction
{
public:
    CastInnerFireAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "inner fire") {}
};

class CastDispelMagicAction : public CastCureSpellAction
{
public:
    CastDispelMagicAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "dispel magic") {}
};

class CastDispelMagicOnPartyAction : public CurePartyMemberAction
{
public:
    CastDispelMagicOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "dispel magic", DISPEL_MAGIC) {}
};

class CastDispelMagicOnTargetAction : public CastSpellAction
{
public:
    CastDispelMagicOnTargetAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "dispel magic") {}
};

class CastShackleUndeadAction : public CastCrowdControlSpellAction
{
public:
    CastShackleUndeadAction(PlayerbotAI* botAI) : CastCrowdControlSpellAction(botAI, "shackle undead") {}
};

class CastManaBurnAction : public CastSpellAction
{
public:
    CastManaBurnAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mana burn") {}

    bool isUseful() override
    {
        return AI_VALUE2(uint8, "mana", "self target") < 50 && AI_VALUE2(uint8, "mana", "current target") >= 20;
    }
};

class CastLevitateAction : public CastBuffSpellAction
{
public:
    CastLevitateAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "levitate") {}
};

class CastDivineSpiritAction : public GroupBuffSpellAction
{
public:
    CastDivineSpiritAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "divine spirit") {}
};

class CastDivineSpiritOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastDivineSpiritOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "divine spirit") {}
};

// disc 2.4.3
class CastMassDispelAction : public CastSpellAction
{
public:
    CastMassDispelAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mass dispel") {}
};

// disc talents
class CastPowerInfusionAction : public CastBuffSpellAction
{
public:
    CastPowerInfusionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "power infusion") {}
};

class CastPowerInfusionOnPartyAction : public BuffOnPartyAction
{
public:
    CastPowerInfusionOnPartyAction(PlayerbotAI* botAI) : BuffOnPartyAction(botAI, "power infusion") {}
};

class CastInnerFocusAction : public CastBuffSpellAction
{
public:
    CastInnerFocusAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "inner focus") {}
};

// disc 2.4.3 talents
class CastPainSuppressionAction : public CastBuffSpellAction
{
public:
    CastPainSuppressionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "pain suppression") {}
};

class CastPainSuppressionOnPartyAction : public CastProtectSpellAction, public PartyMemberActionNameSupport
{
public:
    CastPainSuppressionOnPartyAction(PlayerbotAI* botAI)
        : CastProtectSpellAction(botAI, "pain suppression"), PartyMemberActionNameSupport("pain suppression") {}

    std::string const getName() override { return PartyMemberActionNameSupport::getName(); }
};

// holy
class CastLesserHealAction : public CastHealingSpellAction
{
public:
    CastLesserHealAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "lesser heal") {}
};

class CastHealAction : public CastHealingSpellAction
{
public:
    CastHealAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "heal") {}
};

class CastGreaterHealAction : public CastHealingSpellAction
{
public:
    CastGreaterHealAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "greater heal") {}
};

class CastFlashHealAction : public CastHealingSpellAction
{
public:
    CastFlashHealAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "flash heal") {}
};

class CastRenewAction : public CastHealingSpellAction
{
public:
    CastRenewAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "renew") {}
};

class CastLesserHealOnPartyAction : public HealPartyMemberAction
{
public:
    CastLesserHealOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "lesser heal", 50.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastHealOnPartyAction : public HealPartyMemberAction
{
public:
    CastHealOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "heal", 50.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastGreaterHealOnPartyAction : public HealPartyMemberAction
{
public:
    CastGreaterHealOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "greater heal", 50.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastFlashHealOnPartyAction : public HealPartyMemberAction
{
public:
    CastFlashHealOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "flash heal", 15.0f, HealingManaEfficiency::LOW) {}
};

class CastRenewOnPartyAction : public HealPartyMemberAction
{
public:
    CastRenewOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "renew", 15.0f, HealingManaEfficiency::VERY_HIGH) {}
};

class CastPrayerOfMendingAction : public HealPartyMemberAction
{
public:
    CastPrayerOfMendingAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "prayer of mending", 10.0f, HealingManaEfficiency::HIGH, false)
    {
    }
};

class CastBindingHealAction : public HealPartyMemberAction
{
public:
    CastBindingHealAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "binding heal", 15.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastPrayerOfHealingAction : public HealPartyMemberAction
{
public:
    CastPrayerOfHealingAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "prayer of healing", 15.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastCircleOfHealingAction : public HealPartyMemberAction
{
public:
    CastCircleOfHealingAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "circle of healing", 15.0f, HealingManaEfficiency::HIGH)
    {
    }
};

class CastLightwellAction : public CastAoeHealSpellAction
{
public:
    CastLightwellAction(PlayerbotAI* botAI) : CastAoeHealSpellAction(botAI, "lightwell") {}
};

class CastSmiteAction : public CastSpellAction
{
public:
    CastSmiteAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "smite") {}
};

class CastHolyNovaAction : public CastSpellAction
{
public:
    CastHolyNovaAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "holy nova") {}
};

class CastResurrectionAction : public ResurrectPartyMemberAction
{
public:
    CastResurrectionAction(PlayerbotAI* botAI) : ResurrectPartyMemberAction(botAI, "resurrection") {}
};

class CastCureDiseaseAction : public CastCureSpellAction
{
public:
    CastCureDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cure disease") {}
};

class CastCureDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastCureDiseaseOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cure disease", DISPEL_DISEASE) {}
};

class CastAbolishDiseaseAction : public CastCureSpellAction
{
public:
    CastAbolishDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "abolish disease") {}
};

class CastAbolishDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastAbolishDiseaseOnPartyAction(PlayerbotAI* botAI)
        : CurePartyMemberAction(botAI, "abolish disease", DISPEL_DISEASE) {}
};

class CastHolyFireAction : public CastDebuffSpellAction
{
public:
    CastHolyFireAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "holy fire", true, 0.0f) {}
};

// shadow 2.4.3
class CastShadowWordDeathAction : public CastSpellAction
{
public:
    CastShadowWordDeathAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shadow word: death") {}
};

// shadow
class CastShadowWordPainAction : public CastDebuffSpellAction
{
public:
    CastShadowWordPainAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "shadow word: pain", true) {}
};

class CastShadowWordPainOnAttackerAction : public CastDebuffSpellOnAttackerAction
{
public:
    CastShadowWordPainOnAttackerAction(PlayerbotAI* botAI)
        : CastDebuffSpellOnAttackerAction(botAI, "shadow word: pain") {}
};

class CastMindBlastAction : public CastSpellAction
{
public:
    CastMindBlastAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mind blast") {}
};

class CastPsychicScreamAction : public CastSpellAction
{
public:
    CastPsychicScreamAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "psychic scream") {}
};

class CastMindSootheAction : public CastDebuffSpellAction
{
public:
    CastMindSootheAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "mind soothe") {}
};

class CastFadeAction : public CastBuffSpellAction
{
public:
    CastFadeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "fade") {}
    bool isUseful() override;
};
class CastShadowProtectionAction : public GroupBuffSpellAction
{
public:
    CastShadowProtectionAction(PlayerbotAI* botAI)
        : GroupBuffSpellAction(botAI, "shadow protection") {}
};

class CastShadowProtectionOnPartyAction : public GroupBuffOnPartyAction
{
public:
    CastShadowProtectionOnPartyAction(PlayerbotAI* botAI)
        : GroupBuffOnPartyAction(botAI, "shadow protection") {}
};

// shadow talents
class CastMindFlayAction : public CastSpellAction
{
public:
    CastMindFlayAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mind flay") {}
};

class CastVampiricEmbraceAction : public CastBuffSpellAction
{
public:
    CastVampiricEmbraceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "vampiric embrace") {}
};

class CastShadowformAction : public CastBuffSpellAction
{
public:
    CastShadowformAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "shadowform") {}
};

class CastSilenceAction : public CastSpellAction
{
public:
    CastSilenceAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "silence") {}
};

class CastSilenceOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastSilenceOnEnemyHealerAction(PlayerbotAI* botAI) : CastSpellOnEnemyHealerAction(botAI, "silence") {}
};

// shadow talents 2.4.3
class CastVampiricTouchAction : public CastDebuffSpellAction
{
public:
    CastVampiricTouchAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "vampiric touch", true) {}
};

class CastVampiricTouchOnAttackerAction : public CastDebuffSpellOnAttackerAction
{
public:
    CastVampiricTouchOnAttackerAction(PlayerbotAI* botAI) : CastDebuffSpellOnAttackerAction(botAI, "vampiric touch") {}
};

// racials
class CastDevouringPlagueAction : public CastDebuffSpellAction
{
public:
    CastDevouringPlagueAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "devouring plague", true) {}
};

class CastTouchOfWeaknessAction : public CastBuffSpellAction
{
public:
    CastTouchOfWeaknessAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "touch of weakness") {}
};

class CastHexOfWeaknessAction : public CastDebuffSpellAction
{
public:
    CastHexOfWeaknessAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "hex of weakness") {}
};

class CastShadowguardAction : public CastBuffSpellAction
{
public:
    CastShadowguardAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "shadowguard") {}
};

class CastDesperatePrayerAction : public CastHealingSpellAction
{
public:
    CastDesperatePrayerAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "desperate prayer") {}
};

class CastStarshardsAction : public CastSpellAction
{
public:
    CastStarshardsAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "starshards") {}

    bool isUseful() override
    {
        return (AI_VALUE2(uint8, "mana", "self target") > 50 && AI_VALUE(Unit*, "current target") &&
                AI_VALUE2(float, "distance", "current target") > 15.0f);
    }
};

class CastElunesGraceAction : public CastBuffSpellAction
{
public:
    CastElunesGraceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "elune's grace") {}
};

class CastFeedbackAction : public CastBuffSpellAction
{
public:
    CastFeedbackAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "feedback") {}
};

class CastSymbolOfHopeAction : public CastBuffSpellAction
{
public:
    CastSymbolOfHopeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "symbol of hope") {}
};

class CastConsumeMagicAction : public CastSpellAction
{
public:
    CastConsumeMagicAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "consume magic") {}
};

class CastChastiseAction : public CastSnareSpellAction
{
public:
    CastChastiseAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "chastise") {}
};

class CastRemoveShadowformAction : public Action
{
public:
    CastRemoveShadowformAction(PlayerbotAI* botAI) : Action(botAI, "remove shadowform") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class CastDispersionAction : public CastSpellAction
{
public:
    CastDispersionAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "dispersion") {}

    virtual std::string const GetTargetName() { return "self target"; }
};

class CastPenanceOnPartyAction : public HealPartyMemberAction
{
public:
    CastPenanceOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "penance", 25.0f, HealingManaEfficiency::HIGH)
    {
    }
};

class CastHymnOfHopeAction : public CastSpellAction
{
public:
    CastHymnOfHopeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hymn of hope") {}

    virtual std::string const GetTargetName() { return "self target"; }
};

class CastDivineHymnAction : public CastSpellAction
{
public:
    CastDivineHymnAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "divine hymn") {}

    virtual std::string const GetTargetName() { return "self target"; }
};

class CastShadowfiendAction : public CastSpellAction
{
public:
    CastShadowfiendAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "shadowfiend") {}

    virtual std::string const GetTargetName() { return "current target"; }
};

class CastPowerWordShieldOnPartyAction : public HealPartyMemberAction
{
public:
    CastPowerWordShieldOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(
            botAI, "power word: shield", 15.0f, HealingManaEfficiency::VERY_HIGH)
    {
    }

    std::string const GetTargetName() override { return "party member to shield"; }
};

class CastPowerWordShieldOnNotFullAction : public HealPartyMemberAction
{
public:
    CastPowerWordShieldOnNotFullAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "power word: shield", 5.0f, HealingManaEfficiency::HIGH)
    {
    }

    bool isUseful() override;
    Unit* GetTarget() override;
};

class CastFearWardOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastFearWardOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "fear ward") {}
};

class CastMindSearAction : public CastSpellAction
{
public:
    CastMindSearAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "mind sear") {}

    ActionThreatType getThreatType() override { return ActionThreatType::Aoe; }
};

class CastGuardianSpiritOnPartyAction : public HealPartyMemberAction
{
public:
    CastGuardianSpiritOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "guardian spirit", 40.0f, HealingManaEfficiency::MEDIUM)
    {
    }
};

#endif
