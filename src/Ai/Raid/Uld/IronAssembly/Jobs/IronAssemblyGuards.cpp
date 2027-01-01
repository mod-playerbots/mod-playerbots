/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyGuards.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "IronAssemblyHazards.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Timer.h"
#include "UldHardMode.h"
#include <algorithm>
#include <set>

using namespace EncounterHelpers;

namespace UldIronAssembly
{
namespace
{
bool OpenerBurst(Player* bot, std::string const& name)
{
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    if (name == "offensive potion" || name == "bloodlust" || name == "heroism" ||
        ViewOf(bot).members.AliveCount() < 3 || !state || !state->engagedAtMs ||
        GetMSTimeDiffToNow(state->engagedAtMs) >= ULDUAR_IRON_ASSEMBLY_OPENER_BURST_WINDOW_MS)
        return false;

    if (name == "use trinket")
        return true;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
    return spellId && SpellCooldownMs(bot, spellId) <= ULDUAR_IRON_ASSEMBLY_OPENER_BURST_MAX_COOLDOWN_MS;
}
}

bool OwnsTargets(Player* bot) { return AiOf(bot)->GetState() == BOT_STATE_COMBAT && ViewOf(bot).active; }

bool HazardMove(Player* bot) { return ViewOf(bot).active && MustMove(bot, bot); }

bool BrundirHazard(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    return view.active && (view.overload || view.tendrils);
}

bool MeltdownCarrierAway(Player* bot)
{
    MeltdownRole const role = MeltdownRoleOf(bot);
    return role == MeltdownRole::Run || role == MeltdownRole::Parked;
}

bool TankDefensiveHeld(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.active || !view.members.steelbreaker)
        return false;

    return bot->GetHealthPct() >= ULDUAR_IRON_ASSEMBLY_TANK_DEFENSIVE_LAST_RESORT_PCT ||
           std::ranges::none_of(view.members.All(),
                                [bot](Unit* member) { return member && member->GetVictim() == bot; });
}

std::vector<std::string> IronAssemblyHeldTankDefensiveNames()
{
    std::vector<std::string> names = HeldTankDefensiveNames();
    names.insert(names.end(), {"divine shield", "lay on hands"});
    return names;
}

bool TankPinned(Player* bot) { return ViewOf(bot).active && AssignedBoss(bot); }

bool HealerStands(Player* bot) { return ViewOf(bot).active && !ViewOf(bot).empowered; }

bool AddDotHeld(Player* bot) { return ViewOf(bot).active && ViewOf(bot).members.AliveCount() > 1; }

bool HoldsDpsCooldown(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (!IsIronAssemblyHardModeActive(AiOf(bot)) || !IsDpsCooldownAction(bot, action))
        return false;

    CouncilView const& view = ViewOf(bot);
    return view.active && !view.empowered && !OpenerBurst(bot, action->getName());
}

bool HoldsTaunt(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (!action || !IsTauntAction(bot, action))
        return false;

    CouncilView const& view = ViewOf(bot);
    return view.active && view.empowered && OtherTankOn(view.members.steelbreaker, bot) &&
           MeltdownRoleOf(bot) != MeltdownRole::Taunt;
}

bool HoldsAreaThreat(Player* bot, Action* action, RaidSplashCache& splash)
{
    static std::set<std::string> const chains = {"avenger's shield", "hammer of the righteous", "heart strike",
                                                 "pestilence"};
    return action && PlayerbotAI::IsTank(bot) && !dynamic_cast<CastHealingSpellAction*>(action) &&
           (chains.count(action->getName()) || IsRaidAreaDamage(AiOf(bot), action, splash)) && AreaThreatHeld(bot);
}
}
