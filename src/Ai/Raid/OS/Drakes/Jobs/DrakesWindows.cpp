/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesWindows.h"

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace OsDrakes
{
RaidBurstWindow ShadronBurstWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Creature* shadron = SoloDrakeAnyPhase(bot, SoloDrake::Shadron);
    bool const immune = shadron && shadron->HasAura(SPELL_GIFT_OF_TWILIGHT_SHADOW);
    return immune ? RaidBurstWindow{false, false} : RaidBurstWindow();
}

std::vector<uint32> const& TenebronOpenerBosses(PlayerbotAI* /*botAI*/)
{
    static std::vector<uint32> const bosses = {NpcId::Tenebron};
    return bosses;
}

std::vector<uint32> const& ShadronOpenerBosses(PlayerbotAI* /*botAI*/)
{
    static std::vector<uint32> const bosses = {NpcId::Shadron};
    return bosses;
}

std::vector<uint32> const& VesperonOpenerBosses(PlayerbotAI* /*botAI*/)
{
    static std::vector<uint32> const bosses = {NpcId::Vesperon};
    return bosses;
}
}
