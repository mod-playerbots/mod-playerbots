/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrTanks.h"

#include <vector>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrState.h"
#include "Unit.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_TAUNT_RANGE = 30.0f;
constexpr uint32 TWIN_FETCH_STALL_MS = 2000;

bool PullCalled(PlayerbotAI* botAI, TwinValkyrState const& state)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : TwinTankGuids(bot))
    {
        Player* tank = ObjectAccessor::GetPlayer(*bot, guid);
        PlayerbotAI* tankAI = tank ? GET_PLAYERBOT_AI(tank) : nullptr;
        if (!tankAI)
            continue;

        ObjectGuid const target = tankAI->GetAiObjectContext()->GetValue<ObjectGuid>("pull target")->Get();
        if (!target.IsEmpty() && (target == state.fjola || target == state.eydis))
            return true;
    }

    return false;
}
}

std::vector<ObjectGuid> ResolveTwinTanks(Group* group)
{
    auto const isTank = [](Player* member)
    { return PlayerbotAI::IsTank(member) || PlayerbotAI::IsTank(member, true); };

    ObjectGuid flagged;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (slot.flags & MEMBER_FLAG_MAINTANK)
        {
            flagged = slot.guid;
            break;
        }
    }

    Player* mainTank = nullptr;
    std::vector<Player*> assistants;
    std::vector<Player*> others;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive())
            continue;

        if (member->GetGUID() == flagged)
        {
            mainTank = member;
            continue;
        }

        if (!isTank(member))
            continue;

        if (flagged.IsEmpty() && !mainTank)
            mainTank = member;
        else
            (group->IsAssistant(member->GetGUID()) ? assistants : others).push_back(member);
    }

    std::vector<ObjectGuid> tanks;
    if (mainTank)
        tanks.push_back(mainTank->GetGUID());

    for (std::vector<Player*> const* list : {&assistants, &others})
        for (Player* tank : *list)
            if (tanks.size() < 2)
                tanks.push_back(tank->GetGUID());

    return tanks;
}

std::vector<ObjectGuid> TwinTankGuids(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (state && state->tankGroup == group->GetGUID())
        return state->tanks;

    return ResolveTwinTanks(group);
}

TwinTankRole TankRoleOf(Player* bot)
{
    std::vector<ObjectGuid> const tanks = TwinTankGuids(bot);
    if (tanks.empty())
        return TwinTankRole::None;

    if (tanks[0] == bot->GetGUID())
        return tanks.size() == 1 ? TwinTankRole::Both : TwinTankRole::Fjola;

    return tanks.size() > 1 && tanks[1] == bot->GetGUID() ? TwinTankRole::Eydis : TwinTankRole::None;
}

Player* GetTwinTank(Player* bot, Unit* twin)
{
    TwinColour const colour = TwinColourOf(twin);
    if (!bot || colour == TwinColour::None)
        return nullptr;

    std::vector<ObjectGuid> const tanks = TwinTankGuids(bot);
    if (tanks.empty())
        return nullptr;

    return ObjectAccessor::GetPlayer(*bot, colour == TwinColour::Light || tanks.size() == 1 ? tanks[0] : tanks[1]);
}

bool IsTwinTank(Player* bot, Unit* twin)
{
    TwinColour const colour = TwinColourOf(twin);
    if (!bot || colour == TwinColour::None)
        return false;

    TwinTankRole const role = TankRoleOf(bot);
    return role == TwinTankRole::Both ||
           role == (colour == TwinColour::Light ? TwinTankRole::Fjola : TwinTankRole::Eydis);
}

bool TwinValkyrFetchDue(PlayerbotAI* botAI, Unit* twin)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    TwinColour const colour = TwinColourOf(twin);
    if (!state || colour == TwinColour::None || twin->GetVictim() == botAI->GetBot())
        return false;

    if (!state->pull.engaged)
        return IsTwinAttackable(twin) && PullCalled(botAI, *state);

    TwinApproach const& approach = state->pull.approach[colour == TwinColour::Light ? 0 : 1];
    Position const spot = CampTankSpot(state->pull.camp, colour, state->tanks.size());
    return approach.valid && twin->GetExactDist2d(spot) > TWIN_TAUNT_RANGE &&
           getMSTimeDiff(approach.sinceMs, getMSTime()) >= TWIN_FETCH_STALL_MS;
}

char const* TwinTankFormSpell(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return nullptr;

    ShapeshiftForm const form = bot->GetShapeshiftForm();
    if (bot->getClass() == CLASS_WARRIOR)
    {
        bool const due = form != FORM_DEFENSIVESTANCE && botAI->CanCastSpell("defensive stance", bot);
        return due ? "defensive stance" : nullptr;
    }

    if (bot->getClass() != CLASS_DRUID || form == FORM_BEAR || form == FORM_DIREBEAR)
        return nullptr;

    for (char const* spell : {"dire bear form", "bear form"})
        if (botAI->CanCastSpell(spell, bot))
            return spell;

    return nullptr;
}
}
