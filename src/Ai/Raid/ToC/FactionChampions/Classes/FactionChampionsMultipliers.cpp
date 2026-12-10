/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsMultipliers.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string>

#include "ToCEncounterGate.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCounterspell.h"
#include "FactionChampionsTargets.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "Playerbots.h"
#include "RaidSplash.h"
#include "RogueActions.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TotemsShamanStrategy.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCFactionChampionsFight;

namespace
{
std::set<std::string> const OWN_SPLASH = {"death and decay", "pestilence", "hammer of the righteous",
                                          "avenger's shield", "blood boil", "consecration", "swipe (bear)",
                                          "fire elemental totem", "searing totem", "starfall"};

bool FireSlotSplashes(Player* bot)
{
    ActionButton const* fire = bot->GetActionButton(TOTEM_BAR_SLOT_FIRE);
    if (!fire || fire->GetType() != ACTION_BUTTON_SPELL)
        return false;

    uint32 const spell = fire->GetAction();
    return std::find(std::begin(MAGMA_TOTEM), std::end(MAGMA_TOTEM), spell) != std::end(MAGMA_TOTEM) ||
           std::find(std::begin(SEARING_TOTEM), std::end(SEARING_TOTEM), spell) != std::end(SEARING_TOTEM);
}
}

bool FactionChampionsSuppressAoeMultiplier::Splashes(Action* action)
{
    RaidSplashCache::Facts& facts = _splash.Of(action);
    Names const& names = _names.Get(action,
                                    [action]
                                    {
                                        std::string const name = action->getName();
                                        return Names{OWN_SPLASH.count(name) != 0, name == "call of the elements"};
                                    });

    if (names.ownSplash || facts.summon || facts.multiTarget)
        return true;

    if (names.callOfTheElements)
        return FireSlotSplashes(bot);

    if (!SpellSplashes(botAI, action, _splash))
        return false;

    if (!facts.cast)
        return true;

    uint32 const spellId = facts.spellId.Get(botAI, facts.cast);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return !info || !info->IsPositive();
}

float FactionChampionsSuppressAoeMultiplier::GetValue(Action* action)
{
    if (!action || _splash.Of(action).heal)
        return 1.0f;

    if (!_splash.Of(action).aoeThreat && !Splashes(action))
        return 1.0f;

    return ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions) ? 0.0f : 1.0f;
}

float FactionChampionsThreatRedirectVetoMultiplier::GetValue(Action* action)
{
    auto const classify = [action]
    {
        return dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
               dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action);
    };

    if (!_mainTankRedirect.Get(action, classify))
        return 1.0f;

    return ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions) ? 0.0f : 1.0f;
}

bool FactionChampionsAntiFearTotemGuardMultiplier::FearWindowActive()
{
    return FactionChampionsFearWindowActive(botAI);
}

float FactionChampionsCcGuardMultiplier::GetValue(Action* action)
{
    auto const classify = [action]
    {
        Facts facts;
        facts.classCc = dynamic_cast<CastCrowdControlSpellAction*>(action);
        facts.spreadDot = dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
                          dynamic_cast<CastDebuffSpellOnMeleeAttackerAction*>(action);
        return facts;
    };

    Facts const& facts = _facts.Get(action, classify);
    if ((!facts.classCc && !facts.spreadDot) || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return 1.0f;

    if (facts.classCc)
        return 0.0f;

    Unit* target = action->GetTarget();
    return target && target->IsCreature() && IsFactionChampion(target->GetEntry()) &&
                   target != FactionChampionsKillTarget(botAI)
               ? 0.0f
               : 1.0f;
}

namespace
{
bool Interrupts(SpellInfo const* info)
{
    return info->HasEffect(SPELL_EFFECT_INTERRUPT_CAST) || info->HasAura(SPELL_AURA_MOD_SILENCE);
}

bool EndsWith(std::string const& text, std::string const& tail)
{
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}
}

float FactionChampionsLateInterruptMultiplier::GetValue(Action* action)
{
    auto const classify = [action]
    {
        Facts facts;
        facts.cast = dynamic_cast<CastSpellAction*>(action);
        facts.healerKick = facts.cast && EndsWith(action->getName(), " on enemy healer");
        return facts;
    };

    Facts& facts = _facts.Get(action, classify);
    if (!facts.cast || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return 1.0f;

    uint32 const spellId = facts.spellId.Get(botAI, facts.cast);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return 1.0f;

    if (!Interrupts(info) && !facts.healerKick)
        return FactionChampionsCounterspellHold(botAI) && info->CalcCastTime(bot) > 0 ? 0.0f : 1.0f;

    Unit* target = action->GetTarget();
    if (!target || !target->IsCreature() || !IsFactionChampion(target->GetEntry()))
        return 1.0f;

    Spell* spell = target->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return spell && spell->GetCastTimeRemaining() > LATE_INTERRUPT_MS ? 0.0f : 1.0f;
}

RaidBurstWindow ToCFactionChampionsBurstWindow(PlayerbotAI* /*botAI*/)
{
    return {true, true};
}
