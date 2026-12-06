/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTARGETS_H
#define PLAYERBOTS_YOGGSARONTARGETS_H

#include <optional>
#include <utility>
#include <vector>

#include "Define.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
struct BrainApproach
{
    bool brainLevel = false;
    bool phaseThreeRanged = false;
    bool burn = false;
    std::optional<bool> approachable;
    std::optional<bool> phaseThreeMelee;
    std::optional<bool> thorim;
    std::optional<bool> gaze;
    std::optional<bool> underBurnLine;
    uint32 allowedMs = 0;
    std::vector<std::pair<Unit*, bool>> allowed;
};

size_t TierOf(Unit* unit, bool brainLevel, bool phaseThreeRanged = false, bool beaconHealFirst = false);

bool IsAllowedTarget(PlayerbotAI* botAI, Player* bot, Unit* candidate, BrainApproach& brain);
Unit* ResolveTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget);
Unit* SpreadTarget(PlayerbotAI* botAI, Player* bot, std::vector<Unit*> const& candidates, Unit* currentTarget,
                   BrainApproach& brain);
}

#endif
