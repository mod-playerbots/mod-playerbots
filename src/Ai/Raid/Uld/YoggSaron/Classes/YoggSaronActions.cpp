/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronActions.h"
#include "RaidTankDefensive.h"
#include "UldSharedActions.h"

#include <CombatStrategy.h>
#include <FollowMasterStrategy.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "AiObjectContext.h"
#include "DBCEnums.h"
#include "GameObject.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Position.h"
#include "YoggSaronCommon.h"
#include "YoggSaronSara.h"
#include "YoggSaronNova.h"
#include "YoggSaronPortals.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronRoar.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronWalk.h"
#include "YoggSaronTargets.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "YoggSaronPile.h"
#include "EncounterHelpers.h"
#include "RtiValue.h"
#include "ScriptedCreature.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"
#include "Vehicle.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Item.h"
#include "Opcodes.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <TankAssistStrategy.h>

using namespace EncounterHelpers;
using namespace UldYoggSaron;

namespace
{
bool YoggSaronCastingAt(Player* bot, Unit* target)
{
    for (CurrentSpellTypes const type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
        if (Spell* spell = bot->GetCurrentSpell(type))
            if (spell->m_targets.GetUnitTarget() == target)
                return true;

    return false;
}

// 2D on purpose: the booked walk stores the ground height it pathed to, not the z we asked for.
void YoggSaronTakeOverForcedWalk(LastMovement& last, Position const& destination)
{
    if (last.lastMoveShort.GetExactDist2d(destination.GetPositionX(), destination.GetPositionY()) > 1.0f)
        last.clear();
}

bool CastYoggSaronTaunt(PlayerbotAI* botAI, Unit* guardian)
{
    switch (botAI->GetBot()->getClass())
    {
        case CLASS_WARRIOR:
            return botAI->CastSpell("taunt", guardian);
        case CLASS_PALADIN:
            return botAI->CastSpell("hand of reckoning", guardian);
        case CLASS_DEATH_KNIGHT:
            return botAI->CastSpell("dark command", guardian);
        case CLASS_DRUID:
            return botAI->CastSpell("growl", guardian);
        default:
            return false;
    }
}

}

const Position ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT = Position(1928.8923f, -24.871964f, 324.88956f, 6.247805f);

bool YoggSaronGuardianPositioningAction::Execute(Event /*event*/)
{
    if (YoggSaronHandoverState(botAI).clearing)
    {
        Position const& spot = YoggSaronHandoverSpot(bot);
        if (!PlayerbotAI::IsTank(bot))
            YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), spot);

        return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
                      false, false, false, true, MovementPriority::MOVEMENT_FORCED, true, false);
    }

    Position destination = ULDUAR_YOGG_SARON_MIDDLE;
    YoggSaronPhase1TankPullSpot(botAI, destination);

    return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                  destination.GetPositionZ(), false, false, false, true, MovementPriority::MOVEMENT_FORCED, true,
                  false);
}

bool YoggSaronSanityAction::Execute(Event /*event*/)
{
    Creature* sanityWell = YoggSaronNearestCreature(botAI, NPC_SANITY_WELL);
    if (!sanityWell)
        return false;

    if (!YoggSaronWalkMakingProgress(botAI, "sanity", sanityWell->GetPosition()))
        return false;

    Position const destination = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON)
                                     ? YoggSaronBodyRoute(bot, sanityWell->GetPosition())
                                     : sanityWell->GetPosition();

    return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                  destination.GetPositionZ(), false, false, false, true, MovementPriority::MOVEMENT_FORCED, true,
                  false);
}

bool YoggSaronSpacingAction::Execute(Event /*event*/)
{
    HazardSet set;
    if (!Collect(set))
        return false;

    auto const stillClear = [](std::vector<HazardCircle> const& circles,
                               std::function<bool(float, float)> const& clear, Position const& spot)
    {
        for (HazardCircle const& hazard : circles)
            if (hazard.first.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < hazard.second)
                return false;

        return !clear || clear(spot.GetPositionX(), spot.GetPositionY());
    };

    uint32 const now = getMSTime();
    bool const latched = heldSpotMs && getMSTimeDiff(heldSpotMs, now) < ULDUAR_YOGG_SARON_SPACING_HOLD_MS;

    if (latched && stillClear(set.hazards, set.clear, heldSpot) && !bot->IsMovementPreventedByCasting() &&
        bot->GetExactDist2d(heldSpot.GetPositionX(), heldSpot.GetPositionY()) > CONTACT_DISTANCE &&
        HeldRouteAcceptable(heldSpot.GetPositionX(), heldSpot.GetPositionY()))
        return true;

    heldSpotMs = 0;

    if (stillClear(set.hazards, set.clear, bot->GetPosition()))
        return false;

    HazardSweepCache sweep;
    Position const middle = Anchor();

    auto const accept = [this, &middle, &set](float x, float y)
    {
        if (middle.GetExactDist2d(x, y) > MaxFromMiddle())
            return false;

        if (!RouteAcceptable(x, y))
            return false;

        return !set.clear || set.clear(x, y);
    };

    auto const fallbackAccept = [this, &middle, &set](float x, float y)
    {
        if (middle.GetExactDist2d(x, y) > MaxFromMiddle())
            return false;

        if (!RouteAcceptable(x, y))
            return false;

        return !set.fallbackClear || set.fallbackClear(x, y);
    };

    Position safe;
    if (set.preferred)
    {
        auto const preferredAccept = [&accept, &set](float x, float y)
        { return accept(x, y) && set.preferred(x, y); };

        float const bearing = middle.GetAngle(bot->GetPositionX(), bot->GetPositionY());
        float const inside = ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS * 0.75f;
        Position const core(middle.GetPositionX() + std::cos(bearing) * inside,
                            middle.GetPositionY() + std::sin(bearing) * inside, bot->GetPositionZ());
        if (preferredAccept(core.GetPositionX(), core.GetPositionY()) &&
            stillClear(set.hazards, set.clear, core))
            safe = core;

        if (safe == Position())
            safe = FindNearestPositionClearOfHazards(bot, set.hazards, SearchRadius(), ULDUAR_YOGG_SARON_SWEEP_STEP,
                                                     ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &middle, preferredAccept,
                                                     &sweep);
    }

    if (safe == Position())
        safe = FindNearestPositionClearOfHazards(bot, set.hazards, SearchRadius(), ULDUAR_YOGG_SARON_SWEEP_STEP,
                                                 ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &middle, accept, &sweep);

    if (safe == Position() && !set.fallback.empty())
        safe = FindNearestPositionClearOfHazards(bot, set.fallback, SearchRadius(), ULDUAR_YOGG_SARON_SWEEP_STEP,
                                                 ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &middle, fallbackAccept, &sweep);

    if (safe == Position())
        return false;

    if (OverridesWalkInFlight())
        AI_VALUE(LastMovement&, "last movement").clear();

    if (!MoveTo(bot->GetMapId(), safe.GetPositionX(), safe.GetPositionY(), safe.GetPositionZ(), false, false, false,
                true, MovementPriority::MOVEMENT_FORCED, true, false))
        return false;

    heldSpot = safe;
    heldSpotMs = now;

    return true;
}

bool YoggSaronPhase1SpacingAction::Collect(HazardSet& set)
{
    clouds.clear();

    std::list<Creature*> found;
    if (YoggSaronCloudsCanWake(botAI))
        bot->GetCreatureListWithEntryInGrid(found, NPC_OMINOUS_CLOUD,
                                            SearchRadius() + ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);
    for (Creature* cloud : found)
    {
        if (!cloud->IsAlive())
            continue;

        clouds.push_back(cloud->GetPosition());
        set.hazards.emplace_back(cloud->GetPosition(), ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);

        set.hazards.emplace_back(YoggSaronCloudLead(cloud), ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);
    }

    std::vector<Unit*> const novas =
        GetYoggSaronNovaThreats(botAI, SearchRadius() + ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS);
    for (Unit* guardian : novas)
        set.fallback.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS);

    set.hazards.insert(set.hazards.end(), set.fallback.begin(), set.fallback.end());

    bool const pileDodger = PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot);

    if (novas.empty() && PlayerbotAI::IsMelee(bot))
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (target && YoggSaronGuardianOnTheStack(target))
        {
            Position const at = target->GetPosition();
            float const reach = sPlayerbotAIConfig.MeleeDistance;

            set.clear = [at, reach](float x, float y) { return at.GetExactDist2d(x, y) <= reach; };
            set.fallback = set.hazards;
        }

        if (pileDodger)
        {
            set.preferred = [](float x, float y)
            {
                return ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y) <=
                       ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS;
            };
        }
    }

    if (!novas.empty() && pileDodger)
    {
        set.preferred = [](float x, float y)
        {
            float const fromMiddle = ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y);

            return std::abs(fromMiddle - ULDUAR_YOGG_SARON_P1_RANGED_STATION_RADIUS) <=
                   ULDUAR_YOGG_SARON_P1_RANGED_BAND_TOLERANCE;
        };
    }

    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || YoggSaronHandoverBackLine(botAI))
    {
        set.clear = [](float x, float y)
        {
            return ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y) >= ULDUAR_YOGG_SARON_P1_BACK_LINE_INNER_EDGE;
        };
        set.fallbackClear = set.clear;
    }
    else if ((PlayerbotAI::IsTank(bot) || YoggSaronHandoverChased(bot)) && YoggSaronHandoverState(botAI).active)
    {
        set.clear = [](float x, float y)
        {
            return ULDUAR_YOGG_SARON_P1_RANGED_SPOT.GetExactDist2d(x, y) >=
                   ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS + ULDUAR_YOGG_SARON_P1_RANGED_STACK_RADIUS;
        };
        set.fallbackClear = set.clear;
    }

    return !set.hazards.empty();
}

