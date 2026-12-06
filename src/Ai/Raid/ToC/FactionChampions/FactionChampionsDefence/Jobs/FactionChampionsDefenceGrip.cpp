/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceGrip.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Creature.h"
#include "FactionChampionsChain.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsIce.h"
#include "FactionChampionsTargets.h"
#include "Map.h"
#include "Pet.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float GRIP_GOAL = 45.0f;
constexpr float CHAMPION_HEAL_REACH = 40.0f;

bool WantsPull(Unit* target, std::vector<Unit*> const& champions, Position const& packCentre)
{
    if (target->GetExactDist2d(&packCentre) < GRIP_GOAL)
        return true;

    return std::any_of(champions.begin(), champions.end(),
                       [target](Unit* champion)
                       {
                           return champion != target && IsFactionChampionHealer(champion->GetEntry()) &&
                                  champion->GetExactDist2d(target) <= CHAMPION_HEAL_REACH;
                       });
}

Unit* GripCandidate(PlayerbotAI* botAI, std::vector<Unit*> const& champions, Unit* killTarget,
                    Position const& packCentre)
{
    GripChainState const* chain = nullptr;
    if (OpenChainOf(botAI->GetBot(), chain))
        return nullptr;

    if (killTarget && !MidJump(killTarget) && FactionChampionsIsPulled(botAI, killTarget) && GripLands(killTarget) &&
        WantsPull(killTarget, champions, packCentre))
        return killTarget;

    return nullptr;
}

bool GripsFromHere(Player* dk, Unit* target, Position const& packCentre)
{
    return dk->GetExactDist2d(&packCentre) >= target->GetExactDist2d(&packCentre) + GRIP_MIN_GAIN &&
           dk->IsWithinCombatRange(target, GRIP_RANGE) && dk->IsWithinLOSInMap(target);
}

Player* ElectGripper(std::vector<Member> const& members, Unit* target, Position const& stand, bool fromHere,
                     Position const& packCentre)
{
    Player* chosen = nullptr;
    bool chosenIce = false;
    for (Member const& member : members)
    {
        Player* player = member.player;
        if (player->getClass() != CLASS_DEATH_KNIGHT || !GET_PLAYERBOT_AI(player) || !InControl(player) ||
            !player->HasSpell(SPELL_DEATH_GRIP) ||
            !GripReadyInTime(player, fromHere ? player->GetPosition() : stand, false))
            continue;

        if (fromHere ? !GripsFromHere(player, target, packCentre) : player->GetExactDist2d(target) > GRIP_ELECT_REACH)
            continue;

        bool const ice = !FactionChampionsIceDutyOf(player).IsEmpty();
        if (!chosen || (ice != chosenIce ? !ice : player->GetGUID() < chosen->GetGUID()))
        {
            chosen = player;
            chosenIce = ice;
        }
    }

    return chosen;
}

bool HoldsDirectly(SpellInfo const* info)
{
    return info->HasAura(SPELL_AURA_MOD_ROOT) || info->HasAura(SPELL_AURA_MOD_STUN) ||
           info->HasAura(SPELL_AURA_MOD_FEAR) || info->HasAura(SPELL_AURA_MOD_CONFUSE) ||
           info->HasEffect(SPELL_EFFECT_CHARGE) || info->HasEffect(SPELL_EFFECT_KNOCK_BACK);
}

bool TauntsOrThreatens(SpellInfo const* info)
{
    return info->HasAura(SPELL_AURA_MOD_TAUNT) || info->HasEffect(SPELL_EFFECT_ATTACK_ME) ||
           info->HasEffect(SPELL_EFFECT_THREAT);
}

bool IsAutocast(Pet* pet, uint32 spellId)
{
    for (uint8 pos = 0; pos < pet->GetPetAutoSpellSize(); ++pos)
        if (pet->GetPetAutoSpellOnPos(pos) == spellId)
            return true;

    return false;
}
}

bool DeriveGripStand(Unit* target, Position const& packCentre, Position& stand)
{
    bool found = false;
    float best = 0.0f;
    for (uint32 bearing = 0; bearing < GRIP_BEARINGS; ++bearing)
    {
        float const angle = 2.0f * static_cast<float>(M_PI) * bearing / GRIP_BEARINGS;
        Position const spot(target->GetPositionX() + GRIP_STAND_DIST * std::cos(angle),
                            target->GetPositionY() + GRIP_STAND_DIST * std::sin(angle), target->GetPositionZ());
        if (ARENA_CENTER.GetExactDist2d(spot) > ARENA_FLOOR_RADIUS)
            continue;

        float const away = packCentre.GetExactDist2d(spot);
        if (!found || away > best)
        {
            stand = spot;
            best = away;
            found = true;
        }
    }

    return found;
}

