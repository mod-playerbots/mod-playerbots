/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TKMultipliers.h"
#include "ChooseTargetActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "EquipAction.h"
#include "FollowActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "PaladinActions.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "ShamanActions.h"
#include "TKActions.h"
#include "TKHelpers.h"
#include "UseItemAction.h"
#include "WarlockActions.h"
#include "WarriorActions.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace TkHelpers;
using namespace EncounterHelpers;

// Shared

float TempestKeepDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_TEMPEST_KEEP);
    if (!bossId)
        return 1.0f;

    TkBosses const bossInProgress = static_cast<TkBosses>(*bossId);
    Unit* boss = GetTkBoss(bot, bossInProgress);

    // A boss the bot can't find mid-encounter usually means the bot was just resurrected and isn't
    // on the boss's threat list yet, so hold cooldowns.
    if (!boss)
        return 0.0f;

    // Kael'thas: hold Bloodlust until phase 3 and other DPS cooldowns until phase 2. From 50%
    // health, hold them all until the first Gravity Lapse ends, and during each later one.
    if (bossInProgress == TkBosses::DATA_KAELTHAS_SUNSTRIDER)
    {
        uint32 const phase = GetKaelthasTkPhase(boss);
        bool const isBloodlust = bot->getClass() == CLASS_SHAMAN &&
            (dynamic_cast<CastBloodlustAction*>(action) ||
             dynamic_cast<CastHeroismAction*>(action));
        if (isBloodlust && phase == PHASE_WEAPONS)
            return 0.0f;

        if (phase == PHASE_FINAL)
            return ShouldHoldCooldownsForGravityLapse(boss) ? 0.0f : 1.0f;

        return phase == PHASE_SINGLE_ADVISOR || phase == PHASE_TRANSITION ? 0.0f : 1.0f;
    }

    // Bosses other than Kael'thas: hold DPS cooldowns until 95%, or 99% for Al'ar.
    float const holdHealthPct = bossInProgress == TkBosses::DATA_ALAR ?
        ALAR_DPS_COOLDOWN_HEALTH_PCT : BOSS_ENGAGED_HEALTH_PCT;
    return boss->GetHealthPct() > holdHealthPct ? 0.0f : 1.0f;
}

// Because "Tempest Keep keep tremor totem" sounds ridiculous.
float TempestKeepPreserveTremorTotemMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    // The totem bar has to keep Tremor Totem too, because Call of the Elements drops what it holds.
    if (!dynamic_cast<CastStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<SetStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<CastStoneskinTotemAction*>(action) &&
        !dynamic_cast<SetStoneskinTotemAction*>(action) &&
        !dynamic_cast<CastStoneclawTotemAction*>(action) &&
        !dynamic_cast<CastEarthbindTotemAction*>(action) &&
        !dynamic_cast<SetEarthbindTotemAction*>(action))
    {
        return 1.0f;
    }

    return IsTkFearCasterActive(bot) ? 0.0f : 1.0f;
}

// Trash

float BloodwarderMarshalAvoidWhirlwindMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action) && !IsKillingSpree(bot, action))
    {
        return 1.0f;
    }

    if (PlayerbotAI::IsTank(bot))
        return 1.0f;

    Unit* marshal = GetMarshalCastingWhirlwind(botAI);
    return marshal && bot->GetExactDist2d(marshal) <= MARSHAL_WHIRLWIND_HOLD_DISTANCE ? 0.0f : 1.0f;
}

// Al'ar <Phoenix God>

