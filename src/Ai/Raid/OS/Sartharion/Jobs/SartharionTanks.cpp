/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTanks.h"

#include "Creature.h"
#include "Group.h"
#include "GroupReference.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionDrakes.h"
#include "SartharionState.h"
#include "SartharionWindows.h"
#include "SharedDefines.h"
#include "Strategy.h"

#include <list>

namespace OsSartharion
{
bool MainTankDragDone(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->mainTankDragged;
}

uint32 MainTankDragArrivedMs(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state ? state->mainTankDragArrivedMs : 0;
}

uint32 MainTankDragStartedMs(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state ? state->mainTankDragStartedMs : 0;
}

Unit* DemoralizeTargetFor(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_WARRIOR || !PlayerbotAI::IsMainTank(bot) || !OnThePlatform(bot) ||
        !SartharionEncounterActive(bot))
        return nullptr;

    Unit* boss = GetSartharion(bot);
    if (!boss || boss->GetVictim() != bot || !bot->IsWithinMeleeRange(boss) ||
        boss->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_ATTACK_POWER) < 0)
        return nullptr;

    return botAI->CanCastSpell("demoralizing shout", boss) ? boss : nullptr;
}

bool MainTankKeepsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return LoneOffTankRaid(bot) && OnThePlatform(bot) && SartharionDamageImmune(bot);
}

bool RaidHasSecondOffTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && PlayerbotAI::IsAssistTankOfIndex(member, 1))
            return true;
    }
    return false;
}

bool LeavesDrakesToOffTank(Player* bot)
{
    if (!SartharionStateOf(bot) || !OnThePlatform(bot) || !PlayerbotAI::IsAssistTank(bot) || IsOffTank(bot))
        return false;

    Player* offTank = GetOffTank(bot);
    return offTank && offTank != bot && OnThePlatform(offTank);
}

bool DrakeTauntWasted(Player* bot, Unit* drake)
{
    return drake->GetVictim() == bot || drake->GetDiminishing(DIMINISHING_TAUNT) >= DIMINISHING_LEVEL_TAUNT_IMMUNE;
}

bool OffTankAtPile(Player* bot)
{
    return bot && PlayerbotAI::IsAssistTank(bot) && OnThePlatform(bot) && DrakesGone(bot);
}

Unit* PileAddFor(Player* bot)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, OFFTANK_PICKUP_ENTRIES, LAVA_BLAZE_TAUNT_RANGE);

    Unit* pick = nullptr;
    bool pickLoose = false;
    float best = 0.0f;
    for (Creature* add : found)
    {
        if (!add || !add->IsAlive() || add->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || !InsideRoom(add))
            continue;

        Unit* victim = add->GetVictim();
        Player* holder = victim ? victim->ToPlayer() : nullptr;
        if (holder && holder != bot && PlayerbotAI::IsAssistTank(holder))
            continue;

        bool const loose = victim != bot;
        float const distance = bot->GetExactDist2d(add);
        if (!pick || (loose != pickLoose ? loose : distance < best))
        {
            pick = add;
            pickLoose = loose;
            best = distance;
        }
    }
    return pick;
}

void AppendSartharionTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions, TargetValueExclusionType type)
{
    Player* bot = botAI->GetBot();
    if (type != TargetValueExclusionType::TankTarget)
        return;

    if (OffTankAtPile(bot))
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, OFFTANK_PICKUP_ENTRIES, ROOM_SEARCH_RADIUS);
        for (Creature* add : found)
        {
            Player* holder = add->GetVictim() ? add->GetVictim()->ToPlayer() : nullptr;
            if (holder && holder != bot && PlayerbotAI::IsAssistTank(holder))
                exclusions.insert(add->GetGUID());
        }
    }
    else if (!LeavesDrakesToOffTank(bot))
        return;

    for (Unit* drake : LandedDrakes(bot))
        exclusions.insert(drake->GetGUID());

    if (Unit* boss = GetSartharion(bot))
        exclusions.insert(boss->GetGUID());
}

void WarnWithoutOffTank(SartharionEncounterState& state, Player* bot)
{
    if (state.offTankWarned || GetOffTank(bot))
        return;

    state.offTankWarned = true;
    LOG_WARN("playerbots", "Obsidian Sanctum: raid has no assist tank, every off-tank behaviour stays inactive");
}
}
