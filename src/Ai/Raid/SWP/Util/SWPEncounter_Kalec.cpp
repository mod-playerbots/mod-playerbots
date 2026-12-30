/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPEncounter_Kalec.h"
#include "EncounterHelpers.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PlayerbotTextMgr.h"
#include "SWPInstanceState.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace SwpHelpers
{

namespace
{

bool IsActiveRiftOpen(KalecgosEncounterState const& state)
{
    return state.activeRiftOpenedMs &&
        getMSTimeDiff(*state.activeRiftOpenedMs, getMSTime()) <= SPECTRAL_RIFT_ACTIVE_WINDOW_MS;
}

bool ClearExpiredActiveRift(KalecgosEncounterState& state)
{
    if (!state.activeRiftOpenedMs || IsActiveRiftOpen(state))
        return false;

    state.activeRiftOpenedMs.reset();
    state.activeRiftGroup = KALECGOS_INVALID_GROUP;
    state.blastedPlayerGuid = ObjectGuid::Empty;
    state.activeRiftOutgoingTankGuid = ObjectGuid::Empty;
    return true;
}

uint8 GetAssignedGroup(KalecgosEncounterState const& state, ObjectGuid playerGuid)
{
    auto const assignment = state.playerToGroup.find(playerGuid);
    return assignment != state.playerToGroup.end() ? assignment->second : KALECGOS_INVALID_GROUP;
}

// The spell listener runs when Spectral Blast lands or a player enters the realm, not on a bot's
// tick. The tracker refreshes the state only once a second, so the listener refreshes it first:
// what it records needs the current groups and tank slots, and no expired rift left over.
KalecgosEncounterState& GetPreparedEncounterState(Player* player)
{
    UpdateKalecgosEncounterState(player);
    return KalecgosState(player->GetInstanceId());
}

bool CanEnterRiftBeforeExpiry(Player* player, KalecgosEncounterState const& state)
{
    Aura const* exhaustion = player->GetAura(Id(SwpSpells::SPELL_SPECTRAL_EXHAUSTION));
    if (!exhaustion)
        return true;

    uint32 const riftAgeMs = state.activeRiftOpenedMs ?
        getMSTimeDiff(*state.activeRiftOpenedMs, getMSTime()) : 0;
    int32 const riftRemainingMs = static_cast<int32>(SPECTRAL_RIFT_ACTIVE_WINDOW_MS) -
        static_cast<int32>(riftAgeMs) - SPECTRAL_RIFT_ENTRY_MARGIN_MS;
    return exhaustion->GetDuration() <= riftRemainingMs;
}

bool IsRiftCandidate(Player* player)
{
    return player->IsAlive() && GET_PLAYERBOT_AI(player) && !IsInSpectralRealm(player);
}

void AnnounceTankTransition(
    PlayerbotAI* botAI, std::string const& textId, std::string const& defaultText,
    std::map<std::string, std::string> const& placeholders)
{
    botAI->SayToRaid(
        PlayerbotTextMgr::instance().GetBotTextOrDefault(textId, defaultText, placeholders));
}

KalecgosTankGuids GetExpectedTankAssignmentGuids(Player* player)
{
    KalecgosTankGuids tankGuids{};

    Group* group = player->GetGroup();
    if (!group)
        return tankGuids;

    ObjectGuid const mainTankGuid = PlayerbotAI::GetMainTankGuid(group);

    Player* mainTank = nullptr;
    std::vector<Player*> assistTanks;
    std::vector<Player*> otherTanks;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !player->IsInMap(member))
            continue;

        if (member->GetGUID() == mainTankGuid)
        {
            mainTank = member;
            continue;
        }

        if (!PlayerbotAI::IsTank(member))
            continue;

        if (group->IsAssistant(member->GetGUID()))
            assistTanks.push_back(member);
        else
            otherTanks.push_back(member);
    }

    assistTanks.insert(assistTanks.end(), otherTanks.begin(), otherTanks.end());

    auto const assignSlot = [&tankGuids](uint8 slot, Player* tank)
    {
        if (tank)
            tankGuids[slot] = tank->GetGUID();
    };

    assignSlot(0, mainTank);
    for (uint8 index = 0; index < KALECGOS_MAX_ROTATION_TANKS - 1 && index < assistTanks.size();
        ++index)
    {
        assignSlot(index + 1, assistTanks[index]);
    }

    return tankGuids;
}

