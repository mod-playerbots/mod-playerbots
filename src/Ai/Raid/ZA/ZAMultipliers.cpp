/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZAMultipliers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "PaladinActions.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "ShamanActions.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ZAActions.h"
#include "ZAHelpers.h"
#include <optional>

using namespace ZaHelpers;
using namespace EncounterHelpers;

namespace
{

// CombatFormationMoveAction is the parent of SetBehindTargetAction, which circles around targets
// when they are near, even if the bot is otherwise held in position.
bool IsApproachMovement(Player* bot, Action* action)
{
    return dynamic_cast<ReachTargetAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action) ||
        dynamic_cast<CombatFormationMoveAction*>(action) || IsKillingSpree(bot, action);
}

bool IsHazardousMovement(Player* bot, Action* action)
{
    return (dynamic_cast<MovementAction*>(action) && !dynamic_cast<AttackAction*>(action)) ||
        dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action) ||
        IsBlinkOrDisengage(bot, action);
}

// Only harmful spells in the magic damage class can be reflected, unless they're flagged otherwise.
// Melee abilities, hunter shots, Judgements, and ground AoEs like Blizzard all go through.
bool IsReflectable(SpellInfo const* spell)
{
    return spell && spell->DmgClass == SPELL_DAMAGE_CLASS_MAGIC && !spell->IsPositive() &&
        !spell->HasAttribute(SPELL_ATTR0_IS_ABILITY) &&
        !spell->HasAttribute(SPELL_ATTR1_NO_REFLECTION);
}

}

// Shared

float ZulAmanDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_ZUL_AMAN);
    if (!bossId)
        return 1.0f;

    // A boss the bot can't find mid-encounter usually means the bot was just resurrected and isn't
    // on the boss's threat list yet, so hold cooldowns.
    ZaBosses const bossInProgress = static_cast<ZaBosses>(*bossId);
    Unit* boss = GetZaBoss(bot, bossInProgress);
    if (!boss)
        return 0.0f;

    if (bossInProgress == ZaBosses::DATA_ZULJIN && IsZuljinTransforming(boss))
        return 0.0f;

    // Special Bloodlust/Heroism rules apply for Zul'jin and Jan'alai only. Other bosses treat it
    // the same as other DPS cooldowns.
    if (bot->getClass() == CLASS_SHAMAN &&
        (dynamic_cast<CastBloodlustAction*>(action) || dynamic_cast<CastHeroismAction*>(action)))
    {
        // Zul'jin: hold until Phase 3 (or later).
        if (bossInProgress == ZaBosses::DATA_ZULJIN &&
            !boss->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_EAGLE)) &&
            !boss->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_LYNX)) &&
            !boss->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_DRAGONHAWK)))
        {
            return 0.0f;
        }

        // Jan'alai: hold until time to burn Hatchlings (see comments to constants in ZAHelpers.h).
        if (bossInProgress == ZaBosses::DATA_JANALAI &&
            boss->GetHealthPct() > JANALAI_HATCH_ALL_HEALTH_PCT &&
            CountJanalaiHatchlingsByEntry(bot) < JANALAI_BLOODLUST_HATCHLING_COUNT)
        {
            return 0.0f;
        }
    }

    // For all bosses, hold cooldowns until 95%.
    return boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

float ZulAmanDisableTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    bool const isTankFace = dynamic_cast<TankFaceAction*>(action);
    bool const isTankAssist = dynamic_cast<TankAssistAction*>(action);
    bool const isTaunt = IsTauntAction(bot, action);

    if (!isTankFace && !isTankAssist && !isTaunt)
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_ZUL_AMAN);
    if (!bossId)
        return 1.0f;

    ZaBosses const bossInProgress = static_cast<ZaBosses>(*bossId);
    Unit* boss = GetZaBoss(bot, bossInProgress);
    if (!boss)
        return 1.0f;

    // Nalorakk: The tanks swap by form, so only the current form's tank may taunt. As in
    // NalorakkTanksPositionBossAction, the main tank gets bear, and the assist tank gets troll.
    if (bossInProgress == ZaBosses::DATA_NALORAKK)
    {
        if (!isTaunt)
            return 0.0f;

        bool const isFormTank = IsNalorakkInBearForm(boss)
            ? PlayerbotAI::IsMainTank(bot) : PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);

        return isFormTank ? 1.0f : 0.0f;
    }

    // Halazzi: The assist tank picks up the Lynx, so the main tank may not taunt it.
    if (bossInProgress == ZaBosses::DATA_HALAZZI)
    {
        if (!isTaunt)
            return 0.0f;

        if (!PlayerbotAI::IsMainTank(bot))
            return 1.0f;

        Unit* target = action->GetTarget();
        return target && target->GetEntry() == Id(ZaNpcs::NPC_SPIRIT_OF_THE_LYNX) ? 0.0f : 1.0f;
    }

    if (isTaunt)
        return 1.0f;

    // Zul'jin: Allow tank face in Phase 5 for the tank to turn him away from the raid.
    if (bossInProgress == ZaBosses::DATA_ZULJIN)
    {
        return isTankFace &&
            !boss->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_DRAGONHAWK)) ? 0.0f : 1.0f;
    }

    // Jan'alai: Allow tank assist for the assist tank to pick up the Hatchlings. Tank face is
    // already disabled as part of ZulAmanDisableCombatFormationMoveMultiplier so the addition here
    // is just belt-and-suspenders for no cost.
    if (bossInProgress == ZaBosses::DATA_JANALAI)
        return isTankFace || PlayerbotAI::IsMainTank(bot) ? 0.0f : 1.0f;

    // Akil'zon disables only tank face action, and that is already handled by
    // ZulAmanDisableCombatFormationMoveMultiplier.
    return 1.0f;
}

// Nalorakk's troll form and Halazzi's Lynx add need to be handled by the assist tank.
float ZulAmanControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    return IsBossInProgress(bot, MAP_ZUL_AMAN, Id(ZaBosses::DATA_NALORAKK)) ||
        IsBossInProgress(bot, MAP_ZUL_AMAN, Id(ZaBosses::DATA_HALAZZI)) ? 0.0f : 1.0f;
}

float ZulAmanDisableCombatFormationMoveMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    if (dynamic_cast<SetBehindTargetAction*>(action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_ZUL_AMAN);
    if (!bossId)
        return 1.0f;

    ZaBosses const bossInProgress = static_cast<ZaBosses>(*bossId);
    Unit* boss = GetZaBoss(bot, bossInProgress);
    if (!boss)
        return 1.0f;

    switch (bossInProgress)
    {
        case ZaBosses::DATA_ZULJIN:
            return boss->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_EAGLE)) ? 0.0f : 1.0f;
        case ZaBosses::DATA_JANALAI:
        case ZaBosses::DATA_AKILZON:
            return 0.0f;
        default:
            return 1.0f;
    }
}

// Malacrass siphoning a Warrior soul and Zul'jin in troll form have very similar Whirlwinds.
float ZulAmanAvoidWhirlwindMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsApproachMovement(bot, action))
        return 1.0f;

    Unit* boss = nullptr;
    uint32 whirlwind = 0;
    if (Unit* zuljin = GetZaBoss(bot, ZaBosses::DATA_ZULJIN))
    {
        boss = zuljin;
        whirlwind = Id(ZaSpells::SPELL_ZULJIN_WHIRLWIND);
    }
    else if (Unit* malacrass = GetZaBoss(bot, ZaBosses::DATA_HEX_LORD_MALACRASS))
    {
        boss = malacrass;
        whirlwind = Id(ZaSpells::SPELL_HEX_LORD_WHIRLWIND);
    }

    if (!boss || !boss->HasAura(whirlwind) || boss->GetVictim() == bot)
        return 1.0f;

    return bot->GetExactDist2d(boss) <= ZA_WHIRLWIND_HOLD_DISTANCE ? 0.0f : 1.0f;
}

// The gong ringer must continuously channel Zul'Aman Object Visual (45222) for 5s.
float ZulAmanContinueRingingGongMultiplier::GetValue(Action* action)
{
    Spell const* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!channel || channel->GetSpellInfo()->Id != Id(ZaSpells::SPELL_ZULAMAN_OBJECT_VISUAL))
        return 1.0f;

    return dynamic_cast<MovementAction*>(action) ? 0.0f : 1.0f;
}

// Akil'zon <Eagle Avatar>

float AkilzonStayInEyeOfTheStormMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsHazardousMovement(bot, action))
        return 1.0f;

    if (dynamic_cast<AkilzonMoveToEyeOfTheStormAction*>(action))
        return 1.0f;

    std::optional<uint32> const& stormCycleStartMs =
        ZaState(bot->GetInstanceId()).akilzonStormCycleStartMs;
    return stormCycleStartMs && IsInStormWindow(*stormCycleStartMs) ? 0.0f : 1.0f;
}

// Nalorakk <Bear Avatar>

// N/A

// Jan'alai <Dragonhawk Avatar>

float JanalaiStayAwayFromFireBombsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsHazardousMovement(bot, action))
        return 1.0f;

    if (dynamic_cast<JanalaiAvoidFireBombsAction*>(action))
        return 1.0f;

    Unit* janalai = GetEncounterBoss();
    return janalai && IsJanalaiBombing(janalai) ? 0.0f : 1.0f;
}

float JanalaiDoNotCrowdControlHatchersMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastCrowdControlSpellAction*>(action))
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && target->GetEntry() == Id(ZaNpcs::NPC_AMANISHI_HATCHER) ? 0.0f : 1.0f;
}

// Halazzi <Lynx Avatar>

float HalazziDisableAutoTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    return dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ? 0.0f : 1.0f;
}

// Hex Lord Malacrass

// Weirdly, Unstable Affliction is considered a magic effect, not a curse.
float HexLordMalacrassUnstableAfflictionMultiplier::GetValueInEncounter(Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
        {
            if (!dynamic_cast<CastDispelMagicOnPartyAction*>(action) &&
                !dynamic_cast<CastDispelMagicAction*>(action))
            {
                return 1.0f;
            }
            break;
        }
        case CLASS_PALADIN:
        {
            // Cleanse also dispels magic when it is cast for a poison or disease.
            if (!dynamic_cast<CastCleanseMagicOnPartyAction*>(action) &&
                !dynamic_cast<CastCleanseMagicAction*>(action) &&
                !dynamic_cast<CastCleansePoisonOnPartyAction*>(action) &&
                !dynamic_cast<CastCleansePoisonAction*>(action) &&
                !dynamic_cast<CastCleanseDiseaseOnPartyAction*>(action) &&
                !dynamic_cast<CastCleanseDiseaseAction*>(action))
            {
                return 1.0f;
            }
            break;
        }
        default:
            return 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && target->HasAura(Id(ZaSpells::SPELL_UNSTABLE_AFFLICTION)) ? 0.0f : 1.0f;
}

float HexLordMalacrassSpellReflectionMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    CastSpellAction* castSpellAction = dynamic_cast<CastSpellAction*>(action);
    if (!castSpellAction)
        return 1.0f;

    Unit* malacrass = GetEncounterBoss();
    if (!malacrass || !malacrass->HasAura(Id(ZaSpells::SPELL_HEX_LORD_SPELL_REFLECTION)))
        return 1.0f;

    SpellInfo const* spell = sSpellMgr->GetSpellInfo(
        AI_VALUE2(uint32, "spell id", castSpellAction->getSpell()));
    if (!spell)
        return 1.0f;

    if (IsReflectable(spell))
        return 0.0f;

    // Arcane Missiles isn't reflectable itself, but the missiles it triggers are.
    for (SpellEffectInfo const& effect : spell->GetEffects())
    {
        if (effect.TriggerSpell && IsReflectable(sSpellMgr->GetSpellInfo(effect.TriggerSpell)))
            return 0.0f;
    }

    return 1.0f;
}

float HexLordMalacrassStayAwayFromFreezingTrapMultiplier::GetValueInEncounter(Action* action)
{
    return IsApproachMovement(bot, action) && GetNearbyFreezingTrap(botAI) ? 0.0f : 1.0f;
}

// Zul'jin

float ZuljinNoAttackingDuringPhaseChangeMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsTank(bot) || !IsDpsHoldCandidate(bot, action))
        return 1.0f;

    Unit* zuljin = GetEncounterBoss();
    return zuljin && IsZuljinTransforming(zuljin) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float ZuljinEagleDisableAvoidAoeMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<AvoidAoeAction*>(action))
        return 1.0f;

    Unit* zuljin = GetEncounterBoss();
    return zuljin && zuljin->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_EAGLE)) ? 0.0f : 1.0f;
}
