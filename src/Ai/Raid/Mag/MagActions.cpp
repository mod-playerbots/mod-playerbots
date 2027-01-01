/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MagActions.h"
#include "EncounterHelpers.h"
#include "MagHelpers.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include <cmath>
#include <limits>
#include <vector>

using namespace MagHelpers;
using namespace EncounterHelpers;

bool MagtheridonResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;
    reset |= MagResetInstance(bot->GetInstanceId());
    reset |= ClearStrategyTargetIcon(
        bot, RtiTargetValue::skullIndex, { Id(MagNpcs::NPC_HELLFIRE_CHANNELER) });

    return reset;
}

bool MagtheridonMainTankAttackFirstThreeChannelersAction::Execute(Event /*event*/)
{
    Creature* channeler = GetChanneler(bot, SOUTH_CHANNELER_DB_GUID);
    if (!channeler)
        channeler = GetChanneler(bot, WEST_CHANNELER_DB_GUID);
    if (!channeler)
        channeler = GetChanneler(bot, EAST_CHANNELER_DB_GUID);

    if (channeler)
        return AI_VALUE(Unit*, "current target") != channeler && Attack(channeler);

    // After the first three Channelers are dead, go wait for Magtheridon to break free.
    Position const& position = WAITING_FOR_MAGTHERIDON_POSITION;
    if (bot->GetExactDist2d(position) <= MAG_ARRIVAL_DISTANCE)
    {
        if (std::fabs(bot->GetOrientation() - position.GetOrientation()) > 0.1f)
            bot->SetFacingTo(position.GetOrientation());

        return true;
    }

    return MoveTo(
        MAP_MAGTHERIDONS_LAIR, position.GetPositionX(), position.GetPositionY(),
        position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool MagtheridonAssistTanksAttackLastTwoChannelersAction::Execute(Event /*event*/)
{
    Creature* channeler = nullptr;
    Position position;
    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
    {
        channeler = GetChanneler(bot, NORTHWEST_CHANNELER_DB_GUID);
        position = NW_CHANNELER_TANK_POSITION;
    }
    else // Second assist tank
    {
        channeler = GetChanneler(bot, NORTHEAST_CHANNELER_DB_GUID);
        position = NE_CHANNELER_TANK_POSITION;
    }

    if (!channeler)
        return false;

    if (AI_VALUE(Unit*, "current target") != channeler)
        return Attack(channeler);

    if (channeler->GetVictim() != bot)
        return false;

    // Tanks intentionally move only forward to get to their positions as soon as possible. The
    // Channelers don't hit hard.
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, MAG_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_MAGTHERIDONS_LAIR, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool MagtheridonMisdirectChannelersToMainTankAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> hunters;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->getClass() == CLASS_HUNTER &&
            bot->IsInMap(member) && GET_PLAYERBOT_AI(member))
        {
            hunters.push_back(member);
        }
    }

    int hunterIndex = -1;
    for (size_t i = 0; i < hunters.size(); ++i)
    {
        if (hunters[i] == bot)
        {
            hunterIndex = static_cast<int>(i);
            break;
        }
    }

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || !mainTank->IsAlive())
        return false;

    Creature* channeler = nullptr;
    if (hunterIndex == 0)
        channeler = GetChanneler(bot, WEST_CHANNELER_DB_GUID);
    else if (hunterIndex == 1)
        channeler = GetChanneler(bot, EAST_CHANNELER_DB_GUID);

    if (!channeler)
        return false;

    return MisdirectToTank(botAI, channeler, mainTank);
}

