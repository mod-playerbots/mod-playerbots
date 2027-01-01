/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINACTIONS_H
#define PLAYERBOTS_PALADINACTIONS_H

#include "AiObject.h"
#include "GenericSpellActions.h"

// seals
class CastSealOfRighteousnessAction : public CastBuffSpellAction
{
public:
    CastSealOfRighteousnessAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of righteousness") {}
};

class CastSealOfJusticeAction : public CastBuffSpellAction
{
public:
    CastSealOfJusticeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of justice") {}
};

class CastSealOfLightAction : public CastBuffSpellAction
{
public:
    CastSealOfLightAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of light") {}
};

class CastSealOfWisdomAction : public CastBuffSpellAction
{
public:
    CastSealOfWisdomAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of wisdom") {}
};

class CastSealOfCommandAction : public CastBuffSpellAction
{
public:
    CastSealOfCommandAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of command") {}
};

class CastSealOfVengeanceAction : public CastBuffSpellAction
{
public:
    CastSealOfVengeanceAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of vengeance") {}
};

class CastSealOfCorruptionAction : public CastBuffSpellAction
{
public:
    CastSealOfCorruptionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "seal of corruption") {}
};

// judgements
class CastJudgementAction : public CastSpellAction
{
public:
    CastJudgementAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "judgement") {}
};

class CastJudgementOfLightAction : public CastSpellAction
{
public:
    CastJudgementOfLightAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "judgement of light") {}
};

class CastJudgementOfWisdomAction : public CastSpellAction
{
public:
    CastJudgementOfWisdomAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "judgement of wisdom") {}
};

class CastJudgementOfJusticeAction : public CastSpellAction
{
public:
    CastJudgementOfJusticeAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "judgement of justice") {}
};

// auras
class CastDevotionAuraAction : public CastBuffSpellAction
{
public:
    CastDevotionAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "devotion aura") {}
};

class CastRetributionAuraAction : public CastBuffSpellAction
{
public:
    CastRetributionAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "retribution aura") {}
};

class CastConcentrationAuraAction : public CastBuffSpellAction
{
public:
    CastConcentrationAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "concentration aura") {}
};

class CastShadowResistanceAuraAction : public CastBuffSpellAction
{
public:
    CastShadowResistanceAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "shadow resistance aura") {}
};

class CastFrostResistanceAuraAction : public CastBuffSpellAction
{
public:
    CastFrostResistanceAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "frost resistance aura") {}
};

class CastFireResistanceAuraAction : public CastBuffSpellAction
{
public:
    CastFireResistanceAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "fire resistance aura") {}
};

class CastCrusaderAuraAction : public CastBuffSpellAction
{
public:
    CastCrusaderAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "crusader aura") {}
};

class CastSanctityAuraAction : public CastBuffSpellAction
{
public:
    CastSanctityAuraAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "sanctity aura") {}
};

class CastHolyShockAction : public CastSpellAction
{
public:
    CastHolyShockAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "holy shock") {}
};

// consecration
class CastConsecrationAction : public CastMeleeSpellAction
{
public:
    CastConsecrationAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "consecration") {}
};

// repentance
class CastRepentanceSnareAction : public CastSnareSpellAction
{
public:
    CastRepentanceSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "repentance") {}
};

class CastRepentanceAction : public CastDebuffSpellAction
{
public:
    CastRepentanceAction(PlayerbotAI* botAI) : CastDebuffSpellAction(botAI, "repentance") {}
};

class CastRepentanceOnHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastRepentanceOnHealerAction(PlayerbotAI* botAI) : CastSpellOnEnemyHealerAction(botAI, "repentance") {}
};

// hamme of wrath
class CastHammerOfWrathAction : public CastSpellAction
{
public:
    CastHammerOfWrathAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hammer of wrath") {}
};

// buffs
class CastDivineFavorAction : public CastBuffSpellAction
{
public:
    CastDivineFavorAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine favor") {}
};

// blessings

// fury
class CastRighteousFuryAction : public CastBuffSpellAction
{
public:
    CastRighteousFuryAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "righteous fury") {}
};

class CastDivineStormAction : public CastMeleeSpellAction
{
public:
    CastDivineStormAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "divine storm") {}
};

class CastCrusaderStrikeAction : public CastMeleeSpellAction
{
public:
    CastCrusaderStrikeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "crusader strike") {}
};