bool YoggSaronPhase1SpacingAction::RouteAcceptable(float x, float y) const
{
    return YoggSaronRouteClearOfClouds(bot, clouds, x, y);
}

bool YoggSaronPhase1StationAction::Execute(Event /*event*/)
{
    if (!YoggSaronWalkMakingProgress(botAI, "p1station", ULDUAR_YOGG_SARON_P1_RANGED_SPOT))
        return false;

    return MoveTo(bot->GetMapId(), ULDUAR_YOGG_SARON_P1_RANGED_SPOT.GetPositionX(),
                  ULDUAR_YOGG_SARON_P1_RANGED_SPOT.GetPositionY(),
                  ULDUAR_YOGG_SARON_P1_RANGED_SPOT.GetPositionZ(), false, false, false, true,
                  MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronPhase2SpacingAction::Collect(HazardSet& set)
{
    inDeathRay = false;
    rays.clear();

    for (Unit* guardian :
         GetYoggSaronNovaThreats(botAI, SearchRadius() + ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS))
    {
        set.hazards.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS);
        set.fallback.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS);
    }

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_DEATH_RAY,
                                        SearchRadius() + ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);
    for (Creature* ray : found)
    {
        if (!ray->IsAlive())
            continue;

        rays.push_back(ray->GetPosition());
        set.hazards.emplace_back(ray->GetPosition(), ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);
        inDeathRay = inDeathRay || bot->GetExactDist2d(ray) < ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS;
    }

    set.hazards.emplace_back(ULDUAR_YOGG_SARON_MIDDLE, ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS);

    std::vector<Position> wedges = GetYoggSaronCrushWedges(botAI, SearchRadius() + ULDUAR_YOGG_SARON_CRUSH_RANGE);
    if (!wedges.empty())
    {
        set.clear = [wedges](float x, float y)
        { return !InYoggSaronCrushWedge(wedges, x, y, ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC); };

        set.fallbackClear = set.clear;
    }

    set.fallback.emplace_back(ULDUAR_YOGG_SARON_MIDDLE, ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS);

    for (Position const& reach :
         GetYoggSaronCrusherReaches(botAI, SearchRadius() + ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS))
    {
        set.hazards.emplace_back(reach, ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS);
        set.fallback.emplace_back(reach, ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS);
    }

    Position portalSpot;
    Unit* target = AI_VALUE(Unit*, "current target");
    if (YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_ARENA && YoggSaronPortalWalkSpot(botAI, portalSpot))
    {
        float const reach = std::max(bot->GetExactDist2d(portalSpot), ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);

        set.preferred = [portalSpot, reach](float x, float y) { return portalSpot.GetExactDist2d(x, y) <= reach; };
    }
    else if (target && target->IsAlive())
    {
        float const reach =
            PlayerbotAI::IsMelee(bot) ? sPlayerbotAIConfig.MeleeDistance : sPlayerbotAIConfig.SpellDistance;
        float const targetX = target->GetPositionX();
        float const targetY = target->GetPositionY();

        set.preferred = [targetX, targetY, reach](float x, float y)
        { return std::hypot(targetX - x, targetY - y) <= reach; };
    }

    return true;
}

bool YoggSaronPhase2SpacingAction::RouteAcceptable(float x, float y) const
{
    return YoggSaronRouteClearOfBody(bot, x, y) && YoggSaronRouteClearOfDeathRays(bot, rays, x, y);
}

bool YoggSaronPhase2SpacingAction::HeldRouteAcceptable(float x, float y) const
{
    return YoggSaronRouteClearOfDeathRays(bot, rays, x, y);
}

bool YoggSaronIllusionFacingAction::Collect(HazardSet& set)
{
    if (!YoggSaronRoomMiddle(bot, roomMiddle))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    std::vector<Position> const skulls = GetYoggSaronSkullsInRange(botAI);
    if (skulls.empty())
        return false;

    for (Position const& skull : skulls)
        set.hazards.emplace_back(skull, ULDUAR_YOGG_SARON_SKULL_CLEAR_RADIUS);

    if (PlayerbotAI::IsRanged(bot))
        set.hazards.emplace_back(target->GetPosition(), bot->getClass() == CLASS_HUNTER
                                                            ? ULDUAR_YOGG_SARON_ILLUSION_FACING_HUNTER_GAP
                                                            : ULDUAR_YOGG_SARON_ILLUSION_FACING_RANGED_GAP);

    float const targetX = target->GetPositionX();
    float const targetY = target->GetPositionY();
    float const reach =
        PlayerbotAI::IsMelee(bot) ? sPlayerbotAIConfig.MeleeDistance : sPlayerbotAIConfig.SpellDistance;

    set.clear = [skulls, targetX, targetY, reach](float x, float y)
    {
        return std::hypot(targetX - x, targetY - y) <= reach &&
               YoggSaronFacingClearOfSkulls(skulls, x, y, targetX, targetY);
    };

    return true;
}

bool YoggSaronBodyDetourAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    Position waypoint;
    if (!YoggSaronBodyDetour(bot, target->GetPosition(), waypoint))
        return false;

    bool const rayHeld = YoggSaronWalkMeetsDeathRay(bot, waypoint.GetPositionX(), waypoint.GetPositionY());

    if (rayHeld)
        return YoggSaronHoldWalkForDeathRay(botAI);

    if (!YoggSaronWalkMakingProgress(botAI, "detour", waypoint))
        return false;

    return MoveNear(bot->GetMapId(), waypoint.GetPositionX(), waypoint.GetPositionY(), waypoint.GetPositionZ(),
                    sPlayerbotAIConfig.ContactDistance, MovementPriority::MOVEMENT_FORCED);
}