bool MagtheridonAttackAndMarkChannelersAction::Execute(Event /*event*/)
{
    Creature* channeler = nullptr;
    if (Creature* channelerS = GetChanneler(bot, SOUTH_CHANNELER_DB_GUID))
        channeler = channelerS;
    else if (Creature* channelerW = GetChanneler(bot, WEST_CHANNELER_DB_GUID))
        channeler = channelerW;
    else if (Creature* channelerE = GetChanneler(bot, EAST_CHANNELER_DB_GUID))
        channeler = channelerE;
    else if (Creature* channelerNw = GetChanneler(bot, NORTHWEST_CHANNELER_DB_GUID))
        channeler = channelerNw;
    else if (Creature* channelerNe = GetChanneler(bot, NORTHEAST_CHANNELER_DB_GUID))
        channeler = channelerNe;

    if (!channeler)
        return false;

    if (IsMechanicTrackerBot(bot, MAP_MAGTHERIDONS_LAIR) && MarkTargetWithSkull(bot, channeler))
        return true;

    if (PlayerbotAI::IsTank(bot))
        return false;

    return AI_VALUE(Unit*, "current target") != channeler && Attack(channeler);
}

bool MagtheridonSelectTargetForHoldAction::Execute(Event /*event*/)
{
    Unit* magtheridon = GetMagtheridon(bot);
    return SelectTarget(botAI, magtheridon);
}

// Each warlock keeps one Burning Abyssal banished. If there are more Burning Abyssals than
// warlocks, the warlocks split up the extras and keep them feared.
bool MagtheridonWarlockCcBurningAbyssalAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Unit*> const abyssals = GetBurningAbyssals(bot);

    std::vector<Player*> warlocks;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->getClass() == CLASS_WARLOCK &&
            bot->IsInMap(member) && GET_PLAYERBOT_AI(member))
        {
            warlocks.push_back(member);
        }
    }

    int warlockIndex = -1;
    for (size_t i = 0; i < warlocks.size(); ++i)
    {
        if (warlocks[i] == bot)
        {
            warlockIndex = static_cast<int>(i);
            break;
        }
    }

    if (warlockIndex < 0)
        return false;

    if (warlockIndex < static_cast<int>(abyssals.size()))
    {
        Unit* assignedAbyssal = abyssals[warlockIndex];
        uint32 const banish = AI_VALUE2(uint32, "spell id", "banish");
        if (!botAI->HasAura("banish", assignedAbyssal) &&
            IsInSpellReach(bot, assignedAbyssal, banish) &&
            botAI->CanCastSpell(banish, assignedAbyssal))
        {
            return botAI->CastSpell(banish, assignedAbyssal);
        }
    }

    size_t const firstExcessIndex = warlocks.size() + warlockIndex;
    if (firstExcessIndex >= abyssals.size())
        return false;

    uint32 const fear = AI_VALUE2(uint32, "spell id", "fear");
    SpellReach const fearReach = GetSpellReach(bot, fear);
    for (size_t i = firstExcessIndex; i < abyssals.size(); i += warlocks.size())
    {
        Unit* excessAbyssal = abyssals[i];
        if (!botAI->HasAura("banish", excessAbyssal) &&
            !botAI->HasAura("fear", excessAbyssal) &&
            IsInSpellReach(bot, excessAbyssal, fearReach) &&
            botAI->CanCastSpell(fear, excessAbyssal))
        {
            return botAI->CastSpell(fear, excessAbyssal);
        }
    }

    return false;
}

bool MagtheridonCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    Unit* target = GetMagtheridonPetTarget(botAI, pet);
    return target && CommandPetAttack(pet, target);
}

bool MagtheridonMainTankPositionBossAction::Execute(Event /*event*/)
{
    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon)
        return false;

    if (AI_VALUE(Unit*, "current target") != magtheridon)
        return Attack(magtheridon);

    constexpr float stopForHealHealthPct = 50.0f;
    if (magtheridon->GetVictim() != bot || !bot->IsWithinMeleeRange(magtheridon) ||
        bot->GetHealthPct() < stopForHealHealthPct)
    {
        return false;
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, MAGTHERIDON_TANK_POSITION, MAG_ARRIVAL_DISTANCE, magtheridon, moveX, moveY,
            backwards))
    {
        return false;
    }

    // Don't go back to the tank position until any Debris there has landed.
    if (IsPositionInActiveDebris(botAI, moveX, moveY))
        return false;

    return MoveTo(
        MAP_MAGTHERIDONS_LAIR, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool MagtheridonSpreadRangedAction::Execute(Event /*event*/)
{
    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon)
        return false;

    // This 20 yd flee is a rough, cheap way to stay out of Cleave, since Magtheridon's combat reach
    // is 12 yd.
    constexpr float safeDistFromBoss = 20.0f;
    constexpr uint32 minInterval = 0;
    if (bot->GetExactDist(magtheridon) < safeDistFromBoss &&
        FleePosition(magtheridon->GetPosition(), safeDistFromBoss, minInterval))
    {
        return true;
    }

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, MAGTHERIDON_RANGED_SPREAD_DISTANCE);
    return nearestPlayer &&
        FleePosition(nearestPlayer->GetPosition(), MAGTHERIDON_RANGED_SPREAD_DISTANCE);
}

