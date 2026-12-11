/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesDodges.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"

#include <cmath>
#include <list>
#include <vector>

namespace OsDrakes
{
namespace
{
constexpr float DRAKE_BREATH_DEPTH = 15.0f;
constexpr float DRAKE_BREATH_ARC_DEGREES = 60.0f;
constexpr float DRAKE_BREATH_MARGIN_DEGREES = 30.0f;
constexpr float DRAKE_BREATH_STAND_OFF = 2.0f;

std::vector<Position> FissuresNear(Player* bot, float radius)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NpcId::TwilightFissure, radius);

    std::vector<Position> fissures;
    for (Creature* fissure : found)
        if (fissure && fissure->IsAlive())
            fissures.push_back(fissure->GetPosition());

    return fissures;
}
}

bool NeedsDrakeFissureDodge(Player* bot)
{
    return bot && !HasTwilightShift(bot) && !FissuresNear(bot, DRAKE_FISSURE_CLEAR_RADIUS).empty();
}

Position DrakeFissureEscape(Player* bot)
{
    return EncounterHelpers::FindNearestPositionClearOfHazards(bot, FissuresNear(bot, DRAKE_FISSURE_SWEEP_RADIUS),
                                                               DRAKE_FISSURE_CLEAR_RADIUS, DRAKE_FISSURE_SWEEP_RADIUS);
}

bool InDrakeBreathCone(Player* bot, Unit* drake)
{
    if (!bot || !drake || bot->GetExactDist2d(drake) > DRAKE_BREATH_DEPTH + DRAKE_BREATH_STAND_OFF)
        return false;

    float const arc = (DRAKE_BREATH_ARC_DEGREES + DRAKE_BREATH_MARGIN_DEGREES) * static_cast<float>(M_PI) / 180.0f;
    return drake->HasInArc(arc, bot);
}
}