// Phase 1 positions are fixed, so block reaching targets, Blink, and Disengage. Block Killing Spree
// because it can cause rogues to fall off the platforms (directly behind Al'ar is off the platform
// edge, based on the tank positions). Block gap closers on Al'ar unless it is on a platform, so
// bots do not attempt to charge at the boss in flight.
float AlarSuppressGapClosersMultiplier::GetValueInEncounter(Action* action)
{
    bool const isBlockedMovement = dynamic_cast<ReachTargetAction*>(action) ||
        IsKillingSpree(bot, action) || IsBlinkOrDisengage(bot, action);

    if (!isBlockedMovement && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    Unit* alar = GetEncounterBoss();
    if (!alar || IsAlarInPhase2(alar->GetInstanceId()))
        return 1.0f;

    if (isBlockedMovement)
        return 0.0f;

    if (action->GetTarget() != alar)
        return 1.0f;

    int8 const currentLocationIndex = GetAlarCurrentLocationIndex(alar);
    return currentLocationIndex < PLATFORM_0_IDX ||
        currentLocationIndex > PLATFORM_3_IDX ? 0.0f : 1.0f;
}

// Bots never follow, flee, use the standard AoE avoidance, or spread out for disperse during Al'ar.
// Tanks turning Al'ar away and melee getting behind it are allowed in phase 2, when positions are
// no longer fixed.
float AlarControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        dynamic_cast<AvoidAoeAction*>(action))
    {
        return 0.0f;
    }

    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    if (!dynamic_cast<TankFaceAction*>(action) && !dynamic_cast<SetBehindTargetAction*>(action))
        return 0.0f;

    Unit* alar = GetEncounterBoss();
    return alar && IsAlarInPhase2(alar->GetInstanceId()) ? 1.0f : 0.0f;
}

float AlarDisableAssistTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    return dynamic_cast<TankAssistAction*>(action) || dynamic_cast<DpsAssistAction*>(action) ||
        dynamic_cast<DpsAoeAction*>(action) ? 0.0f : 1.0f;
}

// From 5% health in phase 1 until phase 2 starts, melee DPS make no moves but jumping down and
// moving away from Rebirth.
float AlarStayAwayFromRebirthMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AlarMoveAwayFromRebirthAction*>(action))
        return 1.0f;

    // Also don't block Flame Quills avoidance in case of bad timing for the transition.
    if (dynamic_cast<AlarJumpFromPlatformAction*>(action))
        return 1.0f;

    Unit* alar = GetEncounterBoss();
    if (!alar || IsAlarInPhase2(alar->GetInstanceId()))
        return 1.0f;

    Creature* alarCreature = alar->ToCreature();
    if (alarCreature && alarCreature->GetReactState() == REACT_PASSIVE)
        return 0.0f;

    return alar->GetHealthPct() <= ALAR_MELEE_JUMP_DOWN_HEALTH_PCT ? 0.0f : 1.0f;
}

float AlarControlTauntingMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsTauntAction(bot, action))
        return 1.0f;

    bool const isFirstAlarTank = IsFirstAlarTank(bot);

    if (!isFirstAlarTank && !IsSecondAlarTank(bot))
        return 1.0f;

    Unit* alar = GetEncounterBoss();
    if (!alar)
        return 1.0f;

    // Phase 2: do not taunt Al'ar when armor is melted.
    if (IsAlarInPhase2(alar->GetInstanceId()))
    {
        return bot->HasAura(Id(TkSpells::SPELL_MELT_ARMOR)) &&
            (AI_VALUE(Unit*, "current target") == alar ||
             action->GetTarget() == alar) ? 0.0f : 1.0f;
    }

    // Phase 1: only taunt when Al'ar is at an assigned platform.
    int8 const platformIndex = GetAlarPlatformIndex(alar);
    if (isFirstAlarTank)
        return platformIndex == PLATFORM_0_IDX || platformIndex == PLATFORM_2_IDX ? 1.0f : 0.0f;

    // Second Al'ar tank.
    return platformIndex == PLATFORM_1_IDX || platformIndex == PLATFORM_3_IDX ? 1.0f : 0.0f;
}

// In phase 1, melee shamans drop totems only up on the platforms. This keeps them from pointlessly
// dropping new totems after jumping off for Flame Quills.
float AlarDisableTotemsBelowPlatformsMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastTotemAction*>(action) &&
        !dynamic_cast<CastCallOfTheElementsAction*>(action))
    {
        return 1.0f;
    }

    if (!PlayerbotAI::IsMelee(bot) || IsAlarInPhase2(bot->GetInstanceId()))
        return 1.0f;

    return bot->GetPositionZ() > ALAR_PLATFORM_MIN_Z ? 1.0f : 0.0f;
}

// A paladin tank needs its mana for tanking, so do not let it heal from its non-combat engine. The
// ember tank drops to that engine between Embers in phase 1, because it can't target Al'ar. A druid
// has no use for its mana as a bear, so it may heal.
float AlarDisablePaladinTankHealingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_COMBAT || bot->getClass() != CLASS_PALADIN)
        return 1.0f;

    return dynamic_cast<CastHealingSpellAction*>(action) && PlayerbotAI::IsTank(bot) ? 0.0f : 1.0f;
}

