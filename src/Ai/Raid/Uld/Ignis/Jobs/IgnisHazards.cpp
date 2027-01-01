/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisHazards.h"
#include "Creature.h"
#include "GenericSpellActions.h"
#include "IgnisKite.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>

namespace UldIgnis
{
namespace
{
constexpr float SCORCH_FRONT_DEGREES = 90.0f;

std::vector<Creature*> MoltenConstructs(Player* bot)
{
    std::vector<Creature*> constructs = ConstructsSeen(bot);
    std::erase_if(constructs, [](Creature* construct) { return !IsMolten(construct); });
    return constructs;
}

Creature* NearestInReach(Player* bot, std::vector<Creature*> const& hazards)
{
    return NearestTo(bot, hazards,
                     [bot](Creature* hazard) { return bot->GetExactDist2d(hazard) <= ULDUAR_IGNIS_AVOID_RADIUS; });
}

Spell* FlameJets(Player* bot)
{
    Creature* boss = ViewOf(bot).boss;
    Spell* spell = boss && boss->HasUnitState(UNIT_STATE_CASTING) ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL)
                                                                  : nullptr;
    bool const jets = spell && (spell->m_spellInfo->Id == SPELL_IGNIS_FLAME_JETS ||
                                spell->m_spellInfo->Id == SPELL_IGNIS_FLAME_JETS_25);
    return jets ? spell : nullptr;
}
}

bool IgnisFleeAction::Execute(Event /*event*/)
{
    Creature* hazard = _hazard(bot);
    return hazard && FleePosition(hazard->GetPosition(), ULDUAR_IGNIS_AVOID_RADIUS);
}

Creature* PatchToFlee(Player* bot) { return Engaged(bot) ? NearestInReach(bot, LitPatches(bot)) : nullptr; }

Creature* MoltenToFlee(Player* bot)
{
    IgnisView const& view = ViewOf(bot);
    if (!view.engaged || view.boss->GetVictim() == bot || HeldConstruct(bot))
        return nullptr;

    return NearestInReach(bot, MoltenConstructs(bot));
}

bool BehindMeetsFire(Player* bot)
{
    Unit* target = Engaged(bot) ? CurrentTargetOf(bot) : nullptr;
    if (!target || (target == ViewOf(bot).boss && InArc(StanceOf(target), At(bot), SCORCH_FRONT_DEGREES)))
        return false;

    Point const behind = SetBehindSpot(bot, target);
    auto const burns = [&](Creature* hazard) { return Distance(At(hazard), behind) <= ULDUAR_IGNIS_AVOID_RADIUS; };
    return std::ranges::any_of(LitPatches(bot), burns) || std::ranges::any_of(MoltenConstructs(bot), burns);
}

bool CastsIntoJets(Player* bot) { return bot->HasUnitState(UNIT_STATE_CASTING) && Engaged(bot) && FlameJets(bot); }

bool StopLateCast(Player* bot)
{
    Spell* jets = CastsIntoJets(bot) ? FlameJets(bot) : nullptr;
    Spell* own = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!jets || !own || own->GetCastTimeRemaining() < jets->GetCastTimeRemaining())
        return false;

    bot->CastStop();
    return true;
}

bool VetoLateCast(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    Spell* jets = FlameJets(bot);
    int32 const left = jets ? jets->GetCastTimeRemaining() : 0;
    auto* const cast = left > 0 ? dynamic_cast<CastSpellAction*>(action) : nullptr;
    if (!cast || dynamic_cast<CastMeleeSpellAction*>(action))
        return false;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    SpellInfo const* info = sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", cast->getSpell()));
    return info && static_cast<int32>(info->CalcCastTime()) >= left;
}
}