bool HasKalecgosTankAssignment(KalecgosTankGuids const& tankAssignmentGuids, ObjectGuid guid)
{
    if (guid == ObjectGuid::Empty)
        return false;

    return std::find(tankAssignmentGuids.begin(), tankAssignmentGuids.end(), guid) !=
        tankAssignmentGuids.end();
}

KalecgosTankGuids RebuildTankRiftRotationGuids(
    KalecgosTankGuids const& existingRotationGuids, KalecgosTankGuids const& tankAssignmentGuids)
{
    KalecgosTankGuids rotationGuids{};

    uint8 nextIndex = 0;

    auto const appendGuid = [&](ObjectGuid guid)
    {
        if (!HasKalecgosTankAssignment(tankAssignmentGuids, guid) ||
            nextIndex >= KALECGOS_MAX_ROTATION_TANKS)
        {
            return;
        }

        if (std::find(rotationGuids.begin(), rotationGuids.end(), guid) == rotationGuids.end())
            rotationGuids[nextIndex++] = guid;
    };

    for (ObjectGuid guid : existingRotationGuids)
        appendGuid(guid);

    // New tanks join from the last slot, so the main tank starts on Kalecgos and is the last tank
    // to enter a rift in the initial rotation.
    for (auto guid = tankAssignmentGuids.rbegin(); guid != tankAssignmentGuids.rend(); ++guid)
        appendGuid(*guid);

    return rotationGuids;
}

Player* ResolveSurfaceTank(Player* player, ObjectGuid guid)
{
    if (!player->GetGroup() || guid == ObjectGuid::Empty)
        return nullptr;

    Player* tank = ObjectAccessor::GetPlayer(*player, guid);
    if (!tank || !player->IsInSameRaidWith(tank) || !tank->IsAlive() || !player->IsInMap(tank) ||
        IsInSpectralRealm(tank))
    {
        return nullptr;
    }

    return tank;
}

Player* GetFirstResolvedSurfaceTank(
    Player* player, KalecgosTankGuids const& orderedGuids,
    ObjectGuid firstExcludedGuid = ObjectGuid::Empty,
    ObjectGuid secondExcludedGuid = ObjectGuid::Empty)
{
    for (ObjectGuid guid : orderedGuids)
    {
        if (guid == firstExcludedGuid || guid == secondExcludedGuid)
            continue;

        if (Player* tank = ResolveSurfaceTank(player, guid))
            return tank;
    }

    return nullptr;
}

// The first tank in the rotation who is alive on the surface. Until every tank has been down once,
// the order is by slot, last slot first. A tank moves to the back each time it enters the realm, so
// after the initial rotation, the next tank is the one that went down longest ago.
Player* GetNextSurfaceTankInRotation(
    Player* player, KalecgosEncounterState const& state,
    ObjectGuid firstExcludedGuid = ObjectGuid::Empty,
    ObjectGuid secondExcludedGuid = ObjectGuid::Empty)
{
    return GetFirstResolvedSurfaceTank(
        player, state.tankRiftRotationGuids, firstExcludedGuid, secondExcludedGuid);
}

// When the current tank is the one leaving for the realm (sent down or blasted), the next tank in
// the rotation takes over Kalecgos.
Player* GetSurfaceTankAfterCurrentHandOff(Player* player, KalecgosEncounterState const& state)
{
    ObjectGuid const currentTankGuid = state.currentTankGuid;
    if (currentTankGuid == ObjectGuid::Empty)
        return nullptr;

    if (currentTankGuid != state.activeRiftOutgoingTankGuid &&
        currentTankGuid != state.blastedPlayerGuid)
    {
        return nullptr;
    }

    return GetNextSurfaceTankInRotation(player, state, currentTankGuid);
}

