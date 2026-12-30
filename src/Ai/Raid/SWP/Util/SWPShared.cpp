/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPShared.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPInstanceState.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <utility>

using namespace EncounterHelpers;

namespace SwpHelpers
{

// Shared

namespace
{

std::mutex swpStateMutex;
std::unordered_map<uint32, SwpInstanceState> swpStates;

constexpr std::string_view BossName(SwpBosses boss)
{
    switch (boss)
    {
        case SwpBosses::DATA_KALECGOS:
            return "kalecgos";
        case SwpBosses::DATA_BRUTALLUS:
            return "brutallus";
        case SwpBosses::DATA_FELMYST:
            return "felmyst";
        // Sacrolash is killed first, so Alythess stands for the whole encounter.
        case SwpBosses::DATA_EREDAR_TWINS:
            return "grand warlock alythess";
        case SwpBosses::DATA_MURU:
            return "m'uru";
        case SwpBosses::DATA_KILJAEDEN:
            return "kil'jaeden";
        default:
            return {};
    }
}

} // end anonymous namespace

Unit* GetSwpBoss(Player* bot, SwpBosses boss)
{
    if (!IsBossInProgress(bot, MAP_THE_SUNWELL, Id(boss)))
        return nullptr;

    return FindThreatTarget(bot, BossName(boss));
}

// Ice Block and Divine Shield stop a bot from contributing so should be cancelled; a Holy Paladin's
// Divine Shield and Cloak of Shadows don't so they can remain for their duration. A tank cancels at
// any health, since immunity suppresses its threat and it loses aggro for the duration.
uint32 GetCancelableSelfImmunity(Player* bot)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || bot->getClass() == CLASS_ROGUE || PlayerbotAI::IsHeal(bot) ||
        (!PlayerbotAI::IsTank(bot) && bot->GetHealthPct() < KEEP_SELF_IMMUNITY_HEALTH_PCT))
    {
        return 0;
    }

    return bot->HasAura(spellId) ? spellId : 0;
}

// The cooldown to set by hand after a triggered cast, which skips cooldowns.
uint32 GetManualCastCooldown(uint32 spellId)
{
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo)
        return MIN_GLOBAL_COOLDOWN_MS;

    uint32 const cooldownMs = std::max(spellInfo->GetRecoveryTime(), spellInfo->StartRecoveryTime);
    return cooldownMs ? cooldownMs : MIN_GLOBAL_COOLDOWN_MS;
}

// A path step that keeps the unit a tank is meleeing in front of it, flagged backwards when it
// leads away from that unit. Pass the bot's Z to MoveTo().
bool GetTankPathStep(
    Player* bot, Position const& position, float arrivalDist, Unit* tankedUnit, float& stepX,
    float& stepY, bool& backwards)
{
    backwards = false;
    if (bot->GetExactDist2d(position) <= arrivalDist)
        return false;

    // A step's direction is known only once its path is built, so a tank always takes the shorter
    // backward length rather than build a second path.
    bool const tanking = tankedUnit && tankedUnit->GetVictim() == bot &&
        bot->IsWithinMeleeRange(tankedUnit);
    float const stepDistance = tanking ? PATH_BACKWARD_STEP_DISTANCE : PATH_STEP_DISTANCE;
    if (!GetPathStepTowardPoint(bot, position, arrivalDist, stepDistance, stepX, stepY))
        return false;

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    backwards = tanking &&
        (stepX - botX) * (tankedUnit->GetPositionX() - botX) +
        (stepY - botY) * (tankedUnit->GetPositionY() - botY) < 0.0f;

    return true;
}

Position ClosestPointOnSegment(Position const& position, Position const& start, Position const& end)
{
    float const deltaX = end.GetPositionX() - start.GetPositionX();
    float const deltaY = end.GetPositionY() - start.GetPositionY();
    float const lengthSquared = deltaX * deltaX + deltaY * deltaY;
    if (lengthSquared <= 0.0f)
        return start;

    float const ratio = std::clamp(
        ((position.GetPositionX() - start.GetPositionX()) * deltaX +
         (position.GetPositionY() - start.GetPositionY()) * deltaY) / lengthSquared, 0.0f, 1.0f);

    return Position(
        start.GetPositionX() + ratio * deltaX, start.GetPositionY() + ratio * deltaY,
        start.GetPositionZ());
}

