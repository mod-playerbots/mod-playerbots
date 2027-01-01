/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronBrain.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "YoggSaronBrainPace.h"
#include "YoggSaronIllusions.h"
#include <algorithm>
#include <cmath>
#include <list>

using namespace EncounterHelpers;

namespace UldYoggSaron
{
namespace
{
using HoldMode = YoggSaronEncounterState::BrainHoldMode;

// keep in YOGG_SARON_ROOM_* order, the room number picks the row
Position const SIGHT_SPOTS[] = {ULDUAR_YOGG_SARON_BRAIN_WEST_SPOT, ULDUAR_YOGG_SARON_BRAIN_SOUTH_SPOT,
                                ULDUAR_YOGG_SARON_BRAIN_NORTH_SPOT};

Spell* MadnessOf(Creature* brain)
{
    Spell* cast = brain ? brain->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return cast && cast->m_spellInfo->Id == SPELL_INDUCE_MADNESS ? cast : nullptr;
}

uint32 WalkOutMs(Player* bot)
{
    GameObject* portal = bot->FindNearestGameObject(GO_FLEE_TO_THE_SURFACE_PORTAL, ULDUAR_YOGG_SARON_SEARCH_RANGE);
    return portal ? static_cast<uint32>(bot->GetDistance2d(portal) / baseMoveSpeed[MOVE_RUN] *
                                        ULDUAR_YOGG_SARON_EXIT_LEAD_SAFETY * IN_MILLISECONDS)
                  : 0;
}

bool LeaveNow(Player* bot)
{
    Creature* brain = LivingBrain(bot);
    if (!brain)
        return false;

    if (!brain->HasUnitState(UNIT_STATE_CASTING))
        return brain->GetHealth() < brain->GetMaxHealth() * ULDUAR_YOGG_SARON_BRAIN_PHASE_3_SHARE;

    Spell* madness = MadnessOf(brain);
    if (!madness)
        return false;

    uint32 const left = madness->GetCastTimeRemaining();
    bool const latched = YoggSaronLeavingBrainLevel(bot);
    bool const inBrainRoom = YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN;
    uint32 const lead =
        std::max(ULDUAR_YOGG_SARON_EXIT_LEAD_FLOOR_MS, latched || !inBrainRoom ? 0 : WalkOutMs(bot));

    Mine(bot).exitLeadMs = lead;
    if (!latched && (!inBrainRoom || left >= lead))
        return false;

    Mine(bot).leavingUntilMs = getMSTime() + left;
    return true;
}

bool ExitHoldLive(Player* bot)
{
    return bot->GetMapId() == ULDUAR_MAP_ID && YoggSaronOnBrainLevel(bot) &&
           (YoggSaronLeavingBrainLevel(bot) || YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN);
}

bool ExitOutlasted(Player* bot, uint32 busyMs)
{
    if (YoggSaronLeavingBrainLevel(bot))
        return true;

    uint32 const left = YoggSaronInduceMadnessLeftMs(bot);
    return left && busyMs + YoggSaronExitLeadMs(bot) > left;
}

bool PlatformTentacleAlive(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::platformTentacle,
                  [bot]
                  {
                      Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
                      return yogg && !LivingAround(bot, yogg,
                                                   {NPC_CRUSHER_TENTACLE, NPC_CORRUPTOR_TENTACLE,
                                                    NPC_CONSTRICTOR_TENTACLE},
                                                   ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS)
                                          .empty();
                  });
}

bool SameCast(uint32 left, uint32 right) { return (left > right ? left - right : right - left) < IN_MILLISECONDS; }

float PctPerMs(YoggSaronEncounterState::BrainPace& pace, float health, uint32 castEndMs, uint32 now)
{
    if (!SameCast(castEndMs, pace.castEndMs))
        pace = {castEndMs, 0, 0, health, health};

    if (health < pace.lastPct && health > ULDUAR_YOGG_SARON_BRAIN_HOLD_PCT)
    {
        if (!pace.startMs)
            pace.startMs = now;

        pace.lastMs = now;
        pace.lastPct = health;
    }

    return YoggSaronBrainPace::PctPerMs(pace.startPct - pace.lastPct, pace.lastMs - pace.startMs);
}

HoldMode HoldModeOf(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return YoggSaronEncounterState::BRAIN_HOLD_NONE;

    auto const it = state->brainHold.find(bot->GetGUID());
    return it == state->brainHold.end() ? YoggSaronEncounterState::BRAIN_HOLD_NONE : it->second.mode;
}

bool HoldsDots(HoldMode mode)
{
    return mode == YoggSaronEncounterState::BRAIN_HOLD_FULL || mode == YoggSaronEncounterState::BRAIN_HOLD_DOTS;
}

bool MayRunFaster(Player* bot)
{
    return YoggSaronOnBrainLevel(bot) && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) && !YoggSaronLeavingBrainLevel(bot);
}