bool YoggSaronPetGuardAction::Execute(Event /*event*/)
{
    std::vector<Creature*> owned;
    for (Unit* controlled : bot->m_Controlled)
        if (Creature* creature = controlled->ToCreature())
            owned.push_back(creature);

    if (owned.empty())
        return false;

    auto const swinging = [this](Unit* unit)
    {
        return unit && unit->IsAlive() && unit->GetEntry() == NPC_CRUSHER_TENTACLE &&
               !YoggSaronCrusherStunHolds(botAI, unit);
    };

    Unit* target = AI_VALUE(Unit*, "current target");
    bool const ownerOnCrusher = swinging(target);
    if (target && (!target->IsAlive() || target->GetEntry() == NPC_CRUSHER_TENTACLE))
        target = nullptr;

    Unit* const leftover = bot->GetPet() ? YoggSaronPhase3PetLeftover(botAI) : nullptr;

    for (Creature* pet : owned)
    {
        Unit* const petLeftover = pet->IsPet() ? leftover : nullptr;
        Unit* const petYogg = pet->IsPet() && !leftover ? YoggSaronPhase3PetYogg(botAI, pet) : nullptr;

        std::list<Creature*> crushers;
        pet->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_CRUSH_RANGE);

        bool touching = false;
        for (Creature* crusher : crushers)
        {
            if (swinging(crusher) && (crusher->GetVictim() == pet || crusher->IsWithinMeleeRange(pet)))
            {
                touching = true;
                break;
            }
        }

        Unit* const victim = pet->GetVictim();
        bool const onCrusher = swinging(victim);

        if (!touching && !onCrusher && !ownerOnCrusher)
        {
            Unhush(pet);

            if (petLeftover && victim != petLeftover)
                CommandPetAttack(pet, petLeftover);
            else if (petYogg && victim != petYogg)
                CommandPetAttack(pet, petYogg);
            else if (!petLeftover && pet->IsPet() && pet->AI() && YoggSaronPetLeftoverSpent(botAI, victim))
            {
                Unit* const next = target && !YoggSaronPetLeftoverSpent(botAI, target) ? target : nullptr;
                if (CharmInfo* charm = pet->GetCharmInfo())
                    charm->SetIsCommandAttack(next != nullptr);

                if (next)
                    pet->AI()->AttackStart(next);
                else
                {
                    pet->AttackStop();
                    pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
                }
            }

            continue;
        }

        Hush(pet);

        bool const victimSpent = pet->IsPet() && YoggSaronPetLeftoverSpent(botAI, victim);
        Unit* elsewhere = nullptr;
        if (petLeftover)
            elsewhere = petLeftover;
        else if (petYogg)
            elsewhere = petYogg;
        else if (!touching && victim && victim->IsAlive() && victim->GetEntry() != NPC_CRUSHER_TENTACLE &&
                 !victimSpent)
            elsewhere = victim;
        else
            elsewhere = target ? target : YoggSaronPetFallbackTarget(botAI, pet);

        if (CharmInfo* charm = pet->GetCharmInfo())
            charm->SetIsCommandAttack(elsewhere != nullptr);

        bool const drop = touching || onCrusher || (victimSpent && !elsewhere);
        if (drop)
            pet->AttackStop();

        if (elsewhere && elsewhere != pet->GetVictim() && pet->AI())
            pet->AI()->AttackStart(elsewhere);
        else if (!elsewhere && drop)
            pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
    }

    return false;
}

void YoggSaronPetGuardAction::Hush(Creature* pet)
{
    // emplace on purpose: a second hush must not save passive as the stance to give back.
    hushed.emplace(pet->GetGUID(), pet->GetReactState());
    pet->SetReactState(REACT_PASSIVE);
}

void YoggSaronPetGuardAction::Unhush(Creature* pet)
{
    auto const it = hushed.find(pet->GetGUID());
    if (it == hushed.end())
        return;

    pet->SetReactState(it->second);
    hushed.erase(it);
}

void YoggSaronSetDpsPriorityAction::DropTarget(Unit* target, bool interruptCasts)
{
    bot->AttackStop();
    if (interruptCasts)
        bot->InterruptNonMeleeSpells(true);
    bot->SetTarget(ObjectGuid::Empty);
    bot->SetSelection(ObjectGuid());
    context->GetValue<Unit*>("current target")->Set(nullptr);

    for (Unit* minion : bot->m_Controlled)
        if (minion && minion->GetVictim() == target)
            minion->AttackStop();
}

bool YoggSaronSetDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* currentTarget = AI_VALUE(Unit*, "current target");

    bool const phaseOne = !YoggSaronOnBrainLevel(bot) && YoggSaronInPhase1(botAI);

    if (phaseOne && currentTarget && currentTarget->GetEntry() == NPC_GUARDIAN_OF_YS &&
        !YoggSaronPhase1GuardianKillable(botAI, currentTarget))
    {
        DropTarget(currentTarget);
        currentTarget = nullptr;
    }

    bool const leftovers = !phaseOne && !YoggSaronOnBrainLevel(bot);
    if (leftovers && currentTarget && currentTarget->GetEntry() == NPC_GUARDIAN_OF_YS && currentTarget->IsAlive() &&
        !YoggSaronLeftoverGuardianKillable(botAI, currentTarget))
    {
        DropTarget(currentTarget);
        currentTarget = nullptr;
    }

    if (phaseOne || leftovers)
    {
        Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (channel && channel->GetSpellInfo()->IsAffectingArea() &&
            (phaseOne ? YoggSaronPhase1AoeHold(botAI) : YoggSaronLeftoverAoeHold(botAI)))
            bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    }

    if (YoggSaronReprisalHold(botAI))
    {
        if (currentTarget)
            DropTarget(currentTarget, YoggSaronCastingAt(bot, currentTarget));

        return false;
    }

    if (currentTarget && currentTarget->IsAlive() && YoggSaronOnBrainLevel(bot) && TierOf(currentTarget, true) <= 1 &&
        !YoggSaronIllusionTentacleAllowed(botAI, currentTarget))
    {
        DropTarget(currentTarget, YoggSaronCastingAt(bot, currentTarget));
        currentTarget = nullptr;
    }

    Position roomMiddle;
    if (PlayerbotAI::IsHeal(bot) && (YoggSaronRoomMiddle(bot, roomMiddle) ||
                                     (!YoggSaronOnBrainLevel(bot) && YoggSaronInPhase3(botAI))))
    {
        if (currentTarget)
            DropTarget(currentTarget, false);

        return false;
    }

    if (currentTarget && currentTarget->GetEntry() == NPC_BRAIN && YoggSaronBrainHeld(botAI))
    {
        DropTarget(currentTarget, true);
        currentTarget = nullptr;
    }

    Unit* target = phaseOne ? YoggSaronPhase1Focus(botAI) : ResolveTarget(botAI, bot, currentTarget);

    if (target && currentTarget && target != currentTarget && currentTarget->GetEntry() == NPC_IMMORTAL_GUARDIAN)
        for (Unit* minion : bot->m_Controlled)
            if (minion && minion->GetVictim() == currentTarget)
                minion->AttackStop();

    if (!target)
    {
        if (currentTarget && currentTarget->GetEntry() == NPC_CRUSHER_TENTACLE && PlayerbotAI::IsMelee(bot) &&
            !YoggSaronCrusherStunHolds(botAI, currentTarget))
            DropTarget(currentTarget, false);

        return false;
    }

    bool needsAttack = currentTarget != target;
    if (PlayerbotAI::IsMelee(bot))
        needsAttack = needsAttack || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);

    return needsAttack ? Attack(target) : false;
}

int32 YoggSaronDarkVolleyInterruptAction::GetInterrupterIndex()
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    int32 index = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !YoggSaronCanInterrupt(member))
            continue;

        if (member == bot)
            return index;

        ++index;
    }

    return 0;
}

bool YoggSaronDarkVolleyInterruptAction::CastClassInterrupt(Unit* target)
{
    if (YoggSaronInterruptClaimedByOther(bot, target))
        return false;

    for (char const* spell : YoggSaronInterruptSpellsFor(bot, target))
    {
        if (YoggSaronInterruptReady(botAI, spell, target) && botAI->CastSpell(spell, target))
        {
            ClaimYoggSaronInterrupt(bot, target);
            return true;
        }
    }

    return false;
}

bool YoggSaronDarkVolleyInterruptAction::Execute(Event /*event*/)
{
    std::vector<Unit*> casters = GetYoggSaronInterruptCasters(botAI);
    if (casters.empty())
        return false;

    size_t const marks = static_cast<size_t>(
        std::find_if_not(casters.begin(), casters.end(), YoggSaronMarkCaster) - casters.begin());
    for (size_t i = 0; i < marks; ++i)
    {
        if (!CastClassInterrupt(casters[i]))
            continue;

        return true;
    }

    size_t const rest = casters.size() - marks;
    if (!rest)
        return false;

    size_t const start = YoggSaronInPhase3(botAI) ? 0 : static_cast<size_t>(GetInterrupterIndex()) % rest;
    for (size_t i = 0; i < rest; ++i)
        if (CastClassInterrupt(casters[marks + (start + i) % rest]))
            return true;

    return false;
}

bool YoggSaronDiminishPowerJudgementAction::Execute(Event /*event*/)
{
    std::vector<char const*> const spells = YoggSaronJudgementSpells(bot);

    for (Unit* crusher : GetYoggSaronChannellingCrushers(botAI))
    {
        for (char const* spell : spells)
        {
            if (!botAI->CanCastSpell(spell, crusher) || !botAI->CastSpell(spell, crusher))
                continue;

            return true;
        }
    }

    return false;
}

