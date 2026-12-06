/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaHazards.h"

#include "FreyaLashers.h"
#include "GameObject.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"

#include <cmath>
#include <functional>
#include <list>
#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
std::vector<Position> GetFreyaNatureBombPositions(Player* bot, float searchRadius)
{
    std::list<GameObject*> bombs;
    bot->GetGameObjectListWithEntryInGrid(bombs, GOBJECT_NATURE_BOMB, searchRadius);

    std::vector<Position> positions;
    positions.reserve(bombs.size());
    for (GameObject* bomb : bombs)
    {
        if (bomb)
            positions.push_back(bomb->GetPosition());
    }

    return positions;
}

bool FreyaWalkCrossesNatureBomb(Position const& from, Position const& to, std::vector<Position> const& bombs,
                                float clearance)
{
    for (Position const& bomb : bombs)
        if (bomb.GetExactDist2d(from.GetPositionX(), from.GetPositionY()) >= clearance &&
            SegmentCrossesCircle(from, to, HazardCircle(bomb, clearance)))
            return true;

    return false;
}

std::vector<Position> GetFreyaSunBeamPositions(PlayerbotAI* botAI, float searchRadius)
{
    Player* bot = botAI->GetBot();

    std::vector<Position> beams;
    for (ObjectGuid const& guid : GetFreyaScan(botAI).Stalkers())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        if (unit->GetEntry() != NPC_FREYA_SUN_BEAM && unit->GetEntry() != NPC_FREYA_UNSTABLE_SUN_BEAM)
            continue;

        if (bot->GetExactDist2d(unit) < searchRadius)
            beams.push_back(unit->GetPosition());
    }

    return beams;
}

std::vector<EncounterHelpers::HazardCircle> BuildFreyaEscapeHazards(std::vector<Position> const& bombs,
                                                                    std::vector<Position> const& beams,
                                                                    std::vector<Position> const& lashers)
{
    std::vector<EncounterHelpers::HazardCircle> hazards;
    hazards.reserve(bombs.size() + beams.size() + lashers.size());
    for (Position const& bomb : bombs)
        hazards.emplace_back(bomb, ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS);

    for (Position const& beam : beams)
        hazards.emplace_back(beam, ULDUAR_FREYA_SUN_BEAM_CLEARANCE);

    for (Position const& lasher : lashers)
        hazards.emplace_back(lasher, ULDUAR_FREYA_DETONATE_RADIUS);

    return hazards;
}

std::vector<Position> GetFreyaEscapeLasherPositions(PlayerbotAI* botAI, float searchRadius)
{
    Player* bot = botAI->GetBot();

    if (PlayerbotAI::IsTank(bot))
        return {};

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    return GetFreyaLowLasherPositions(botAI, state, ULDUAR_FREYA_LASHER_BAIL_PCT, searchRadius,
                                      PlayerbotAI::IsMelee(bot));
}

std::vector<EncounterHelpers::HazardCircle> GetFreyaEscapeHazards(PlayerbotAI* botAI, float searchRadius)
{
    return BuildFreyaEscapeHazards(GetFreyaNatureBombPositions(botAI->GetBot(), searchRadius),
                                   GetFreyaSunBeamPositions(botAI, searchRadius),
                                   GetFreyaEscapeLasherPositions(botAI, searchRadius));
}