Player* GetKalecgosCurrentVictimTank(Player* player, KalecgosEncounterState const& state)
{
    if (Creature* kalecgos = GetKalecgosUnit(player, SwpNpcs::NPC_KALECGOS_DRAGON))
    {
        Unit* victim = kalecgos->GetVictim();
        if (victim && victim->IsPlayer() &&
            HasKalecgosTankAssignment(state.tankAssignmentGuids, victim->GetGUID()))
        {
            return victim->ToPlayer();
        }
    }

    return GetFirstResolvedSurfaceTank(player, state.tankAssignmentGuids);
}

Player* ResolveKalecgosDesignatedTank(Player* player, KalecgosEncounterState const& state)
{
    if (Player* tank = ResolveSurfaceTank(player, state.currentTankGuid))
    {
        if (Player* replacementTank = GetSurfaceTankAfterCurrentHandOff(player, state))
            return replacementTank;

        return tank;
    }

    return GetKalecgosCurrentVictimTank(player, state);
}

Player* SelectOutgoingTankForRift(Player* player, KalecgosEncounterState const& state)
{
    if (!state.activeRiftOpenedMs ||
        HasKalecgosTankAssignment(state.tankAssignmentGuids, state.blastedPlayerGuid))
    {
        return nullptr;
    }

    KalecgosTankGuids const& tankGuids = state.tankAssignmentGuids;
    auto const surfaceTankCount = std::count_if(
        tankGuids.begin(), tankGuids.end(),
        [player](ObjectGuid guid) -> bool { return ResolveSurfaceTank(player, guid); });
    if (surfaceTankCount <= 1)
        return nullptr;

    Player* nextTank = GetNextSurfaceTankInRotation(player, state);
    return nextTank && !IsExhausted(nextTank) ? nextTank : nullptr;
}

void AssignKalecgosTankTargetsForActiveRift(Player* player, KalecgosEncounterState& state)
{
    Player* currentTank = GetKalecgosCurrentVictimTank(player, state);
    Player* outgoingTank = SelectOutgoingTankForRift(player, state);

    state.activeRiftOutgoingTankGuid = outgoingTank ?
        outgoingTank->GetGUID() : ObjectGuid::Empty;

    if (!currentTank)
    {
        currentTank = GetNextSurfaceTankInRotation(
            player, state, state.activeRiftOutgoingTankGuid);
    }

    state.currentTankGuid = currentTank ? currentTank->GetGUID() : ObjectGuid::Empty;
}

void AdvanceKalecgosTankRiftRotation(KalecgosEncounterState& state, ObjectGuid tankGuid)
{
    KalecgosTankGuids& rotation = state.tankRiftRotationGuids;
    auto const tank = std::find(rotation.begin(), rotation.end(), tankGuid);
    if (tank == rotation.end())
        return;

    std::rotate(tank, tank + 1, std::find(tank, rotation.end(), ObjectGuid::Empty));
}

bool GroupHasEligibleEntrant(Player* player, KalecgosEncounterState const& state, uint8 groupIndex)
{
    Group* group = player->GetGroup();
    if (!group || groupIndex >= KALECGOS_GROUP_COUNT)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !player->IsInMap(member) || member->GetGUID() == state.blastedPlayerGuid ||
            GetAssignedGroup(state, member->GetGUID()) != groupIndex)
        {
            continue;
        }

        // After the banish, only healers enter (ShouldEnterKalecgosRift).
        if (state.sathrovarrBanishCalled && !PlayerbotAI::IsHeal(member))
            continue;

        if (IsRiftCandidate(member) && CanEnterRiftBeforeExpiry(member, state))
            return true;
    }

    return false;
}

// The group that can enter and entered a rift longest ago. Groups that have not entered yet come
// first, in group order.
uint8 GetNextRiftGroupInRotation(Player* player, KalecgosEncounterState const& state)
{
    uint8 nextGroup = KALECGOS_INVALID_GROUP;
    for (uint8 groupIndex = 0; groupIndex < KALECGOS_GROUP_COUNT; ++groupIndex)
    {
        if (nextGroup != KALECGOS_INVALID_GROUP &&
            state.groupLastRiftCounts[groupIndex] >= state.groupLastRiftCounts[nextGroup])
        {
            continue;
        }

        if (GroupHasEligibleEntrant(player, state, groupIndex))
            nextGroup = groupIndex;
    }

    return nextGroup;
}