class CastSealSpellAction : public CastBuffSpellAction
{
public:
    CastSealSpellAction(PlayerbotAI* botAI, std::string const name) : CastBuffSpellAction(botAI, name) {}

    bool isUseful() override;
};

class CastHolyLightAction : public CastHealingSpellAction
{
public:
    CastHolyLightAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "holy light") {}
};

class CastHolyShockOnPartyAction : public HealPartyMemberAction
{
public:
    CastHolyShockOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "holy shock", 25.0f, HealingManaEfficiency::LOW) {}
};

class CastHolyLightOnPartyAction : public HealPartyMemberAction
{
public:
    CastHolyLightOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "holy light", 50.0f, HealingManaEfficiency::MEDIUM) {}
};

class CastFlashOfLightAction : public CastHealingSpellAction
{
public:
    CastFlashOfLightAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "flash of light") {}
};

class CastFlashOfLightOnPartyAction : public HealPartyMemberAction
{
public:
    CastFlashOfLightOnPartyAction(PlayerbotAI* botAI)
        : HealPartyMemberAction(botAI, "flash of light", 15.0f, HealingManaEfficiency::HIGH) {}
};

class CastLayOnHandsAction : public CastHealingSpellAction
{
public:
    CastLayOnHandsAction(PlayerbotAI* botAI) : CastHealingSpellAction(botAI, "lay on hands") {}
};

class CastLayOnHandsOnPartyAction : public HealPartyMemberAction
{
public:
    CastLayOnHandsOnPartyAction(PlayerbotAI* botAI) : HealPartyMemberAction(botAI, "lay on hands") {}
};

class CastDivineProtectionAction : public CastBuffSpellAction
{
public:
    CastDivineProtectionAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine protection") {}
};

class CastDivineProtectionOnPartyAction : public HealPartyMemberAction
{
public:
    CastDivineProtectionOnPartyAction(PlayerbotAI* botAI) : HealPartyMemberAction(botAI, "divine protection") {}

    std::string const getName() override { return "divine protection on party"; }
};

class CastDivineShieldAction : public CastBuffSpellAction
{
public:
    CastDivineShieldAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine shield") {}
};

class CastHolyWrathAction : public CastMeleeSpellAction
{
public:
    CastHolyWrathAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "holy wrath") {}
};

class CastHammerOfJusticeAction : public CastMeleeSpellAction
{
public:
    CastHammerOfJusticeAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "hammer of justice") {}
};

class CastHammerOfTheRighteousAction : public CastMeleeSpellAction
{
public:
    CastHammerOfTheRighteousAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "hammer of the righteous") {}
};

class CastPurifyPoisonAction : public CastCureSpellAction
{
public:
    CastPurifyPoisonAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "purify") {}
};

class CastPurifyDiseaseAction : public CastCureSpellAction
{
public:
    CastPurifyDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "purify") {}
};

class CastPurifyPoisonOnPartyAction : public CurePartyMemberAction
{
public:
    CastPurifyPoisonOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "purify", DISPEL_POISON) {}

    std::string const getName() override { return "purify poison on party"; }
};

class CastPurifyDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastPurifyDiseaseOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "purify", DISPEL_DISEASE) {}

    std::string const getName() override { return "purify disease on party"; }
};

class CastHandOfReckoningAction : public CastSpellAction
{
public:
    CastHandOfReckoningAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "hand of reckoning") {}
};

class CastRighteousDefenseAction : public CastSpellAction
{
public:
    CastRighteousDefenseAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "righteous defense") {}
    virtual Unit* GetTarget() override;
};

class CastCleansePoisonAction : public CastCureSpellAction
{
public:
    CastCleansePoisonAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleanseDiseaseAction : public CastCureSpellAction
{
public:
    CastCleanseDiseaseAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleanseMagicAction : public CastCureSpellAction
{
public:
    CastCleanseMagicAction(PlayerbotAI* botAI) : CastCureSpellAction(botAI, "cleanse") {}
};

class CastCleansePoisonOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleansePoisonOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_POISON) {}

    std::string const getName() override { return "cleanse poison on party"; }
};

class CastCleanseDiseaseOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleanseDiseaseOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_DISEASE) {}

    std::string const getName() override { return "cleanse disease on party"; }
};

