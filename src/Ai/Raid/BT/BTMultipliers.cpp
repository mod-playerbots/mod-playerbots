/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BTMultipliers.h"
#include "BTActions.h"
#include "BTHelpers.h"
#include "ChooseTargetActions.h"
#include "DKActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "PaladinActions.h"
#include "PlayerbotAIConfig.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "ShamanActions.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "UseItemAction.h"
#include "WarlockActions.h"
#include "WarriorActions.h"
#include "WipeAction.h"
#include <algorithm>
#include <initializer_list>
#include <limits>

using namespace BtHelpers;
using namespace EncounterHelpers;

// Shared

namespace
{

// Set behind is also a CombatFormationMoveAction, but it only moves melee behind their target.
bool IsDisperseOrTankFace(Action* action)
{
    return dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<SetBehindTargetAction*>(action);
}

} // end anonymous namespace (Shared)

float BlackTempleDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_BLACK_TEMPLE);
    if (!bossId)
        return 1.0f;

    // Use cooldowns immediately during Shade of Akama.
    BtBosses const bossInProgress = static_cast<BtBosses>(*bossId);
    if (bossInProgress == BtBosses::DATA_SHADE_OF_AKAMA)
        return 1.0f;

    // A boss the bot can't find mid-encounter usually means the bot was just resurrected and isn't
    // on the boss's threat list yet, so hold cooldowns.
    Unit* boss = GetBtBoss(bot, bossInProgress);
    if (!boss)
        return 0.0f;

    switch (bossInProgress)
    {
        case BtBosses::DATA_SUPREMUS:
        {
            // The kite phase is mainly a survival phase, so save cooldowns.
            if (IsSupremusKitePhase(boss))
                return 0.0f;
            break;
        }
        case BtBosses::DATA_RELIQUARY_OF_SOULS:
        {
            // Hold cooldowns until 95% on each essence and between essences.
            for (BtNpcs entry : {
                     BtNpcs::NPC_ESSENCE_OF_SUFFERING,
                     BtNpcs::NPC_ESSENCE_OF_DESIRE,
                     BtNpcs::NPC_ESSENCE_OF_ANGER,
                 })
            {
                Unit* essence = GetReliquaryEssence(bot, entry);
                if (IsReliquaryEssenceAttackable(essence))
                    return essence->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
            }

            return 0.0f;
        }
        case BtBosses::DATA_ILLIDAN_STORMRAGE:
        {
            // At 62%, Bloodlust and all cooldowns are freed.
            if (boss->GetHealthPct() <= ILLIDAN_DPS_COOLDOWN_RELEASE_HEALTH_PCT)
                return 1.0f;

            // A bot can use only one potion per fight, so save it for phase 3 like Bloodlust.
            if (dynamic_cast<UseOffensivePotion*>(action))
                return 0.0f;

            if (bot->getClass() == CLASS_SHAMAN &&
                (dynamic_cast<CastHeroismAction*>(action) ||
                 dynamic_cast<CastBloodlustAction*>(action)))
            {
                return 0.0f;
            }

            // Above 95%, other cooldowns can be used, then disable them until 62%
            // (i.e., get one use in and then save until phase 3, when cooldowns should be back up).
            return boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 1.0f : 0.0f;
        }
        // For all remaining bosses (other than Shade of Akama), hold cooldowns until 95%.
        default:
            break;
    }

    return boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

// Supremus's bounding radius is 80 yd, far beyond his combat reach, and Killing Spree places the
// rogue by bounding radius, so it takes the rogue well out of the fight.
//
// Essence of Suffering targets the closest player, and Killing Spree makes the rogue the closest.
float BlackTempleDisableKillingSpreeMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsKillingSpree(bot, action))
        return 1.0f;

    return GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING) ||
        GetBtBoss(bot, BtBosses::DATA_SUPREMUS) ? 0.0f : 1.0f;
}

// Shade of Akama and his Channelers and Sorcerers are not tankable, and Fel Rage fixes Gurtogg on
// its target, so either way, a taunt or Misdirection is useless.
float BlackTempleNoThreatRedirectsMultiplier::GetValueInEncounter(Action* action)
{
    bool const isMisdirect = bot->getClass() == CLASS_HUNTER &&
        (dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
         dynamic_cast<BlackTempleMisdirectToMainTankAction*>(action));
    if (!isMisdirect && !IsTauntAction(bot, action))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return 1.0f;

    uint32 const entry = target->GetEntry();
    if (entry == Id(BtNpcs::NPC_SHADE_OF_AKAMA) ||
        entry == Id(BtNpcs::NPC_ASHTONGUE_CHANNELER) ||
        entry == Id(BtNpcs::NPC_ASHTONGUE_SORCERER))
    {
        return 0.0f;
    }

    if (entry != Id(BtNpcs::NPC_GURTOGG_BLOODBOIL))
        return 1.0f;

    return target->HasAura(Id(BtSpells::SPELL_BOSS_FEL_RAGE)) ? 0.0f : 1.0f;
}

float BlackTempleSuppressAssistTankPullThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    return IsAssistTankPullHoldActive(bot) ? 0.0f : 1.0f;
}

float BlackTempleHoldDpsOnPullMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    return IsDpsPullHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Trash

// Non-tanks attack a Sister of Pain only once her linked Sister of Pleasure is dead or out of the
// bot's sight, and never while Shell of Pain is up.
float SisterOfPainHoldDpsMultiplier::GetValue(Action* action)
{
    if (PlayerbotAI::IsTank(bot) || !IsDpsHoldCandidate(bot, action))
        return 1.0f;

    if (!IsSisterOfPainHeld(botAI, action->GetTarget()))
        return 1.0f;

    if (dynamic_cast<SisterOfPleasureFocusDpsAction*>(action))
        return 1.0f;

    return GetDpsHoldValue(bot, action);
}

