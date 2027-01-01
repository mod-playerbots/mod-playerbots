/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYCASTS_H
#define PLAYERBOTS_ULDIRONASSEMBLYCASTS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
struct SpellOn
{
    char const* spell = nullptr;
    Unit* target = nullptr;

    explicit operator bool() const { return spell; }
};

bool InterruptDue(Player* bot);
SpellOn BrundirInterrupt(Player* bot);
SpellOn ShieldDispel(Player* bot);
SpellOn PunchDispel(Player* bot);

template <SpellOn (*Pick)(Player*)>
bool CastPick(Player* bot)
{
    SpellOn const pick = Pick(bot);
    return pick && AiOf(bot)->CastSpell(pick.spell, pick.target);
}
}

#endif