bool MagtheridonUseManticronCubeAction::Execute(Event /*event*/)
{
    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon)
        return false;

    CubeInfo const* cubeInfo = GetAssignedCube();
    if (!cubeInfo)
        return false;

    GameObject* cube = botAI->GetGameObject(cubeInfo->guid);
    if (!cube)
        return false;

    // Release cubes after Blast Nova is interrupted.
    if (HandleCubeRelease(magtheridon))
        return true;

    // If Magtheridon is casting Blast Nova (2s cast), always try to click the cube.
    if (IsBlastNovaCasting(magtheridon))
        return HandleCubeInteraction(cube);

    // Otherwise, if Blast Nova is coming soon, go wait near the cube.
    return HandleWaitingPhase(*cubeInfo);
}

CubeInfo const* MagtheridonUseManticronCubeAction::GetAssignedCube()
{
    auto const& assignments = MagState(bot->GetInstanceId()).botToCubeAssignments;
    auto it = assignments.find(bot->GetGUID());
    return it != assignments.end() ? &it->second : nullptr;
}

bool MagtheridonUseManticronCubeAction::HandleCubeRelease(Unit* magtheridon)
{
    if (!bot->HasAura(Id(MagSpells::SPELL_SHADOW_GRASP)) ||
        IsBlastNovaCasting(magtheridon))
    {
        return false;
    }

    // Stagger releasing the cubes because the clickers all doing it at once looks stupid.
    constexpr uint32 minReleaseDelayMs = 400;
    constexpr uint32 maxReleaseDelayMs = 1500;
    uint32 const releaseDelayMs = urand(minReleaseDelayMs, maxReleaseDelayMs);

    botAI->AddTimedEvent(
        [this]
        {
            bot->CastStop();
        },
        releaseDelayMs);

    botAI->SetNextCheckDelay(releaseDelayMs + ONE_WORLD_UPDATE_MS);
    return true;
}

bool MagtheridonUseManticronCubeAction::HandleCubeInteraction(GameObject* cube)
{
    if (cube->IsAtInteractDistance(*bot, cube->GetInteractionDistance()))
    {
        // If already clicked, don't let go!
        if (bot->HasAura(Id(MagSpells::SPELL_SHADOW_GRASP)))
            return true;

        bot->StopMoving();
        cube->Use(bot);
        return true;
    }

    // If the bot is already moving, don't randomize another move.
    if (!bot->movespline->Finalized())
        return true;

    ObjectGuid const cubeGuid = cube->GetGUID();
    // Stagger the run to the cubes because the clickers all moving at once looks stupid.
    constexpr uint32 minRunDelayMs = 200;
    constexpr uint32 maxRunDelayMs = 1000;
    uint32 const runDelayMs = urand(minRunDelayMs, maxRunDelayMs);

    botAI->AddTimedEvent(
        [this, cubeGuid]
        {
            GameObject* cube = botAI->GetGameObject(cubeGuid);
            if (!cube)
                return;

            float const targetDist = cube->GetInteractionDistance() - 0.5f;
            float const angle = cube->GetAngle(bot);
            float const destX = cube->GetPositionX() + std::cos(angle) * targetDist;
            float const destY = cube->GetPositionY() + std::sin(angle) * targetDist;

            bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
            MoveTo(
                MAP_MAGTHERIDONS_LAIR, destX, destY, cube->GetPositionZ(), false, false, false,
                false, MovementPriority::MOVEMENT_FORCED, true, false);
        },
        runDelayMs);

    botAI->SetNextCheckDelay(runDelayMs + ONE_WORLD_UPDATE_MS);
    return true;
}