bool YoggSaronDiminishPowerBreakAction::Execute(Event /*event*/)
{
    Unit* crusher = nullptr;
    Position spot;
    YoggSaronPowerBreakStep const step = YoggSaronPowerBreakPlan(botAI, crusher, spot);
    if (step == YOGG_SARON_POWER_BREAK_NONE || !crusher)
        return false;

    if (step == YOGG_SARON_POWER_BREAK_OUT)
    {
        if (bot->GetVictim() == crusher)
            bot->AttackStop();

        if (AI_VALUE(Unit*, "current target") == crusher)
        {
            bot->SetTarget(ObjectGuid::Empty);
            bot->SetSelection(ObjectGuid());
            context->GetValue<Unit*>("current target")->Set(nullptr);
        }

        MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
               true, MovementPriority::MOVEMENT_FORCED, true, false);
        return true;
    }

    bool walking = false;
    if (step == YOGG_SARON_POWER_BREAK_WALK && YoggSaronWalkMakingProgress(botAI, "powerbreak", spot))
    {
        Position const destination = YoggSaronBodyRoute(bot, spot);
        MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ(),
               false, false, false, true, MovementPriority::MOVEMENT_FORCED, true, false);
        walking = true;
    }

    if (!bot->IsWithinMeleeRange(crusher))
        return walking;

    if (AI_VALUE(Unit*, "current target") != crusher || bot->GetVictim() != crusher)
        Attack(crusher);

    for (char const* strike : YoggSaronPowerBreakStrikes(bot))
        if (botAI->CanCastSpell(strike, crusher) && botAI->CastSpell(strike, crusher))
            break;

    return true;
}

bool YoggSaronMortalStrikeAction::Execute(Event /*event*/)
{
    char const* reason = nullptr;
    Unit* guardian = YoggSaronMortalStrikeTarget(botAI, reason);
    if (!guardian || !botAI->CanCastSpell("mortal strike", guardian) || !botAI->CastSpell("mortal strike", guardian))
        return false;

    return true;
}

bool YoggSaronWarlockPetAction::Execute(Event /*event*/)
{
    char const* summon = YoggSaronWarlockSummon(botAI);
    if (!summon)
        return false;

    char const* spell = botAI->CanCastSpell("fel domination", bot) ? "fel domination" : summon;
    if (!botAI->CastSpell(spell, bot))
        return false;

    return true;
}

bool YoggSaronRebirthFormAction::Execute(Event /*event*/)
{
    Unit* corpse = YoggSaronFormBlockedRebirth(botAI);
    if (!corpse)
        return false;

    botAI->RemoveShapeshift();
    return botAI->CastSpell("rebirth", corpse);
}

bool YoggSaronTankRebirthAction::Execute(Event /*event*/)
{
    Player* corpse = YoggSaronTankRebirthCorpse(botAI);
    if (!corpse)
        return false;

    NoteYoggSaronTankRebirth(bot);
    botAI->RemoveShapeshift();
    bool const cast = botAI->CastSpell("rebirth", corpse);

    return cast;
}

bool YoggSaronPhase3ControlAction::Execute(Event /*event*/)
{
    bool acted = false;

    TankFaceStrategy tankFaceStrategy(botAI);
    if (botAI->HasStrategy(tankFaceStrategy.getName(), BotState::BOT_STATE_COMBAT))
    {
        botAI->ChangeStrategy(REMOVE_STRATEGY_CHAR + tankFaceStrategy.getName(), BotState::BOT_STATE_COMBAT);
        acted = true;
    }

    TankAssistStrategy tankAssistStrategy(botAI);
    if (!botAI->HasStrategy(tankAssistStrategy.getName(), BotState::BOT_STATE_COMBAT))
    {
        botAI->ChangeStrategy(ADD_STRATEGY_CHAR + tankAssistStrategy.getName(), BotState::BOT_STATE_COMBAT);
        acted = true;
    }

    return acted;
}

bool YoggSaronBrainLinkAction::Execute(Event /*event*/)
{
    Player* partner = YoggSaronBrainLinkTarget(botAI);
    if (!partner)
        return false;

    float x = (bot->GetPositionX() + partner->GetPositionX()) / 2.0f;
    float y = (bot->GetPositionY() + partner->GetPositionY()) / 2.0f;

    float const middleX = ULDUAR_YOGG_SARON_MIDDLE.GetPositionX();
    float const middleY = ULDUAR_YOGG_SARON_MIDDLE.GetPositionY();
    float const fromMiddle = std::hypot(x - middleX, y - middleY);
    if (fromMiddle < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS)
    {
        float const heading = fromMiddle > 0.1f ? std::atan2(y - middleY, x - middleX) : bot->GetOrientation();
        x = middleX + std::cos(heading) * ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS;
        y = middleY + std::sin(heading) * ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS;
    }

    constexpr float crusherSearchRadius = 80.0f;
    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, crusherSearchRadius);
    for (Creature* crusher : crushers)
    {
        if (!crusher->IsAlive() || YoggSaronCrusherStunHolds(botAI, crusher))
            continue;

        float const gap = std::hypot(x - crusher->GetPositionX(), y - crusher->GetPositionY());
        if (gap >= ULDUAR_YOGG_SARON_CRUSH_RANGE)
            continue;

        float const heading = gap > 0.1f ? std::atan2(y - crusher->GetPositionY(), x - crusher->GetPositionX())
                                         : crusher->GetAngle(bot);
        x = crusher->GetPositionX() + std::cos(heading) * ULDUAR_YOGG_SARON_CRUSH_RANGE;
        y = crusher->GetPositionY() + std::sin(heading) * ULDUAR_YOGG_SARON_CRUSH_RANGE;
    }

    return MoveNear(bot->GetMapId(), x, y, bot->GetPositionZ(), sPlayerbotAIConfig.ContactDistance,
                    MovementPriority::MOVEMENT_FORCED);
}

bool YoggSaronMoveToEnterPortalAction::Execute(Event /*event*/)
{
    Position spot;
    YoggSaronPortalIntent const intent = YoggSaronPortalPlan(botAI, spot);
    if (intent != YOGG_SARON_PORTAL_SPREADING && intent != YOGG_SARON_PORTAL_LATE)
        return false;

    botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("diamond");

    Position destination = YoggSaronBodyRoute(bot, spot);
    bool const blocked = YoggSaronWalkMeetsDeathRay(bot, destination.GetPositionX(), destination.GetPositionY());
    bool const dash = blocked && YoggSaronPortalDash(botAI);
    Position leg;
    bool const side = blocked && !dash && YoggSaronPortalSideLeg(botAI, destination, leg);

    if (blocked && !dash && !side)
        return YoggSaronHoldWalkForDeathRay(botAI);

    if (side)
        destination = leg;
    else if (!YoggSaronWalkMakingProgress(botAI, "enter", spot))
        return false;

    YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), destination);
    YoggSaronReleaseStalledWalk(botAI);

    return MoveNear(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                    destination.GetPositionZ(), sPlayerbotAIConfig.ContactDistance,
                    MovementPriority::MOVEMENT_FORCED);
}

bool YoggSaronFallFromFloorAction::Execute(Event /*event*/)
{
    std::string rtiMark = AI_VALUE(std::string, "rti");
    if (rtiMark == "skull")
    {
        bot->NearTeleportTo(ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT.GetPositionX(),
                            ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT.GetPositionY(),
                            ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT.GetPositionZ(),
                            ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT.GetOrientation());
        return true;
    }

    if (rtiMark == "cross")
    {
        bot->NearTeleportTo(ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE.GetPositionX(),
                            ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE.GetPositionY(),
                            ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE.GetPositionZ(), bot->GetOrientation());
        return true;
    }

    if (rtiMark == "circle")
    {
        bot->NearTeleportTo(ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE.GetPositionX(),
                            ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE.GetPositionY(),
                            ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE.GetPositionZ(), bot->GetOrientation());
        return true;
    }

    if (rtiMark == "star")
    {
        bot->NearTeleportTo(ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE.GetPositionX(),
                            ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE.GetPositionY(),
                            ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE.GetPositionZ(), bot->GetOrientation());
        return true;
    }

    return false;
}

bool YoggSaronStopFollowingAction::Execute(Event /*event*/)
{
    FollowMasterStrategy followMasterStrategy(botAI);
    if (!botAI->HasStrategy(followMasterStrategy.getName(), BotState::BOT_STATE_NON_COMBAT))
        return false;

    botAI->ChangeStrategy(REMOVE_STRATEGY_CHAR + followMasterStrategy.getName(), BotState::BOT_STATE_NON_COMBAT);
    return true;
}

bool YoggSaronUsePortalAction::Execute(Event /*event*/)
{
    Creature* assignedPortal = YoggSaronPlannedPortal(botAI);
    if (!assignedPortal)
        return false;

    botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("diamond");

    YoggSaronCancelAbilityLock(bot);

    return assignedPortal->HandleSpellClick(bot);
}

