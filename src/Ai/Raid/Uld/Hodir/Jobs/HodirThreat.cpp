/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirThreat.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "AiObjectContext.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "HodirCommon.h"

using namespace EncounterHelpers;

namespace UldHodir
{
float GetHodirThreatShare(Unit* hodir, Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!hodir || !group)
        return 0.0f;

    float const own = hodir->GetThreatMgr().GetThreat(bot);
    if (own <= 0.0f)
        return 0.0f;

    float top = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->GetMapId() == bot->GetMapId() &&
            PlayerbotAI::IsTank(member))
            top = std::max(top, hodir->GetThreatMgr().GetThreat(member));
    }

    return top > 0.0f ? own / top : 0.0f;
}

static float HodirThreatRing(Unit* hodir, Player* bot)
{
    return hodir->GetMeleeRange(bot) + ULDUAR_HODIR_THREAT_STEP_OUT_MARGIN;
}

static bool IsHodirThreatHot(Unit* hodir, Player* bot)
{
    return PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsTank(bot) && hodir->GetVictim() != bot &&
           GetHodirThreatShare(hodir, bot) >= ULDUAR_HODIR_THREAT_STEP_OUT_SHARE;
}

bool IsHodirThreatKeptOut(PlayerbotAI* botAI, Player* bot, Position const& spot)
{
    Unit* hodir = bot ? GetHodir(botAI) : nullptr;
    return hodir && hodir->GetExactDist2d(&spot) < HodirThreatRing(hodir, bot) && IsHodirThreatHot(hodir, bot);
}

bool IsHodirThreatStepOutDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsHodirEngaged(botAI) || IsHodirFlashFreezeIncoming(botAI) ||
        bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED))
        return false;

    return IsHodirThreatKeptOut(botAI, bot, bot->GetPosition());
}

static Unit* HodirStepOutTarget(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() ? target : nullptr;
}

static bool HodirStepOutReaches(PlayerbotAI* botAI, Player* bot, Unit* target, float x, float y)
{
    return !target || target->GetExactDist2d(x, y) <= botAI->GetRange("spell") + CONTACT_DISTANCE +
                                                           bot->GetCombatReach() + target->GetCombatReach();
}

static bool IsClearOfIcicles(Player* bot, Position const& spot)
{
    for (HazardCircle const& icicle : CollectHodirIcicleHazards(bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS,
                                                               ULDUAR_HODIR_ICE_SHARDS_CLEAR,
                                                               ULDUAR_HODIR_BIG_SHARDS_CLEAR))
        if (icicle.first.GetExactDist2d(&spot) < icicle.second)
            return false;

    return true;
}

bool IsHodirThreatStepOutClear(PlayerbotAI* botAI, Player* bot, Position const& dest)
{
    Unit* hodir = GetHodir(botAI);
    return hodir && hodir->GetExactDist2d(&dest) >= HodirThreatRing(hodir, bot) && IsClearOfIcicles(bot, dest) &&
           HodirStepOutReaches(botAI, bot, HodirStepOutTarget(botAI), dest.GetPositionX(), dest.GetPositionY());
}

Position FindHodirThreatStepOut(PlayerbotAI* botAI, Player* bot)
{
    Unit* hodir = GetHodir(botAI);
    if (!hodir)
        return Position();

    float const clear = hodir->GetMeleeRange(bot) + ULDUAR_HODIR_THREAT_STEP_OUT_CLEAR;
    std::vector<HazardCircle> hazards = CollectHodirIcicleHazards(
        bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS, ULDUAR_HODIR_ICE_SHARDS_CLEAR, ULDUAR_HODIR_BIG_SHARDS_CLEAR);
    hazards.emplace_back(hodir->GetPosition(), clear);

    Unit* target = HodirStepOutTarget(botAI);
    Position const prefer = target ? target->GetPosition() : hodir->GetPosition();

    return FindNearestPositionClearOfHazards(bot, hazards, clear + ULDUAR_HODIR_SWEEP_STEP, ULDUAR_HODIR_SWEEP_STEP,
                                             ULDUAR_HODIR_SWEEP_ANGLE_STEP, &prefer,
                                             [&](float x, float y)
                                             { return HodirStepOutReaches(botAI, bot, target, x, y); });
}
}