uint8 ResolveActiveRiftGroup(Player* player, KalecgosEncounterState const& state)
{
    if (state.blastedPlayerGuid == ObjectGuid::Empty)
        return KALECGOS_INVALID_GROUP;

    uint8 const blastedGroup = GetAssignedGroup(state, state.blastedPlayerGuid);
    if (blastedGroup != KALECGOS_INVALID_GROUP &&
        GroupHasEligibleEntrant(player, state, blastedGroup))
    {
        return blastedGroup;
    }

    return GetNextRiftGroupInRotation(player, state);
}

uint8 GetLeastFilledGroup(
    std::array<size_t, KALECGOS_GROUP_COUNT> const& groupSizes,
    std::array<bool, KALECGOS_GROUP_COUNT> const* filledRoles = nullptr)
{
    uint8 bestGroup = KALECGOS_INVALID_GROUP;
    size_t smallestSize = std::numeric_limits<size_t>::max();

    for (uint8 groupIndex = 0; groupIndex < KALECGOS_GROUP_COUNT; ++groupIndex)
    {
        if (filledRoles && (*filledRoles)[groupIndex])
            continue;

        if (groupSizes[groupIndex] < smallestSize)
        {
            bestGroup = groupIndex;
            smallestSize = groupSizes[groupIndex];
        }
    }

    if (bestGroup != KALECGOS_INVALID_GROUP || !filledRoles)
        return bestGroup;

    return GetLeastFilledGroup(groupSizes);
}

} // end anonymous namespace

bool IsExhausted(Player* player)
{
    return player->HasAura(Id(SwpSpells::SPELL_SPECTRAL_EXHAUSTION));
}

bool IsInSpectralRealm(Player* player)
{
    return player->HasAura(Id(SwpSpells::SPELL_SPECTRAL_REALM));
}

bool IsKalecgosDecurser(Player* player)
{
    uint8 const playerClass = player->getClass();
    bool const canDecurse = playerClass == CLASS_MAGE ||
        (playerClass == CLASS_SHAMAN && player->HasSpell(Id(SwpSpells::SPELL_CLEANSE_SPIRIT))) ||
        (playerClass == CLASS_DRUID && PlayerbotAI::IsRanged(player));
    return canDecurse && GET_PLAYERBOT_AI(player)->HasStrategy("cure", BOT_STATE_COMBAT);
}

