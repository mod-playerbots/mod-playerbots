/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyFocus.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "IronAssemblyTanks.h"
#include "RtiTargetValue.h"
#include "UldHardMode.h"

namespace UldIronAssembly
{
Unit* FocusOf(Player* bot)
{
    return Once(ViewOf(bot).focus,
                [bot]
                {
                    PlayerbotAI* botAI = AiOf(bot);
                    Group* group = bot->GetGroup();
                    Unit* marked =
                        group ? botAI->GetUnit(group->GetTargetIcon(RtiTargetValue::skullIndex)) : nullptr;
                    bool const skull = marked && marked->IsAlive() && DesignOf(marked);
                    return skull ? marked : GetIronAssemblyNextKillTarget(botAI);
                });
}

bool AttacksFocus(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    return !view.tank && view.active && FocusOf(bot);
}

bool AttackFocus(RaidTankAction& action, Player* bot)
{
    Unit* focus = FocusOf(bot);
    if (!focus)
        return false;

    EncounterHelpers::CommandPetAttack(AiOf(bot), focus);
    return CurrentTargetOf(bot) != focus && action.Attack(focus);
}

Player* RedirectTank(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return nullptr;

    Unit* focus = FocusOf(bot);
    if (!focus)
        return nullptr;

    if (Player* holder = OtherTankOn(focus, bot))
        return holder;

    Player* mainTank = EncounterHelpers::GetGroupMainTank(bot);
    return mainTank != bot ? mainTank : nullptr;
}

bool RedirectThreat(Player* bot)
{
    Player* tank = RedirectTank(bot);
    if (!tank)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    char const* redirect = bot->getClass() == CLASS_ROGUE ? "tricks of the trade" : "misdirection";
    if (botAI->CanCastSpell(redirect, tank))
        return botAI->CastSpell(redirect, tank);

    Unit* focus = FocusOf(bot);
    return bot->HasAura(SPELL_MISDIRECTION) && botAI->CanCastSpell("steady shot", focus) &&
           botAI->CastSpell("steady shot", focus);
}
}
