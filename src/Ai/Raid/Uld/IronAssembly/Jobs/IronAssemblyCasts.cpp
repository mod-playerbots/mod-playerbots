/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyCasts.h"
#include "IronAssemblyHazards.h"

namespace UldIronAssembly
{
namespace
{
char const* ReadyInterrupt(Player* member, Unit* brundir)
{
    return Castable(member,
                    {"kick", "pummel", "shield bash", "counterspell", "wind shear", "mind freeze", "hammer of justice",
                     "bash", "kidney shot", "shockwave"},
                    brundir);
}

bool CastingChainLightning(Unit* brundir)
{
    return brundir->HasUnitState(UNIT_STATE_CASTING) &&
           (brundir->FindCurrentSpellBySpellId(SPELL_CHAIN_LIGHTNING_10_MAN) ||
            brundir->FindCurrentSpellBySpellId(SPELL_CHAIN_LIGHTNING_25_MAN));
}
}

bool InterruptDue(Player* bot)
{
    Unit* brundir = ViewOf(bot).members.brundir;
    bool const whirl = HasEither(brundir, SPELL_LIGHTNING_WHIRL_10_MAN, SPELL_LIGHTNING_WHIRL_25_MAN);
    if (!brundir || (!whirl && !CastingChainLightning(brundir)) || !ReadyInterrupt(bot, brundir) ||
        MustMove(bot, bot))
        return false;

    int const turn = whirl ? 0 : 1;
    int ahead = 0;
    for (Player* member : Raid(bot))
        if (ahead <= turn && member->GetGUID() < bot->GetGUID() && ReadyInterrupt(member, brundir) &&
            !MustMove(bot, member))
            ++ahead;

    return ahead == turn;
}

SpellOn BrundirInterrupt(Player* bot)
{
    Unit* brundir = ViewOf(bot).members.brundir;
    return {brundir ? ReadyInterrupt(bot, brundir) : nullptr, brundir};
}

SpellOn ShieldDispel(Player* bot)
{
    Unit* molgeim = ViewOf(bot).members.molgeim;
    bool const shielded = HasEither(molgeim, SPELL_SHIELD_OF_RUNES_10_MAN, SPELL_SHIELD_OF_RUNES_25_MAN);
    return {shielded ? Castable(bot, {"spellsteal", "purge", "dispel magic"}, molgeim) : nullptr, molgeim};
}

SpellOn PunchDispel(Player* bot)
{
    if (ViewOf(bot).members.steelbreaker)
        for (Player* member : Raid(bot))
            if (HasEither(member, SPELL_FUSION_PUNCH_10_MAN, SPELL_FUSION_PUNCH_25_MAN))
                if (char const* dispel = Castable(bot, {"dispel magic", "cleanse", "mass dispel"}, member))
                    return {dispel, member};

    return {};
}
}