bool MagtheridonUseManticronCubeAction::HandleWaitingPhase(CubeInfo const& cubeInfo)
{
    if (!IsBlastNovaInterimOver(bot->GetInstanceId()))
        return false;

    // If a hazard appears at the waiting position, find a new waiting position at the same distance
    // from the cube.
    bool const onRing =
        std::fabs(bot->GetExactDist2d(cubeInfo.x, cubeInfo.y) - CUBE_WAIT_DISTANCE) <= 1.0f;
    bool const inHazard =
        IsPositionInActiveDebris(botAI, bot->GetPositionX(), bot->GetPositionY()) ||
        IsPositionInActiveConflagration(botAI, bot->GetPositionX(), bot->GetPositionY());
    if (onRing && !inHazard)
        return false;

    Position safePos;
    if (!FindSafePositionNearCube(cubeInfo, CUBE_WAIT_DISTANCE, safePos))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_MAGTHERIDONS_LAIR, safePos.GetPositionX(), safePos.GetPositionY(), bot->GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_FORCED);
}

bool MagtheridonUseManticronCubeAction::FindSafePositionNearCube(
    CubeInfo const& cubeInfo, float preferredDistance, Position& outPos)
{
    constexpr uint8 numAngles = 16;
    constexpr float angleStep = 2.0f * M_PI / numAngles;

    Position debris;
    bool const hasDebris = GetActiveDebrisPosition(botAI, debris);
    std::vector<GameObject*> const blazes = GetActiveConflagrations(botAI);

    float minMoveDistance = std::numeric_limits<float>::max();
    bool foundSafe = false;

    for (uint8 i = 0; i < numAngles; ++i)
    {
        float const angle = i * angleStep;
        float const x = cubeInfo.x + std::cos(angle) * preferredDistance;
        float const y = cubeInfo.y + std::sin(angle) * preferredDistance;

        if (hasDebris && debris.GetExactDist2d(x, y) <= DEBRIS_CLEARANCE)
            continue;

        if (IsPositionInConflagration(blazes, x, y))
            continue;

        float const moveDistance = bot->GetExactDist2d(x, y);
        if (moveDistance < minMoveDistance)
        {
            outPos = Position(x, y, bot->GetPositionZ());
            minMoveDistance = moveDistance;
            foundSafe = true;
        }
    }

    return foundSafe;
}

bool MagtheridonMoveOutOfDebrisAction::Execute(Event /*event*/)
{
    Position safePos;
    if (!FindSafePosition(safePos))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_MAGTHERIDONS_LAIR, safePos.GetPositionX(), safePos.GetPositionY(),
        safePos.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED, true,
        false);
}

bool MagtheridonMoveOutOfDebrisAction::FindSafePosition(Position& outPos)
{
    constexpr float minSearchRadius = 2.0f;
    constexpr float distanceStep = 1.0f;
    constexpr uint8 numDistSteps = 18;
    constexpr uint8 numAngles = 24;
    constexpr float angleStep = 2.0f * M_PI / numAngles;

    Position debris;
    bool const hasDebris = GetActiveDebrisPosition(botAI, debris);
    std::vector<GameObject*> const blazes = GetActiveConflagrations(botAI);

    for (uint8 i = 0; i <= numDistSteps; ++i)
    {
        float const distance = minSearchRadius + i * distanceStep;
        for (uint8 j = 0; j < numAngles; ++j)
        {
            float const angle = j * angleStep;
            float const x = bot->GetPositionX() + distance * std::cos(angle);
            float const y = bot->GetPositionY() + distance * std::sin(angle);

            if (hasDebris && debris.GetExactDist2d(x, y) <= DEBRIS_CLEARANCE)
                continue;

            if (IsPositionInConflagration(blazes, x, y))
                continue;

            float safeX;
            float safeY;
            float safeZ;
            if (!CanTakeStepTowards(bot, x, y, distance, safeX, safeY, safeZ))
                continue;

            outPos = Position(safeX, safeY, safeZ);
            return true;
        }
    }

    return false;
}

