/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLMultipliers.h"
#include "BWLActions.h"
#include "BWLHelpers.h"
#include "ChatShortcutActions.h"
#include "ChooseTargetActions.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "GoAction.h"
#include "HunterActions.h"
#include "Playerbots.h"
#include "PositionAction.h"
#include "PullActions.h"
#include "ReachTargetActions.h"
#include "UseMeetingStoneAction.h"
#include "WarriorActions.h"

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
    // The hold select gives melee the kill target, and a reach would take them into War Stomp before the pack is held.
    bool const reaches = dynamic_cast<ReachTargetAction*>(action);
    if (!reaches && !IsDpsHoldCandidate(bot, action))
        return 1.0f;

    Unit const* target = action->GetTarget();
    if (!IsPackWyrmguard(target) || !target->IsInCombat())
        return 1.0f;

    if (PlayerbotAI::IsTank(bot) && GetAssignedWyrmguard(botAI))
        return 1.0f;

    if (!IsWyrmguardHoldActive(botAI))
        return 1.0f;

    return reaches ? 0.0f : GetDpsHoldValue(bot, action);
}

float DeathTalonWyrmguardTankMultiplier::GetValue(Action* action)
{
    // A non-combat buff or rage action must not shift a tank that holds out of its tank form or stance.
    if ((bot->getClass() == CLASS_DRUID || bot->getClass() == CLASS_WARRIOR) &&
        (dynamic_cast<CastCasterFormAction*>(action) || dynamic_cast<CastCatFormAction*>(action) ||
         dynamic_cast<CastBattleStanceAction*>(action) || dynamic_cast<CastBerserkerStanceAction*>(action)) &&
        IsWyrmguardTankHolding(botAI))
        return 0.0f;

    // Tank face walks the tank back to the group and `stay` back to its spot, and the Wyrmguard follows it out of its
    // distance.
    if ((dynamic_cast<TankFaceAction*>(action) || dynamic_cast<ReturnToStayPositionAction*>(action)) &&
        PlayerbotAI::IsTank(bot) && GetAssignedWyrmguard(botAI))
        return 0.0f;

    // A tank that walks a Wyrmguard back uses no charge or reach towards the pack.
    if ((dynamic_cast<ReachTargetAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action)) &&
        PlayerbotAI::IsTank(bot) && FindWyrmguardToPullBack(botAI))
        return 0.0f;

    // The main tank holds by the puller's hold point through the tag, so that follow, assist and reach do not take it
    // to the pack before its Wyrmguard comes.
    if ((dynamic_cast<FollowAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<ReachTargetAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action)) &&
        !dynamic_cast<BwlDeathTalonWyrmguardWaitFollowAction*>(action) && IsWyrmguardMainTankWaiting(botAI))
        return 0.0f;

    // Follow, tank assist, reach and the movement of other modules pull an off-tank away from its station.
    // The movements that answer a direct command and the actions of this module are not stopped.
    if (!(dynamic_cast<MovementAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action)) ||
        dynamic_cast<BwlDeathTalonWyrmguardTakePositionAction*>(action) ||
        dynamic_cast<BwlDeathTalonWyrmguardTakeAction*>(action) || dynamic_cast<SummonAction*>(action) ||
        dynamic_cast<GoAction*>(action) || dynamic_cast<FollowChatShortcutAction*>(action) ||
        dynamic_cast<ReachPullAction*>(action))
        return 1.0f;

    return IsWyrmguardStationActive(botAI) ? 0.0f : 1.0f;
}

float DeathTalonWyrmguardEbonrocHoldMultiplier::GetValue(Action* action)
{
    // A commanded action reads its target from the master or the RTI, not from GetTarget(); the pull commands act on
    // tanks only. The chat trigger nodes answer and release; this only scales.
    Unit* target = nullptr;
    if (dynamic_cast<AttackMyTargetAction*>(action) || dynamic_cast<TankAttackChatShortcutAction*>(action))
        target = GetWyrmguardCommandTarget(botAI, "attack my target");
    else if (dynamic_cast<PullRtiTargetAction*>(action))
        target = PlayerbotAI::IsTank(bot) ? GetWyrmguardCommandTarget(botAI, "pull rti target") : nullptr;
    else if (dynamic_cast<PullMyTargetAction*>(action))
        return PlayerbotAI::IsTank(bot) && HasWyrmguardHeldPull(botAI) ? 0.0f : 1.0f;
    else if (dynamic_cast<AttackAction*>(action) || dynamic_cast<CastSpellAction*>(action))
        target = action->GetTarget();

    return IsWyrmguardTagHeld(botAI, target) ? 0.0f : 1.0f;
}

float DeathTalonWyrmguardRaidWaitMultiplier::GetValue(Action* action)
{
    // A bot under `stay` has a wait point only as the main tank, and that wins over its spot.
    if (!(dynamic_cast<FollowAction*>(action) || dynamic_cast<ReturnToStayPositionAction*>(action)) ||
        dynamic_cast<BwlDeathTalonWyrmguardWaitFollowAction*>(action))
        return 1.0f;

    Position point;
    if (GetWyrmguardWaitPoint(botAI, point))
        return 0.0f;

    // The wait point ends with the tag, and the leader is still at the pack then.
    return dynamic_cast<FollowAction*>(action) && !PlayerbotAI::IsTank(bot) && !IsWyrmguardReleased(botAI) &&
                   IsWyrmguardHoldActive(botAI)
               ? 0.0f
               : 1.0f;
}
