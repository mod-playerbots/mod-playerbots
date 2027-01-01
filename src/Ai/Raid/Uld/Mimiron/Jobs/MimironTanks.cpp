/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironTanks.h"
#include "AttackersValue.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Map.h"
#include "MimironTargets.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "ThreatManager.h"
#include <algorithm>

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
constexpr char const* HEALER_EXTERNALS[] = {"pain suppression", "guardian spirit", "hand of sacrifice"};
constexpr char const* BEAR_FORMS[] = {"dire bear form", "bear form"};

Unit* BombBotToTaunt(Player* bot)
{
    if (!IsBombTank(bot))
        return nullptr;

    return Lowest(
        TargetsOf(bot, NPC_BOMB_BOT),
        [bot](Unit* bombBot)
        {
            return ServerFacade::instance().GetChaseTarget(bombBot) != bot &&
                   bot->IsWithinDistInMap(bombBot, ULDUAR_MIMIRON_TAUNT_RANGE);
        },
        [bot](Unit* bombBot) { return BombBotApproach(bot, bombBot); });
}

Unit* JunkBotToTaunt(Player* bot)
{
    if (!IsJunkBotHolder(bot))
        return nullptr;

    auto const tauntable = [bot](Unit* unit)
    {
        return unit->GetVictim() != bot && !unit->HasAuraType(SPELL_AURA_MOD_TAUNT) &&
               bot->IsWithinDistInMap(unit, ULDUAR_MIMIRON_TAUNT_RANGE);
    };
    auto const reach = [bot](Unit* unit)
    { return Distance(At(unit), At(unit->GetVictim() ? unit->GetVictim() : bot)); };

    std::vector<Unit*> const junkBots = TargetsOf(bot, NPC_JUNK_BOT);
    if (Unit* onHealer = Lowest(
            junkBots,
            [&](Unit* junkBot)
            { return tauntable(junkBot) && HeldBy(junkBot) && PlayerbotAI::IsHeal(HeldBy(junkBot)); },
            reach))
        return onHealer;

    MimironView const& view = ViewOf(bot);
    return tauntable(view.acu) && view.acu->GetVictim() && !view.AcuGrounded()
               ? view.acu
               : Lowest(junkBots, tauntable, reach);
}

Unit* Phase4Pick(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.phase4 || (!view.mainTank && !IsPhase4AcuTank(bot)))
        return nullptr;

    Unit* const own = view.mainTank ? view.mkII : view.acu;
    return own ? own : Phase4Focus(bot, true);
}

bool OffPhase4Pick(Player* bot)
{
    Unit* const pick = Phase4Pick(bot);
    return pick && CurrentTargetOf(bot) != pick;
}

bool OffPhase4Spacing(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return !ViewOf(bot).mainTank && AI_VALUE(float, "disperse distance") != ULDUAR_MIMIRON_PHASE4_DISPERSE_DISTANCE;
}

Unit* PlasmaVictim(Player* bot)
{
    Creature* cannon = NearestUnit(bot, NPC_LEVIATHAN_MKII_CANNON, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);
    Spell* spell = cannon ? cannon->FindCurrentSpellBySpellId(SPELL_MIMIRON_PLASMA_BLAST) : nullptr;
    if (cannon && !spell)
        spell = cannon->FindCurrentSpellBySpellId(SPELL_MIMIRON_PLASMA_BLAST_25);

    Unit* victim =
        spell ? ObjectAccessor::GetUnit(*cannon, spell->m_targets.GetUnitTargetGUID()) : nullptr;
    return victim && victim->IsAlive() ? victim : nullptr;
}

bool HasTankDefensive(Unit* victim)
{
    PlayerbotAI* tankAI = victim->ToPlayer() ? AiOf(victim->ToPlayer()) : nullptr;
    return tankAI && NextTankDefensive(tankAI, victim->ToPlayer()) != 0;
}
}

bool MimironBombBotTaunt::Execute(Event /*event*/)
{
    Unit* const bombBot = BombBotToTaunt(bot);
    if (!bombBot || !CastClassTaunt(botAI, bombBot))
        return false;

    AttackDirect(bombBot);
    return true;
}

bool TankAnchored(Player* bot) { return ViewOf(bot).mainTank && ViewOf(bot).mkII; }

bool TankDragReady(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.tankDragReady;
}

void UpdateTankDrag(MimironFightState& state, Player* bot)
{
    if (state.tankDragReady)
        return;

    if (!state.tankHoldStartedMs)
        state.tankHoldStartedMs = getMSTime();
    else if (GetMSTimeDiffToNow(state.tankHoldStartedMs) >= ULDUAR_MIMIRON_TANK_HOLD_MAX_MS)
    {
        state.tankDragReady = true;
        return;
    }

    Unit* const mkII = ViewOf(bot).mkII;
    float const threat = mkII->GetVictim() == bot ? mkII->GetThreatMgr().GetThreat(bot) : 0.0f;
    if (threat <= 0.0f || !bot->GetGroup())
        return;

    float highest = 0.0f;
    for (Player* member : Raiders(bot))
        if (member != bot && member->IsAlive() && !PlayerbotAI::IsTank(member))
            highest = std::max(highest, mkII->GetThreatMgr().GetThreat(member));

    state.tankDragReady = threat >= highest * ULDUAR_MIMIRON_TANK_THREAT_LEAD;
}

bool VetoTankMove(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (!action || !PlayerbotAI::IsMainTank(bot))
        return false;

    bool const reachMelee = action->getName() == "reach melee";
    if (!reachMelee && !dynamic_cast<TankFaceAction*>(action))
        return false;

    MimironView const& view = ViewOf(bot);
    return (reachMelee && view.AcuAirborne()) || (view.firefighter && view.Phase1() &&
                                                  view.mkII->GetVictim() == bot && TankDragReady(bot));
}