void UpdateGrip(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                std::vector<Unit*> const& champions, Unit* killTarget, uint32 now)
{
    GripDuty& duty = state.grip;
    Position anchor;
    Position centre;
    Unit* target = nullptr;
    if (FactionChampionsPack(botAI, anchor, centre))
        target = GripCandidate(botAI, champions, killTarget, centre);

    ObjectGuid const heldBy = duty.dk;
    ObjectGuid const heldOn = duty.target;
    if (!duty.dk.IsEmpty())
    {
        auto const holder = FindMember(members, duty.dk);
        Player* dk = holder != members.end() ? holder->player : nullptr;
        bool const holds = dk && InControl(dk) && target && target->GetGUID() == duty.target &&
                           GripReadyInTime(dk, duty.stand, false) && getMSTimeDiff(duty.sinceMs, now) < GRIP_DUTY_MS &&
                           (duty.fromHere ? GripsFromHere(dk, target, centre)
                                          : target->GetExactDist2d(&duty.stand) <= GRIP_KEEP_RANGE);
        if (holds)
        {
            if (duty.fromHere)
                duty.stand = dk->GetPosition();

            return;
        }

        duty = GripDuty();
    }

    Player* dk = nullptr;
    Position stand;
    bool fromHere = false;
    if (target)
    {
        dk = ElectGripper(members, target, stand, true, centre);
        fromHere = dk != nullptr;
        if (!dk && DeriveGripStand(target, centre, stand))
            dk = ElectGripper(members, target, stand, false, centre);
    }

    if (!dk)
    {
        if (!heldBy.IsEmpty())
            state.grips.erase(heldBy);

        return;
    }

    duty.fromHere = fromHere;
    duty.dk = dk->GetGUID();
    duty.target = target->GetGUID();
    duty.stand = fromHere ? dk->GetPosition() : stand;
    duty.sinceMs = now;
    if (!heldBy.IsEmpty() && (heldBy != duty.dk || heldOn != duty.target))
        state.grips.erase(heldBy);

    state.grips[duty.dk] = duty.target;
}

void UpdateGuard(FactionChampionsDefenceState& state, Player* bot, std::vector<Unit*> const& champions, uint32 now)
{
    state.guarded.clear();
    GripChainState const* chain = nullptr;
    if (Creature* chained = OpenChainOf(bot, chain))
        state.guarded.push_back(chained->GetGUID());

    if (chain && !chain->lastTarget.IsEmpty() && getMSTimeDiff(chain->lastLinkMs, now) < GRIP_GUARD_TAIL_MS)
        state.guarded.push_back(chain->lastTarget);

    if (!state.grip.dk.IsEmpty())
        state.guarded.push_back(state.grip.target);

    for (Unit* champion : champions)
        if (MidJump(champion))
            state.guarded.push_back(champion->GetGUID());
}

bool FactionChampionsSpellHoldsTarget(uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return false;

    if (HoldsDirectly(info))
        return true;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (SpellInfo const* triggered = sSpellMgr->GetSpellInfo(info->Effects[i].TriggerSpell))
            if (HoldsDirectly(triggered))
                return true;

    for (int32 key : {static_cast<int32>(spellId), static_cast<int32>(spellId) + SPELL_LINK_HIT})
        if (std::vector<int32> const* linked = sSpellMgr->GetSpellLinked(key))
            for (int32 next : *linked)
                if (SpellInfo const* triggered = next > 0 ? sSpellMgr->GetSpellInfo(next) : nullptr)
                    if (HoldsDirectly(triggered))
                        return true;

    return false;
}

bool FactionChampionsGripGuarded(PlayerbotAI* botAI, Unit* champion)
{
    FactionChampionsDefenceState const* state = champion ? DefenceOf(botAI) : nullptr;
    return state && std::find(state->guarded.begin(), state->guarded.end(), champion->GetGUID()) != state->guarded.end();
}

bool FactionChampionsGripGuardActive(PlayerbotAI* botAI)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    return state && !state->guarded.empty();
}

uint32 FactionChampionsPetAutocastToggle(PlayerbotAI* botAI, bool& enable)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Pet* pet = bot ? bot->GetPet() : nullptr;
    FactionChampionsDefenceState const* state = pet && pet->IsAlive() ? DefenceOf(botAI) : nullptr;
    FactionChampionsDefenceMine* mine = state ? DefenceMineFor(bot) : nullptr;
    if (!mine)
        return 0;

    std::vector<uint32>& held = mine->petHolds;
    held.erase(std::remove_if(held.begin(), held.end(), [pet](uint32 spellId)
                              { return !pet->HasSpell(spellId) || IsAutocast(pet, spellId); }),
               held.end());

    Map* map = bot->FindMap();
    bool const heroic = map && map->IsHeroic();
    bool const guard = !state->guarded.empty();
    for (uint8 pos = 0; pos < pet->GetPetAutoSpellSize(); ++pos)
    {
        uint32 const spellId = pet->GetPetAutoSpellOnPos(pos);
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (!info)
            continue;

        if (heroic && TauntsOrThreatens(info))
        {
            enable = false;
            return spellId;
        }

        if (guard && FactionChampionsSpellHoldsTarget(spellId))
        {
            if (std::find(held.begin(), held.end(), spellId) == held.end())
                held.push_back(spellId);

            enable = false;
            return spellId;
        }
    }

    if (guard || held.empty())
        return 0;

    enable = true;
    return held.front();
}

bool FactionChampionsGripPending(PlayerbotAI* botAI)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* killTarget = state ? FactionChampionsKillTarget(botAI) : nullptr;
    return killTarget && !state->grip.dk.IsEmpty() && state->grip.target == killTarget->GetGUID() &&
           !FactionChampionsIsPulled(botAI, killTarget);
}

Unit* FactionChampionsGripTarget(PlayerbotAI* botAI, Position& stand)
{
    if (!botAI || botAI->GetBot()->getClass() != CLASS_DEATH_KNIGHT)
        return nullptr;

    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state || state->grip.dk != botAI->GetBot()->GetGUID())
        return nullptr;

    Creature* target = AliveCreature(botAI->GetBot(), state->grip.target);
    if (target)
        stand = state->grip.stand;

    return target;
}
}
