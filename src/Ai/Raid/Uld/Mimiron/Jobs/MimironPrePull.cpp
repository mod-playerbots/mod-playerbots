/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironPrePull.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "EncounterHelpers.h"
#include "InstanceScript.h"
#include "MimironCommon.h"
#include "MimironHandover.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidEncounter.h"
#include "RaidInstanceState.h"
#include "Timer.h"
#include "UldEncounterGate.h"

namespace UldMimiron
{
namespace
{
constexpr uint32 WAKES_AFTER_MS = 8100;
constexpr uint32 WAKES_AFTER_BUTTON_MS = 13300;
constexpr uint32 MIMIRON_DATA_HARD_MODE = 1;

RaidInstanceState<uint32> starts;

Creature* InstanceCreature(Player* bot, uint32 data)
{
    InstanceScript* instance = bot->GetInstanceScript();
    return instance ? instance->GetCreature(data) : nullptr;
}

bool ButtonPressed(Player* bot)
{
    Creature* mimiron = InstanceCreature(bot, ULD_BOSS_MIMIRON);
    return mimiron && mimiron->AI() && mimiron->AI()->GetData(MIMIRON_DATA_HARD_MODE);
}
}

std::optional<uint32> MimironWakesAtMs(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 const instanceId = bot->GetInstanceId();
    if (!BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
    {
        starts.Reset(instanceId);
        return std::nullopt;
    }

    uint32& startedMs = starts.For(instanceId);
    uint32 const now = getMSTime();
    if (!startedMs)
        startedMs = now;

    if (getMSTimeDiff(startedMs, now) > WAKES_AFTER_BUTTON_MS + RaidPrePullSchedule::EXPIRE_AFTER_ZERO_MS)
        return std::nullopt;

    Creature* mkII = InstanceCreature(bot, ULD_DATA_MIMIRON_MKII);
    if (!mkII || !mkII->IsAlive() || !mkII->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        return std::nullopt;

    return startedMs + (ButtonPressed(bot) ? WAKES_AFTER_BUTTON_MS : WAKES_AFTER_MS);
}

void SetMimironPrePullJob(PlayerbotAI* botAI, RaidPrePullJob& job)
{
    Player* bot = botAI->GetBot();
    Creature* mkII = InstanceCreature(bot, ULD_DATA_MIMIRON_MKII);
    job.ready = mkII && InRoom(bot);
    if (!job.ready)
        return;

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    job.boss = mkII->GetGUID();
    job.tank = tank ? tank->GetGUID() : ObjectGuid::Empty;
    job.takesBoss = tank == bot && (!ButtonPressed(bot) || HandoverStepOf(bot) != MimironHandoverStep::Pocket);
    job.waitsAtBoss = true;
}
}