// Void Reaver

float VoidReaverMaintainPositionsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    if (!dynamic_cast<SetBehindTargetAction*>(action))
        return 0.0f;

    std::vector<Position> const activeOrbs = GetActiveArcaneOrbs(bot->GetInstanceId());
    Unit* target = AI_VALUE(Unit*, "current target");
    if (activeOrbs.empty() || !target)
        return 1.0f;

    // Set behind moves the bot to the nearer of two points 108° to either side of its target's
    // facing, at its current distance from the target's center (half of melee range at least) less
    // its combat reach. A melee bot that just moved away from an orb mustn't go back into it, so
    // neither point may be within the orb's clearance.
    constexpr float behindOffset = 3.0f * M_PI / 5.0f;
    float const distance =
        std::max(bot->GetExactDist2d(target), bot->GetMeleeRange(target) / 2.0f) -
        bot->GetCombatReach();
    for (float const offset : { behindOffset, -behindOffset })
    {
        float const angle = target->GetOrientation() + offset;
        Position const point(
            target->GetPositionX() + distance * std::cos(angle),
            target->GetPositionY() + distance * std::sin(angle), target->GetPositionZ());
        if (IsNearArcaneOrb(point, activeOrbs, ARCANE_ORB_CLEARANCE))
            return 0.0f;
    }

    return 1.0f;
}

// High Astromancer Solarian

float HighAstromancerSolarianDisableMeleeTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    if (!dynamic_cast<TankAssistAction*>(action) && !dynamic_cast<DpsAssistAction*>(action) &&
        !dynamic_cast<DpsAoeAction*>(action))
    {
        return 1.0f;
    }

    Unit* astromancer = GetEncounterBoss();
    if (!astromancer)
        return 1.0f;

    if (IsSolarianTank(bot))
        return IsSolarianVanished(astromancer) ? 1.0f : 0.0f;

    return GetTkAdds(botAI, TkNpcs::NPC_SOLARIUM_PRIEST).empty() ? 1.0f : 0.0f;
}

float HighAstromancerSolarianWrathStayAwayMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) && !IsKillingSpree(bot, action) &&
        !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<HighAstromancerSolarianMoveAwayFromGroupAction*>(action))
    {
        return 1.0f;
    }

    return HasWrathOfTheAstromancer(bot) ? 0.0f : 1.0f;
}

// Kael'thas Sunstrider <Lord of the Blood Elves>

// In phase 1, DPS hold their attacks and don't move into melee or spell range from when each
// advisor activates until a few seconds after it first takes damage. That keeps them out of
// Sanguinar's fear and Telonicus's Bombs while their tanks pick them up, and lets Capernian's
// warlock tank build threat.
float KaelthasSunstriderHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) && !dynamic_cast<ReachMeleeAction*>(action) &&
        !dynamic_cast<ReachSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<CastFearWardOnMainTankAction*>(action) ||
        dynamic_cast<KaelthasSunstriderAssignAdvisorDpsPriorityAction*>(action))
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    return kaelthas && IsKaelthasAdvisorDpsHoldActive(botAI, kaelthas) ?
        GetDpsHoldValue(bot, action) : 1.0f;
}

// Bots can attack Thaladred from where they wait but can't move in on him. Pets can go right in
// because he never targets them.
float KaelthasSunstriderWaitForThaladredToApproachMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) && !IsKillingSpree(bot, action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<KaelthasSunstriderMoveToApproachWaitingPositionAction*>(action) ||
        dynamic_cast<KaelthasSunstriderKiteThaladredAction*>(action) ||
        dynamic_cast<KaelthasSunstriderRangedMoveAwayFromThaladredAction*>(action))
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    return kaelthas && ShouldWaitForThaladredToApproach(kaelthas) ? 0.0f : 1.0f;
}

