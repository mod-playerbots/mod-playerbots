/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyBattleRez.h"

#include "Group.h"
#include "IronAssemblyState.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"

#include <algorithm>
#include <string>
#include <vector>

namespace UldIronAssembly
{
namespace
{
bool IronAssemblyMeltdownDueNear(Player* bot, Position const& spot, uint32 withinMs, float radius)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    uint32 const instanceId = bot->GetInstanceId();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !IronAssemblyMemberCounts(member, instanceId))
            continue;

        uint32 const left = IronAssemblyOverwhelmingPowerLeftMs(member);
        if (left && left <= withinMs && member->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < radius)
            return true;
    }

    return false;
}

constexpr uint32 IRON_ASSEMBLY_REBIRTH_RANKS[] = {48477, 26994, 20748, 20747, 20742, 20739, 20484};

uint32 IronAssemblyRebirthReady(Player* druid)
{
    if (druid->getClass() != CLASS_DRUID)
        return 0;

    for (uint32 rank : IRON_ASSEMBLY_REBIRTH_RANKS)
    {
        if (!druid->HasSpell(rank))
            continue;

        SpellInfo const* info = sSpellMgr->GetSpellInfo(rank);
        if (!info || druid->GetSpellHistory()->HasCooldown(rank) ||
            static_cast<int32>(druid->GetPower(POWER_MANA)) < info->CalcPowerCost(druid, info->GetSchoolMask()))
            return 0;

        return rank;
    }

    return 0;
}

bool IronAssemblyBeingRaised(Group* group, Player* body)
{
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == body || !member->IsAlive())
            continue;

        Spell const* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->m_targets.GetUnitTargetGUID() != body->GetGUID())
            continue;

        SpellInfo const* info = spell->GetSpellInfo();
        if (info->HasEffect(SPELL_EFFECT_RESURRECT) || info->HasEffect(SPELL_EFFECT_RESURRECT_NEW))
            return true;
    }

    return false;
}

enum class IronAssemblyTankLife : uint8
{
    Ready,
    Rising,
    Body,
    Out,
};

IronAssemblyTankLife IronAssemblyTankLifeOf(Group* group, Player* tank, Unit* steelbreaker)
{
    if (tank->IsAlive())
        return IronAssemblySwappedOut(tank, steelbreaker) ? IronAssemblyTankLife::Out : IronAssemblyTankLife::Ready;

    if (tank->getDeathState() != DeathState::Corpse || tank->HasPlayerFlag(PLAYER_FLAGS_GHOST))
        return IronAssemblyTankLife::Out;

    if (tank->isResurrectRequested() || tank->GetUInt32Value(PLAYER_SELF_RES_SPELL) ||
        IronAssemblyBeingRaised(group, tank))
        return IronAssemblyTankLife::Rising;

    return IronAssemblyBotInHall(tank) ? IronAssemblyTankLife::Body : IronAssemblyTankLife::Out;
}

bool IronAssemblyRezDruid(Player* member, uint32 instanceId)
{
    return IronAssemblyMemberCounts(member, instanceId) && GET_PLAYERBOT_AI(member) &&
           !PlayerbotAI::IsTank(member) && IronAssemblyBotInHall(member) &&
           !IronAssemblyOverwhelmingPowerLeftMs(member) && IronAssemblyRebirthReady(member);
}

uint32 GatherIronAssemblyRezBodies(Group* group, Player* bot, Unit* steelbreaker, std::vector<Player*>& bodies)
{
    uint32 const instanceId = bot->GetInstanceId();
    uint32 ready = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != ULDUAR_MAP_ID || member->GetInstanceId() != instanceId ||
            !GET_PLAYERBOT_AI(member) || !PlayerbotAI::IsTank(member))
            continue;

        switch (IronAssemblyTankLifeOf(group, member, steelbreaker))
        {
            case IronAssemblyTankLife::Ready:
            case IronAssemblyTankLife::Rising:
                ++ready;
                break;
            case IronAssemblyTankLife::Body:
                bodies.push_back(member);
                break;
            default:
                break;
        }
    }

    return ready;
}

bool IronAssemblyRezLatched(Player* druid, Player* tank, std::vector<Player*> const& bodies, uint32 instanceId)
{
    return druid && IronAssemblyRezDruid(druid, instanceId) &&
           std::find(bodies.begin(), bodies.end(), tank) != bodies.end();
}