float ShadowmoonReaverHoldChargeBuildingSpellsMultiplier::GetValue(Action* action)
{
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction)
        return 1.0f;

    auto const& reavers = context->GetValue<GuidVector>("shadowmoon reavers")->RefGet();
    if (reavers.empty())
        return 1.0f;

    // Summons whose own casts build charges must be held for the whole pull.
    if (dynamic_cast<CastMirrorImageAction*>(action) ||
        dynamic_cast<CastSummonGargoyleAction*>(action) ||
        dynamic_cast<CastSearingTotemAction*>(action) ||
        dynamic_cast<CastFireElementalTotemAction*>(action) ||
        dynamic_cast<CastFireElementalTotemMeleeAction*>(action))
    {
        return 0.0f;
    }

    SpellInfo const* spellInfo =
        sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", spellAction->getSpell()));
    ChaoticChargeReach const reach = GetChaoticChargeReach(spellInfo);
    if (reach == ChaoticChargeReach::None)
        return 1.0f;

    if (reach == ChaoticChargeReach::Target)
        return IsShadowmoonReaverUnsafeForMagic(action->GetTarget()) ? 0.0f : 1.0f;

    return IsAnyShadowmoonReaverUnsafeForMagic(botAI) ? 0.0f : 1.0f;
}

// High Warlord Naj'entus

float HighWarlordNajentusDisableDisperseAndTankFaceMultiplier::GetValueInEncounter(Action* action)
{
    return IsDisperseOrTankFace(action) ? 0.0f : 1.0f;
}

// Tidal Shield makes Naj'entus invalid, causing bots to drop combat. Stop them from breaking their
// spread (due to FollowAction) and from alternating attack/drop target repeatedly.
float HighWarlordNajentusTidalShieldHoldPositionMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_COMBAT)
        return 1.0f;

    if (!dynamic_cast<AttackAction*>(action) && !dynamic_cast<FollowAction*>(action))
        return 1.0f;

    Unit* najentus = GetEncounterBoss();
    return najentus && najentus->HasAura(Id(BtSpells::SPELL_TIDAL_SHIELD)) ? 0.0f : 1.0f;
}

// Supremus

float SupremusRunAwayWhenFixatedMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !(bot->getClass() == CLASS_MAGE && dynamic_cast<CastEvocationAction*>(action)))
    {
        return 1.0f;
    }

    // Attack doesn't move the bot, and a fixated bot that dropped its target needs Attack to pick a
    // new one.
    if (dynamic_cast<SupremusKiteBossAction*>(action) || dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* supremus = GetEncounterBoss();
    if (!supremus || supremus->GetVictim() != bot)
        return 1.0f;

    return IsSupremusKitePhase(supremus) ? 0.0f : 1.0f;
}

// If reaching a target would mean moving through fire, hold that standard reach. The encounter's
// reach around fire action moves around it instead. A blocked reach the action doesn't route around
// simply doesn't run.
float SupremusDoNotReachThroughFireMultiplier::GetValueInEncounter(Action* action)
{
    bool const isHealReach = dynamic_cast<ReachPartyMemberToHealAction*>(action);
    bool const isSpellReach = dynamic_cast<ReachSpellAction*>(action);
    bool const isMeleeReach = dynamic_cast<ReachMeleeAction*>(action);
    if (!isHealReach && !isSpellReach && !isMeleeReach)
        return 1.0f;

    float range;
    if (isHealReach)
        range = botAI->GetRange("heal");
    else if (isSpellReach)
        range = GetStandardSpellRange(botAI);
    else
        range = sPlayerbotAIConfig.MeleeDistance;

    return IsSupremusReachBlockedByFire(botAI, action->GetTarget(), range) ? 0.0f : 1.0f;
}

float SupremusControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (IsDisperseOrTankFace(action) || dynamic_cast<AvoidAoeAction*>(action))
        return 0.0f;

    // Charges don't check for fire, so in the kite phase, they can take a bot into a volcano.
    return dynamic_cast<CastReachTargetSpellAction*>(action) &&
        IsSupremusKitePhase(GetEncounterBoss()) ? 0.0f : 1.0f;
}

// Shade of Akama

// The platform where Shade starts is out of sight of bots next to it, causing melee to drop their
// targets on the way up.
float ShadeOfAkamaDoNotDropOutOfSightTargetMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<DropTargetAction*>(action))
        return 1.0f;

    if (!PlayerbotAI::IsDps(bot) || !PlayerbotAI::IsMelee(bot))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return 1.0f;

    return target->GetEntry() == Id(BtNpcs::NPC_ASHTONGUE_CHANNELER) ||
        target->GetEntry() == Id(BtNpcs::NPC_ASHTONGUE_SORCERER) ? 0.0f : 1.0f;
}

// Teron Gorefiend

float TeronGorefiendControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isRangedReach =
        PlayerbotAI::IsRanged(bot) && dynamic_cast<ReachTargetAction*>(action);

    return isRangedReach || IsDisperseOrTankFace(action) ||
        dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsBlinkOrDisengage(bot, action) ? 0.0f : 1.0f;
}

float TeronGorefiendMarkedBotOnlyMoveToDieMultiplier::GetValueInEncounter(Action* action)
{
    Aura const* shadow = bot->GetAura(Id(BtSpells::SPELL_SHADOW_OF_DEATH));
    if (!shadow || shadow->GetDuration() > GOREFIEND_SHADOW_OF_DEATH_MOVE_MS)
        return 1.0f;

    if (dynamic_cast<TeronGorefiendMoveToCornerToDieAction*>(action))
        return 1.0f;

    return dynamic_cast<WipeAction*>(action) ? 1.0f : 0.0f;
}