class CastCleanseMagicOnPartyAction : public CurePartyMemberAction
{
public:
    CastCleanseMagicOnPartyAction(PlayerbotAI* botAI) : CurePartyMemberAction(botAI, "cleanse", DISPEL_MAGIC) {}

    std::string const getName() override { return "cleanse magic on party"; }
};

class CastAvengersShieldAction : public CastSpellAction
{
public:
    CastAvengersShieldAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "avenger's shield") {}
};

class CastExorcismAction : public CastSpellAction
{
public:
    CastExorcismAction(PlayerbotAI* botAI) : CastSpellAction(botAI, "exorcism") {}
};

class CastHolyShieldAction : public CastBuffSpellAction
{
public:
    CastHolyShieldAction(PlayerbotAI* botAI);
};

class CastRedemptionAction : public ResurrectPartyMemberAction
{
public:
    CastRedemptionAction(PlayerbotAI* botAI) : ResurrectPartyMemberAction(botAI, "redemption") {}
};

class CastHammerOfJusticeOnEnemyHealerAction : public CastSpellOnEnemyHealerAction
{
public:
    CastHammerOfJusticeOnEnemyHealerAction(PlayerbotAI* botAI)
        : CastSpellOnEnemyHealerAction(botAI, "hammer of justice") {}
};

class CastHammerOfJusticeSnareAction : public CastSnareSpellAction
{
public:
    CastHammerOfJusticeSnareAction(PlayerbotAI* botAI) : CastSnareSpellAction(botAI, "hammer of justice") {}
};

class CastSenseUndeadAction : public CastBuffSpellAction
{
public:
    CastSenseUndeadAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "sense undead") {}
};

class CastTurnUndeadAction : public CastBuffSpellAction
{
public:
    CastTurnUndeadAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "turn undead") {}

    Value<Unit*>* GetTargetValue() override;
};

class CastHandOfFreedomOnPartyAction : public CastBuffSpellAction, public PartyMemberActionNameSupport
{
public:
    CastHandOfFreedomOnPartyAction(PlayerbotAI* botAI)
        : CastBuffSpellAction(botAI, "hand of freedom"), PartyMemberActionNameSupport("hand of freedom") {}

    Unit* GetTarget() override;
    Value<Unit*>* GetTargetValue() override;
    std::string const GetTargetName() override { return "party member snared target"; }
    std::string const getName() override { return PartyMemberActionNameSupport::getName(); }
    bool isUseful() override;
};

class CastHandOfProtectionOnPartyAction : public CastProtectSpellAction, public PartyMemberActionNameSupport
{
public:
    CastHandOfProtectionOnPartyAction(PlayerbotAI* botAI)
        : CastProtectSpellAction(botAI, "hand of protection"), PartyMemberActionNameSupport("hand of protection") {}

    std::string const getName() override { return PartyMemberActionNameSupport::getName(); }
};

class CastDivinePleaAction : public CastBuffSpellAction
{
public:
    CastDivinePleaAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine plea") {}
};

class ShieldOfRighteousnessAction : public CastMeleeSpellAction
{
public:
    ShieldOfRighteousnessAction(PlayerbotAI* botAI) : CastMeleeSpellAction(botAI, "shield of righteousness") {}
};

class CastBeaconOfLightOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastBeaconOfLightOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "beacon of light", true) {}
};

class CastSacredShieldOnMainTankAction : public BuffOnMainTankAction
{
public:
    CastSacredShieldOnMainTankAction(PlayerbotAI* botAI) : BuffOnMainTankAction(botAI, "sacred shield", false) {}
};

class CastAvengingWrathAction : public CastBuffSpellAction
{
public:
    CastAvengingWrathAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "avenging wrath") {}
    bool isUseful() override;
};

class CastDivineIlluminationAction : public CastBuffSpellAction
{
public:
    CastDivineIlluminationAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine illumination") {}
};

class CastDivineSacrificeAction : public CastBuffSpellAction
{
public:
    CastDivineSacrificeAction(PlayerbotAI* botAI) : CastBuffSpellAction(botAI, "divine sacrifice") {}
    bool isUseful() override;
};

class CastCancelDivineSacrificeAction : public Action
{
public:
    CastCancelDivineSacrificeAction(PlayerbotAI* botAI) : Action(botAI, "cancel divine sacrifice") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