bool FarFromBrain(Player* bot)
{
    return YoggSaronRoomStateOf(bot) == YOGG_SARON_ROOM_STATE_TO_BRAIN &&
           bot->GetExactDist2d(YoggSaronBrainSpot(bot)) > ULDUAR_YOGG_SARON_NITRO_MIN_WALK;
}
}

bool YoggSaronShouldLeaveBrainLevel(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::leaveBrainLevel, [bot] { return LeaveNow(bot); });
}

bool YoggSaronLeavingBrainLevel(Player* bot)
{
    YoggSaronMine const* mine = MineOf(bot);

    // Signed on purpose: getMSTimeDiff would read an end still ahead as a timer wrap.
    return mine && mine->leavingUntilMs && static_cast<int32>(*mine->leavingUntilMs - getMSTime()) > 0;
}

Position const& YoggSaronBrainSpot(Player* bot)
{
    if (PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot))
        return ULDUAR_YOGG_SARON_BRAIN_MELEE_SPOT;

    YoggSaronRoom room = YoggSaronRoomOf(bot);
    if (IsIllusionRoom(room))
        Mine(bot).lastIllusionRoom = room;
    else if (YoggSaronMine const* mine = MineOf(bot))
        room = mine->lastIllusionRoom;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || !IsIllusionRoom(room) || state->brainSpotSight[room - YOGG_SARON_ROOM_STORMWIND] != 1)
        return ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE;

    return SIGHT_SPOTS[room - YOGG_SARON_ROOM_STORMWIND];
}