float TeronGorefiendSpiritsAttackShadowyConstructsMultiplier::GetValueInEncounter(Action* action)
{
    if (!bot->HasAura(Id(BtSpells::SPELL_SPIRITUAL_VENGEANCE)))
        return 1.0f;

    if (dynamic_cast<TeronGorefiendDestroyShadowyConstructsAction*>(action))
        return 1.0f;

    return dynamic_cast<WipeAction*>(action) ? 1.0f : 0.0f;
}

// Gurtogg Bloodboil

float GurtoggBloodboilControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (IsGurtoggFelRageTarget(bot))
    {
        // The Fel Rage target moves only to bring the boss to the tank position.
        if (!dynamic_cast<MovementAction*>(action))
            return 1.0f;

        return dynamic_cast<AttackAction*>(action) ? 1.0f : 0.0f;
    }

    return IsDisperseOrTankFace(action) || dynamic_cast<FollowAction*>(action) ||
        dynamic_cast<FleeAction*>(action) || IsBlinkOrDisengage(bot, action) ? 0.0f : 1.0f;
}

// Gurtogg should stay on the Fel Rage target until Fel Rage ends, so that player should not use
// abilities that drop threat or make it an invalid target.
float GurtoggBloodboilFelRageTargetHoldsAggroMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsGurtoggFelRageTarget(bot))
        return 1.0f;

    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return dynamic_cast<CastCowerAction*>(action) ? 0.0f : 1.0f;
        case CLASS_HUNTER:
            return dynamic_cast<CastFeignDeathAction*>(action) ? 0.0f : 1.0f;
        case CLASS_MAGE:
        {
            return dynamic_cast<CastIceBlockAction*>(action) ||
                dynamic_cast<CastInvisibilityAction*>(action) ? 0.0f : 1.0f;
        }
        case CLASS_PALADIN:
            return dynamic_cast<CastDivineShieldAction*>(action) ? 0.0f : 1.0f;
        case CLASS_PRIEST:
            return dynamic_cast<CastFadeAction*>(action) ? 0.0f : 1.0f;
        case CLASS_ROGUE:
        {
            return dynamic_cast<CastFeintAction*>(action) ||
                dynamic_cast<CastVanishAction*>(action) ? 0.0f : 1.0f;
        }
        case CLASS_WARLOCK:
            return dynamic_cast<CastSoulshatterAction*>(action) ? 0.0f : 1.0f;
        default:
            return 1.0f;
    }
}

float GurtoggBloodboilHoldThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* gurtogg = GetEncounterBoss();
    if (!gurtogg)
        return 1.0f;

    if (AI_VALUE(Unit*, "current target") != gurtogg && action->GetTarget() != gurtogg)
        return 1.0f;

    if (!IsGurtoggThreatHoldActive(botAI, gurtogg))
        return 1.0f;

    return dynamic_cast<CastHealingSpellAction*>(action) ? 1.0f : GetDpsHoldValue(bot, action);
}

// Reliquary of Souls

float ReliquaryOfSoulsDoNotWasteHealingMultiplier::GetValueInEncounter(Action* action)
{
    bool const isHealingItem = dynamic_cast<UseItemAction*>(action) &&
        (action->getName() == "healthstone" || action->getName() == "healing potion");
    if (!isHealingItem && !dynamic_cast<CastTreeFormAction*>(action) &&
        !dynamic_cast<CastHealingSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<CastPowerWordShieldOnNotFullAction*>(action) ||
        dynamic_cast<CastPowerWordShieldOnPartyAction*>(action))
    {
        return 1.0f;
    }

    return GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING) ? 0.0f : 1.0f;
}

// Tank face, set behind, and disperse move melee around Suffering, which can mess with the
// tailored actions to keep tanks closest to the boss to ensure they are the fixated targets.
float ReliquaryOfSoulsControlMeleeMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsRanged(bot))
        return 1.0f;

    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    return GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING) ? 0.0f : 1.0f;
}

float ReliquaryOfSoulsLetMagesStealRuneShieldMultiplier::GetValueInEncounter(Action* action)
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_HUNTER && botClass != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastPurgeAction*>(action) &&
        !dynamic_cast<CastTranquilizingShotAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    if (!target || target->GetEntry() != Id(BtNpcs::NPC_ESSENCE_OF_DESIRE))
        return 1.0f;

    Aura const* runeShield = target->GetAura(Id(BtSpells::SPELL_RUNE_SHIELD));
    if (!runeShield)
        return 1.0f;

    return GetAuraElapsedMs(runeShield) < RUNE_SHIELD_MAGE_PRIORITY_MS ? 0.0f : 1.0f;
}

// Spell Reflection triggers from any cast at the tank, so it would be blown on Spirit Shock,
// which can't be reflected. Rely on BlackTempleCastSpellReflectionAction for Deaden instead.
float ReliquaryOfSoulsSaveSpellReflectionForDeadenMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_WARRIOR)
        return 1.0f;

    if (!dynamic_cast<CastSpellReflectionAction*>(action))
        return 1.0f;

    return GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_DESIRE) ? 0.0f : 1.0f;
}

// Mother Shahraz

float MotherShahrazControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isReachAction = dynamic_cast<ReachTargetAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action);
    if (isReachAction)
    {
        if (!PlayerbotAI::IsMelee(bot) || !PlayerbotAI::IsDps(bot))
            return 1.0f;

        Unit* shahraz = GetEncounterBoss();
        return shahraz && IsShahrazBeingPositioned(shahraz) ? 0.0f : 1.0f;
    }

    return IsDisperseOrTankFace(action) || dynamic_cast<FleeAction*>(action) ||
        IsBlinkOrDisengage(bot, action) ? 0.0f : 1.0f;
}