bool EnsureKalecgosRaidAssignments(Player* player)
{
    Group* group = player->GetGroup();
    if (!group)
        return false;

    KalecgosEncounterState& state = KalecgosState(player->GetInstanceId());
    std::vector<Player*> botMembers;
    KalecgosTankGuids const expectedTankAssignmentGuids = GetExpectedTankAssignmentGuids(player);

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !player->IsInMap(member))
            continue;

        if (GET_PLAYERBOT_AI(member) && !PlayerbotAI::IsTank(member))
            botMembers.push_back(member);
    }

    bool const needsRebuild = state.tankAssignmentGuids != expectedTankAssignmentGuids ||
        state.playerToGroup.size() != botMembers.size() ||
        std::any_of(
            botMembers.begin(), botMembers.end(),
            [&state](Player* member) { return !state.playerToGroup.contains(member->GetGUID()); });
    if (!needsRebuild)
        return false;

    state.playerToGroup.clear();
    state.tankAssignmentGuids = expectedTankAssignmentGuids;
    state.tankRiftRotationGuids = RebuildTankRiftRotationGuids(
        state.tankRiftRotationGuids, state.tankAssignmentGuids);

    if (!HasKalecgosTankAssignment(state.tankAssignmentGuids, state.currentTankGuid))
    {
        Player* fallbackTank = GetKalecgosCurrentVictimTank(player, state);
        state.currentTankGuid = fallbackTank ? fallbackTank->GetGUID() : ObjectGuid::Empty;
    }

    if (!HasKalecgosTankAssignment(state.tankAssignmentGuids, state.activeRiftOutgoingTankGuid))
        state.activeRiftOutgoingTankGuid = ObjectGuid::Empty;

    std::array<size_t, KALECGOS_GROUP_COUNT> groupSizes{};
    std::array<bool, KALECGOS_GROUP_COUNT> groupHasDecurser{};
    std::array<bool, KALECGOS_GROUP_COUNT> groupHasHealer{};

    auto const assignToGroup = [&](Player* member, uint8 groupIndex)
    {
        if (groupIndex >= KALECGOS_GROUP_COUNT)
            return;

        state.playerToGroup[member->GetGUID()] = groupIndex;
        ++groupSizes[groupIndex];
        groupHasDecurser[groupIndex] = groupHasDecurser[groupIndex] || IsKalecgosDecurser(member);
        // A resto shaman or druid placed as a decurser also counts as its group's healer.
        groupHasHealer[groupIndex] = groupHasHealer[groupIndex] || PlayerbotAI::IsHeal(member);
    };

    std::vector<Player*> decursers;
    std::vector<Player*> healers;
    std::vector<Player*> rangedDps;
    std::vector<Player*> meleeDps;
    std::vector<Player*> others;

    for (Player* member : botMembers)
    {
        if (IsKalecgosDecurser(member))
            decursers.push_back(member);
        else if (PlayerbotAI::IsHeal(member))
            healers.push_back(member);
        else if (PlayerbotAI::IsRangedDps(member))
            rangedDps.push_back(member);
        else if (PlayerbotAI::IsMelee(member) && PlayerbotAI::IsDps(member))
            meleeDps.push_back(member);
        else
            others.push_back(member);
    }

    for (Player* decurser : decursers)
        assignToGroup(decurser, GetLeastFilledGroup(groupSizes, &groupHasDecurser));

    for (Player* healer : healers)
        assignToGroup(healer, GetLeastFilledGroup(groupSizes, &groupHasHealer));

    for (auto const* role : { &rangedDps, &meleeDps, &others })
    {
        for (Player* member : *role)
            assignToGroup(member, GetLeastFilledGroup(groupSizes));
    }

    if (state.activeRiftGroup == KALECGOS_INVALID_GROUP)
        state.activeRiftGroup = ResolveActiveRiftGroup(player, state);

    return true;
}

bool UpdateKalecgosEncounterState(Player* player)
{
    KalecgosEncounterState& state = KalecgosState(player->GetInstanceId());
    bool const isStarted = EncounterHelpers::EmplaceIfUnset(state.encounterStartMs, getMSTime());
    bool const isRiftCleared = ClearExpiredActiveRift(state);
    bool const isRebuilt = EnsureKalecgosRaidAssignments(player);
    return isStarted || isRiftCleared || isRebuilt;
}

Player* FindKalecgosDesignatedTank(Player* player)
{
    if (!player->GetGroup())
        return nullptr;

    KalecgosEncounterState* state = FindKalecgosState(player->GetInstanceId());
    if (!state)
        return nullptr;

    return ResolveKalecgosDesignatedTank(player, *state);
}

Player* GetKalecgosDesignatedTank(Player* player)
{
    if (!player->GetGroup())
        return nullptr;

    KalecgosEncounterState& state = KalecgosState(player->GetInstanceId());
    Player* tank = ResolveKalecgosDesignatedTank(player, state);

    if (!ResolveSurfaceTank(player, state.currentTankGuid))
        state.currentTankGuid = tank ? tank->GetGUID() : ObjectGuid::Empty;

    return tank;
}

ObjectGuid FindKalecgosSpectralRiftGuid(Player* bot)
{
    GameObject* rift = bot->FindNearestGameObject(
        Id(SwpObjects::GO_SPECTRAL_RIFT), SPECTRAL_RIFT_SEARCH_RADIUS, true);

    return rift ? rift->GetGUID() : ObjectGuid::Empty;
}