bool YoggSaronIllusionRoomAction::Execute(Event /*event*/)
{
    YoggSaronTrigger yoggSaronTrigger(botAI);

    bool resultSetRtiMark = SetRtiMark(yoggSaronTrigger);
    bool resultGoToBrainRoom = GoToBrainRoom(yoggSaronTrigger);

    return resultSetRtiMark || resultGoToBrainRoom || WalkIntoRoom() || WalkToStage();
}

bool YoggSaronIllusionRoomAction::WalkIntoRoom()
{
    if (YoggSaronRoomStateOf(botAI) != YOGG_SARON_ROOM_STATE_WALKING_IN || PlayerbotAI::IsHeal(bot))
        return false;

    Position middle;
    if (!YoggSaronRoomMiddle(bot, middle))
        return false;

    std::vector<Unit*> const mobs = GetYoggSaronRoomIllusionMobs(botAI);
    auto const share = std::find_if(mobs.begin(), mobs.end(),
                                    [this](Unit* mob) { return YoggSaronIllusionTentacleAllowed(botAI, mob); });
    Position const destination = share == mobs.end() ? middle : (*share)->GetPosition();

    if (!YoggSaronWalkMakingProgress(botAI, "illusion", destination))
        return false;

    YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), destination);
    YoggSaronReleaseStalledWalk(botAI);

    return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ(),
                  false, false, false, true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronIllusionRoomAction::WalkToStage()
{
    Position spot;
    if (YoggSaronRoomStateOf(botAI) != YOGG_SARON_ROOM_STATE_STAGED || !YoggSaronIllusionStageSpot(bot, spot) ||
        bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) <= ULDUAR_YOGG_SARON_STAGE_ARRIVED_RADIUS)
        return false;

    YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), spot);
    YoggSaronReleaseStalledWalk(botAI);

    return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronIllusionRoomAction::SetRtiMark(YoggSaronTrigger yoggSaronTrigger)
{
    if (AI_VALUE(std::string, "rti") == "diamond")
    {
        if (yoggSaronTrigger.IsInStormwindKeeperIllusion())
        {
            botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("cross");
            return true;
        }
        else if (yoggSaronTrigger.IsInIcecrownKeeperIllusion())
        {
            botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("circle");
            return true;
        }
        else if (yoggSaronTrigger.IsInChamberOfTheAspectsIllusion())
        {
            botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("star");
            return true;
        }
    }
    return false;
}

bool YoggSaronIllusionRoomAction::GoToBrainRoom(YoggSaronTrigger yoggSaronTrigger)
{
    if (AI_VALUE(std::string, "rti") == "square" || !yoggSaronTrigger.IsBrainRoomApproachable())
        return false;

    botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("square");

    return true;
}

bool YoggSaronIllusionHealerStationAction::Execute(Event /*event*/)
{
    Position station;
    if (!YoggSaronIllusionHealerStation(botAI, station))
        return false;

    YoggSaronReleaseStalledWalk(botAI);

    return MoveTo(bot->GetMapId(), station.GetPositionX(), station.GetPositionY(), station.GetPositionZ(), false, false,
                  false, true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronReprisalRegroupAction::Execute(Event /*event*/)
{
    Player* healer = YoggSaronRoomHealer(botAI);
    if (!healer)
        return false;

    bool const seen = healer->IsWithinLOSInMap(bot);
    float const stop = seen ? ULDUAR_YOGG_SARON_REPRISAL_REGROUP_STOP : ULDUAR_YOGG_SARON_REPRISAL_REGROUP_SIGHT_STOP;

    float const angle = healer->GetAngle(bot);
    Position const spot(healer->GetPositionX() + std::cos(angle) * stop, healer->GetPositionY() + std::sin(angle) * stop,
                        healer->GetPositionZ());

    YoggSaronReleaseStalledWalk(botAI);

    return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronReprisalHealAction::Execute(Event /*event*/)
{
    Player* held = YoggSaronReprisalHealTarget(botAI);
    if (held && bot->isMoving())
    {
        bot->StopMoving();
        AI_VALUE(LastMovement&, "last movement").clear();
    }

    char const* spell = held ? YoggSaronReprisalHealSpell(botAI, held) : nullptr;
    if (!spell || !botAI->CastSpell(spell, held))
        return false;

    return true;
}

bool YoggSaronBrainSpotAction::Execute(Event /*event*/)
{
    Position const spot = YoggSaronBrainSpot(bot);

    YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), spot);
    YoggSaronReleaseStalledWalk(botAI);

    return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronNitroBoostsAction::Execute(Event /*event*/)
{
    if (!UseNitroBoosts(bot))
        return false;

    return false;
}

bool YoggSaronBrainDashAction::Execute(Event /*event*/)
{
    if (!botAI->CastSpell("dash", bot))
        return false;

    return false;
}

bool YoggSaronBrainChargeAction::Execute(Event /*event*/)
{
    Unit* brain = AI_VALUE(Unit*, "current target");
    if (!brain || brain->GetEntry() != NPC_BRAIN)
        return false;

    for (char const* spell : {"charge", "intercept"})
    {
        if (!botAI->CanCastSpell(spell, brain) || !botAI->CastSpell(spell, brain))
            continue;

        AI_VALUE(LastMovement&, "last movement").clear();

        return true;
    }

    return false;
}

bool YoggSaronMoveToExitPortalAction::Execute(Event /*event*/)
{
    std::list<GameObject*> found;
    bot->GetGameObjectListWithEntryInGrid(found, GO_FLEE_TO_THE_SURFACE_PORTAL, ULDUAR_YOGG_SARON_SEARCH_RANGE);

    std::vector<GameObject*> portals(found.begin(), found.end());
    std::sort(portals.begin(), portals.end(), [this](GameObject* left, GameObject* right)
              { return bot->GetDistance2d(left) < bot->GetDistance2d(right); });

    for (GameObject* portal : portals)
    {
        if (!YoggSaronWalkMakingProgress(botAI, "exit", portal->GetPosition()))
            continue;

        YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), portal->GetPosition());

        YoggSaronReleaseStalledWalk(botAI);

        MoveTo(bot->GetMapId(), portal->GetPositionX(), portal->GetPositionY(), portal->GetPositionZ(), false, false,
               false, true, MovementPriority::MOVEMENT_FORCED, true, false);

        if (bot->GetDistance2d(portal) > INTERACTION_DISTANCE)
            return true;

        YoggSaronCancelAbilityLock(bot);

        portal->Use(bot);

        botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("skull");
        return true;
    }

    return false;
}

bool YoggSaronLaughingSkullAction::Execute(Event /*event*/)
{
    if (bot->isMoving())
        return false;

    std::vector<Position> const skulls = GetYoggSaronSkullsInRange(botAI);
    if (skulls.empty())
        return false;

    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    float const current = bot->GetOrientation();

    uint32 const now = YoggSaronSkullsAhead(skulls, x, y, current);

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive())
    {
        float heading = current;
        uint32 const fewest = YoggSaronAngledSkullHeading(skulls, x, y, bot->GetAngle(target), heading);
        if (fewest < now && YoggSaronHeadingGap(current, heading) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
            bot->SetFacingTo(heading);

        return false;
    }

    uint32 fewest = now;
    float heading = current;
    for (uint32 i = 0; i < ULDUAR_YOGG_SARON_SKULL_HEADINGS; ++i)
    {
        float const candidate = 2.0f * static_cast<float>(M_PI) * i / ULDUAR_YOGG_SARON_SKULL_HEADINGS;
        uint32 const ahead = YoggSaronSkullsAhead(skulls, x, y, candidate);
        if (ahead < fewest || (ahead == fewest && ahead < now &&
                               YoggSaronHeadingGap(current, candidate) < YoggSaronHeadingGap(current, heading)))
        {
            fewest = ahead;
            heading = candidate;
        }
    }

    if (fewest >= now || YoggSaronHeadingGap(current, heading) <= ULDUAR_YOGG_SARON_FACING_TOLERANCE)
        return false;

    bot->SetFacingTo(heading);

    return false;
}

