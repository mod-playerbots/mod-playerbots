/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonVetoes.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonStars.h"
#include "AlgalonTanks.h"
#include "AlgalonTargets.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "ReachTargetActions.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <limits>
#include <unordered_map>

namespace UldAlgalon
{
namespace
{
constexpr float SET_BEHIND_SPOT_ANGLE = 3.0f * static_cast<float>(M_PI) / 5.0f;

SpellInfo const* SpellOf(Player* bot, Action* action)
{
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    uint32 const spellId = cast ? SpellIdOf(bot, cast->getSpell().c_str()) : 0;
    return spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
}

bool CastsPositiveSpell(Player* bot, Action* action)
{
    SpellInfo const* info = SpellOf(bot, action);
    return info && info->IsPositive();
}

bool MostlyPeriodic(SpellInfo const* info, Player* caster)
{
    if (!info || info->IsChanneled())
        return false;

    int32 const duration = info->GetMaxDuration();
    float periodic = 0.0f;
    float direct = 0.0f;
    for (SpellEffectInfo const& effect : info->Effects)
    {
        if (effect.Effect == SPELL_EFFECT_SCHOOL_DAMAGE)
            direct += static_cast<float>(effect.CalcValue(caster));

        if (effect.Effect != SPELL_EFFECT_APPLY_AURA)
            continue;

        if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE_PERCENT)
            return true;

        if (effect.ApplyAuraName != SPELL_AURA_PERIODIC_DAMAGE && effect.ApplyAuraName != SPELL_AURA_PERIODIC_LEECH)
            continue;

        if (duration <= 0 || effect.Amplitude <= 0)
            return true;

        periodic += static_cast<float>(effect.CalcValue(caster)) * static_cast<float>(duration / effect.Amplitude);
    }

    return periodic > direct;
}

AlgalonStarSpell StarSpellOf(Player* bot, Action* action)
{
    SpellInfo const* info = SpellOf(bot, action);
    return {info, MostlyPeriodic(info, bot),
            info && info->IsChanneled() &&
                (info->HasAura(SPELL_AURA_PERIODIC_DAMAGE) || info->HasAura(SPELL_AURA_PERIODIC_LEECH))};
}

AlgalonAim AimOf(Player* bot, Action* action)
{
    AlgalonAim aim;
    CastSpellAction* spell = dynamic_cast<CastSpellAction*>(action);
    if (dynamic_cast<MeleeAction*>(action) ||
        (ClassifyAction(bot, action) & RaidEncounterRules::Family::PetAttack))
        aim.aimed = true;
    else if (spell && !dynamic_cast<CastHealingSpellAction*>(action))
        aim.aimed = aim.ownTarget =
            spell->GetTargetName() == "current target" || !CastsPositiveSpell(bot, action);

    return aim;
}

AlgalonReserve ReserveOf(Player* bot, Action* action)
{
    std::string const& name = action->getName();
    AlgalonReserve reserve;
    reserve.dispersion = name == "dispersion";
    reserve.layOnHands = name == "lay on hands" || name == "lay on hands on party";
    reserve.own = name == "lay on hands" || IsHeldTankDefensive(name);
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (cast && (reserve.dispersion || reserve.layOnHands || reserve.own || name == "pain suppression" ||
                 name == "guardian spirit on party"))
        reserve.spellId = SpellIdOf(bot, cast->getSpell().c_str());

    return reserve;
}

AlgalonHeal HealOf(Action* action)
{
    if (dynamic_cast<CastAoeHealSpellAction*>(action))
        return AlgalonHeal::Party;

    return dynamic_cast<CastHealingSpellAction*>(action) || dynamic_cast<ReachPartyMemberToHealAction*>(action)
               ? AlgalonHeal::Targeted
               : AlgalonHeal::None;
}

AlgalonSplash SplashOf(Player* bot, Action* action)
{
    static std::unordered_map<std::string, AlgalonSplash> const named = {
        {"starfall", AlgalonSplash::Always},
        {"blade flurry", AlgalonSplash::Always},
        {"sweeping strikes", AlgalonSplash::Always},
        {"bladestorm", AlgalonSplash::Always},
        {"explosive trap", AlgalonSplash::Always},
        {"fire elemental totem", AlgalonSplash::Always},
        {"fire elemental totem melee", AlgalonSplash::Always},
        {"consecration", AlgalonSplash::GroundAtBot},
        {"magma totem", AlgalonSplash::GroundAtBot},
        {"death and decay", AlgalonSplash::GroundAtTarget},
        {"blizzard", AlgalonSplash::GroundAtTarget},
        {"flamestrike", AlgalonSplash::GroundAtTarget},
        {"hurricane", AlgalonSplash::GroundAtTarget},
        {"rain of fire", AlgalonSplash::GroundAtTarget},
        {"volley", AlgalonSplash::GroundAtTarget},
        {"living bomb", AlgalonSplash::GroundAtTarget},
        {"living bomb on attackers", AlgalonSplash::GroundAtTarget},
        {"maul", AlgalonSplash::Cleave},
        {"mangle (bear)", AlgalonSplash::BerserkCleave},
        {"hammer of the righteous", AlgalonSplash::Near},
        {"avenger's shield", AlgalonSplash::Near},
        {"revenge", AlgalonSplash::Near},
        {"seed of corruption", AlgalonSplash::Near},
        {"mind sear", AlgalonSplash::Near},
        {"corpse explosion", AlgalonSplash::Near},
    };
    std::string const& name = action->getName();
    auto const found = named.find(name);
    if (found != named.end())
        return found->second;

    bool const splashes =
        MULTI_TARGET_ACTIONS.count(name) ||
        (!dynamic_cast<CastHealingSpellAction*>(action) && !CastsPositiveSpell(bot, action) &&
         (action->getThreatType() == Action::ActionThreatType::Aoe || SpellSplashes(AiOf(bot), action)));
    return splashes ? AlgalonSplash::Near : AlgalonSplash::None;
}
}