float MotherShahrazFatalAttractionRunAwayMultiplier::GetValueInEncounter(Action* action)
{
    if (!bot->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION)))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    return dynamic_cast<MotherShahrazBreakFatalAttractionAction*>(action) ? 1.0f : 0.0f;
}

// Illidari Council

float IllidariCouncilControlMovementAndTargetingMultiplier::GetValueInEncounter(Action* action)
{
    bool const inCombat = botAI->GetState() == BOT_STATE_COMBAT;
    if (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<DpsAoeAction*>(action) ||
        dynamic_cast<TankAssistAction*>(action))
    {
        return inCombat ? 0.0f : 1.0f;
    }

    if (PlayerbotAI::IsTank(bot))
        return inCombat ? GetTankValue(action) : 1.0f;

    return GetNonTankValue(action);
}

float IllidariCouncilControlMovementAndTargetingMultiplier::GetTankValue(Action* action)
{
    if (bot->getClass() == CLASS_WARRIOR)
    {
        // Save Spell Reflection for Judgement of Command via BlackTempleCastSpellReflectionAction.
        if (dynamic_cast<CastSpellReflectionAction*>(action))
            return 0.0f;

        if (dynamic_cast<CastVigilanceAction*>(action))
        {
            // Do not siphon aggro from the mage tank.
            Player* mageTank = GetZerevorMageTank(bot);
            return mageTank && action->GetTarget() == mageTank ? 0.0f : 1.0f;
        }
    }

    bool const isAoeThreat = IsAoeThreatAction(bot, action);
    bool const isTaunt = IsTauntAction(bot, action);
    bool const isAvoidAoe = dynamic_cast<AvoidAoeAction*>(action);
    if (!isAoeThreat && !isTaunt && !isAvoidAoe &&
        !dynamic_cast<CombatFormationMoveAction*>(action))
    {
        return 1.0f;
    }

    IllidariCouncilMembers const members = GetIllidariCouncilMembers(bot);
    if (!members.gathios)
        return 1.0f;

    if (isAoeThreat)
    {
        if (members.zerevor && members.zerevor->GetVictim() == bot)
            return 0.0f;

        return IsAnotherCouncilMemberWithin(
            botAI, action->GetTarget(), COUNCIL_AOE_THREAT_CLEARANCE) ? 0.0f : 1.0f;
    }

    // Malande and Veras can be taunted, so their tanks may taunt back their own member, though
    // I'm not sure if this is Blizzlike.
    if (isTaunt)
    {
        bool const isSingleTargetTaunt = dynamic_cast<CastTauntAction*>(action) ||
            dynamic_cast<CastGrowlAction*>(action) ||
            dynamic_cast<CastHandOfReckoningAction*>(action) ||
            dynamic_cast<CastDarkCommandAction*>(action);
        if (!isSingleTargetTaunt)
            return 0.0f;

        Unit* target = action->GetTarget();
        if (!target)
            return 0.0f;

        if (target == members.malande)
            return IsMalandeTank(bot) ? 1.0f : 0.0f;

        return target == members.veras && IsVerasTank(bot) ? 1.0f : 0.0f;
    }

    // The council tanks handle hazards via encounter actions.
    if (isAvoidAoe)
    {
        if (IsGathiosTank(bot) || IsMalandeTank(bot))
            return 0.0f;

        return members.veras && !IsVerasVanished(members.veras) && IsVerasTank(bot) ? 0.0f : 1.0f;
    }

    // The Malande tank is the only one without a planned position, so it is allowed to tank face.
    // Tank face arcs around Malande, so while a patch reaches into her melee range, it can move the
    // tank back into the patch, undoing the Focus Malande action's step out.
    if (members.malande && dynamic_cast<TankFaceAction*>(action) && IsMalandeTank(bot))
    {
        float const reach = bot->GetMeleeRange(members.malande) + COUNCIL_PATCH_MARGIN;
        return IsInCouncilPatch(*members.malande, members.gathios, members.zerevor, reach) ?
            0.0f : 1.0f;
    }

    return 0.0f;
}

float IllidariCouncilControlMovementAndTargetingMultiplier::GetNonTankValue(Action* action)
{
    bool const isSetBehind = dynamic_cast<SetBehindTargetAction*>(action);
    bool const isMeleeApproach = PlayerbotAI::IsMelee(bot) &&
        (isSetBehind || dynamic_cast<ReachMeleeAction*>(action) ||
         dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action));
    if (isMeleeApproach && IsMeleeTargetNearZerevor())
        return 0.0f;

    if (isSetBehind)
        return 1.0f;

    if (dynamic_cast<ReachSpellAction*>(action))
        return IsCircleRangedInterrupter(bot) ? 0.0f : 1.0f;

    if (!dynamic_cast<CombatFormationMoveAction*>(action) && !IsBlinkOrDisengage(bot, action) &&
        !dynamic_cast<FollowAction*>(action) && !dynamic_cast<FleeAction*>(action))
    {
        // Healers are subject to stricter rules.
        return PlayerbotAI::IsHeal(bot) ? GetHealerValue(action) : 1.0f;
    }

    return 0.0f;
}

// The mage tank's healer moves only by its own positioning action when Zerevor is on the mage tank,
// and no other healer attempts to reach the mage tank to heal it.
float IllidariCouncilControlMovementAndTargetingMultiplier::GetHealerValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) || dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<IllidariCouncilPositionMageTankHealerAction*>(action))
    {
        return 1.0f;
    }

    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!zerevor)
        return 1.0f;

    if (IsMageTankHealer(bot))
        return IsZerevorOnMageTank(bot, zerevor) ? 0.0f : 1.0f;

    if (!dynamic_cast<ReachPartyMemberToHealAction*>(action))
        return 1.0f;

    Player* mageTank = GetZerevorMageTank(bot);
    return mageTank && AI_VALUE(Unit*, "party member to heal") == mageTank ? 0.0f : 1.0f;
}