bool YoggSaronLunaticGazeAction::Execute(Event /*event*/)
{
    Creature* boss = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!boss || !boss->IsAlive())
        return false;

    float const pi = static_cast<float>(M_PI);
    float const towardYogg = bot->GetAngle(boss);
    float const away = Position::NormalizeOrientation(towardYogg + pi);

    if (PlayerbotAI::IsHeal(bot))
    {
        if (!bot->isMoving() && YoggSaronHeadingGap(bot->GetOrientation(), away) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
            bot->SetFacingTo(away);

        return false;
    }

    Unit* target = AI_VALUE(Unit*, "current target");
    float facePile = away;
    if (PlayerbotAI::IsTank(bot) && !bot->isMoving() && !YoggSaronBeaconDragging(bot))
    {
        std::vector<float> const pile = YoggSaronPileBearings(bot);
        std::optional<YoggSaronPile::Facing> const keep =
            target && target != bot && target->IsAlive()
                ? YoggSaronPile::Best(pile, bot->GetAngle(target), towardYogg, away)
                : std::nullopt;
        if (keep)
        {
            float const heading = Position::NormalizeOrientation(keep->heading);

            if (YoggSaronHeadingGap(bot->GetOrientation(), heading) > ULDUAR_YOGG_SARON_FACING_TOLERANCE ||
                YoggSaronHeadingGap(bot->GetOrientation(), bot->GetAngle(target)) > YoggSaronPile::TARGET_ARC)
                bot->SetFacingTo(heading);

            return false;
        }

        if (std::optional<YoggSaronPile::Facing> const turn = YoggSaronPile::Best(pile, std::nullopt, towardYogg, away))
            facePile = Position::NormalizeOrientation(turn->heading);
    }

    if (target && target->IsAlive() && !bot->isMoving())
    {
        float const towardTarget = bot->GetAngle(target);
        float const offset = Position::NormalizeOrientation(towardTarget - towardYogg);
        float const separation = offset > pi ? 2.0f * pi - offset : offset;

        if (separation >= ULDUAR_YOGG_SARON_GAZE_SAFE_SEPARATION)
        {
            float const turn = std::max(0.0f, (0.75f * pi - separation) / 2.0f);
            float const heading = Position::NormalizeOrientation(towardTarget + (offset > pi ? -turn : turn));

            if (YoggSaronHeadingGap(bot->GetOrientation(), heading) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
                bot->SetFacingTo(heading);

            return false;
        }
    }

    bool const dragging = YoggSaronBeaconDragging(bot);
    if (dragging || YoggSaronBeaconStageWalking(bot))
    {
        if (!bot->isMoving() && YoggSaronHeadingGap(bot->GetOrientation(), away) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
            bot->SetFacingTo(away);

        return false;
    }

    if (PlayerbotAI::IsTank(bot) && YoggSaronGuardianLoose(botAI))
    {
        if (!bot->isMoving() &&
            YoggSaronHeadingGap(bot->GetOrientation(), facePile) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
            bot->SetFacingTo(facePile);

        return false;
    }

    bot->SetFacingTo(facePile);

    return true;
}

bool YoggSaronBeaconDragAction::Execute(Event /*event*/)
{
    Unit* guardian = YoggSaronBeaconDragGuardian(botAI, true);
    if (!guardian)
        return ReturnHealed();

    if (bot->getClass() == CLASS_HUNTER)
        return HunterDrag(guardian);

    if (guardian->GetVictim() != bot)
    {
        if (CastYoggSaronTaunt(botAI, guardian))
        {
            NoteYoggSaronBeaconTaunt(bot);

            return true;
        }

        if (!YoggSaronBeaconTauntSent(bot))
        {
            Position const& reach = YoggSaronBeaconReachSpot(bot);
            if (bot->IsWithinCombatRange(guardian, ULDUAR_YOGG_SARON_BEACON_TAUNT_RANGE) ||
                !YoggSaronWalkMakingProgress(botAI, "beaconreach", reach))
                return false;

            return WalkTo(reach);
        }
    }

    Position const& spot = YoggSaronBeaconDragSpot(bot);
    if (bot->GetExactDist2d(spot) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS &&
        YoggSaronWalkMakingProgress(botAI, "beacondrag", spot))
        return WalkTo(spot);

    if (guardian->GetVictim() == bot && AI_VALUE(Unit*, "current target") != guardian)
        Attack(guardian);

    return true;
}

bool YoggSaronBeaconDragAction::WalkTo(Position const& spot)
{
    Position const step = YoggSaronBodyRoute(bot, spot);
    YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), step);
    MoveTo(bot->GetMapId(), step.GetPositionX(), step.GetPositionY(), step.GetPositionZ(), false, false, false, true,
           MovementPriority::MOVEMENT_FORCED, true, false);

    return true;
}

bool YoggSaronBeaconDragAction::HunterDrag(Unit* guardian)
{
    if (bot->GetVictim() == guardian)
    {
        bot->AttackStop();
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
    }

    for (Unit* minion : bot->m_Controlled)
        if (minion && minion->GetVictim() == guardian)
            minion->AttackStop();

    Aura const* mark = guardian->GetAura(SPELL_SHADOW_BEACON);
    uint32 const leftMs = mark && mark->GetDuration() > 0 ? static_cast<uint32>(mark->GetDuration()) : 0;
    YoggSaronHunterStand const stand = YoggSaronBeaconHunterStand(botAI, guardian, leftMs);
    bool const due =
        stand.shot && mark && mark->GetDuration() >= 0 && leftMs <= ULDUAR_YOGG_SARON_BEACON_SHOT_LEFT_MS;
    if (due && guardian->GetVictim() != bot && !guardian->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()) &&
        bot->IsWithinDistInMap(guardian, ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE) &&
        bot->IsWithinLOSInMap(guardian) && botAI->CastSpell("distracting shot", guardian))
    {
        NoteYoggSaronBeaconTaunt(bot);

        return true;
    }

    if (bot->HasAura(SPELL_DETERRENCE) && guardian->GetVictim() == bot)
    {
        float const heading = YoggSaronHunterDeterrenceHeading(botAI, guardian);
        if (YoggSaronHeadingGap(bot->GetOrientation(), heading) > ULDUAR_YOGG_SARON_FACING_TOLERANCE)
            bot->SetFacingTo(heading);

        return true;
    }

    if (stand.walk && (!stand.lane || YoggSaronWalkMakingProgress(botAI, "beacondrag", stand.spot)))
    {
        Position const step = stand.lane ? YoggSaronBodyRoute(bot, stand.spot) : stand.spot;
        YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), step);
        MoveTo(bot->GetMapId(), step.GetPositionX(), step.GetPositionY(), step.GetPositionZ(), false, false, false,
               true, MovementPriority::MOVEMENT_FORCED, true, false);
        return true;
    }

    if (!stand.lane && bot->isMoving())
    {
        bot->StopMoving();
        AI_VALUE(LastMovement&, "last movement").clear();
    }

    return true;
}

bool YoggSaronBeaconDragAction::ReturnHealed()
{
    Unit* guardian = YoggSaronBeaconReturning(bot);
    if (!guardian)
        return false;

    if (bot->getClass() == CLASS_HUNTER)
    {
        if (guardian->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()) || !botAI->CanCastSpell("feign death", bot))
            return false;

        Aura const* heal = guardian->GetAura(SPELL_EMPOWERING_SHADOWS_25);
        if (!heal)
            heal = guardian->GetAura(SPELL_EMPOWERING_SHADOWS_10);
        if (heal &&
            heal->GetMaxDuration() - heal->GetDuration() < static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_FEIGN_DELAY_MS))
            return false;

        if (!botAI->CastSpell("feign death", bot))
            return false;

        return true;
    }

    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    if (bot->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS ||
        !YoggSaronWalkMakingProgress(botAI, "beaconreturn", spot))
        return false;

    Position const step = YoggSaronBodyRoute(bot, spot);

    return MoveTo(bot->GetMapId(), step.GetPositionX(), step.GetPositionY(), step.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool YoggSaronBeaconStageAction::Execute(Event /*event*/)
{
    Position const* spot = YoggSaronBeaconStageSpot(bot);
    if (!spot)
        return false;

    bool const away = bot->GetExactDist2d(*spot) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS;
    if (away && YoggSaronWalkMakingProgress(botAI, "beaconstage", *spot))
    {
        Position const step = YoggSaronBodyRoute(bot, *spot);
        YoggSaronTakeOverForcedWalk(AI_VALUE(LastMovement&, "last movement"), step);
        MoveTo(bot->GetMapId(), step.GetPositionX(), step.GetPositionY(), step.GetPositionZ(), false, false, false,
               true, MovementPriority::MOVEMENT_FORCED, true, false);
        return true;
    }

    return true;
}

bool YoggSaronBeaconBearFormAction::Execute(Event /*event*/)
{
    if (bot->GetShapeshiftForm() != FORM_NONE)
        botAI->RemoveShapeshift();

    for (char const* form : {"dire bear form", "bear form"})
    {
        if (botAI->CanCastSpell(form, bot) && botAI->CastSpell(form, bot))
            return true;
    }

    return false;
}

bool YoggSaronPhase3LustAction::Execute(Event /*event*/)
{
    for (char const* spell : {"heroism", "bloodlust"})
    {
        if (botAI->CanCastSpell(spell, bot) && botAI->CastSpell(spell, bot))
            return true;
    }

    return false;
}

bool YoggSaronPhase3YoggDotAction::Execute(Event /*event*/)
{
    Unit* yogg = nullptr;
    char const* spell = YoggSaronPhase3YoggDot(botAI, yogg);
    if (!spell || !botAI->CastSpell(spell, yogg))
        return false;

    return true;
}

bool YoggSaronPhase3PositioningAction::Execute(Event /*event*/)
{
    if (!PlayerbotAI::IsTank(bot))
    {
        YoggSaronTrigger yoggSaronTrigger(botAI);
        Unit* target = AI_VALUE(Unit*, "current target");
        if (target && target->IsAlive() && !yoggSaronTrigger.PhaseThreeStationReaches(target))
            return false;
    }

    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    if (bot->GetExactDist2d(spot) > ULDUAR_YOGG_SARON_NITRO_MIN_WALK && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL))
        UseNitroBoosts(bot);

    Position const destination = YoggSaronBodyRoute(bot, spot);

    return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                  destination.GetPositionZ(), false, false, false, true, MovementPriority::MOVEMENT_FORCED, true,
                  false);
}