float KaelthasSunstriderKiteThaladredMultiplier::GetValueInEncounter(Action* action)
{
    bool const isMovementAction = dynamic_cast<MovementAction*>(action);

    // When gazed by Thaladred, melee can only kite, use a speed boost, call Attack to stay in the
    // combat engine, or break Sanguinar's fear.
    if (PlayerbotAI::IsMelee(bot))
    {
        if (!isMovementAction && !dynamic_cast<CastSpellAction*>(action))
            return 1.0f;

        if (dynamic_cast<CastWillOfTheForsakenAction*>(action) ||
            dynamic_cast<CastEveryManForHimselfAction*>(action) ||
            (bot->getClass() == CLASS_WARRIOR && dynamic_cast<CastBerserkerRageAction*>(action)))
        {
            return 1.0f;
        }
    }
    // For ranged, block movement (other than kiting) but allow casting generally, excluding threat
    // drop spells (they make Thaladred switch immediately to another player) and survivability
    // spells (using them wastes the cooldowns because Thaladred is not supposed to catch the bot).
    else
    {
        switch (bot->getClass())
        {
            case CLASS_DRUID:
            {
                if (!isMovementAction && !dynamic_cast<CastBarkskinAction*>(action))
                    return 1.0f;
                break;
            }
            case CLASS_HUNTER:
            {
                if (!isMovementAction && !dynamic_cast<CastFeignDeathAction*>(action) &&
                    !dynamic_cast<CastDeterrenceAction*>(action))
                {
                    return 1.0f;
                }
                break;
            }
            case CLASS_MAGE:
            {
                if (!isMovementAction && !dynamic_cast<CastIceBlockAction*>(action) &&
                    !dynamic_cast<CastInvisibilityAction*>(action) &&
                    !dynamic_cast<CastMirrorImageAction*>(action))
                {
                    return 1.0f;
                }
                break;
            }
            case CLASS_PALADIN:
            {
                if (!isMovementAction && !dynamic_cast<CastDivineShieldAction*>(action) &&
                    !dynamic_cast<CastDivineProtectionAction*>(action))
                {
                    return 1.0f;
                }
                break;
            }
            case CLASS_PRIEST:
            {
                if (!isMovementAction && !dynamic_cast<CastFadeAction*>(action) &&
                    !dynamic_cast<CastDispersionAction*>(action))
                {
                    return 1.0f;
                }
                break;
            }
            case CLASS_SHAMAN:
            {
                if (!isMovementAction)
                    return 1.0f;
                break;
            }
            case CLASS_WARLOCK:
            {
                if (!isMovementAction && !dynamic_cast<CastSoulshatterAction*>(action))
                    return 1.0f;
                break;
            }
            default:
                return 1.0f;
        }
    }

    // Thaladred picks his first target right as he activates, before that bot can target him. If
    // AttackAction were blocked, the bot couldn't attack him until he picked somebody else.
    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<KaelthasSunstriderKiteThaladredAction*>(action))
    {
        return 1.0f;
    }

    // At critical health, Thaladred has probably cornered the bot and is about to kill it. He would
    // then switch to another player anyway, so the bot may as well save itself with an immunity.
    bool const isImmunity =
        (bot->getClass() == CLASS_MAGE && dynamic_cast<CastIceBlockAction*>(action)) ||
        (bot->getClass() == CLASS_PALADIN && dynamic_cast<CastDivineShieldAction*>(action));
    if (isImmunity &&
        AI_VALUE2(uint8, "health", "self target") < sPlayerbotAIConfig.CriticalHealth)
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    return kaelthas && ShouldKiteThaladred(bot, kaelthas) ? 0.0f : 1.0f;
}

// Until Thaladred dies in phase 3, bots save speed boosts to get away from him, which they do
// through KaelthasSunstriderUseSpeedBoostAction. From 50% health, they save them until the first
// Gravity Lapse ends, and during each later one, as with DPS cooldowns. Warp Slicer procs Speed
// Infusion (36479), which increases run speed by 50% for 30s and doesn't stack with Sprint, so
// rogues wait for it to end.
float KaelthasSunstriderSaveSpeedBoostsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSprintAction*>(action) && !dynamic_cast<CastDashAction*>(action) &&
        !dynamic_cast<CastSpiritWalkAction*>(action))
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    if (bot->HasAura(Id(TkSpells::SPELL_SPEED_INFUSION)))
        return 0.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase == PHASE_NONE)
        return 1.0f;

    if (phase == PHASE_FINAL)
        return ShouldHoldCooldownsForGravityLapse(kaelthas) ? 0.0f : 1.0f;

    return phase == PHASE_ALL_ADVISORS &&
        !GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER) ? 1.0f : 0.0f;
}

float KaelthasSunstriderControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    return phase != PHASE_NONE && phase != PHASE_FINAL ? 0.0f : 1.0f;
}