bool IllidariCouncilControlMovementAndTargetingMultiplier::IsMeleeTargetNearZerevor()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    return IsTooCloseToZerevorForMelee(
        bot, target, GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR));
}

float IllidariCouncilDisableMageTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_MAGE)
        return 1.0f;

    bool const isAvoidAoe = dynamic_cast<AvoidAoeAction*>(action);
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!isAvoidAoe && !spellAction)
        return 1.0f;

    if (!IsZerevorMageTank(bot))
        return 1.0f;

    if (isAvoidAoe || action->getThreatType() == Action::ActionThreatType::Aoe ||
        dynamic_cast<CastIceBlockAction*>(action) ||
        dynamic_cast<CastInvisibilityAction*>(action) ||
        dynamic_cast<CastManaShieldAction*>(action))
    {
        return 0.0f;
    }

    if (!dynamic_cast<CastEvocationAction*>(action))
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", spellAction->getSpell());
        return WouldSpendSpellstealReserve(bot, spellId) ? 0.0f : 1.0f;
    }

    Aura const* dampenMagic = bot->GetAura(Id(BtSpells::SPELL_ZEREVOR_DAMPEN_MAGIC));
    return dampenMagic && dampenMagic->GetDuration() >= EVOCATION_MIN_DAMPEN_MAGIC_MS ? 1.0f : 0.0f;
}

// Dampen Magic is the only buff on the council that can be dispelled, and the mage tank steals it.
float IllidariCouncilHoldMisdirectionAndDispelsMultiplier::GetValueInEncounter(Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_HUNTER:
            return dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
                dynamic_cast<CastTranquilizingShotAction*>(action) ? 0.0f : 1.0f;
        case CLASS_MAGE:
            return dynamic_cast<CastSpellstealAction*>(action) ? 0.0f : 1.0f;
        case CLASS_SHAMAN:
            return dynamic_cast<CastPurgeAction*>(action) ? 0.0f : 1.0f;
        default:
            return 1.0f;
    }
}

// Ranged interrupts are saved for Circle of Healing. Melee ones are gated by a range check because
// CastSpell selects the target and turns the bot toward it before the cast fails for range.
float IllidariCouncilManageInterruptsMultiplier::GetValueInEncounter(Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_MAGE:
            return dynamic_cast<CastCounterspellAction*>(action) ||
                dynamic_cast<CastCounterspellOnEnemyHealerAction*>(action) ? 0.0f : 1.0f;
        case CLASS_SHAMAN:
            return dynamic_cast<CastWindShearAction*>(action) ||
                dynamic_cast<CastWindShearOnEnemyHealerAction*>(action) ? 0.0f : 1.0f;
        case CLASS_WARLOCK:
            return dynamic_cast<CastSpellLockAction*>(action) ? 0.0f : 1.0f;
        case CLASS_DEATH_KNIGHT:
        case CLASS_ROGUE:
        case CLASS_WARRIOR:
        {
            auto* healerInterrupt = dynamic_cast<CastSpellOnEnemyHealerAction*>(action);
            if (!healerInterrupt)
                return 1.0f;

            Unit* malande = GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
            if (!malande)
                return 1.0f;

            uint32 const spellId = AI_VALUE2(uint32, "spell id", healerInterrupt->getSpell());
            return IsInSpellReach(bot, malande, spellId) ? 1.0f : 0.0f;
        }
        default:
            return 1.0f;
    }
}

float IllidariCouncilHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) ||
        dynamic_cast<IllidariCouncilAssignDpsTargetsAction*>(action))
    {
        return 1.0f;
    }

    return IsIllidariCouncilDpsHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Illidan Stormrage <The Betrayer>

namespace
{

bool IsHeldAtIllidanLandingStack(Action* action)
{
    return dynamic_cast<MovementAction*>(action) && !dynamic_cast<AttackAction*>(action) &&
        !dynamic_cast<IllidanStormragePositionForLandingAction*>(action) &&
        !dynamic_cast<IllidanStormrageIsolateBotWithInfectionAction*>(action);
}

bool IsHeldIllidanReach(PlayerbotAI* botAI, Unit* illidan, Action* action, IllidanPhase phase)
{
    Player* bot = botAI->GetBot();

    bool const isGapCloser =
        dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action);
    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<SetBehindTargetAction*>(action) && !isGapCloser)
    {
        return false;
    }

    if (HasParasiticShadowfiend(bot))
        return true;

    if (phase != IllidanPhase::Demon)
        return false;

    if (!PlayerbotAI::IsMelee(bot))
        return true;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || target->GetEntry() != Id(BtNpcs::NPC_SHADOW_DEMON))
        return true;

    float const releaseDistance = isGapCloser ?
        ILLIDAN_SHADOW_DEMON_GAP_CLOSER_DISTANCE : ILLIDAN_SHADOW_DEMON_CHASE_DISTANCE;
    return illidan->GetExactDist2d(target) < releaseDistance;
}

bool IsIllidanHealHeld(Player* bot, Unit* illidan)
{
    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase == IllidanPhase::MaievArrival)
        return true;

    if (phase == IllidanPhase::Flying || GetIllidanDpsHold(bot, illidan) == IllidanDpsHold::None)
        return false;

    // Heals do not cause any threat on a stunned creature, and Illidan is stunned while he is caged
    // and for all but the last half second of his transform into Demon Form.
    if (illidan->HasUnitState(UNIT_STATE_CONTROLLED))
        return false;

    return !DoIllidanTanksHaveAggro(bot, illidan, phase);
}

bool IsAoeAction(Player* bot, Action* action)
{
    return IsAoeThreatAction(bot, action) ||
        action->getThreatType() == Action::ActionThreatType::Aoe;
}

// Debuffs that pick their own target among the attackers, whatever the bot's current target is.
bool IsAttackerDebuff(Action* action)
{
    return dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnMeleeAttackerAction*>(action);
}

