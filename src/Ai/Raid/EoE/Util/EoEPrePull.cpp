/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "Creature.h"
#include "EoEData.h"
#include "EoEEncounter_Malygos.h"
#include "EoEEncounter_SpeedKill.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RaidPrePull.h"
#include "TemporarySummon.h"
#include "Timer.h"
#include <cmath>

using namespace EyeOfEternity;

namespace
{
using RaidPrePullSchedule::Step;
using RaidPrePullSchedule::StepBit;

constexpr uint32 MALYGOS_ARRIVAL = 1;
constexpr float TOTEM_PLACE_TOLERANCE = 10.0f;

constexpr uint8 MALYGOS_OFF = StepBit(Step::Army) | StepBit(Step::Potion) | StepBit(Step::LongCast);

uint32 PortalLeftMs(Unit* boss)
{
    Creature* portal = ObjectAccessor::GetCreature(*boss, boss->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT));
    TempSummon* summon = portal ? portal->ToTempSummon() : nullptr;
    return summon ? summon->GetTimer() : 0;
}

uint32 LandsInMs(Unit* boss)
{
    float const fromCenter = boss->GetExactDist2d(MALYGOS_CENTER_POSITION.x, MALYGOS_CENTER_POSITION.y);
    float const flightYd = std::fabs(fromCenter - MALYGOS_LANDING_OFFSET);
    return PortalLeftMs(boss) + MALYGOS_LANDING_DROP_MS + static_cast<uint32>(flightYd * MALYGOS_LANDING_MS_PER_YARD);
}

RaidPrePullArrival MalygosArrival(PlayerbotAI* botAI)
{
    Unit* boss = GetMalygos(botAI->GetBot());
    if (!boss || !boss->IsFullHealth() || !boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        return {};

    RaidPrePullArrival arrival;
    arrival.id = MALYGOS_ARRIVAL;
    arrival.scriptStarts = boss->IsInCombat();
    if (arrival.scriptStarts)
        arrival.scriptZeroMs = getMSTime() + LandsInMs(boss);

    return arrival;
}

RaidPrePullJob MalygosJob(PlayerbotAI* botAI, uint32 /*arrival*/, ObjectGuid /*selected*/)
{
    Player* bot = botAI->GetBot();
    Unit* boss = GetMalygos(bot);
    if (!boss || !boss->IsInCombat())
        return {};

    Player* tank = MainTankOf(bot);
    Point const place = P1HoldOf(bot, true).at;

    RaidPrePullJob job;
    job.ready = true;
    job.boss = boss->GetGUID();
    job.tank = tank ? tank->GetGUID() : ObjectGuid::Empty;
    job.takesBoss = tank == bot;
    job.leavesAtZero = true;
    job.stepsOff = MALYGOS_OFF;
    if (bot->GetExactDist2d(place.x, place.y) > TOTEM_PLACE_TOLERANCE)
        job.stepsOff |= StepBit(Step::Totems);
    if (RunningSpeedKill(bot))
        job.stepsOff |= StepBit(Step::MirrorImage);

    return job;
}

std::string MalygosMissing(PlayerbotAI* /*botAI*/, uint32 /*arrival*/, Unit* /*selected*/)
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "eoe_prepull_use_iris",
        "Malygos needs no countdown. Use the Focusing Iris, the bots get ready while he flies in", {});
}
}

void AddEoEPrePull()
{
    RegisterRaidPrePull({EOE_MAP_ID, &MalygosArrival, &MalygosJob, &MalygosMissing});
}