void PickIronAssemblyRezPair(Group* group, std::vector<Player*> const& bodies, uint32 instanceId, Player*& druid,
                             Player*& tank)
{
    druid = nullptr;
    tank = nullptr;
    float best = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IronAssemblyRezDruid(member, instanceId))
            continue;

        for (Player* body : bodies)
        {
            float const distance = member->GetExactDist2d(body);
            if (!druid || distance < best)
            {
                druid = member;
                tank = body;
                best = distance;
            }
        }
    }
}
}

void ElectIronAssemblyRez(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot,
                          IronAssemblyTargets const& targets)
{
    Group* group = bot->GetGroup();
    if (!group || !targets.steelbreaker ||
        !IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
        return;

    std::vector<Player*> bodies;
    uint32 const ready = GatherIronAssemblyRezBodies(group, bot, targets.steelbreaker, bodies);
    if (ready >= 2 || bodies.empty())
    {
        if (!state.rezDruid.IsEmpty())
        {
            state.rezDruid = ObjectGuid::Empty;
            state.rezTank = ObjectGuid::Empty;
        }

        return;
    }

    uint32 const instanceId = bot->GetInstanceId();
    Player* druid = ObjectAccessor::GetPlayer(*bot, state.rezDruid);
    Player* tank = ObjectAccessor::GetPlayer(*bot, state.rezTank);
    if (IronAssemblyRezLatched(druid, tank, bodies, instanceId))
        return;

    PickIronAssemblyRezPair(group, bodies, instanceId, druid, tank);
    state.rezDruid = druid ? druid->GetGUID() : ObjectGuid::Empty;
    state.rezTank = tank ? tank->GetGUID() : ObjectGuid::Empty;
}

static bool DeriveIronAssemblyBattleRez(PlayerbotAI* botAI, Player* bot, IronAssemblyBattleRez& duty)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    Group* group = bot->GetGroup();
    if (!group || !targets.steelbreaker ||
        !IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
    {
        return false;
    }

    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    uint32 const instanceId = bot->GetInstanceId();

    std::vector<Player*> bodies;
    uint32 const ready = GatherIronAssemblyRezBodies(group, bot, targets.steelbreaker, bodies);
    if (ready >= 2 || bodies.empty())
        return false;

    Player* druid = state ? ObjectAccessor::GetPlayer(*bot, state->rezDruid) : nullptr;
    Player* tank = state ? ObjectAccessor::GetPlayer(*bot, state->rezTank) : nullptr;
    if (!IronAssemblyRezLatched(druid, tank, bodies, instanceId))
        PickIronAssemblyRezPair(group, bodies, instanceId, druid, tank);

    if (!druid)
        return false;

    if (druid != bot)
        return false;

    duty.tank = tank;
    duty.spellId = IronAssemblyRebirthReady(bot);

    float const distance = bot->GetExactDist2d(tank);
    if (distance <= ULDUAR_IRON_ASSEMBLY_REBIRTH_CAST_REACH && bot->IsWithinLOSInMap(tank))
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(duty.spellId);
        uint32 const castMs = info ? info->CalcCastTime(bot) : 0;
        if (IronAssemblyMeltdownDueNear(bot, bot->GetPosition(), ULDUAR_IRON_ASSEMBLY_MELTDOWN_STEP_OUT_MS + castMs,
                                        ULDUAR_IRON_ASSEMBLY_MELTDOWN_DANGER_RADIUS))
        {
            return false;
        }

        duty.step = IronAssemblyBattleRezStep::Cast;
        return true;
    }

    Position goal = tank->GetPosition();
    if (distance > ULDUAR_IRON_ASSEMBLY_REBIRTH_CAST_REACH)
    {
        float const scale = ULDUAR_IRON_ASSEMBLY_REBIRTH_WALK_REACH / distance;
        goal = Position(tank->GetPositionX() + (bot->GetPositionX() - tank->GetPositionX()) * scale,
                        tank->GetPositionY() + (bot->GetPositionY() - tank->GetPositionY()) * scale,
                        tank->GetPositionZ());
    }

    if (IronAssemblyMeltdownDueNear(bot, goal, ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS,
                                    ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE))
    {
        return false;
    }

    duty.walkTo = goal;
    duty.step = IronAssemblyBattleRezStep::Walk;
    return true;
}

bool IronAssemblyBattleRezDuty(PlayerbotAI* botAI, Player* bot, IronAssemblyBattleRez& duty)
{
    duty = IronAssemblyBattleRez();
    if (!botAI || !bot || bot->getClass() != CLASS_DRUID || PlayerbotAI::IsTank(bot) ||
        !IronAssemblyFormationActive(botAI))
        return false;

    return DeriveIronAssemblyBattleRez(botAI, bot, duty);
}
}