void ScanYoggSaronBrainSpotSight(YoggSaronEncounterState& state, Player* bot)
{
    if (std::ranges::all_of(state.brainSpotSight, [](int8 sight) { return sight >= 0; }))
        return;

    Creature* brain = YoggSaronFindNearestCreature(bot, NPC_BRAIN);
    if (!brain)
        return;

    for (std::size_t index = 0; index < std::size(SIGHT_SPOTS); ++index)
    {
        if (state.brainSpotSight[index] >= 0)
            continue;

        Position eye = SIGHT_SPOTS[index];
        eye.m_positionZ += bot->GetCollisionHeight();
        Position const hit = brain->GetHitSpherePointFor(eye);
        state.brainSpotSight[index] = brain->GetMap()->isInLineOfSight(
            eye.GetPositionX(), eye.GetPositionY(), eye.GetPositionZ(), hit.GetPositionX(), hit.GetPositionY(),
            hit.GetPositionZ(), brain->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
    }
}

uint32 YoggSaronInduceMadnessLeftMs(Player* bot)
{
    Creature* brain = LivingBrain(bot);
    Spell* madness = brain && brain->HasUnitState(UNIT_STATE_CASTING) ? MadnessOf(brain) : nullptr;
    return madness ? static_cast<uint32>(std::max(1, madness->GetCastTimeRemaining())) : 0;
}

bool YoggSaronInduceMadnessWithin(Player* bot, uint32 ms)
{
    uint32 const left = YoggSaronInduceMadnessLeftMs(bot);
    return left && left <= ms;
}

uint32 YoggSaronExitLeadMs(Player* bot)
{
    YoggSaronMine const* mine = MineOf(bot);
    return mine && mine->exitLeadMs ? *mine->exitLeadMs : ULDUAR_YOGG_SARON_EXIT_LEAD_FLOOR_MS;
}

bool YoggSaronExitHoldsCast(Player* bot, std::string const& spell)
{
    SpellInfo const* spellInfo = ExitHoldLive(bot) ? sSpellMgr->GetSpellInfo(SpellIdOf(bot, spell)) : nullptr;
    if (!spellInfo)
        return false;

    int32 busyMs = spellInfo->CalcCastTime();
    if (spellInfo->IsChanneled() || spellInfo->HasAura(SPELL_AURA_ALLOW_ONLY_ABILITY))
        busyMs = std::max({busyMs, spellInfo->GetMaxDuration(), 1});

    return busyMs > 0 && ExitOutlasted(bot, static_cast<uint32>(busyMs));
}

bool YoggSaronExitPoisonHeld(Player* bot)
{
    return ExitHoldLive(bot) && ExitOutlasted(bot, ULDUAR_YOGG_SARON_POISON_CAST_MS);
}

bool YoggSaronBrainHoldInForce(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && std::ranges::any_of(state->brainHold,
                                        [now = getMSTime()](auto const& entry)
                                        {
                                            return HoldsDots(entry.second.mode) &&
                                                   getMSTimeDiff(entry.second.seenMs, now) <
                                                       ULDUAR_YOGG_SARON_BRAIN_HOLD_SEEN_MS;
                                        });
}

void YoggSaronTickBrainHold(YoggSaronEncounterState& state, Player* bot)
{
    bool const dealer =
        bot->IsAlive() && !PlayerbotAI::IsHeal(bot) && YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN;
    Creature* brain = dealer ? LivingBrain(bot) : nullptr;
    Spell* madness = MadnessOf(brain);
    if (!madness)
    {
        state.brainHold.erase(bot->GetGUID());
        return;
    }

    uint32 const now = getMSTime();
    uint32 const left = static_cast<uint32>(std::max(0, madness->GetCastTimeRemaining()));

    YoggSaronEncounterState::BrainHold& hold = state.brainHold[bot->GetGUID()];
    hold.seenMs = now;
    if (hold.mode == YoggSaronEncounterState::BRAIN_HOLD_FINISH && SameCast(now + left, hold.finishCastEndMs))
        return;

    float const health = brain->GetHealthPct();
    float const pace = PctPerMs(state.brainPace, health, now + left, now);

    hold.mode = YoggSaronEncounterState::BRAIN_HOLD_NONE;
    if (health > ULDUAR_YOGG_SARON_BRAIN_DOT_STOP_PCT)
        return;

    if (!PlatformTentacleAlive(bot) ||
        YoggSaronBrainPace::FinishDue(health, pace, left, ULDUAR_YOGG_SARON_BRAIN_FINISH_LEAD_MS,
                                      ULDUAR_YOGG_SARON_BRAIN_RESUME_MS))
    {
        hold.mode = YoggSaronEncounterState::BRAIN_HOLD_FINISH;
        hold.finishCastEndMs = now + left;
    }
    else
        hold.mode = health <= ULDUAR_YOGG_SARON_BRAIN_HOLD_PCT ? YoggSaronEncounterState::BRAIN_HOLD_FULL
                                                               : YoggSaronEncounterState::BRAIN_HOLD_DOTS;
}

bool YoggSaronBrainHeld(Player* bot) { return HoldModeOf(bot) == YoggSaronEncounterState::BRAIN_HOLD_FULL; }
bool YoggSaronBrainDotHeld(Player* bot) { return HoldsDots(HoldModeOf(bot)); }

bool OffBrainSpot(Player* bot)
{
    if (!YoggSaronOnBrainLevel(bot) || !AiOf(bot)->CanMove() || YoggSaronFloorOf(bot) != YOGG_SARON_ROOM_BRAIN ||
        YoggSaronShouldLeaveBrainLevel(bot))
        return false;

    Position const& spot = YoggSaronBrainSpot(bot);
    return bot->GetExactDist2d(spot) > ULDUAR_YOGG_SARON_BRAIN_SPOT_ARRIVED_RADIUS && LivingBrain(bot) &&
           YoggSaronWalkMakingProgress(bot, "brainspot", spot);
}

bool WalkToBrainSpot(YoggSaronWalker& legs, Player* bot) { return legs.GoAnew(YoggSaronBrainSpot(bot)); }

bool NitroToBrainDue(Player* bot)
{
    return MayRunFaster(bot) && GetNitroBoostBoots(bot) && YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_CHAMBER &&
           FarFromBrain(bot) && !bot->GetSpellHistory()->HasCooldown(NITRO_BOOSTS_USE_SPELL);
}

bool NitroToBrain(Player* bot)
{
    UseNitroBoosts(bot);
    return false;
}

bool DashToBrainDue(Player* bot)
{
    if (bot->getClass() != CLASS_DRUID || bot->GetShapeshiftForm() != FORM_CAT || !MayRunFaster(bot) ||
        (YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_CHAMBER && GetNitroBoostBoots(bot)) || !FarFromBrain(bot) ||
        AiOf(bot)->HasAura("dash", bot))
        return false;

    return AiOf(bot)->CanCastSpell("dash", bot);
}

bool DashToBrain(Player* bot)
{
    AiOf(bot)->CastSpell("dash", bot);
    return false;
}

bool ChargeBrainDue(Player* bot)
{
    if (bot->getClass() != CLASS_WARRIOR || !YoggSaronOnBrainLevel(bot) ||
        YoggSaronFloorOf(bot) != YOGG_SARON_ROOM_BRAIN || !AiOf(bot)->CanMove())
        return false;

    Unit* brain = CurrentTargetOf(bot);
    if (!brain || !brain->IsAlive() || brain->GetEntry() != NPC_BRAIN || YoggSaronLeavingBrainLevel(bot) ||
        YoggSaronShouldLeaveBrainLevel(bot) || YoggSaronBrainHeld(bot))
        return false;

    Position const& spot = YoggSaronBrainSpot(bot);
    float const walkLeft = bot->GetExactDist2d(spot);
    if (walkLeft <= ULDUAR_YOGG_SARON_BRAIN_SPOT_ARRIVED_RADIUS)
        return false;

    float const reach = brain->GetCombatReach() + bot->GetCombatReach();
    float const angle = brain->GetAngle(bot);
    float const walkAfter = spot.GetExactDist2d(brain->GetPositionX() + std::cos(angle) * reach,
                                                brain->GetPositionY() + std::sin(angle) * reach);
    return walkLeft - walkAfter >= ULDUAR_YOGG_SARON_BRAIN_CHARGE_MIN_GAIN &&
           (AiOf(bot)->CanCastSpell("charge", brain) || AiOf(bot)->CanCastSpell("intercept", brain));
}

bool ChargeBrain(Player* bot)
{
    Unit* brain = CurrentTargetOf(bot);
    if (!brain || brain->GetEntry() != NPC_BRAIN)
        return false;

    for (char const* spell : {"charge", "intercept"})
        if (TryCast(bot, spell, brain))
        {
            BookedWalk(bot).clear();
            return true;
        }

    return false;
}

bool ExitDue(Player* bot)
{
    return YoggSaronOnBrainLevel(bot) && YoggSaronEncounterActive(bot) &&
           (YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN || YoggSaronBrainRoomApproachable(bot)) &&
           YoggSaronShouldLeaveBrainLevel(bot);
}

bool TakeExitPortal(YoggSaronWalker& legs, Player* bot)
{
    std::list<GameObject*> found;
    bot->GetGameObjectListWithEntryInGrid(found, GO_FLEE_TO_THE_SURFACE_PORTAL, ULDUAR_YOGG_SARON_SEARCH_RANGE);
    std::vector<GameObject*> portals(found.begin(), found.end());
    std::ranges::sort(portals, {}, [bot](GameObject* portal) { return bot->GetDistance2d(portal); });
    auto const portal =
        std::ranges::find_if(portals, [bot](GameObject* known)
                             { return YoggSaronWalkMakingProgress(bot, "exit", known->GetPosition()); });
    if (portal == portals.end())
        return false;

    legs.GoAnew((*portal)->GetPosition());
    if (bot->GetDistance2d(*portal) > INTERACTION_DISTANCE)
        return true;

    YoggSaronCancelAbilityLock(bot);
    (*portal)->Use(bot);
    Mine(bot).floor = YOGG_SARON_ROOM_ARENA;
    return true;
}
}