bool AlgalonGuardsTarget(Player* bot, Action* action, RaidActionCache<AlgalonAim>& known)
{
    AlgalonAim& aim = known.Get(action, [&] { return AimOf(bot, action); });
    Unit* target = !aim.aimed ? nullptr : aim.ownTarget ? action->GetTarget() : CurrentTargetOf(bot);
    if (!target)
        return false;

    switch (target->GetEntry())
    {
        case PB_NPC_COLLAPSING_STAR:
        {
            AlgalonStarSpell const& spell = Once(aim.onStar, [&] { return StarSpellOf(bot, action); });
            if (spell.lingers || (spell.drains && IsAlgalonUnderStar(bot, target)))
                return true;

            if (spell.info && !spell.info->IsChanneled() && !spell.info->IsAutoRepeatRangedSpell() &&
                !spell.info->CalcCastTime(bot) && IsAlgalonFinishing(bot, target))
                return true;

            [[fallthrough]];
        }
        case PB_NPC_ALGALON:
        case PB_NPC_LIVING_CONSTELLATION:
        case PB_NPC_UNLEASHED_DARK_MATTER:
            return !AlgalonMayDamage(bot, target);
        default:
            return false;
    }
}

bool AlgalonReservesCooldown(Player* bot, Action* action, RaidActionCache<AlgalonReserve>& known)
{
    AlgalonReserve const& reserve = known.Get(action, [&] { return ReserveOf(bot, action); });
    if (!reserve.spellId || !AlgalonEngaged(bot))
        return false;

    bool const swapTank = IsAlgalonSwapTank(bot);
    if (reserve.own && !swapTank)
        return false;

    int32 const untilHit = AlgalonMsToBigBangHit(bot);
    auto const backAfter = [&](int32 ms)
    { return untilHit == 0 || EncounterHelpers::SpellCooldownMs(bot, reserve.spellId) > ms; };
    if (reserve.dispersion)
        return backAfter(untilHit - ULDUAR_ALGALON_SOAK_DISPERSION_MS);

    if (AlgalonDispersionSoak(bot))
    {
        Player* holder = GetAlgalonBossTank(bot);
        if (reserve.own)
            return bot == holder;

        Unit* target = action->GetTarget();
        Player* player = target ? target->ToPlayer() : nullptr;
        return !player || player == holder || !IsAlgalonSwapTank(player);
    }

    Player* lone = AlgalonBigBangCasting(bot) ? nullptr : AlgalonLoneHolder(bot);
    if (lone && lone == (reserve.own ? bot : action->GetTarget()))
        return false;

    return (reserve.layOnHands && swapTank) || backAfter(untilHit);
}

bool AlgalonCastsTooLong(Player* bot, Action* action, RaidActionCache<SpellInfo const*>& known)
{
    if (!AlgalonBigBangLatched(bot))
        return false;

    SpellInfo const* info = known.Get(action, [&] { return SpellOf(bot, action); });
    int32 const slack = info ? AlgalonHideSlackMs(bot) : std::numeric_limits<int32>::max();
    if (slack == std::numeric_limits<int32>::max())
        return false;

    int32 const castMs = info->IsChanneled() ? info->GetDuration() : static_cast<int32>(info->CalcCastTime(bot));
    return castMs + ULDUAR_ALGALON_HIDE_CAST_SLACK_MS > slack;
}

