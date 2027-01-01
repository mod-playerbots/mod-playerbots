/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSDefinitions.h"
#include "OSSeams.h"
#include "OSShared.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidRows.h"
#include "Strategy.h"

using namespace ObsidianSanctum;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr uint32 OS_BOSS_NONE = 255;

bool AlwaysOpen(PlayerbotAI* /*botAI*/, uint32 /*encounterId*/) { return true; }
bool NeverLive(PlayerbotAI* /*botAI*/, uint32 /*encounterId*/) { return false; }

class OpenerSwingTrigger : public RaidOpenerSwingTrigger
{
public:
    using RaidOpenerSwingTrigger::RaidOpenerSwingTrigger;
    bool IsActive() override
    {
        return !HasTwilightShift(bot) && !OsOpenerBosses(botAI).empty() && RaidOpenerSwingTrigger::IsActive();
    }
};

class OpenerRedirectTrigger : public RaidOpenerRedirectTrigger
{
public:
    using RaidOpenerRedirectTrigger::RaidOpenerRedirectTrigger;
    bool IsActive() override { return !HasTwilightShift(bot) && RaidOpenerRedirectTrigger::IsActive(); }
};

class OpenerHoldMultiplier : public RaidOpenerHoldMultiplier
{
public:
    OpenerHoldMultiplier(PlayerbotAI* botAI) : RaidOpenerHoldMultiplier(botAI, "os opener hold", OS_OPENER) {}
    float GetValue(Action* action) override
    {
        return HasTwilightShift(bot) ? 1.0f : RaidOpenerHoldMultiplier::GetValue(action);
    }
};

template <class Row>
auto OpenerRow()
{
    return [](PlayerbotAI* botAI, std::string const& name) { return new Row(botAI, name, OS_OPENER); };
}

bool HoldsStaleRedirect(Player* bot) { return OsRedirectsKeptForPull(AiOf(bot)) && OsRedirectWaiting(bot); }

bool DropRedirect(Player* bot)
{
    bot->RemoveAurasDueToSpell(SpellId::Misdirection);
    bot->RemoveAurasDueToSpell(SpellId::TricksOfTheTrade);
    return true;
}

void DefineRaidWide(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("os opener swing", OpenerRow<OpenerSwingTrigger>(), "os opener stop swing",
              OpenerRow<RaidOpenerStopSwingAction>(), ACTION_RAID + 2.5f);
    rows.Node("os opener redirect", OpenerRow<OpenerRedirectTrigger>(), "os opener redirect",
              OpenerRow<RaidOpenerRedirectAction>(), ACTION_RAID + 0.5f);
    rows.Node("os stale redirect", When(&HoldsStaleRedirect), "os drop redirect", Do(&DropRedirect),
              ACTION_RAID + 0.5f);

    e.Multiplier<OpenerHoldMultiplier>(Family::Spell | Family::Attack);
    e.Block("os redirects kept for the pull", Role::Any, &OsRedirectsKeptForPull, 0,
            {"misdirection on main tank", "tricks of the trade on main tank"});
}
}

EncounterDefinition const& OsRaidWideDefinition()
{
    static EncounterDefinition const definition(OS_BOSS_NONE, {&AlwaysOpen, &NeverLive, nullptr}, &DefineRaidWide);
    return definition;
}