float KaelthasSunstriderDisableWarlockTankSoulshatterMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSoulshatterAction*>(action) || !IsCapernianTank(bot))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase != PHASE_SINGLE_ADVISOR && phase != PHASE_ALL_ADVISORS)
        return 1.0f;

    return IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN)) ?
        0.0f : 1.0f;
}

// In phase 1, while Capernian is active, bots don't make standard moves or move to reach spells.
// Only attack actions and the spread from Capernian move them, and the warlock tank may also move
// into range of her until it can reach her with Searing Pain.
float KaelthasSunstriderKeepDistanceFromCapernianMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction*>(action))
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    if (GetKaelthasTkPhase(kaelthas) != PHASE_SINGLE_ADVISOR)
        return 1.0f;

    Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
    if (!IsAdvisorActive(capernian))
        return 1.0f;

    if (IsCapernianTank(bot) && dynamic_cast<ReachSpellAction*>(action) &&
        action->GetTarget() == capernian)
    {
        uint32 const searingPain = AI_VALUE2(uint32, "spell id", "searing pain");
        return IsInSpellReach(bot, capernian, searingPain) ? 0.0f : 1.0f;
    }

    return 0.0f;
}

// Melee have nothing to do while Capernian is active in phase 1. Keeping them from targeting her
// leaves them in their non-combat engines, so they can rebuff.
float KaelthasSunstriderKeepMeleeOffCapernianMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<AttackAction*>(action))
        return 1.0f;

    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas || GetKaelthasTkPhase(kaelthas) != PHASE_SINGLE_ADVISOR)
        return 1.0f;

    return IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN)) ?
        0.0f : 1.0f;
}

// Until the transition into phase 3 ends, the main tank holds Devastation away from the raid and
// must not pull any other weapon to it. It may taunt the axe back, but it uses no AoE taunt or AoE
// threat.
float KaelthasSunstriderManageWeaponTankingMultiplier::GetValueInEncounter(Action* action)
{
    bool const isTaunt = IsTauntAction(bot, action);
    if (!isTaunt && !IsAoeThreatAction(bot, action))
        return 1.0f;

    if (!IsKaelthasTank(bot))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase != PHASE_WEAPONS && phase != PHASE_TRANSITION)
        return 1.0f;

    // Challenging Shout and Challenging Roar target the axe but taunt every weapon nearby.
    if (isTaunt && !dynamic_cast<CastChallengingShoutAction*>(action) &&
        !dynamic_cast<CastChallengingRoarAction*>(action))
    {
        Unit* target = action->GetTarget();
        if (target && target->GetEntry() == Id(TkNpcs::NPC_DEVASTATION))
            return 1.0f;
    }

    return 0.0f;
}

// Looting an item makes bots equip every upgrade in their bags (Playerbots.AutoEquipUpgradeLoot, on
// by default). The upgrade check may rate another weapon above a legendary weapon, so bots don't
// change gear on their own during the Kael fight.
float KaelthasSunstriderSuppressEquipUpgradeMultiplier::GetValueInEncounter(Action* action)
{
    return dynamic_cast<EquipUpgradeAction*>(action) ||
        dynamic_cast<EquipUpgradesPacketAction*>(action) ? 0.0f : 1.0f;
}

// Once Kael joins the fight, bots do not put DoTs on enemies other than their target, because
// Phoenixes kill themselves and the raid kills Phoenix Eggs in priority order.
float KaelthasSunstriderManageAssistTargetingMultiplier::GetValueInEncounter(Action* action)
{
    bool const isDpsTargeting =
        dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<DpsAoeAction*>(action);
    bool const isAttackerDebuff = dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnMeleeAttackerAction*>(action);
    if (!isDpsTargeting && !isAttackerDebuff && !dynamic_cast<TankAssistAction*>(action))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase == PHASE_NONE)
        return 1.0f;

    if (isDpsTargeting)
        return 0.0f;

    if (isAttackerDebuff)
        return phase == PHASE_FINAL ? 0.0f : 1.0f;

    // During his scene at 50% health, Kael drops every attacker and can't be attacked or selected,
    // so tanks stay off assist then, even in their non-combat engines.
    if (botAI->GetState() == BOT_STATE_NON_COMBAT &&
        !(phase == PHASE_FINAL && kaelthas->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE)))
    {
        return 1.0f;
    }

    // TankAssistAction: all tanks are blocked during advisor and final phases.
    if (phase == PHASE_SINGLE_ADVISOR || phase == PHASE_ALL_ADVISORS || phase == PHASE_FINAL)
        return 0.0f;

    // Only the main tank's tank assist is blocked during the weapons and transition phases.
    return IsKaelthasTank(bot) ? 0.0f : 1.0f;
}