bool YoggSaronGuardianControlAction::Execute(Event /*event*/)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    if (YoggSaronInPhase1(botAI))
        return ControlPhaseOne();

    return ControlPhaseThree();
}

bool YoggSaronGuardianControlAction::ControlPhaseThree()
{
    Unit* const aimed = AI_VALUE(Unit*, "current target");
    if (YoggSaronTankLeavesDraggedMark(bot, aimed))
        return LeaveDraggedMark(aimed);

    Position const& spot = YoggSaronPileSpot(bot);

    GuidVector const targets = GetYoggSaronGuardiansInSight(botAI);
    struct LooseGuardian
    {
        uint8 tier;
        float distance;
        Unit* guardian;
        bool chain;
        bool onRaider;
    };
    std::vector<LooseGuardian> loose;
    std::vector<Unit*> inReach;
    std::vector<Unit*> atSpot;
    for (ObjectGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!IsYoggSaronHoldableGuardian(unit))
            continue;

        Player* victim = unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
        if (!victim || !PlayerbotAI::IsTank(victim))
        {
            uint8 const tier = YoggSaronLooseGuardianTier(bot, unit);
            loose.push_back({tier, bot->GetDistance(unit), unit, false, victim && tier == 1});
        }
        else if (YoggSaronTauntFadesShort(bot, unit))
            loose.push_back({YoggSaronLooseGuardianTier(bot, unit), bot->GetDistance(unit), unit, true, false});

        if (!YoggSaronPileHolds(bot, unit))
            continue;

        if (bot->IsWithinMeleeRange(unit))
            inReach.push_back(unit);
        else if (unit->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE)
            atSpot.push_back(unit);
    }

    std::sort(loose.begin(), loose.end(),
              [](LooseGuardian const& left, LooseGuardian const& right)
              {
                  return std::make_tuple(left.tier, -left.guardian->GetHealthPct(), left.distance) <
                         std::make_tuple(right.tier, -right.guardian->GetHealthPct(), right.distance);
              });

    auto const tauntLoose = [&](bool raidersOnly)
    {
        for (auto const& [tier, distance, guardian, chain, onRaider] : loose)
        {
            if (raidersOnly && !onRaider)
                continue;

            auto const& taunts = guardian->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT);
            if (!chain && std::any_of(taunts.begin(), taunts.end(),
                                      [this](AuraEffect const* taunt)
                                      {
                                          Unit* caster = taunt->GetCaster();
                                          Player* tank = caster ? caster->ToPlayer() : nullptr;
                                          return tank && (tank == bot || PlayerbotAI::IsTank(tank));
                                      }))
                continue;

            if (!chain && !raidersOnly && YoggSaronLighterPile(bot, guardian))
                continue;

            if (Taunt(guardian))
                return true;

            if (chain)
                continue;

            if (Defend(guardian))
                return true;
        }

        return false;
    };

    Player* const holder = YoggSaronTankSwapHolder(botAI);
    if (holder && holder->GetHealthPct() > ULDUAR_YOGG_SARON_TANK_SWAP_DEFER_PCT && tauntLoose(true))
        return true;

    if (holder && TakeFrom(holder))
    {
        ClaimYoggSaronTankSwap(botAI, holder);

        return true;
    }

    bool const shedding = YoggSaronTankShedding(botAI);

    if (shedding && bot->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT && tauntLoose(true))
        return true;

    if (!shedding && !YoggSaronTankLowHold(bot) && tauntLoose(false))
        return true;

    if (bot->GetDistance(spot) > ULDUAR_YOGG_SARON_PHASE_3_STACK_RADIUS)
    {
        Position const destination = YoggSaronBodyRoute(bot, spot);

        return MoveTo(bot->GetMapId(), destination.GetPositionX(), destination.GetPositionY(),
                      destination.GetPositionZ(), false, false, false, true, MovementPriority::MOVEMENT_FORCED,
                      true, false);
    }

    Unit* hold = nullptr;
    float holdLead = 0.0f;
    for (Unit* guardian : inReach.empty() ? atSpot : inReach)
    {
        float const lead = YoggSaronTankThreatLead(bot, guardian);
        if (!hold || lead < holdLead)
        {
            hold = guardian;
            holdLead = lead;
        }
    }

    Unit* current = AI_VALUE(Unit*, "current target");
    bool const currentHeld = IsYoggSaronHoldableGuardian(current) && YoggSaronPileHolds(bot, current) &&
                             current->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE;
    float const currentLead = currentHeld ? YoggSaronTankThreatLead(bot, current) : 0.0f;
    bool const comfortable = hold && !inReach.empty() && holdLead > ULDUAR_YOGG_SARON_TANK_THREAT_SWITCH_LEAD &&
                             (!currentHeld || currentLead > ULDUAR_YOGG_SARON_TANK_THREAT_SWITCH_LEAD);
    if (comfortable)
        hold = YoggSaronPileTarget(bot, inReach, current);

    if (!hold)
    {
        Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
        if (!IsYoggSaronHoldableGuardian(current) || YoggSaronPileHolds(bot, current) || !yogg || !yogg->IsAlive() ||
            !bot->IsWithinMeleeRange(yogg))
            return false;

        return Attack(yogg);
    }

    if (current == hold)
        return false;

    if (currentHeld && !comfortable &&
        (currentLead <= ULDUAR_YOGG_SARON_TANK_THREAT_SWITCH_LEAD || currentLead <= holdLead))
        return false;

    return Attack(hold);
}

