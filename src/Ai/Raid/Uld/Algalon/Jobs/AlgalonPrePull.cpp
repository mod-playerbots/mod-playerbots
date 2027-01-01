/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonPrePull.h"
#include "AlgalonHealing.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Playerbots.h"
#include "UldScripts.h"

namespace UldAlgalon
{
namespace
{
constexpr uint32 FIRST_INTRO_MS = 26000;
constexpr uint32 LATER_INTRO_MS = 8500;
}

std::optional<uint32> AlgalonCanBeHitAtMs(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    AlgalonEncounterState const* state = FindState(bot);
    InstanceScript* instance = bot->GetInstanceScript();
    Creature* boss = state && state->engagedMs && instance ? FindAlgalon(bot) : nullptr;
    if (!boss || !boss->IsInCombat() || !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        return std::nullopt;

    bool const introPlayed = instance->GetPersistentData(PERSISTENT_DATA_ALGALON_FIRST_PULL);
    return state->engagedMs + (introPlayed ? LATER_INTRO_MS : FIRST_INTRO_MS);
}

void SetAlgalonPrePullJob(PlayerbotAI* botAI, RaidPrePullJob& job)
{
    Player* bot = botAI->GetBot();
    AlgalonEncounterState const* state = FindState(bot);
    job.ready = state && AlgalonInRoom(bot);
    if (!job.ready)
        return;

    job.boss = state->boss;
    job.tank = GuidOf(GetAlgalonPickupTank(bot));
    if (IsAlgalonTankHealer(bot))
        job.stepsOff |= RaidPrePullSchedule::StepBit(RaidPrePullSchedule::Step::TankCare);
}
}