GuidVector FindKalecgosUnitGuids(Player* bot)
{
    return EncounterHelpers::FindCreatureGuidsAround(
        bot, KALECGOS_SPAWN_POSITION, KALECGOS_UNIT_SEARCH_RADIUS,
        { Id(SwpNpcs::NPC_KALECGOS_DRAGON), Id(SwpNpcs::NPC_KALECGOS_HUMANOID) });
}

Creature* GetKalecgosUnit(Player* player, SwpNpcs npc)
{
    GuidVector const& guids = EncounterHelpers::GetInstanceObjectList(
        SwpState(player->GetInstanceId()).kalecgosUnits, KALECGOS_UNIT_CACHE_INTERVAL_MS, player,
        FindKalecgosUnitGuids);
    for (ObjectGuid const& guid : guids)
    {
        if (guid.GetEntry() != Id(npc))
            continue;

        Creature* unit = ObjectAccessor::GetCreature(*player, guid);
        if (unit && unit->IsAlive())
            return unit;
    }

    return nullptr;
}

bool IsInFrontOfKalecgos(Player* bot, Unit* kalecgos)
{
    return bot->IsWithinMeleeRange(kalecgos) && kalecgos->HasInArc(KALECGOS_TANK_FRONT_ARC, bot);
}

Position GetKalecgosFrontPosition(Unit* kalecgos)
{
    float const distance = kalecgos->GetCombatReach();
    float const orientation = kalecgos->GetOrientation();
    return Position(
        kalecgos->GetPositionX() + std::cos(orientation) * distance,
        kalecgos->GetPositionY() + std::sin(orientation) * distance,
        kalecgos->GetPositionZ());
}

bool CanDesignatedTankTauntKalecgos(Player* bot, Unit* kalecgos)
{
    if (IsInFrontOfKalecgos(bot, kalecgos) ||
        bot->GetExactDist2d(KALECGOS_TANK_POSITION) <= SWP_ARRIVAL_DISTANCE)
    {
        return true;
    }

    Unit* victim = kalecgos->GetVictim();
    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    return victim && state &&
        !HasKalecgosTankAssignment(state->tankAssignmentGuids, victim->GetGUID());
}

bool ShouldEnterKalecgosRift(Player* bot)
{
    if (!IsRiftCandidate(bot))
        return false;

    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    if (!state || !IsActiveRiftOpen(*state) || !CanEnterRiftBeforeExpiry(bot, *state))
        return false;

    if (HasKalecgosTankAssignment(state->tankAssignmentGuids, bot->GetGUID()))
    {
        if (state->sathrovarrBanishCalled)
            return false;

        return ResolveSurfaceTank(bot, state->activeRiftOutgoingTankGuid) == bot &&
            state->blastedPlayerGuid != bot->GetGUID();
    }

    if (state->activeRiftGroup == KALECGOS_INVALID_GROUP ||
        GetAssignedGroup(*state, bot->GetGUID()) != state->activeRiftGroup)
    {
        return false;
    }

    // Once Sathrovarr is banished, there is nothing to attack in the Spectral Realm. Only healers
    // continue to enter rifts, so the blasted player isn't left there with no one to heal them.
    if (state->sathrovarrBanishCalled && !PlayerbotAI::IsHeal(bot))
        return false;

    return state->blastedPlayerGuid != bot->GetGUID();
}

void RecordSpectralBlastTarget(Player* player, PlayerbotAI* announcerAI)
{
    if (!player->GetGroup())
        return;

    KalecgosEncounterState& state = GetPreparedEncounterState(player);
    state.activeRiftOpenedMs = getMSTime();
    ++state.riftCount;
    state.blastedPlayerGuid = player->GetGUID();
    state.activeRiftGroup = ResolveActiveRiftGroup(player, state);
    AssignKalecgosTankTargetsForActiveRift(player, state);

    Player* currentTank = GetSurfaceTankAfterCurrentHandOff(player, state);
    if (!currentTank)
        currentTank = ResolveSurfaceTank(player, state.currentTankGuid);

    if (HasKalecgosTankAssignment(state.tankAssignmentGuids, player->GetGUID()))
    {
        if (!currentTank)
            return;

        AnnounceTankTransition(
            announcerAI, "kalecgos_tank_sent_to_spectral_realm",
            "Tank %tank has been sent to the Spectral Realm. The active Kalecgos tank is %current.",
            {
                {"%tank", player->GetName()},
                {"%current", currentTank->GetName()}
            });

        return;
    }

    if (Player* outgoingTank = ResolveSurfaceTank(player, state.activeRiftOutgoingTankGuid);
        outgoingTank && currentTank)
    {
        AnnounceTankTransition(
            announcerAI, "kalecgos_tank_should_enter_spectral_realm",
            "Tank %tank should enter the Spectral Realm. The active Kalecgos tank is %current.",
            {
                {"%tank", outgoingTank->GetName()},
                {"%current", currentTank->GetName()}
            });
    }
}