bool YoggSaronGuardianControlAction::ControlPhaseOne()
{
    if (!YoggSaronHandoverState(botAI).clearing &&
        bot->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) >
            ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS)
        return MoveTo(bot->GetMapId(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(),
                      ULDUAR_YOGG_SARON_MIDDLE.GetPositionY(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionZ(), false,
                      false, false, true, MovementPriority::MOVEMENT_FORCED, true, false);

    if (Unit* guardian = YoggSaronPhase1TauntTarget(botAI))
    {
        if (Taunt(guardian))
            return true;
    }

    Unit* hold = YoggSaronPhase1StackTarget(botAI);
    Unit* current = AI_VALUE(Unit*, "current target");
    if (!hold || current == hold)
        return false;

    return Attack(hold);
}

bool YoggSaronGuardianControlAction::LeaveDraggedMark(Unit* mark)
{
    Unit* next = nullptr;
    for (Unit* attacker : bot->getAttackers())
        if (attacker != mark && attacker->GetVictim() == bot && IsYoggSaronHoldableGuardian(attacker) &&
            (!next || bot->GetExactDist2d(attacker) < bot->GetExactDist2d(next)))
            next = attacker;

    if (!next)
    {
        Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
        if (yogg && yogg->IsAlive() && bot->IsWithinMeleeRange(yogg))
            next = yogg;
    }

    bool const attacked = next && Attack(next);

    if (attacked)
        return true;

    bot->AttackStop();
    bot->SetTarget(ObjectGuid::Empty);
    bot->SetSelection(ObjectGuid());
    context->GetValue<Unit*>("current target")->Set(nullptr);

    return true;
}

bool YoggSaronGuardianControlAction::Taunt(Unit* guardian) { return CastYoggSaronTaunt(botAI, guardian); }

bool YoggSaronGuardianControlAction::Defend(Unit* guardian)
{
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    Player* victim = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
    if (!victim || victim == bot || !victim->IsAlive())
        return false;

    return botAI->CastSpell("righteous defense", victim);
}

bool YoggSaronGuardianControlAction::TakeFrom(Player* holder)
{
    if (bot->getClass() == CLASS_PALADIN && botAI->CanCastSpell("righteous defense", holder) &&
        botAI->CastSpell("righteous defense", holder))
    {
        return true;
    }

    Unit* highest = nullptr;
    for (Unit* attacker : holder->getAttackers())
        if (attacker->GetVictim() == holder && IsYoggSaronHoldableGuardian(attacker) &&
            (!highest || attacker->GetHealthPct() > highest->GetHealthPct()))
            highest = attacker;

    if (!highest || !Taunt(highest))
        return false;

    return true;
}

bool YoggSaronSanityConservationAction::Execute(Event /*event*/)
{
    Unit* yogg = AI_VALUE2(Unit*, "find target", "yogg-saron");
    if (!yogg || !yogg->IsAlive())
        return false;

    constexpr float behindDistance = 15.0f;
    constexpr float arriveRadius = 5.0f;
    float behindAngle = Position::NormalizeOrientation(yogg->GetOrientation() + M_PI);
    float behindX = yogg->GetPositionX() + behindDistance * cos(behindAngle);
    float behindY = yogg->GetPositionY() + behindDistance * sin(behindAngle);
    float behindZ = yogg->GetPositionZ();

    if (bot->GetDistance2d(behindX, behindY) > arriveRadius)
        return MoveTo(bot->GetMapId(), behindX, behindY, behindZ, false, false, false, true,
                      MovementPriority::MOVEMENT_FORCED, true, false);

    float awayAngle = Position::NormalizeOrientation(bot->GetAngle(yogg) + M_PI);
    bot->SetFacingTo(awayAngle);

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive())
    {
        float diff = Position::NormalizeOrientation(bot->GetAngle(target) - awayAngle);
        if (diff > M_PI)
            diff = 2 * M_PI - diff;
        if (diff <= M_PI / 2)
            return false;
    }

    return true;
}

bool YoggSaronSqueezeRescueAction::Execute(Event /*event*/)
{
    Player* victim = YoggSaronSqueezeVictim(botAI);
    if (!victim)
        return false;

    constexpr uint32 SPELL_FORBEARANCE = 25771;
    if (victim->HasAura(SPELL_FORBEARANCE))
        return false;

    if (!botAI->CanCastSpell("hand of protection", victim))
        return false;

    if (!ClaimYoggSaronSqueezeRescue(botAI, victim))
        return false;

    return botAI->CastSpell("hand of protection", victim);
}

bool YoggSaronSqueezeEscapeAction::Execute(Event /*event*/)
{
    switch (bot->getClass())
    {
        case CLASS_MAGE:
            return botAI->CanCastSpell("ice block", bot) && botAI->CastSpell("ice block", bot);

        case CLASS_PALADIN:
            return botAI->CanCastSpell("divine shield", bot) && botAI->CastSpell("divine shield", bot);

        default:
            return false;
    }
}

bool YoggSaronNovaDefensiveAction::Execute(Event /*event*/)
{
    uint32 const needMs = YoggSaronNovaNeedMs(bot, true);
    if (!needMs)
        return false;

    YoggSaronNovaFeint const feint = YoggSaronNovaFeintFor(botAI, needMs);
    if (feint.running && feint.enough)
        return false;

    uint32 const defensive =
        feint.target && feint.enough ? 0 : NextMagicDefensive(botAI, bot, needMs);
    if (defensive)
        return botAI->CastSpell(defensive, bot);

    if (!feint.target)
        return false;

    return botAI->CastSpell(feint.spellId, feint.target);
}

char const* YoggSaronNovaExternalAction::PickExternal(PlayerbotAI* botAI, Player* victim)
{
    Player* bot = botAI->GetBot();

    for (char const* external : HEALER_EXTERNALS)
    {
        if (!botAI->CanCastSpell(external, victim))
            continue;

        if (!bot->IsWithinDistInMap(victim, sPlayerbotAIConfig.SpellDistance))
            continue;

        if (std::string_view(external) == "hand of sacrifice" && !YoggSaronSacrificeAffordable(bot, victim))
            continue;

        return external;
    }

    return nullptr;
}

bool YoggSaronNovaExternalAction::Execute(Event /*event*/)
{
    Player* victim = YoggSaronNovaVictim(botAI);
    if (!victim)
        return false;

    char const* external = PickExternal(botAI, victim);
    if (!external)
        return false;

    if (!ClaimYoggSaronNovaExternal(botAI))
        return false;

    return botAI->CastSpell(external, victim);
}

bool YoggSaronShadowAuraAction::Execute(Event /*event*/)
{
    return botAI->CastSpell("shadow resistance aura", bot);
}

bool YoggSaronRoarAuraAction::Execute(Event /*event*/)
{
    if (!botAI->CastSpell("concentration aura", bot))
        return false;

    return true;
}

bool YoggSaronRoarAuraMasteryAction::Execute(Event /*event*/)
{
    if (!bot->HasAura(SPELL_CONCENTRATION_AURA, bot->GetGUID()))
        return false;

    if (!ClaimYoggSaronRoar(botAI))
        return false;

    if (!botAI->CastSpell("aura mastery", bot))
        return false;

    return true;
}

bool YoggSaronBeaconDefensiveAction::Execute(Event /*event*/)
{
    if (Unit* mark = YoggSaronHunterDeterrenceMark(botAI))
    {
        bot->SetFacingTo(YoggSaronHunterDeterrenceHeading(botAI, mark));
        if (!botAI->CastSpell(SPELL_DETERRENCE, bot))
            return false;

        return true;
    }

    uint32 const defensive = NextPhysicalDefensive(botAI, bot, 0);

    return defensive && !YoggSaronHoldsTankButton(botAI, bot, defensive) && botAI->CastSpell(defensive, bot);
}

bool YoggSaronBeaconExternalAction::Execute(Event /*event*/)
{
    Player* victim = YoggSaronBeaconExternalVictim(botAI);
    if (!victim)
        return false;

    char const* external = YoggSaronNovaExternalAction::PickExternal(botAI, victim);
    if (!external || !ClaimYoggSaronBeaconExternal(botAI, victim) || !botAI->CastSpell(external, victim))
        return false;

    return true;
}

bool YoggSaronTankSaveAction::Execute(Event /*event*/)
{
    return CastYoggSaronTankSave(botAI, YoggSaronTankSaveButtons(botAI));
}

bool YoggSaronRaidSaveAction::Execute(Event /*event*/)
{
    char const* spell = nullptr;
    Player* tank = YoggSaronRaidSaveTarget(botAI, spell);
    return tank && CastYoggSaronRaidSave(botAI, tank, spell);
}

bool YoggSaronTankLayOnHandsAction::Execute(Event /*event*/)
{
    Player* tank = YoggSaronTankLayOnHandsTarget(botAI);
    if (!tank || !ClaimYoggSaronTankLayOnHands(botAI, tank) || !botAI->CastSpell("lay on hands", tank))
        return false;

    return true;
}

bool YoggSaronVigilanceAction::Execute(Event /*event*/)
{
    Player* tank = YoggSaronVigilanceTarget(botAI);
    if (!tank || !botAI->CastSpell("vigilance", tank))
        return false;

    return true;
}

bool YoggSaronTankPileFacingAction::Execute(Event /*event*/)
{
    std::optional<YoggSaronPileTurnPlan> const turn = YoggSaronPileTurn(botAI);
    if (!turn)
        return false;

    bot->SetFacingTo(turn->heading);

    return false;
}

bool YoggSaronHealerCombatEngineAction::Execute(Event /*event*/)
{
    botAI->ChangeEngine(BOT_STATE_COMBAT);

    return true;
}

bool YoggSaronNovaRaidCooldownAction::Execute(Event /*event*/)
{
    char const* cover = YoggSaronNovaRaidCover(botAI);
    if (!cover)
        return false;

    if (!ClaimYoggSaronNovaWindow(bot))
        return false;

    if (std::string(cover) == "aura mastery")
        return botAI->CastSpell(cover, bot);

    return botAI->DoSpecificAction(cover);
}