bool IsGuardianSummon(Player* bot, Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
        {
            return dynamic_cast<CastSummonGargoyleAction*>(action) ||
                dynamic_cast<CastArmyOfTheDeadAction*>(action);
        }
        case CLASS_DRUID:
            return dynamic_cast<CastForceOfNatureAction*>(action);
        case CLASS_MAGE:
            return dynamic_cast<CastMirrorImageAction*>(action);
        case CLASS_PRIEST:
            return dynamic_cast<CastShadowfiendAction*>(action);
        case CLASS_SHAMAN:
        {
            return dynamic_cast<CastFeralSpiritAction*>(action) ||
                dynamic_cast<CastFireElementalTotemAction*>(action) ||
                dynamic_cast<CastFireElementalTotemMeleeAction*>(action);
        }
        default:
            return false;
    }
}

bool IsIllidanShadowBlastOnBot(Unit* illidan, Player* bot)
{
    if (!illidan)
        return false;

    Spell* spell = illidan->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return spell && spell->m_spellInfo->Id == Id(BtSpells::SPELL_SHADOW_BLAST) &&
        spell->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}

bool IsTargetingIllidanAdd(PlayerbotAI* botAI)
{
    return IsIllidanAdd(botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get());
}

} // end anonymous namespace (Illidan Stormrage)

// During Illidan's speech, bots move only to their pull positions. Not gated on the encounter,
// which starts as the speech ends.
float IllidanStormrageHoldPullPositionsMultiplier::GetValue(Action* action)
{
    if (botAI->GetState() == BOT_STATE_COMBAT || bot->GetMapId() != MAP_BLACK_TEMPLE)
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<IllidanStormragePositionOnGrateDuringSpeechAction*>(action))
    {
        return 1.0f;
    }

    return IsIllidanSpeechInProgress(bot) ? 0.0f : 1.0f;
}

float IllidanStormrageControlMovementAndTargetingMultiplier::GetValueInEncounter(Action* action)
{
    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return 1.0f;

    if (bot->getClass() == CLASS_WARRIOR && dynamic_cast<CastVigilanceAction*>(action))
    {
        Player* warlockTank = GetIllidanWarlockTank(bot);
        return warlockTank && action->GetTarget() == warlockTank ? 0.0f : 1.0f;
    }

    IllidanPhase const phase = GetIllidanPhase(illidan);
    // Only the main tank moves, to get between Illidan and the raid.
    if (phase == IllidanPhase::MaievArrival)
    {
        if (dynamic_cast<MovementAction*>(action) &&
            !dynamic_cast<IllidanStormrageMainTankRepositionBossAction*>(action))
        {
            return 0.0f;
        }

        return dynamic_cast<DropTargetAction*>(action) && IsIllidanTank(bot) ? 0.0f : 1.0f;
    }

    if (phase == IllidanPhase::Demon &&
        (dynamic_cast<CastSprintAction*>(action) || dynamic_cast<CastDashAction*>(action) ||
         dynamic_cast<CastSpiritWalkAction*>(action)))
    {
        return 0.0f;
    }

    // Shadowfiends and infections do not end during the death scene, so infected bots need to
    // continue to stay away from the raid.
    if (phase == IllidanPhase::Dying)
    {
        bool const isHeldMove = dynamic_cast<FollowAction*>(action) ||
            dynamic_cast<CombatFormationMoveAction*>(action) ||
            IsHeldIllidanReach(botAI, illidan, action, phase);
        return isHeldMove && HasParasiticShadowfiend(bot) ? 0.0f : 1.0f;
    }

    // Transforming back to humanoid form does not end a pending Shadow Blast cast. The warlock tank
    // needs to stay in the Demon Form position until the cast finishes, as moving to its phase 3/5
    // position early would result in Shadow Blast hitting the raid.
    if (phase != IllidanPhase::Demon && dynamic_cast<MovementAction*>(action) &&
        IsIllidanShadowBlastOnBot(illidan, bot))
    {
        return 0.0f;
    }

    // Keep combat strategies active.
    if (dynamic_cast<DropTargetAction*>(action))
    {
        // While Illidan is in flight and landing, he is unselectable and an invalid target.
        if (phase == IllidanPhase::Flying || phase == IllidanPhase::Landing)
            return 0.0f;

        if (!IsIllidanTank(bot))
            return 1.0f;

        // The main tank stays in its combat engine while waiting for Illidan to transform back to
        // humanoid form, so it is ready for an immediate pickup. Other melee can be in their
        // non-combat engines; mainly that allows assist tank paladins/druids to help with healing.
        return phase == IllidanPhase::Demon &&
            IsIllidanDemonFormEnding(illidan, ILLIDAN_MAIN_TANK_MOVE_IN_MS) ? 0.0f : 1.0f;
    }

    bool const inCombat = botAI->GetState() == BOT_STATE_COMBAT;
    bool const isTankAssist = dynamic_cast<TankAssistAction*>(action);
    if (isTankAssist || dynamic_cast<DpsAssistAction*>(action) ||
        dynamic_cast<DpsAoeAction*>(action))
    {
        if (!inCombat)
            return 1.0f;

        bool const isBlocked = isTankAssist ? IsIllidanTank(bot) : PlayerbotAI::IsRanged(bot);
        return phase == IllidanPhase::Landing && !isBlocked ? 1.0f : 0.0f;
    }

    // A DoT on an attacker would go on something other than the add, and the add must be focused.
    if (inCombat && IsAttackerDebuff(action) &&
        action->getThreatType() != Action::ActionThreatType::None && IsTargetingIllidanAdd(botAI))
    {
        return 0.0f;
    }

    if (PlayerbotAI::IsTank(bot))
        return GetTankMovementValue(illidan, phase, action);

    return GetNonTankMovementValue(illidan, phase, action);
}

