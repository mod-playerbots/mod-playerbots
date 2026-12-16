/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLMultipliers.h"
#include "BWLActions.h"
#include "BWLHelpers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "Playerbots.h"
#include "PullActions.h"
#include "PullStrategy.h"
#include "ReachTargetActions.h"

using namespace BlackwingLairHelpers;
using namespace EncounterHelpers;

static constexpr float VAELASTRASZ_BA_SAFE_DISTANCE = 20.0f;
static constexpr float VAELASTRASZ_BA_BOSS_DISTANCE = 30.0f;

float RazorgoreTankMultiplier::GetValue(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    Unit* boss = AI_VALUE2(Unit*, "find target", "razorgore the untamed");
    if (!boss)
        return 1.0f;

    if (AreRazorgoreEggsAlive(botAI))
    {
        // Off-tank picks up boss, blocks TankAssistAction to avoid changing targets
        if (IsRazorgoreOffTank(bot) && bot->GetVictim() != nullptr && dynamic_cast<TankAssistAction*>(action))
            return 0.0f;
        return 1.0f;
    }

    // All eggs destroyed. Tanks not targeted by the boss don't run into the Cleave.
    if (boss->GetVictim() != bot && dynamic_cast<TankFaceAction*>(action))
        return 0.0f;
    return 1.0f;
}

float VaelastraszTankMultiplier::GetValue(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    Unit* boss = AI_VALUE2(Unit*, "find target", "vaelastrasz the corrupt");
    if (!boss)
        return 1.0f;

    // Stay at rear flank position and don't move in front of the boss.
    if (dynamic_cast<TankFaceAction*>(action))
    {
        Unit* victim = boss->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        if (victim != bot && victimPlayer && PlayerbotAI::IsTank(victimPlayer))
            return 0.0f;
    }

    return 1.0f;
}

float VaelastraszBurningAdrenalineMultiplier::GetValue(Action* action)
{
    if (bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_BURNING_ADRENALINE)))
    {
        if (dynamic_cast<MovementAction*>(action))
        {
            if (dynamic_cast<BwlVaelastraszMoveAwayAction*>(action))
            {
                // Allow movement when boss is dead or bot was knocked away
                Unit* boss = AI_VALUE2(Unit*, "find target", "vaelastrasz the corrupt");
                if (!boss || !boss->IsAlive() || bot->GetDistance2d(boss) > VAELASTRASZ_BA_BOSS_DISTANCE)
                    return 1.0f;
            }

            // Block ALL other movement once bot is far enough from non-BA bots
            if (!IsNonBABotNearPosition(bot, bot->GetPosition(), VAELASTRASZ_BA_SAFE_DISTANCE) ||
                !dynamic_cast<BwlVaelastraszMoveAwayAction*>(action))
                return 0.0f;
        }
        // Also block charge actions
        if (dynamic_cast<CastReachTargetSpellAction*>(action))
            return 0.0f;
    }

    return 1.0f;
}

float EbonrocShadowMultiplier::GetValue(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    Unit* ebonroc = AI_VALUE2(Unit*, "find target", "ebonroc");
    if (!ebonroc || !ebonroc->IsAlive())
        return 1.0f;

    if (!bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_SHADOW_OF_EBONROC)))
        return 1.0f;

    // Explicit main tank must not taunt back after the other tank takes over.
    if (IsTauntAction(bot, action))
        return 0.0f;

    return 1.0f;
}

float NefarianCorruptedHealingMultiplier::GetValue(Action* action)
{
    // Priest call: a holy heal that is not a heal-over-time puts a damage-over-time effect on its target instead.
    if (bot->getClass() != CLASS_PRIEST ||
        !bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_CORRUPTED_HEALING)))
        return 1.0f;

    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction)
        return 1.0f;

    static std::unordered_set<std::string> const directHeals = {
        "lesser heal", "heal", "greater heal", "flash heal", "binding heal", "penance", "prayer of healing",
        "circle of healing", "prayer of mending", "desperate prayer", "divine hymn", "holy nova"};
    std::string const spell = spellAction->getSpell();
    if (directHeals.count(spell))
        return 0.0f;

    // Empowered Renew adds an instant direct heal to Renew.
    if (spell == "renew" && (bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_EMPOWERED_RENEW_R1)) ||
                             bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_EMPOWERED_RENEW_R2)) ||
                             bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_EMPOWERED_RENEW_R3))))
        return 0.0f;

    // The glyph adds a direct heal to the shield.
    if (spell == "power word: shield" &&
        bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_GLYPH_OF_POWER_WORD_SHIELD)))
        return 0.0f;

    return 1.0f;
}

