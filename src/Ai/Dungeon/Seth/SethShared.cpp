/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SethShared.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <cmath>
#include <string_view>

using namespace EncounterHelpers;

namespace SethShared
{

// Shared

namespace
{

constexpr std::string_view BossName(SethBosses boss)
{
    switch (boss)
    {
        case SethBosses::DATA_DARKWEAVER_SYTH:
            return "darkweaver syth";
        case SethBosses::DATA_ANZU:
            return "anzu";
        case SethBosses::DATA_IKISS:
            return "talon king ikiss";
        default:
            return {};
    }
}

} // end anonymous namespace (Shared)

Unit* GetSethBoss(Player* bot, SethBosses boss)
{
    if (!IsBossInProgress(bot, MAP_AUCHINDOUN_SETHEKK_HALLS, Id(boss)))
        return nullptr;

    return FindThreatTarget(bot, BossName(boss));
}

// Talon King Ikiss

// Take one step along the shorter way around the pillar toward targetAngle, at the bot's current
// distance from the pillar.
bool GetStepAroundPillar(Player* bot, float targetAngle, float& stepX, float& stepY)
{
    float const botAngle = PILLAR_CENTER.GetAngle(bot);
    float delta = Position::NormalizeOrientation(targetAngle - botAngle);
    if (delta > static_cast<float>(M_PI))
        delta -= 2.0f * static_cast<float>(M_PI);

    if (std::fabs(delta) < PILLAR_ANGULAR_TOLERANCE)
        return false;

    float const stepAngle =
        botAngle + std::clamp(delta, -PILLAR_ANGULAR_STEP, PILLAR_ANGULAR_STEP);
    float const radius = bot->GetExactDist2d(PILLAR_CENTER);

    stepX = PILLAR_CENTER.GetPositionX() + radius * std::cos(stepAngle);
    stepY = PILLAR_CENTER.GetPositionY() + radius * std::sin(stepAngle);

    return true;
}

}
