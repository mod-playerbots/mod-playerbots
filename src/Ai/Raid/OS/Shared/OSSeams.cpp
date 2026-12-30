/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSSeams.h"
#include "Drakes.h"
#include "OSDefinitions.h"
#include "OSShared.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Sartharion.h"

namespace ObsidianSanctum
{
namespace
{
struct EncounterHooks
{
    EncounterDefinition const& (*definition)();
    RaidBurstWindow (*burstWindow)(PlayerbotAI* botAI);
    std::vector<uint32> openerBosses;
};

EncounterHooks const* LiveHooks(PlayerbotAI* botAI)
{
    static std::vector<EncounterHooks> const rows = {
        {&OsSartharionDefinition, &SartharionBurstWindow, {NpcId::Sartharion}},
        {&OsDrakesTenebronDefinition, nullptr, {NpcId::Tenebron}},
        {&OsDrakesShadronDefinition, &ShadronBurstWindow, {NpcId::Shadron}},
        {&OsDrakesVesperonDefinition, nullptr, {NpcId::Vesperon}},
    };
    for (EncounterHooks const& row : rows)
        if (row.definition().Live(botAI))
            return &row;

    return nullptr;
}
}

bool OsRedirectsKeptForPull(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return (bot->getClass() == CLASS_HUNTER || bot->getClass() == CLASS_ROGUE) && IsDutyBot(bot) &&
           bot->GetMapId() == OS_MAP_ID && InsideRoom(bot) && !LiveHooks(botAI);
}

RaidBurstWindow OsLiveBurstWindow(PlayerbotAI* botAI)
{
    EncounterHooks const* live = LiveHooks(botAI);
    return live && live->burstWindow ? live->burstWindow(botAI) : RaidBurstWindow();
}

std::vector<uint32> const& OsOpenerBosses(PlayerbotAI* botAI)
{
    static std::vector<uint32> const none;
    EncounterHooks const* live = LiveHooks(botAI);
    return live ? live->openerBosses : none;
}
}