bool MagtheridonUpdateTimersAndAssignmentsAction::Execute(Event /*event*/)
{
    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon || !IsMagtheridonActive(magtheridon))
        return false;

    uint32 const instanceId = magtheridon->GetInstanceId();
    uint32 const now = getMSTime();
    MagInstanceState& state = MagState(instanceId);

    bool const isCasting = IsBlastNovaCasting(magtheridon);
    if (isCasting && !state.wasCastingBlastNova)
    {
        state.blastNovaStartMs = now;
        state.blastNovaDelayMs = 0;
    }

    state.wasCastingBlastNova = isCasting;

    bool updated = false;
    updated |= EmplaceIfUnset(state.blastNovaStartMs, now);
    updated |= EmplaceIfUnset(state.magDpsHoldStartMs, now);

    if (magtheridon->GetHealthPct() < CEILING_COLLAPSE_HP_PCT && !state.ceilingCollapseApplied)
    {
        state.blastNovaDelayMs += CEILING_COLLAPSE_DELAY_MS;
        state.ceilingCollapseApplied = true;
        updated = true;
    }

    updated |= NeedsCubeReassignment(instanceId) && AssignCubeClickers(instanceId, magtheridon);

    return updated;
}

bool MagtheridonUpdateTimersAndAssignmentsAction::AssignCubeClickers(
    uint32 instanceId, Unit* magtheridon)
{
    std::vector<CubeInfo> const cubes = GetManticronCubes(bot);
    auto& assignment = MagState(instanceId).botToCubeAssignments;
    Group* group = bot->GetGroup();

    if (!group || cubes.empty())
    {
        assignment.clear();
        return true;
    }

    for (auto it = assignment.begin(); it != assignment.end(); )
    {
        Player* player = ObjectAccessor::GetPlayer(*bot, it->first);
        if (!player || !player->IsAlive())
            it = assignment.erase(it);
        else
            ++it;
    }

    Player* victim = magtheridon->GetVictim() ? magtheridon->GetVictim()->ToPlayer() : nullptr;

    for (CubeInfo const& cube : cubes)
    {
        bool alreadyAssigned = false;
        for (auto const& pair : assignment)
        {
            if (pair.second.guid == cube.guid)
            {
                alreadyAssigned = true;
                break;
            }
        }
        if (alreadyAssigned)
            continue;

        Player* candidate = nullptr;

        // Pass 1: ranged DPS bots other than warlocks.
        for (GroupReference* ref = group->GetFirstMember(); ref && !candidate; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
                member->getClass() == CLASS_WARLOCK || !GET_PLAYERBOT_AI(member) ||
                !PlayerbotAI::IsRangedDps(member))
            {
                continue;
            }

            if (assignment.find(member->GetGUID()) != assignment.end())
                continue;

            candidate = member;
        }

        // Pass 2: any bot other than the main tank or whoever Magtheridon is attacking.
        if (!candidate)
        {
            for (GroupReference* ref = group->GetFirstMember();
                 ref && !candidate; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
                    !GET_PLAYERBOT_AI(member) || member == victim ||
                    PlayerbotAI::IsMainTank(member))
                {
                    continue;
                }

                if (assignment.find(member->GetGUID()) != assignment.end())
                    continue;

                candidate = member;
            }
        }

        if (candidate)
            assignment[candidate->GetGUID()] = cube;
    }

    return true;
}

bool MagtheridonUpdateTimersAndAssignmentsAction::NeedsCubeReassignment(uint32 instanceId)
{
    auto const& assignment = MagState(instanceId).botToCubeAssignments;
    if (assignment.empty())
        return true;

    for (auto const& pair : assignment)
    {
        Player* assigned = ObjectAccessor::GetPlayer(*bot, pair.first);
        if (!assigned || !assigned->IsAlive())
            return true;
    }

    return false;
}