float IllidanStormrageControlMovementAndTargetingMultiplier::GetTankMovementValue(
    Unit* illidan, IllidanPhase phase, Action* action)
{
    bool const isMove = dynamic_cast<MovementAction*>(action);
    if (!isMove && !dynamic_cast<CastSpellAction*>(action))
        return 1.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FollowAction*>(action))
        return 0.0f;

    if (phase != IllidanPhase::Flying)
    {
        bool const isGapCloser = dynamic_cast<CastReachTargetSpellAction*>(action);
        if (!IsIllidanTank(bot))
        {
            if (IsHeldIllidanReach(botAI, illidan, action, phase))
                return 0.0f;

            if (phase != IllidanPhase::Landing)
                return 1.0f;

            return isGapCloser || IsHeldAtIllidanLandingStack(action) ? 0.0f : 1.0f;
        }

        // If Illidan aggros onto another player in a humanoid phase, the main tank returns to
        // standard movement to chase him and try to pick him back up.
        if (IsIllidanHumanoid(phase) && illidan->GetVictim() != bot)
            return 1.0f;

        bool const canChaseDemon = phase == IllidanPhase::Demon &&
            !IsIllidanDemonFormEnding(illidan, ILLIDAN_MAIN_TANK_MOVE_IN_MS) &&
            !IsHeldIllidanReach(botAI, illidan, action, phase);

        if (isMove)
        {
            if (dynamic_cast<IllidanStormrageMainTankRepositionBossAction*>(action) ||
                dynamic_cast<IllidanStormrageAssignTargetPriorityAction*>(action))
            {
                return 1.0f;
            }

            return dynamic_cast<ReachTargetAction*>(action) && canChaseDemon ? 1.0f : 0.0f;
        }

        return isGapCloser && !canChaseDemon ? 0.0f : 1.0f;
    }

    if (IsFlameOfAzzinothTank(bot))
    {
        if (!isMove)
            return 1.0f;

        if (dynamic_cast<IllidanStormrageAssistTanksHandleFlamesAction*>(action) ||
            dynamic_cast<IllidanStormrageIsolateBotWithInfectionAction*>(action))
        {
            return 1.0f;
        }

        if (dynamic_cast<AvoidAoeAction*>(action) ||
            IsHeldIllidanReach(botAI, illidan, action, phase))
        {
            return 0.0f;
        }

        // Flame tanks rely on standard movement to pick up their Flame if loose.
        Unit* flame = GetAssignedFlameOfAzzinoth(bot);
        return flame && flame->GetVictim() != bot ? 1.0f : 0.0f;
    }

    // The other tanks, main tank included, only wait out phase 2. They do not cast anything, not
    // even defensives or shouts.
    return dynamic_cast<IllidanStormragePositionAboveGrateAction*>(action) ||
        dynamic_cast<IllidanStormrageIsolateBotWithInfectionAction*>(action) ? 1.0f : 0.0f;
}

float IllidanStormrageControlMovementAndTargetingMultiplier::GetNonTankMovementValue(
    Unit* illidan, IllidanPhase phase, Action* action)
{
    if (IsDisperseOrTankFace(action) || dynamic_cast<FollowAction*>(action) ||
        dynamic_cast<FleeAction*>(action) || IsBlinkOrDisengage(bot, action))
    {
        return 0.0f;
    }

    bool const isPhaseMove = dynamic_cast<ReachTargetAction*>(action) ||
        dynamic_cast<SetBehindTargetAction*>(action) || dynamic_cast<AvoidAoeAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action);

    // Everyone waits at the landing stack while Illidan lands.
    if (phase == IllidanPhase::Landing)
        return isPhaseMove || IsHeldAtIllidanLandingStack(action) ? 0.0f : 1.0f;

    if (!isPhaseMove)
        return 1.0f;

    if (phase == IllidanPhase::Flying)
        return 0.0f;

    return IsHeldIllidanReach(botAI, illidan, action, phase) ? 0.0f : 1.0f;
}

// Near a new Shadowfiend, don't attack it, cast AoE, or heal. Switching targets is fine.
float IllidanStormrageHoldNearNewShadowfiendMultiplier::GetValueInEncounter(Action* action)
{
    // GetTarget returns the target that this action would switch from.
    if (dynamic_cast<IllidanStormrageAssignTargetPriorityAction*>(action))
        return 1.0f;

    auto castSpellAction = dynamic_cast<CastSpellAction*>(action);
    bool const isAttackAction = dynamic_cast<AttackAction*>(action);
    if (!castSpellAction && !isAttackAction)
        return 1.0f;

    // A DoT on an attacker picks its own target, possibly a Shadowfiend while Illidan is selected.
    Unit* target = castSpellAction && !IsAttackerDebuff(action) ?
        AI_VALUE(Unit*, "current target") : action->GetTarget();
    bool const isOnShadowfiend =
        target && target->GetEntry() == Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND);

    if (!isOnShadowfiend && !IsAoeAction(bot, action) &&
        !dynamic_cast<CastHealingSpellAction*>(action))
    {
        return 1.0f;
    }

    return IsNearNewParasiticShadowfiend(botAI) ? 0.0f : 1.0f;
}

// Guardians cannot be set passive like pets, so they are summoned only in phases 3 and 5 (to keep
// them from dying in phase 4 and to save the cooldown through phases 1 and 2), and not during any
// DPS hold, which otherwise lets Mirror Image and Army of the Dead through as buffs.
float IllidanStormrageHoldGuardianSummonsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsGuardianSummon(bot, action))
        return 1.0f;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return 1.0f;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (phase != IllidanPhase::Grounded && phase != IllidanPhase::Maiev)
        return 0.0f;

    return GetIllidanDpsHold(bot, illidan) == IllidanDpsHold::None ? 1.0f : 0.0f;
}