// True while the bot is still moving on a step it took less than one step's travel time ago. A
// caller that searches for its next step skips the search until then.
bool IsLastStepInProgress(Player* bot, std::optional<uint32> const& lastStepMs)
{
    if (!lastStepMs || !bot->isMoving())
        return false;

    float const stepMs = PATH_STEP_DISTANCE / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS;
    return GetMSTimeDiffToNow(*lastStepMs) < stepMs;
}

SwpInstanceState& SwpState(uint32 instanceId)
{
    std::lock_guard lock(swpStateMutex);
    return swpStates[instanceId];
}

SwpInstanceState* FindSwpState(uint32 instanceId)
{
    std::lock_guard lock(swpStateMutex);
    auto it = swpStates.find(instanceId);
    return it != swpStates.end() ? &it->second : nullptr;
}

bool SwpResetInstance(uint32 instanceId)
{
    std::lock_guard lock(swpStateMutex);
    auto it = swpStates.find(instanceId);
    if (it == swpStates.end())
        return false;

    SwpInstanceState& state = it->second;
    bool const wasSet = state.kalecgos || state.brutallus || state.felmyst ||
        state.eredarTwins || state.muru || state.kiljaeden;
    SwpInstanceState kept;
    kept.alythessPaladinTank = state.alythessPaladinTank;
    kept.kiljaedenDragonOrbUser = state.kiljaedenDragonOrbUser;
    state = std::move(kept);
    return wasSet;
}

bool UpdateSwpClassRoles(PlayerbotAI* botAI)
{
    SwpInstanceState& state = SwpState(botAI->GetBot()->GetInstanceId());
    bool const classRolesChanged = UpdateClassRoleAssignments(botAI, MAP_THE_SUNWELL, {
        { ALYTHESS_PALADIN_TANK_ROLE, state.alythessPaladinTank },
    });

    return UpdateKiljaedenDragonOrbUser(botAI) || classRolesChanged;
}

// Trash

// Volatile Fiends

bool IsNearGauntlet(Player* bot)
{
    return bot->GetExactDist(GAUNTLET_CENTER) <= GAUNTLET_RADIUS;
}

// No static fiends are within GAUNTLET_RADIUS, so these are all gauntlet fiends.
GuidVector FindGauntletVolatileFiendGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, GAUNTLET_CENTER, GAUNTLET_RADIUS, { Id(SwpNpcs::NPC_VOLATILE_FIEND) });
}

// Gauntlet fiends: the nearest, engaged or not, since they explode right after engaging.
// Static fiends: only those engaged since they explode only upon death.
Creature* GetNearestVolatileFiend(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const nearGauntlet = IsNearGauntlet(bot);
    GuidVector const& guids = nearGauntlet ?
        GetInstanceObjectList(
            SwpState(bot->GetInstanceId()).gauntletVolatileFiends,
            VOLATILE_FIEND_CACHE_INTERVAL_MS, bot, FindGauntletVolatileFiendGuids) :
        botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet();

    Creature* nearest = nullptr;
    float nearestDistance = VOLATILE_FIEND_SEARCH_RADIUS;
    for (ObjectGuid const& guid : guids)
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_VOLATILE_FIEND))
            continue;

        Creature* fiend = botAI->GetCreature(guid);
        if (!fiend || !fiend->IsAlive())
            continue;

        float const distance = bot->GetExactDist(fiend);
        if (distance <= nearestDistance)
        {
            nearestDistance = distance;
            nearest = fiend;
        }
    }

    return nearest;
}

bool IsVolatileFiendInterceptor(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    if (Player* assistTank = GetGroupAssistTank(bot, 0))
        return assistTank == bot;

    return GetGroupMainTank(bot) == bot;
}

// Apocalypse Guards

Unit* GetInfernalDefenseGuard(PlayerbotAI* botAI)
{
    Unit* guard = nullptr;
    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_APOCALYPSE_GUARD))
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !unit->HasAura(Id(SwpSpells::SPELL_INFERNAL_DEFENSE)))
            continue;

        if (!guard || guid < guard->GetGUID())
            guard = unit;
    }

    return guard;
}

}
