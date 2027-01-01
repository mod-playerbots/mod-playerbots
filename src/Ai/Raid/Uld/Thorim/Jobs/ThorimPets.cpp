/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimPets.h"
#include "CharmInfo.h"
#include "Creature.h"
#include "MotionMaster.h"
#include "PetDefines.h"
#include "ThorimBalcony.h"
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include <vector>

namespace UldThorim
{
namespace
{
constexpr uint32 ULDUAR_THORIM_PET_RECALL_INTERVAL_MS = 2000;

template <class Strays>
std::vector<Unit*> PetsToCall(ThorimEncounterState const& state, Player* bot, Strays const& strays)
{
    std::vector<Unit*> pets;
    for (Unit* pet : bot->m_Controlled)
    {
        if (!pet || pet->IsTotem() || (!pet->IsPet() && !pet->IsGuardian()) || !pet->IsInWorld() ||
            pet->GetMapId() != bot->GetMapId() || !strays(pet))
            continue;

        uint32 const* sentMs = Known(state.petRecallMs, pet->GetGUID());
        if (!sentMs || GetMSTimeDiffToNow(*sentMs) >= ULDUAR_THORIM_PET_RECALL_INTERVAL_MS)
            pets.push_back(pet);
    }

    return pets;
}

bool AttackerCannotReach(Unit* pet)
{
    return pet->IsAlive() &&
           std::ranges::any_of(pet->getAttackers(),
                               [pet](Unit* attacker)
                               {
                                   Creature* mob = attacker ? attacker->ToCreature() : nullptr;
                                   return mob && mob->IsAlive() && mob->IsInCombat() && mob->GetVictim() == pet &&
                                          mob->GetCannotReachTarget();
                               });
}

std::vector<Unit*> UnreachablePets(Player* bot)
{
    if (!ThorimSplitActive(bot) || !ThorimStateOf(bot))
        return {};

    ThorimEncounterState& state = WriteThorimState(bot);
    return PetsToCall(state, bot,
                      [&state](Unit* pet)
                      {
                          if (!AttackerCannotReach(pet))
                          {
                              state.petUnreachSinceMs.erase(pet->GetGUID());
                              return false;
                          }

                          uint32 const sinceMs =
                              state.petUnreachSinceMs.try_emplace(pet->GetGUID(), getMSTime()).first->second;
                          return GetMSTimeDiffToNow(sinceMs) >= ULDUAR_THORIM_UNREACH_GRACE_MS;
                      });
}

std::vector<Unit*> StrayPets(Player* bot)
{
    ThorimEncounterState const* state = ThorimSplitActive(bot) ? ThorimStateOf(bot) : nullptr;
    ThorimSquad const squad = state ? GetThorimSquad(bot) : ThorimSquad::None;
    if (squad == ThorimSquad::None)
        return {};

    if (squad == ThorimSquad::Arena)
        return PetsToCall(*state, bot,
                          [](Unit* pet)
                          {
                              return pet->IsAlive() &&
                                     (!ThorimInArenaBox(pet) || pet->GetExactDist2d(ULDUAR_THORIM_NEAR_ARENA_CENTER) >
                                                                    ULDUAR_THORIM_ARENA_LEASH_RADIUS);
                          });

    Unit* const spared = ThorimBalconyHeld(bot) ? GetThorim(bot) : nullptr;
    return PetsToCall(*state, bot,
                      [bot, spared](Unit* pet)
                      {
                          return pet->IsAlive() &&
                                 (pet->GetExactDist2d(bot) > ULDUAR_THORIM_PET_OWNER_LEASH_RADIUS ||
                                  (spared && pet->GetVictim() == spared));
                      });
}

float RingBearingFor(ThorimEncounterState const& state, Player* bot)
{
    uint8 const* slot = GetThorimPhase2Role(bot) == ThorimPhase2Role::MeleeRing ? MeleeSlotOf(bot) : nullptr;
    return state.ringSlots[slot ? *slot : bot->GetGUID().GetCounter() % ULDUAR_THORIM_MELEE_SLOTS].composed;
}

std::vector<Unit*> PetsOffRingSlot(Player* bot)
{
    ThorimEncounterState const* state = ThorimPhase2Active(bot) ? ThorimStateOf(bot) : nullptr;
    if (!state || !state->ringLatched)
        return {};

    Unit* boss = GetThorim(bot);
    float const bearing = RingBearingFor(*state, bot);
    return PetsToCall(*state, bot,
                      [boss, bearing](Unit* pet)
                      {
                          return pet->IsAlive() && pet->GetVictim() == boss &&
                                 AbsAngleDelta(BearingTo(*boss, *pet), bearing) > ULDUAR_THORIM_PET_SLOT_TOLERANCE;
                      });
}

void Recall(Player* bot, Unit* pet)
{
    ThorimEncounterState& state = WriteThorimState(bot);
    state.petRecallMs[pet->GetGUID()] = getMSTime();
    state.petRecalls[bot->GetGUID()] = pet->GetGUID();

    pet->AttackStop();
    pet->CastStop();
    pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());

    CharmInfo* charmInfo = pet->GetCharmInfo();
    if (!charmInfo)
        return;

    charmInfo->SetCommandState(COMMAND_FOLLOW);
    charmInfo->SetIsCommandAttack(false);
    charmInfo->SetIsAtStay(false);
    charmInfo->SetIsReturning(true);
    charmInfo->SetIsCommandFollow(true);
    charmInfo->SetIsFollowing(false);
    charmInfo->RemoveStayPosition();
}
}

bool ThorimPetLeashDue(Player* bot)
{
    return !bot->m_Controlled.empty() &&
           (!UnreachablePets(bot).empty() || !StrayPets(bot).empty() || !PetsOffRingSlot(bot).empty());
}

bool LeashThorimPets(Player* bot)
{
    if (!ThorimPetLeashDue(bot))
        return false;

    for (Unit* pet : UnreachablePets(bot))
        Recall(bot, pet);

    for (Unit* pet : StrayPets(bot))
        Recall(bot, pet);

    for (Unit* pet : PetsOffRingSlot(bot))
    {
        ThorimEncounterState& state = WriteThorimState(bot);
        state.petRecallMs[pet->GetGUID()] = getMSTime();

        Unit* boss = GetThorim(bot);
        float const relative = Position::NormalizeOrientation(RingBearingFor(state, bot) - boss->GetOrientation());
        pet->GetMotionMaster()->MoveChase(boss, ChaseRange(0.0f, 0.0f),
                                          ChaseAngle(relative, ULDUAR_THORIM_PET_SLOT_TOLERANCE));
    }

    return false;
}
}