bool IsBombTank(Player* bot)
{
    MimironView& view = ViewOf(bot);
    return Once(view.bombTank, [&]
                { return view.Phase3() && !view.phase4 && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true); });
}

bool BombBotTauntDue(Player* bot) { return ClassTauntReady(AiOf(bot)) && BombBotToTaunt(bot); }

bool BombTankHoldDue(Player* bot)
{
    Unit* const target = CurrentTargetOf(bot);
    return target && target->GetEntry() != NPC_BOMB_BOT && IsBombTank(bot);
}

bool DropTarget(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    SET_AI_VALUE(Unit*, "current target", nullptr);
    bot->AttackStop();
    return true;
}

bool BombTankFormDue(Player* bot)
{
    return bot->getClass() == CLASS_DRUID && bot->GetShapeshiftForm() != FORM_BEAR &&
           bot->GetShapeshiftForm() != FORM_DIREBEAR && IsBombTank(bot) &&
           std::ranges::any_of(BEAR_FORMS, [bot](char const* form) { return AiOf(bot)->CanCastSpell(form, bot); });
}

bool TakeBearForm(Player* bot)
{
    return std::ranges::any_of(BEAR_FORMS,
                               [bot](char const* form)
                               { return AiOf(bot)->CanCastSpell(form, bot) && AiOf(bot)->CastSpell(form, bot); });
}

bool IsJunkBotHolder(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.mainTank && view.Phase3() && !view.phase4 && !bot->GetMap()->Is25ManRaid();
}

bool JunkBotTauntDue(Player* bot) { return ClassTauntReady(AiOf(bot)) && JunkBotToTaunt(bot); }

bool TauntJunkBot(Player* bot) { return CastClassTaunt(AiOf(bot), JunkBotToTaunt(bot)); }

Unit* JunkBotToHold(Player* bot)
{
    if (!IsJunkBotHolder(bot))
        return nullptr;

    Unit* const current = CurrentTargetOf(bot);
    Unit* const junkBot = Lowest(
        TargetsOf(bot, NPC_JUNK_BOT), [bot](Unit* unit) { return unit->GetVictim() == bot; },
        [&](Unit* unit) { return unit == current ? -1.0f : bot->GetExactDist2d(unit); });
    return junkBot ? junkBot : ViewOf(bot).acu;
}

bool JunkBotHoldDue(Player* bot)
{
    Unit* const pick = JunkBotToHold(bot);
    return pick && CurrentTargetOf(bot) != pick;
}

bool IsPhase4AcuTank(Player* bot)
{
    return ViewOf(bot).phase4 && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

bool Phase4FocusDue(Player* bot) { return ViewOf(bot).phase4 && (OffPhase4Pick(bot) || OffPhase4Spacing(bot)); }

bool HoldPhase4Focus(RaidTankAction& tank, Player* bot)
{
    if (!ViewOf(bot).phase4)
        return false;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    if (OffPhase4Spacing(bot))
        SET_AI_VALUE(float, "disperse distance", ULDUAR_MIMIRON_PHASE4_DISPERSE_DISTANCE);

    return OffPhase4Pick(bot) && tank.Attack(Phase4Pick(bot));
}

Unit* LooseAcuFocus(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.Phase3() || view.phase4 || !PlayerbotAI::IsTank(bot) || IsBombTank(bot) || IsJunkBotHolder(bot))
        return nullptr;

    std::vector<Unit*> focus = TargetsOf(bot, NPC_ASSAULT_BOT);
    if (focus.empty())
        focus.push_back(view.acu);

    return NearestTo(bot, focus,
                     [bot](Unit* unit)
                     {
                         Player* const victim = HeldBy(unit);
                         return victim && !PlayerbotAI::IsTank(victim) && AttackersValue::IsValidTarget(unit, bot);
                     });
}

bool HasLooseAcuFocus(Player* bot) { return LooseAcuFocus(bot) != nullptr; }

bool PlasmaDue(Player* bot)
{
    bool const healer = PlayerbotAI::IsHeal(bot);
    if ((!healer && !PlayerbotAI::IsTank(bot)) || !ViewOf(bot).MkIIAlone())
        return false;

    Unit* const victim = PlasmaVictim(bot);
    return victim && (victim == bot || healer);
}

bool CoverPlasma(Player* bot)
{
    if (!PlasmaDue(bot))
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    Unit* const victim = PlasmaVictim(bot);
    if (victim == bot)
    {
        uint32 const defensive = NextTankDefensive(botAI, bot);
        return defensive && ClaimMimironPlasmaWindow(bot) && botAI->CastSpell(defensive, bot);
    }

    if (HasTankDefensive(victim))
        return false;

    auto const external = std::ranges::find_if(
        HEALER_EXTERNALS, [&](char const* spell) { return botAI->CanCastSpell(spell, victim); });
    if (external == std::end(HEALER_EXTERNALS) || !ClaimMimironPlasmaWindow(bot))
        return false;

    return botAI->CastSpell(*external, victim);
}

bool VetoTankDefensive(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    return action && PlayerbotAI::IsMainTank(bot) && IsHeldTankDefensive(action->getName()) &&
           ViewOf(bot).Engaged() && ViewOf(bot).Phase1();
}

bool RedirectDue(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    Player* const tank = RedirectTank(bot);
    return tank && tank != bot && tank->IsAlive();
}

Player* RedirectTank(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* const mainTank = ViewOf(bot).MkIIAlone() ? AI_VALUE(Unit*, "main tank") : nullptr;
    return mainTank ? mainTank->ToPlayer() : nullptr;
}

Unit* RedirectDump(Player* bot) { return ViewOf(bot).mkII; }
}
