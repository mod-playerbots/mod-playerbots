/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirThreat.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include <algorithm>

namespace UldHodir
{
namespace
{
float ThreatShare(Player* bot)
{
    Unit* hodir = ViewOf(bot).hodir;
    float const own = hodir->GetThreatMgr().GetThreat(bot);
    if (own <= 0.0f)
        return 0.0f;

    float top = 0.0f;
    for (Player* member : LivingRaiders(bot))
        if (member != bot && PlayerbotAI::IsTank(member))
            top = std::max(top, hodir->GetThreatMgr().GetThreat(member));

    return top > 0.0f ? own / top : 0.0f;
}

bool IsThreatHot(Player* bot)
{
    HodirView& view = ViewOf(bot);
    return Once(view.threatHot,
                [&]
                {
                    return view.ranged && !view.tank && view.hodir->GetVictim() != bot &&
                           ThreatShare(bot) >= ULDUAR_HODIR_THREAT_STEP_OUT_SHARE;
                });
}

float ThreatRing(Player* bot, float margin) { return ViewOf(bot).hodir->GetMeleeRange(bot) + margin; }

bool Reaches(Player* bot, Unit* target, Position const& spot)
{
    return !target || target->GetExactDist2d(&spot) <= AiOf(bot)->GetRange("spell") + CONTACT_DISTANCE +
                                                           bot->GetCombatReach() + target->GetCombatReach();
}

Position FindStepOut(Player* bot, Unit* target)
{
    Unit* hodir = ViewOf(bot).hodir;
    float const clear = ThreatRing(bot, ULDUAR_HODIR_THREAT_STEP_OUT_CLEAR);
    std::vector<HazardCircle> hazards = IcicleHazards(bot, CLEAR_OF_ICICLES);
    hazards.emplace_back(hodir->GetPosition(), clear);
    return ClearSpot(bot, hazards, clear + ULDUAR_HODIR_SWEEP_STEP, ULDUAR_HODIR_SWEEP_STEP,
                     (target ? target : hodir)->GetPosition(),
                     [&](float x, float y) { return Reaches(bot, target, Position(x, y)); });
}
}

bool ThreatKeptOut(Player* bot, Position const& spot)
{
    Unit* hodir = ViewOf(bot).hodir;
    return hodir && hodir->GetExactDist2d(&spot) < ThreatRing(bot, ULDUAR_HODIR_THREAT_STEP_OUT_MARGIN) &&
           IsThreatHot(bot);
}

bool ThreatStepOutDue(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    return view.engaged && !view.freezing && !bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED) &&
           ThreatKeptOut(bot, bot->GetPosition());
}

bool StepOutOfThreat(RaidWalkAction& act, Player* bot)
{
    if (bot->IsMovementPreventedByCasting())
    {
        if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            act.BreakPinningCast();

        return false;
    }

    CutShedHop(bot);

    Unit* hodir = ViewOf(bot).hodir;
    HodirLeg& leg = Mine(bot).stepOut;
    Unit* current = CurrentTargetOf(bot);
    Unit* target = current && current->IsAlive() ? current : nullptr;
    if (!hodir || !KeepsLeg(bot, leg) ||
        hodir->GetExactDist2d(&leg.dest) < ThreatRing(bot, ULDUAR_HODIR_THREAT_STEP_OUT_MARGIN) ||
        !ClearOf(leg.dest, IcicleHazards(bot, CLEAR_OF_ICICLES)) || !Reaches(bot, target, leg.dest))
        leg = LegTo(bot, hodir ? FindStepOut(bot, target) : Position());

    if (IsEmptyPosition(leg.dest))
        return false;

    act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
    ReleaseWalkElsewhere(act, leg.dest);
    return act.WalkTo(leg.dest);
}
}