// Bots without a target drop to their non-combat engines, where DPS and tanks would waste mana on
// healing. Cat druids are exempted since they do not need their mana (bears don't either, but they
// stay in form to always be ready to pick up their target). As usual, check the strategy because
// checking the spec is very expensive.
float KaelthasSunstriderDisableNonHealerHealingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() != BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    if (PlayerbotAI::IsHeal(bot))
        return 1.0f;

    return bot->getClass() == CLASS_DRUID && botAI->HasStrategy("cat", BOT_STATE_COMBAT) ?
        1.0f : 0.0f;
}

// Bear tanks stay in form for the whole encounter, or the next enemy may get to somebody else while
// they shift. Nearly every spell a druid casts from its non-combat engine takes it out of form.
float KaelthasSunstriderKeepBearTanksInFormMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsBearTank(botAI) || botAI->GetState() != BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!dynamic_cast<CastSpellAction*>(action) || dynamic_cast<CastDireBearFormAction*>(action) ||
        dynamic_cast<CastBearFormAction*>(action))
    {
        return 1.0f;
    }

    return 0.0f;
}

float KaelthasSunstriderDisableDisperseAndTankFaceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action) && !IsBlinkOrDisengage(bot, action))
        return 1.0f;

    // Tank face is deliberately not exempted. Tanks have fixed positions in most phases. They don't
    // in the weapons phase, but with the axe using Whirlwind and the bow blinking around, trying to
    // turn weapons away from the raid causes more trouble than it prevents.
    return dynamic_cast<SetBehindTargetAction*>(action) ? 1.0f : 0.0f;
}

// Bots have no target while they wait for the next enemy in phase 1, for advisors to revive in
// phase 3, or for Kael to finish his scene at 50% health. That puts them in their non-combat
// engines, which is fine in this case, but they should not follow the master or loot.
float KaelthasSunstriderStayAtWaitingPositionMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<FollowAction*>(action) && !dynamic_cast<MoveToLootAction*>(action))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    return GetKaelthasNextEnemy(botAI, kaelthas) != KaelthasNextEnemy::None ||
        ShouldWaitForThaladredToRevive(botAI, kaelthas) ? 0.0f : 1.0f;
}

// In phase 3, the tank healers, and the advisor tanks until the advisors revive, move only through
// their phase 3 action. Tank healers can still pick targets and run from Thaladred.
float KaelthasSunstriderPrepareForPhase3Multiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<KaelthasSunstriderHandleAdvisorRolesInPhase3Action*>(action))
        return 1.0f;

    // Without a target, a healer would drop to its non-combat engine, which lacks many heals as it
    // is intended only to top players off between pulls.
    if ((dynamic_cast<AttackAction*>(action) ||
         dynamic_cast<KaelthasSunstriderKiteThaladredAction*>(action)) &&
        PlayerbotAI::IsHeal(bot))
    {
        return 1.0f;
    }

    Unit* kaelthas = GetEncounterBoss();
    return kaelthas && ShouldHoldPhase3Position(bot, kaelthas) ? 0.0f : 1.0f;
}

float KaelthasSunstriderSuppressAssistTankPullThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    return kaelthas && IsKaelthasAssistTankPullHoldActive(bot, kaelthas) ? 0.0f : 1.0f;
}