// Shamans do not set totems during phase changes until the tanks have aggro, so the ones they
// recalled are not set again at once. In phases 1, 3, and 5, they also do not set totems if they
// are closer to the infection position than their nearest totem. Without this multiplier, shamans
// will drop their totems at the infection position (and then drop them again after they return to
// their normal position).
float IllidanStormrageHoldTotemsMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN ||
        (!dynamic_cast<CastTotemAction*>(action) &&
         !dynamic_cast<CastCallOfTheElementsAction*>(action)))
    {
        return 1.0f;
    }

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return 1.0f;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (IsIllidanTankAggroPending(illidan, phase))
        return 0.0f;

    if (!IsIllidanHumanoid(phase))
        return 1.0f;

    float nearestTotem = std::numeric_limits<float>::max();
    bool hasTotem = false;
    for (uint8 slot = SUMMON_SLOT_TOTEM_FIRE; slot < MAX_TOTEM_SLOT; ++slot)
    {
        Creature* totem = bot->GetMap()->GetCreature(bot->m_SummonSlot[slot]);
        if (totem && totem->IsAlive())
        {
            nearestTotem = std::min(nearestTotem, bot->GetExactDist2d(totem));
            hasTotem = true;
        }
    }

    if (!hasTotem)
        return HasParasiticShadowfiend(bot) ? 0.0f : 1.0f;

    Position const infectionPosition =
        GetIllidanRecordedInfectionPosition(bot, *illidan, phase);
    return bot->GetExactDist2d(infectionPosition) < nearestTotem ? 0.0f : 1.0f;
}

float IllidanStormrageHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    bool const isHeal = dynamic_cast<CastHealingSpellAction*>(action);
    // Healing potions, healthstones, mana potions, and mana gems all cause threat.
    bool const isItem = dynamic_cast<UseItemAction*>(action);
    if (!isHeal && !isItem &&
        (!IsDpsHoldCandidate(bot, action) ||
         dynamic_cast<IllidanStormrageAssignTargetPriorityAction*>(action)))
    {
        return 1.0f;
    }

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return 1.0f;

    if (IsIllidanPickupPending(bot, illidan))
    {
        if (IsIllidanTank(bot))
            return 1.0f;

        if (isHeal || isItem)
            return 0.0f;

        Unit* target = action->GetTarget();
        bool const isAoe = action->getThreatType() == Action::ActionThreatType::Aoe;
        return IsIllidanPickupExemptTarget(target, isAoe) ? 1.0f : 0.0f;
    }

    if (isItem)
        return 1.0f;

    // Delegate any totem hold to IllidanStormrageHoldTotemsMultiplier.
    if (bot->getClass() == CLASS_SHAMAN &&
        (dynamic_cast<CastTotemAction*>(action) ||
         dynamic_cast<CastCallOfTheElementsAction*>(action)))
    {
        return 1.0f;
    }

    if (isHeal)
        return IsIllidanHealHeld(bot, illidan) ? 0.0f : 1.0f;

    if (GetIllidanPhase(illidan) == IllidanPhase::Flying)
    {
        if (!IsFlameOfAzzinothDpsHeld(illidan) || IsFlameOfAzzinothTank(bot))
            return 1.0f;

        Unit* target = action->GetTarget();
        bool const isOnFlame = target && target->GetEntry() == Id(BtNpcs::NPC_FLAME_OF_AZZINOTH);
        return isOnFlame ? GetDpsHoldValue(bot, action) : 1.0f;
    }

    if (GetIllidanDpsHold(bot, illidan) == IllidanDpsHold::None)
        return 1.0f;

    bool const isOnIllidan = AI_VALUE(Unit*, "current target") == illidan ||
        IsAttackerDebuff(action) ||
        (dynamic_cast<AttackAction*>(action) && action->GetTarget() == illidan);

    return isOnIllidan ? GetDpsHoldValue(bot, action) : 1.0f;
}

// The main tank is not tanking in phase 2 or phase 4.
float IllidanStormrageControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    Unit* illidan = GetEncounterBoss();
    if (!illidan)
        return 1.0f;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    return phase == IllidanPhase::Flying || phase == IllidanPhase::Demon ? 0.0f : 1.0f;
}

float IllidanStormrageDisableTankSoulshatterMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_WARLOCK)
        return 1.0f;

    if (!dynamic_cast<CastSoulshatterAction*>(action))
        return 1.0f;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon)
        return 1.0f;

    return IsIllidanWarlockTank(bot) ? 0.0f : 1.0f;
}

// While Shadow Demons are up, the only AoE allowed is Seed of Corruption, which has its own action.
float IllidanStormrageDisableAoeOnShadowDemonsMultiplier::GetValueInEncounter(Action* action)
{
    // Heals report AoE threat too.
    if (dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    if (!IsAoeAction(bot, action))
        return 1.0f;

    Unit* illidan = GetEncounterBoss();
    if (!illidan || GetIllidanPhase(illidan) != IllidanPhase::Demon)
        return 1.0f;

    return GetShadowDemons(bot).empty() ? 1.0f : 0.0f;
}

// Let the bot cast on a Shadow Demon or Shadowfiend even with the +threat strategy, which reads an
// add no tank has hit as 100% threat. The flag is set in a multiplier because +threat clears it on
// every action it checks.
float IllidanStormrageNeglectThreatOnAddsMultiplier::GetValueInEncounter(Action* action)
{
    if (action->getThreatType() == Action::ActionThreatType::None ||
        botAI->GetState() != BOT_STATE_COMBAT)
    {
        return 1.0f;
    }

    if (IsTargetingIllidanAdd(botAI))
        context->GetValue<bool>("neglect threat")->Set(true);

    return 1.0f;
}
