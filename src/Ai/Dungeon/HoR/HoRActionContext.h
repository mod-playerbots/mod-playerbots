/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HORACTIONCONTEXT_H
#define PLAYERBOTS_HORACTIONCONTEXT_H

#include "Action.h"
#include "HoRActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonHoRActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonHoRActionContext()
    {
        creators["hor escape attack"] = &WotlkDungeonHoRActionContext::hor_escape_attack;
        creators["hor escape tank"] = &WotlkDungeonHoRActionContext::hor_escape_tank;
        creators["hor escape follow"] = &WotlkDungeonHoRActionContext::hor_escape_follow;
        creators["hor interrupt aoe"] = &WotlkDungeonHoRActionContext::hor_interrupt_aoe;
    }

private:
    static Action* hor_escape_attack(PlayerbotAI* botAI) { return new HorEscapeAttackAction(botAI); } // NOSONAR S5025
    static Action* hor_escape_tank(PlayerbotAI* botAI) { return new HorEscapeTankAction(botAI); } // NOSONAR S5025
    static Action* hor_escape_follow(PlayerbotAI* botAI) { return new HorEscapeFollowAction(botAI); } // NOSONAR S5025
    static Action* hor_interrupt_aoe(PlayerbotAI* botAI) { return new HorInterruptAoeAction(botAI); } // NOSONAR S5025
};

#endif