Position FindFreyaStaticFloorSpot(Player* bot, std::vector<HazardCircle> const& hazards, float maxRadius,
                                  Position const* preferNear, std::function<bool(float, float)> const& accept)
{
    auto const clearOf = [&hazards](float x, float y)
    {
        for (HazardCircle const& hazard : hazards)
            if (hazard.first.GetExactDist2d(x, y) < hazard.second)
                return false;

        return true;
    };

    for (float distance = ULDUAR_FREYA_SWEEP_STEP; distance <= maxRadius; distance += ULDUAR_FREYA_SWEEP_STEP)
    {
        Position best;
        float bestScore = 0.0f;
        bool found = false;

        for (float angle = 0.0f; angle < 2.0f * static_cast<float>(M_PI); angle += ULDUAR_FREYA_SWEEP_ANGLE_STEP)
        {
            float const x = bot->GetPositionX() + distance * std::cos(angle);
            float const y = bot->GetPositionY() + distance * std::sin(angle);
            if (!clearOf(x, y))
                continue;

            Position const floor = ValidateStaticFloorPoint(bot, Position(x, y, bot->GetPositionZ(), 0.0f));
            if (!clearOf(floor.GetPositionX(), floor.GetPositionY()) ||
                (accept && !accept(floor.GetPositionX(), floor.GetPositionY())))
                continue;

            if (!preferNear)
                return floor;

            float const score = preferNear->GetExactDist2d(floor.GetPositionX(), floor.GetPositionY());
            if (!found || score < bestScore)
            {
                best = floor;
                bestScore = score;
                found = true;
            }
        }

        if (found)
            return best;
    }

    return Position();
}

Unit* GetFreyaSunbeamTarget(Unit* boss)
{
    if (!boss || !boss->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    Spell* spell = boss->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        return nullptr;

    if (spell->m_spellInfo->Id != SPELL_FREYA_SUNBEAM_10 && spell->m_spellInfo->Id != SPELL_FREYA_SUNBEAM_25)
        return nullptr;

    return spell->m_targets.GetUnitTarget();
}

Position const* GetFreyaBeamEscapeBias(PlayerbotAI* botAI)
{
    Unit* freya = GetFreyaScan(botAI).Boss();
    return freya && freya->IsAlive() ? freya : nullptr;
}

Position StepOffNatureBombs(Player* bot, std::vector<Position> const& bombs)
{
    float sumX = 0.0f;
    float sumY = 0.0f;
    uint32 covering = 0;
    for (Position const& bomb : bombs)
    {
        if (bomb.GetExactDist2d(bot->GetPositionX(), bot->GetPositionY()) >= ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS)
            continue;

        sumX += bomb.GetPositionX();
        sumY += bomb.GetPositionY();
        ++covering;
    }

    if (!covering)
        return Position();

    float const centreX = sumX / covering;
    float const centreY = sumY / covering;

    float const bearing = bot->GetExactDist2d(centreX, centreY) > CONTACT_DISTANCE
                              ? std::atan2(bot->GetPositionY() - centreY, bot->GetPositionX() - centreX)
                              : bot->GetOrientation();

    float x = bot->GetPositionX() + std::cos(bearing) * ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;
    float y = bot->GetPositionY() + std::sin(bearing) * ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;
    float z = bot->GetPositionZ();
    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                        bot->GetPositionZ(), x, y, z))
        return Position();

    return Position(x, y, z, 0.0f);
}

bool IsFreyaNearNatureBombDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    return bot->FindNearestGameObject(GOBJECT_NATURE_BOMB, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS) != nullptr;
}

bool IsFreyaTankNatureBombDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (!PlayerbotAI::IsMainTank(bot))
        return false;

    if (bot->FindNearestGameObject(GOBJECT_NATURE_BOMB, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS))
        return true;

    return boss->GetVictim() == bot &&
           boss->FindNearestGameObject(GOBJECT_NATURE_BOMB, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS) != nullptr;
}

bool IsFreyaUnstableSunBeamDue(PlayerbotAI* botAI, Player* bot)
{
    for (ObjectGuid const& guid : GetFreyaScan(botAI).Stalkers())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        if (unit->GetEntry() != NPC_FREYA_SUN_BEAM && unit->GetEntry() != NPC_FREYA_UNSTABLE_SUN_BEAM)
            continue;

        if (bot->GetExactDist2d(unit) < ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS)
            return true;
    }

    return false;
}

bool IsFreyaSunbeamStepDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot) || !(PlayerbotAI::IsRangedDps(bot) || PlayerbotAI::IsHeal(bot)))
        return false;

    Unit* target = GetFreyaSunbeamTarget(boss);
    if (!target || target == bot)
        return false;

    return bot->GetExactDist2d(target) <= ULDUAR_FREYA_SUNBEAM_AVOID_RADIUS;
}
}