void RecordSpectralRealmEnter(Player* player)
{
    if (!player->GetGroup())
        return;

    KalecgosEncounterState& state = GetPreparedEncounterState(player);
    if (state.activeRiftOpenedMs && state.activeRiftGroup == KALECGOS_INVALID_GROUP)
        state.activeRiftGroup = ResolveActiveRiftGroup(player, state);

    ObjectGuid const guid = player->GetGUID();
    uint8 const group = GetAssignedGroup(state, guid);
    if (group != KALECGOS_INVALID_GROUP && group == state.activeRiftGroup)
        state.groupLastRiftCounts[group] = state.riftCount;

    if (!HasKalecgosTankAssignment(state.tankAssignmentGuids, guid))
        return;

    if (state.currentTankGuid == guid)
    {
        Player* replacementTank =
            GetNextSurfaceTankInRotation(player, state, guid, state.activeRiftOutgoingTankGuid);
        state.currentTankGuid = replacementTank ? replacementTank->GetGUID() : ObjectGuid::Empty;
    }

    AdvanceKalecgosTankRiftRotation(state, guid);
    if (state.activeRiftOutgoingTankGuid == guid)
        state.activeRiftOutgoingTankGuid = ObjectGuid::Empty;
}

Position GetKalecgosInitialRangedSlot(Player* bot)
{
    uint32 slot = 0;
    uint32 slotCount = 0;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member) ||
                !PlayerbotAI::IsRanged(member))
            {
                continue;
            }

            if (member == bot)
                slot = slotCount;

            ++slotCount;
        }
    }

    float const angle = slotCount ?
        2.0f * static_cast<float>(M_PI) * static_cast<float>(slot) / static_cast<float>(slotCount) :
        0.0f;
    Position const& center = KALECGOS_INITIAL_RANGED_POSITION;
    return Position(
        center.GetPositionX() + std::cos(angle) * KALECGOS_INITIAL_RANGED_RADIUS,
        center.GetPositionY() + std::sin(angle) * KALECGOS_INITIAL_RANGED_RADIUS,
        center.GetPositionZ());
}

Unit* FindSathrovarr(Player* bot)
{
    return FindThreatTarget(bot, "sathrovarr the corruptor");
}

// FYI, Kalecgos remains on player threat lists for the duration of the encounter, even for players
// in the Spectral Realm and even after he turns friendly after Sathrovarr is killed.
Unit* GetKalecgosSideBoss(Player* bot)
{
    if (IsInSpectralRealm(bot))
        return FindSathrovarr(bot);

    return GetSwpBoss(bot, SwpBosses::DATA_KALECGOS);
}