float NefarianCorruptedTotemMultiplier::GetValue(Action* action)
{
    // Keeps DPS on a corrupted totem until it dies instead of switching back to the dps, AoE or RTI target.
    if ((!dynamic_cast<DpsAssistAction*>(action) && !dynamic_cast<DpsAoeAction*>(action) &&
         !dynamic_cast<AttackRtiTargetAction*>(action)) ||
        !PlayerbotAI::IsDps(bot))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && IsCorruptedTotem(target) ? 0.0f : 1.0f;
}

float DeathTalonWyrmguardDpsHoldMultiplier::GetValue(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    Unit const* target = action->GetTarget();
    if (!IsPackWyrmguard(target) || !target->IsInCombat())
        return 1.0f;

    if (PlayerbotAI::IsTank(bot) && GetAssignedWyrmguard(botAI))
        return 1.0f;

    return IsWyrmguardHoldActive(botAI) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float DeathTalonWyrmguardTankMultiplier::GetValue(Action* action)
{
    // Tank face walks the tank back to the group, and the Wyrmguard follows it out of its distance.
    if (dynamic_cast<TankFaceAction*>(action) && GetAssignedWyrmguard(botAI))
        return 0.0f;

    // A tank that walks a Wyrmguard back uses no charge or reach towards the pack.
    if ((dynamic_cast<ReachTargetAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action)) &&
        PlayerbotAI::IsTank(bot) && FindWyrmguardToPullBack(botAI))
        return 0.0f;

    // Follow, tank assist and reach pull an off-tank away from its station, to the leader or to the pack.
    bool const leavesStation = dynamic_cast<FollowAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
                               dynamic_cast<ReachTargetAction*>(action);
    return leavesStation && IsWyrmguardStationActive(botAI) ? 0.0f : 1.0f;
}

float DeathTalonWyrmguardPullMultiplier::GetValue(Action* action)
{
    Unit* target = nullptr;
    bool const isPullEnd = dynamic_cast<PullEndAction*>(action) != nullptr;
    if (isPullEnd || dynamic_cast<PullStartAction*>(action) || dynamic_cast<ReturnToPullPositionAction*>(action))
    {
        PullStrategy* strategy = PullStrategy::Get(botAI);
        target = strategy ? strategy->GetTarget() : nullptr;
    }
    else if (dynamic_cast<AttackAction*>(action) || dynamic_cast<CastSpellAction*>(action))
        target = action->GetTarget();

    if (!IsPackWyrmguard(target))
        return 1.0f;

    // The pack is pulled back by BwlDeathTalonWyrmguardPullBackAction, not by the pull strategy.
    if (dynamic_cast<ReturnToPullPositionAction*>(action))
        return 0.0f;

    // The puller's request stays until the tag is cast. Our end action may close it when the wait for Ebonroc is over;
    // the module's own end waits one more pull time.
    if (isPullEnd)
    {
        if (target->IsInCombat() || GetWyrmguardPuller(botAI) != bot || IsWyrmguardPullTagged(botAI))
            return 1.0f;

        bool const ours = dynamic_cast<BwlDeathTalonWyrmguardPullEndAction*>(action) != nullptr;
        if (ours && NeedsWyrmguardPullStance(botAI))
            return 1.0f;

        return IsWyrmguardPullWaitOver(botAI, ours ? 0 : PullStrategy::GetMaxPullTime()) ? 1.0f : 0.0f;
    }

    return IsWyrmguardPullHeld(botAI, target) ? 0.0f : 1.0f;
}
