/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonCommon.h"
#include "AlgalonPrePull.h"
#include "AuriayaOpening.h"
#include "HodirOpening.h"
#include "IgnisCommon.h"
#include "IronAssemblyTanks.h"
#include "MimironCommon.h"
#include "MimironPrePull.h"
#include "RaidWaitingPlaces.h"
#include "UldData.h"
#include "UldScripts.h"
#include "VezaxCommon.h"
#include "VezaxState.h"
#include "XT002Formation.h"

void AddUldWaitingBosses()
{
    using RaidPrePullSchedule::Step;
    using RaidPrePullSchedule::StepBit;

    RaidWaitingBosses const bosses = {
        {.entry = UldVezax::NPC_VEZAX,
         .leaderRange = 90.0f,
         .stepsOff = StepBit(Step::Army),
         .facing = UldVezax::ULDUAR_VEZAX_ARC_ORIENTATION,
         .opening = &UldVezax::VezaxWaitingSpot},
        {.entry = NPC_HODIR,
         .leaderRange = 90.0f,
         .stepsOff = StepBit(Step::Totems),
         .facing = -RaidRows::RAID_PI / 2.0f,
         .opening = &UldHodir::HodirWaitingSpot},
        {.entry = UldIgnis::NPC_IGNIS,
         .leaderRange = 60.0f,
         .stepsOff = StepBit(Step::Totems),
         .facing = -RaidRows::RAID_PI / 2.0f},
        {.entry = NPC_KOLOGARN,
         .leaderRange = 70.0f,
         .stepsOff = StepBit(Step::Totems),
         .facing = RaidRows::RAID_PI,
         .company = true},
        {.entry = NPC_STEELBREAKER,
         .leaderRange = 70.0f,
         .stepsOff = StepBit(Step::Army) | StepBit(Step::Totems) | StepBit(Step::MirrorImage),
         .facing = 0.0f,
         .company = true,
         .companyStops = UldIronAssembly::BrundirStops(),
         .puller = &UldIronAssembly::SteelbreakerTank},
        {.entry = NPC_XT002,
         .leaderRange = 90.0f,
         .stepsOff = StepBit(Step::Army) | StepBit(Step::Totems) | StepBit(Step::MirrorImage) |
                     StepBit(Step::Potion) | StepBit(Step::LongCast),
         .facing = RaidRows::RAID_PI,
         .stop = UldXT002::ULDUAR_XT002_WALK_STOP,
         .block = Position(827.0f, -12.6f, 409.8f),
         .stepsUp = true,
         .opening = &UldXT002::XT002WaitingSpot},
        {.entry = NPC_AURIAYA,
         .leaderRange = 90.0f,
         .stepsOff = StepBit(Step::Army) | StepBit(Step::Totems),
         .facing = RaidRows::Radians(114.5f),
         .stop = Position(1938.74f, 42.06f, 411.4f),
         .neverStops = true,
         .zeroAtStop = true,
         .packRadius = 12.0f,
         .opening = &UldAuriaya::AuriayaWaitingSpot},
        {.entry = NPC_FLAME_LEVIATHAN, .noCountdown = true},
        {.entry = NPC_THORIM, .noCountdown = true},
        {.entry = NPC_MIMIRON, .noCountdown = true},
        {.entry = UldMimiron::NPC_LEVIATHAN_MKII,
         .noCountdown = true,
         .stepsOff = StepBit(Step::Army) | StepBit(Step::Totems) | StepBit(Step::Potion),
         .scriptZeroMs = &UldMimiron::MimironWakesAtMs,
         .scriptJob = &UldMimiron::SetMimironPrePullJob},
        {.entry = UldAlgalon::PB_NPC_ALGALON,
         .noCountdown = true,
         .stepsOff = StepBit(Step::Redirect) | StepBit(Step::Potion),
         .scriptZeroMs = &UldAlgalon::AlgalonCanBeHitAtMs,
         .scriptJob = &UldAlgalon::SetAlgalonPrePullJob},
    };
    RegisterRaidWaitingBosses(ULDUAR_MAP_ID, bosses);
}