// Sanguinar and Telonicus revive where they fell in phase 1, which can be close together. Their
// tanks use no AoE threat near the other tank's advisor, so that each tank keeps its own advisor.
float KaelthasSunstriderSuppressAdvisorTankAoeThreatMultiplier::GetValueInEncounter(Action* action)
{
    // While Berserk is active, Mangle (Bear) hits up to 3 targets.
    bool const isChainedMangle =
        dynamic_cast<CastMangleBearAction*>(action) && botAI->HasAura("berserk", bot);
    if (!isChainedMangle && !IsAoeThreatAction(bot, action))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas || GetKaelthasTkPhase(kaelthas) != PHASE_ALL_ADVISORS)
        return 1.0f;

    TkNpcs otherAdvisorEntry;
    if (IsKaelthasTank(bot))
        otherAdvisorEntry = TkNpcs::NPC_MASTER_ENGINEER_TELONICUS;
    else if (IsTelonicusTank(bot))
        otherAdvisorEntry = TkNpcs::NPC_LORD_SANGUINAR;
    else
        return 1.0f;

    Unit* otherAdvisor = GetKaelthasAdvisor(bot, otherAdvisorEntry);
    if (!IsAdvisorActive(otherAdvisor))
        return 1.0f;

    auto const isNearOtherAdvisor = [otherAdvisor](Unit* unit)
    {
        return unit && unit->GetDistance(otherAdvisor) < ADVISOR_AOE_THREAT_CLEARANCE;
    };

    // Berserk targets the bot, but the Mangles it enables jump from the bot's target.
    return isNearOtherAdvisor(bot) || isNearOtherAdvisor(action->GetTarget()) ||
        isNearOtherAdvisor(AI_VALUE(Unit*, "current target")) ? 0.0f : 1.0f;
}

// Only the legendary weapons can be taunted, and tanks hold them until the transition into phase 3
// ends. Kael, his advisors, and Phoenixes are immune.
float KaelthasSunstriderDisableUselessTauntsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsTauntAction(bot, action))
        return 1.0f;

    // A bot that was just resurrected may not be on Kael's threat list yet. Until it is, it can't
    // find him or tell the phase, so let it taunt in case the weapons are up.
    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas)
        return 1.0f;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    return phase == PHASE_WEAPONS || phase == PHASE_TRANSITION ? 1.0f : 0.0f;
}

float KaelthasSunstriderStaySpreadDuringGravityLapseMultiplier::GetValueInEncounter(Action* action)
{
    // After Gravity Lapse, bots don't do anything until they land, except charge, because players
    // can charge in midair too.
    if (!bot->HasAura(Id(TkSpells::SPELL_GRAVITY_LAPSE_AURA)))
    {
        bool const isDropping =
            bot->HasUnitMovementFlag(MOVEMENTFLAG_FALLING) && bot->IsOnParabolicSpline();
        if (!isDropping && !bot->IsFlying())
            return 1.0f;

        Unit* kaelthas = GetEncounterBoss();
        if (!kaelthas || kaelthas->GetHealthPct() > KAELTHAS_GRAVITY_LAPSE_PHASE_HEALTH_PCT)
            return 1.0f;

        return dynamic_cast<KaelthasSunstriderSpreadOutInMidairAction*>(action) ||
            (isDropping && dynamic_cast<CastReachTargetSpellAction*>(action)) ? 1.0f : 0.0f;
    }

    // Using an item, such as a potion, stops a moving bot, which would cut its knockback short.
    if (bot->IsOnParabolicSpline() && dynamic_cast<UseItemAction*>(action))
        return 0.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) && !IsKillingSpree(bot, action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action))
        return 1.0f;

    return dynamic_cast<KaelthasSunstriderSpreadOutInMidairAction*>(action) ? 1.0f : 0.0f;
}

float KaelthasSunstriderHoldMeleeNearHazardsMultiplier::GetValueInEncounter(Action* action)
{
    bool const isChargeOrKillingSpree =
        dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action);
    // Don't exempt set behind, which could take melee DPS that got clear of a Flame Strike back in.
    if (!isChargeOrKillingSpree && !dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<SetBehindTargetAction*>(action))
    {
        return 1.0f;
    }

    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    Unit* kaelthas = GetEncounterBoss();
    if (!kaelthas || GetKaelthasTkPhase(kaelthas) != PHASE_FINAL)
        return 1.0f;

    // For 6s after Gravity Lapse ends, Nether Vapors have not yet despawned, so melee stays back.
    if (ShouldHoldMeleeForNetherVapor(botAI, kaelthas))
        return 0.0f;

    // Tanks can run toward a target near a Flame Strike, because they avoid it on the way, but
    // nobody can avoid it in the middle of a charge.
    if (isChargeOrKillingSpree && CouldLandInFlameStrike(bot, action->GetTarget()))
        return 0.0f;

    return PlayerbotAI::IsDps(bot) &&
        GetNearestFlameStrikeInRadius(bot, FLAME_STRIKE_HOLD_DISTANCE) ? 0.0f : 1.0f;
}