KalecgosCall GetDueKalecgosCall(Player* bot)
{
    Unit* boss = GetKalecgosSideBoss(bot);
    if (!boss)
        return KalecgosCall::None;

    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    bool const inSpectralRealm = IsInSpectralRealm(bot);
    KalecgosBoss const sideBoss =
        inSpectralRealm ? KalecgosBoss::Sathrovarr : KalecgosBoss::Kalecgos;
    bool const isOtherSide = state && state->firstLowBoss && *state->firstLowBoss != sideBoss;
    float const healthPct = boss->GetHealthPct();

    switch (state ? state->healthCall : KalecgosHealthCall::None)
    {
        case KalecgosHealthCall::None:
        {
            if (healthPct < KALECGOS_CALL_HEALTH_PCT)
                return KalecgosCall::FirstUnder;
            break;
        }
        case KalecgosHealthCall::FirstUnder:
        {
            if (isOtherSide)
                return KalecgosCall::OtherHealth;
            break;
        }
        case KalecgosHealthCall::GapHold:
        {
            if (isOtherSide && healthPct < KALECGOS_CALL_HEALTH_PCT)
                return KalecgosCall::GapHoldRelease;
            break;
        }
        default:
            break;
    }

    if (state && state->sathrovarrBanishCalled)
        return KalecgosCall::None;

    if (inSpectralRealm)
    {
        return boss->HasAura(Id(SwpSpells::SPELL_KALECGOS_BANISH)) ?
            KalecgosCall::SathrovarrBanished : KalecgosCall::None;
    }

    bool const isEndHoldCalled = state && state->endHoldCalled;
    return !isEndHoldCalled && healthPct < KALECGOS_END_HOLD_HEALTH_PCT ?
        KalecgosCall::EndHold : KalecgosCall::None;
}

KalecgosDpsHold GetKalecgosSideHoldWindow(uint32 instanceId, bool inSpectralRealm)
{
    KalecgosEncounterState const* state = FindKalecgosState(instanceId);
    if (!state)
        return KalecgosDpsHold::None;

    if (state->healthCall == KalecgosHealthCall::GapHold && state->firstLowBoss &&
        (*state->firstLowBoss == KalecgosBoss::Sathrovarr) == inSpectralRealm)
    {
        return KalecgosDpsHold::HealthGap;
    }

    if (!inSpectralRealm && state->endHoldCalled && !state->sathrovarrBanishCalled)
        return KalecgosDpsHold::End;

    return KalecgosDpsHold::None;
}

KalecgosDpsHold GetKalecgosDpsHoldWindow(Player* bot)
{
    return GetKalecgosSideHoldWindow(bot->GetInstanceId(), IsInSpectralRealm(bot));
}

KalecgosDpsHold GetKalecgosDpsHold(Player* bot)
{
    return PlayerbotAI::IsTank(bot) ? KalecgosDpsHold::None : GetKalecgosDpsHoldWindow(bot);
}

// A pet follows its owner between realms, but a guardian (Feral Spirit, Force of Nature, Army of
// the Dead) stays in the realm it was summoned in, so each minion is checked against its own realm.
bool IsKalecgosPetHoldActive(Player* bot)
{
    uint32 const instanceId = bot->GetInstanceId();
    bool const isSurfaceHeld =
        GetKalecgosSideHoldWindow(instanceId, false) != KalecgosDpsHold::None;
    bool const isRealmHeld =
        GetKalecgosSideHoldWindow(instanceId, true) != KalecgosDpsHold::None;
    if (!isSurfaceHeld && !isRealmHeld)
        return false;

    return std::any_of(
        bot->m_Controlled.begin(), bot->m_Controlled.end(),
        [isSurfaceHeld, isRealmHeld](Unit* unit)
        {
            Creature* minion = unit ? unit->ToCreature() : nullptr;
            if (!minion || !minion->IsAlive() || !minion->GetCharmInfo())
                return false;

            return minion->GetPositionZ() < SPECTRAL_REALM_MAX_Z ? isRealmHeld : isSurfaceHeld;
        });
}

bool IsKalecgosAssistTankPullHoldActive(Player* bot)
{
    if (!PlayerbotAI::IsAssistTank(bot))
        return false;

    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    return !state || !state->encounterStartMs ||
        getMSTimeDiff(*state->encounterStartMs, getMSTime()) < KALECGOS_PULL_THREAT_SUPPRESSION_MS;
}

// Shared encounter state

KalecgosEncounterState& KalecgosState(uint32 instanceId)
{
    std::optional<KalecgosEncounterState>& state = SwpState(instanceId).kalecgos;
    if (!state)
        state.emplace();

    return *state;
}

KalecgosEncounterState* FindKalecgosState(uint32 instanceId)
{
    SwpInstanceState* state = FindSwpState(instanceId);
    return state && state->kalecgos ? &*state->kalecgos : nullptr;
}

}