bool AlgalonHealsAstray(Player* bot, Action* action, RaidActionCache<AlgalonHeal>& known)
{
    AlgalonHeal const heal = known.Get(action, [action] { return HealOf(action); });
    if (heal == AlgalonHeal::None || !IsAlgalonTankHealer(bot))
        return false;

    Unit* target = heal == AlgalonHeal::Targeted ? action->GetTarget() : nullptr;
    if (heal == AlgalonHeal::Targeted && (!target || target == bot))
        return false;

    Player* player = target ? target->ToPlayer() : nullptr;
    return !player || !IsAlgalonSwapTank(player);
}

bool AlgalonSplashesStar(Player* bot, Action* action, RaidActionCache<AlgalonSplash>& known)
{
    AlgalonSplash const splash = known.Get(action, [&] { return SplashOf(bot, action); });
    if (splash == AlgalonSplash::None || !AlgalonEngaged(bot))
        return false;

    if (splash == AlgalonSplash::Always)
        return AlgalonInPhaseOne(bot);

    if (!AlgalonAliveStarCount(bot))
        return false;

    Unit* target = CurrentTargetOf(bot);
    auto const starBy = [&](Unit* around, float radius)
    { return around && AlgalonStarWithin(bot, around->GetPosition(), radius, GuidOf(target)); };
    switch (splash)
    {
        case AlgalonSplash::GroundAtBot:
            return starBy(bot, ULDUAR_ALGALON_GROUND_SPLASH_RADIUS);
        case AlgalonSplash::GroundAtTarget:
            return starBy(target, ULDUAR_ALGALON_GROUND_SPLASH_RADIUS);
        case AlgalonSplash::BerserkCleave:
            return bot->HasAura(SPELL_ALGALON_DRUID_BERSERK) && starBy(bot, ULDUAR_ALGALON_BEAR_CLEAVE_RADIUS);
        case AlgalonSplash::Cleave:
            return starBy(bot, ULDUAR_ALGALON_BEAR_CLEAVE_RADIUS);
        default:
            return starBy(bot, ULDUAR_ALGALON_SPLASH_RADIUS) ||
                   (target && starBy(target, std::max(ULDUAR_ALGALON_SPLASH_RADIUS, ULDUAR_ALGALON_SPLASH_PAST_REACH +
                                                                                        target->GetCombatReach())));
    }
}

bool AlgalonWalksIntoField(Player* bot, Action* action, RaidSplashCache& /*known*/)
{
    if (!AlgalonHoleNear(bot, ULDUAR_ALGALON_SCAN_RADIUS) || !AlgalonEngaged(bot) || AlgalonShouldRunForShelter(bot))
        return false;

    std::string const& name = action->getName();
    bool const behind = name == "set behind" || name == "rear flank";
    PlayerbotAI* botAI = AiOf(bot);
    Unit* target = botAI->GetAiObjectContext()
                       ->GetValue<Unit*>(behind ? "current target" : action->GetTargetName())
                       ->Get();
    if (!target)
        return false;

    auto const enters = [&](float angle, float yards)
    {
        return AlgalonWalkEntersField(bot, SpotAt(*target, angle, yards),
                                      IsAlgalonPhased(bot) ? ULDUAR_ALGALON_HOLE_EXIT_RADIUS
                                                           : ULDUAR_ALGALON_FIELD_STAND_CLEARANCE);
    };
    if (behind)
    {
        float const yards = EncounterHelpers::GetSetBehindRadius(bot, target);
        float const facing = target->GetOrientation();
        return enters(Position::NormalizeOrientation(facing + SET_BEHIND_SPOT_ANGLE), yards) ||
               enters(Position::NormalizeOrientation(facing - SET_BEHIND_SPOT_ANGLE), yards);
    }

    bool const melee = name == "reach melee" || dynamic_cast<CastReachTargetSpellAction*>(action);
    float const range = melee ? bot->GetMeleeRange(target)
                              : botAI->GetRange(dynamic_cast<ReachPartyMemberToHealAction*>(action) ? "heal" : "spell");
    return bot->GetExactDist2d(target) > range && enters(target->GetAngle(bot), range);
}

bool AlgalonPatientInOtherPhase(Player* bot, Action* action, RaidSplashCache& /*known*/)
{
    Unit* patient = AlgalonEngaged(bot) ? action->GetTarget() : nullptr;
    return patient && !patient->InSamePhase(bot);
}

bool AlgalonHeldInField(Player* bot, Action* action, RaidSplashCache& /*known*/)
{
    return IsAlgalonPhased(bot) && action->getName() != "algalon leave black hole action" &&
           AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS);
}
}
