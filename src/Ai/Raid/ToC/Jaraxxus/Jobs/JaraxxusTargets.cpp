/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusTargets.h"

#include "Creature.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidDirectTargeting.h"
#include "Timer.h"
#include "ToCEncounterGate.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
Creature* FirstSelectable(Player* bot, std::vector<ObjectGuid> const& guids)
{
    for (ObjectGuid guid : guids)
    {
        Creature* creature = ResolveAlive(bot, guid);
        if (creature && !creature->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            return creature;
    }

    return nullptr;
}
}

Unit* GetJaraxxusFocusAdd(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return nullptr;

    Unit* focus = FirstSelectable(bot, scan->portals);
    if (!focus)
        focus = FirstSelectable(bot, scan->volcanoes);
    if (!focus)
        focus = FirstAlive(bot, scan->mistresses);
    if (!focus)
        focus = FirstAlive(bot, scan->infernals);

    return focus;
}

Unit* GetJaraxxusDpsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!StateOf(bot) || !IsRaidDpsBot(bot))
        return nullptr;

    Unit* target = nullptr;
    if (ToCEncounterGateOpen(botAI, ToCEncounter::Jaraxxus))
    {
        auto const belongs = [](Unit* unit)
        { return IsJaraxxusAdd(unit) || unit->GetEntry() == static_cast<uint32>(ToCNpcs::NPC_JARAXXUS); };

        target = GetRaidHumanSkull(botAI, belongs);
        if (!target)
        {
            if (Unit* focus = GetJaraxxusFocusAdd(botAI))
                target = focus;
            else if (Unit* boss = GetJaraxxus(botAI); boss && boss->IsInCombat())
                target = boss;
        }
    }

    return target;
}

bool JaraxxusThreatCapped(Player* bot)
{
    JaraxxusMine* mine = StateOf(bot) && IsRaidDpsBot(bot) ? Mine(bot) : nullptr;
    if (!mine)
        return false;

    ThreatCapLatch& cap = mine->threatCap;
    uint32 const now = getMSTime();
    if (cap.memoValid && cap.memoMs == now)
        return cap.value;

    cap.memoValid = true;
    cap.memoMs = now;
    cap.value = false;

    Unit* boss = FindJaraxxus(bot);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank || tank == bot || (!PlayerbotAI::IsTank(tank) && !PlayerbotAI::IsTank(tank, true)))
        return false;

    float const own = boss->GetThreatMgr().GetThreat(bot);
    float const held = boss->GetThreatMgr().GetThreat(tank);
    if (!cap.capped && own > 0.0f && own >= JARAXXUS_THREAT_CAP * held)
        cap.capped = true;
    else if (cap.capped && own < JARAXXUS_THREAT_RELEASE * held)
        cap.capped = false;

    cap.value = cap.capped;
    return cap.value;
}
}
