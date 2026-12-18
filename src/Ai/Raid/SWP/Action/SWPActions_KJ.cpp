/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "MoveSpline.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SWPEncounter_KJ.h"
#include "SWPShared.h"
#include <cmath>
#include <limits>

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool KiljaedenAnnounceDragonOrbUserAction::Execute(Event /*event*/)
{
    return UpdateKiljaedenDragonOrbUserAnnouncement(botAI);
}

bool KiljaedenAnnounceDragonOrbUserAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

bool KiljaedenControlHandsOfTheDeceiverAction::Execute(Event /*event*/)
{
    std::vector<Unit*> hands;
    Unit* controlledHand = nullptr;
    if (!TryGetKiljaedenControlledHand(botAI, controlledHand))
        hands = GetKiljaedenHands(botAI);
    else if (controlledHand)
        hands.push_back(controlledHand);

    for (Unit* target : hands)
    {
        if (target->GetHealthPct() <= HAND_CC_IMMUNE_HEALTH_PCT)
            continue;

        if (target->HasUnitState(UNIT_STATE_STUNNED) || target->HasSilenceAura() ||
            IsKiljaedenHandControlClaimed(target))
        {
            continue;
        }

        if ((!IsStunDiminished(target) && CastStunOnHand(target)) || CastSilenceOnHand(target))
        {
            ClaimKiljaedenHandControl(target);
            return true;
        }
    }

    return false;
}

// Stuns share one diminishing returns group on a creature target. The 2nd stun lasts half as long,
// the 3rd lasts a quarter as long, and the 4th has no effect, until 15s pass without a stun.
// Silences are not subject to diminishing returns on creatures.
bool KiljaedenControlHandsOfTheDeceiverAction::IsStunDiminished(Unit* hand)
{
    return hand->GetDiminishing(DIMINISHING_CONTROLLED_STUN) >= DIMINISHING_LEVEL_3;
}

bool KiljaedenControlHandsOfTheDeceiverAction::CastStunOnHand(Unit* hand)
{
    auto const getSpellId = [&](char const* name)
    {
        return AI_VALUE2(uint32, "spell id", name);
    };

    auto const castClassStun = [&]()
    {
        switch (bot->getClass())
        {
            case CLASS_DRUID:
            {
                return (botAI->HasStrategy("bear", BOT_STATE_COMBAT) &&
                        CastOnHand(hand, getSpellId("bash"))) ||
                    (botAI->HasStrategy("cat", BOT_STATE_COMBAT) &&
                     bot->GetComboPoints() >= HAND_STUN_MIN_COMBO_POINTS &&
                     CastOnHand(hand, getSpellId("maim")));
            }
            case CLASS_PALADIN:
                return CastOnHand(hand, getSpellId("hammer of justice"));
            case CLASS_ROGUE:
            {
                return bot->GetComboPoints() >= HAND_STUN_MIN_COMBO_POINTS &&
                    CastOnHand(hand, getSpellId("kidney shot"));
            }
            case CLASS_WARLOCK:
                return CastOnHand(hand, getSpellId("shadowfury"));
            case CLASS_WARRIOR:
            {
                return CastOnHand(hand, Id(SwpSpells::SPELL_CONCUSSION_BLOW)) ||
                    (bot->isInFront(hand, SHOCKWAVE_CONE_ARC) &&
                     CastOnHand(hand, getSpellId("shockwave")));
            }
            default:
                return false;
        }
    };

    return castClassStun() ||
        (bot->getRace() == RACE_TAUREN && CastOnHand(hand, Id(SwpSpells::SPELL_WAR_STOMP)));
}

bool KiljaedenControlHandsOfTheDeceiverAction::CastSilenceOnHand(Unit* hand)
{
    auto const castClassSilence = [&]()
    {
        switch (bot->getClass())
        {
            case CLASS_HUNTER:
                return CastOnHand(hand, Id(SwpSpells::SPELL_SILENCING_SHOT));
            case CLASS_PRIEST:
                return CastOnHand(hand, Id(SwpSpells::SPELL_SILENCE));
            case CLASS_DEATH_KNIGHT:
                return CastOnHand(hand, Id(SwpSpells::SPELL_STRANGULATE));
            default:
                return false;
        }
    };

    return castClassSilence() || (bot->getRace() == RACE_BLOODELF &&
        CastOnHand(hand, AI_VALUE2(uint32, "spell id", "arcane torrent")));
}

bool KiljaedenControlHandsOfTheDeceiverAction::CastOnHand(Unit* hand, uint32 spellId)
{
    return IsInSpellReach(bot, hand, spellId) && botAI->CanCastSpell(spellId, hand) &&
        botAI->CastSpell(spellId, hand);
}

bool KiljaedenMarkHandOfTheDeceiverAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Unit* hand = GetKiljaedenSkullHand(botAI);
    if (!hand || group->GetTargetIcon(RtiTargetValue::skullIndex) == hand->GetGUID())
        return false;

    return MarkTargetWithSkull(bot, hand);
}

bool KiljaedenMarkHandOfTheDeceiverAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_THE_SUNWELL);
}

// Hammer of Justice!
bool KiljaedenMoveHolyPaladinIntoStunRangeAction::Execute(Event /*event*/)
{
    Unit* hand = nullptr;
    if (!TryGetKiljaedenControlledHand(botAI, hand))
        hand = GetKiljaedenSkullHand(botAI);

    if (!hand)
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, hand->GetPosition(), HAND_HOLY_PALADIN_STANDOFF, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KiljaedenMoveHolyPaladinIntoStunRangeAction::isUseful()
{
    return bot->getClass() == CLASS_PALADIN && PlayerbotAI::IsHeal(bot);
}

bool KiljaedenTankAssignedHandAction::Execute(Event /*event*/)
{
    Unit* hand = GetKiljaedenTankedHand(botAI);
    return hand && Attack(hand);
}

bool KiljaedenMisdirectHandToTankAction::Execute(Event /*event*/)
{
    Unit* hand = nullptr;
    Player* tank = nullptr;
    if (!TryGetKiljaedenMisdirect(botAI, hand, tank) || hand->GetVictim() == tank)
        return false;

    return MisdirectToTank(botAI, hand, tank);
}

bool KiljaedenStartDpsHoldTimerAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(KiljaedenState(bot->GetInstanceId()).dpsHoldStartMs, getMSTime());
}

bool KiljaedenSelectTargetForHoldAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsTank(bot))
        return SelectTarget(botAI, AI_VALUE(Unit*, "tank target"));

    return SelectTarget(botAI, AI_VALUE(Unit*, "dps target"));
}

bool KiljaedenSelectTargetForHoldAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

// Reflections are summoned passive and turn aggressive after 3s. Then they attack the closest
// player within 50 yd without adding threat, so the first hit after that pulls aggro.
bool KiljaedenPickUpSinisterReflectionAction::Execute(Event /*event*/)
{
    // Bots' normal targeting can't find a passive Reflection, because "attackers" lists only units
    // with a group member on their threat list. The add list finds it by entry.
    Creature* reflection = GetNearestSinisterReflection(bot);

    // Once Reflections are aggressive, we don't need this custom action anymore, and tank assist
    // can take over.
    if (!reflection || reflection->GetReactState() != REACT_PASSIVE)
        return false;

    if (AI_VALUE(Unit*, "current target") != reflection)
        return Attack(reflection);

    auto const castSpell = [&](char const* name)
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
        return IsInSpellReach(bot, reflection, spellId) &&
            botAI->CanCastSpell(spellId, reflection) && botAI->CastSpell(spellId, reflection);
    };

    // A charge goes straight to the Reflection, into Kil'jaeden's Knockback if he is in the way.
    bool const canCharge = !IsLineThroughKiljaedenKnockback(*bot, *reflection);

    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            return castSpell("death and decay") || castSpell("icy touch");
        case CLASS_DRUID:
            return (canCharge && castSpell("feral charge - bear")) || castSpell("challenging roar");
        case CLASS_PALADIN:
            return castSpell("avenger's shield") || castSpell("consecration");
        case CLASS_WARRIOR:
            return (canCharge && castSpell("charge")) || castSpell("challenging shout");
        default:
            return false;
    }
}

bool KiljaedenPickUpSinisterReflectionAction::isUseful()
{
    return !PlayerbotAI::IsMainTank(bot);
}

bool KiljaedenPositionAndMoveTanksAction::Execute(Event /*event*/)
{
    if (!PlayerbotAI::IsMainTank(bot) && GetNearestSinisterReflection(bot))
        return MoveAroundKiljaedenToReflection();

    return StepToPosition(KILJAEDEN_TANK_POSITION, SWP_ARRIVAL_DISTANCE);
}

// An off-tank's reach to a Reflection goes straight, so if that line crosses the Knockback, the
// off-tank goes around on the ring until the reach can take over.
bool KiljaedenPositionAndMoveTanksAction::MoveAroundKiljaedenToReflection()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || target->GetEntry() != Id(SwpNpcs::NPC_SINISTER_REFLECTION) ||
        !IsLineThroughKiljaedenKnockback(*bot, *target))
    {
        return false;
    }

    constexpr float arrivalDist = 0.0f;
    return StepToPosition(*target, arrivalDist);
}

bool KiljaedenPositionAndMoveTanksAction::StepToPosition(
    Position const& position, float arrivalDist)
{
    float moveX;
    float moveY;
    if (!GetKiljaedenStepToPosition(bot, position, arrivalDist, moveX, moveY))
        return false;

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KiljaedenPositionMeleeAndAvoidArmageddonsAction::Execute(Event /*event*/)
{
    PruneExpiredKiljaedenArmageddons(bot->GetInstanceId());

    Position position;
    if (!TryGetMeleePosition(position))
        return false;

    if (!TryAdjustMeleeForArmageddon(position))
        return false;

    float moveX;
    float moveY;
    if (!GetKiljaedenStepToPosition(bot, position, SWP_ARRIVAL_DISTANCE, moveX, moveY))
        return false;

    if (!IsOutsideKiljaedenArmageddons(bot->GetInstanceId(), *bot))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KiljaedenPositionMeleeAndAvoidArmageddonsAction::TryGetMeleePosition(Position& position)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    if (bot->HasAura(Id(SwpSpells::SPELL_FIRE_BLOOM)) &&
        !CanClearKiljaedenFireBloomWithImmunity(
            bot, GetSwpBoss(bot, SwpBosses::DATA_KILJAEDEN)) &&
        IsOutsideKiljaedenArmageddons(bot->GetInstanceId(), KILJAEDEN_MELEE_BACK_POSITION))
    {
        position = KILJAEDEN_MELEE_BACK_POSITION;
        return true;
    }

    size_t meleeIndex = 0;
    bool foundAssignment = false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member) ||
            !PlayerbotAI::IsMelee(member) || PlayerbotAI::IsTank(member))
        {
            continue;
        }

        if (member == bot)
        {
            foundAssignment = true;
            break;
        }

        ++meleeIndex;
    }

    if (!foundAssignment)
        return false;

    position = meleeIndex % 2 == 0 ? KILJAEDEN_S_MELEE_POSITION : KILJAEDEN_E_MELEE_POSITION;
    return true;
}

bool KiljaedenPositionMeleeAndAvoidArmageddonsAction::TryAdjustMeleeForArmageddon(
    Position& position)
{
    uint32 const instanceId = bot->GetInstanceId();
    KiljaedenEncounterState const* state = FindKiljaedenState(instanceId);
    if (!state || state->armageddons.empty())
        return true;

    if (IsOutsideKiljaedenArmageddons(instanceId, position))
        return true;

    std::array const meleePositions = {
        &KILJAEDEN_S_MELEE_POSITION, &KILJAEDEN_E_MELEE_POSITION, &KILJAEDEN_MELEE_BACK_POSITION };
    for (Position const* standingPosition : meleePositions)
    {
        if (bot->GetExactDist2d(*standingPosition) <= SWP_ARRIVAL_DISTANCE &&
            !IsOutsideKiljaedenArmageddons(instanceId, *standingPosition) &&
            IsOutsideKiljaedenArmageddons(
                instanceId, *standingPosition, ARMAGEDDON_MELEE_LEAVE_DELAY_MS))
        {
            position = *standingPosition;
            return true;
        }
    }

    bool const isSouthPosition = position == KILJAEDEN_S_MELEE_POSITION;
    Position const& swapPosition =
        isSouthPosition ? KILJAEDEN_E_MELEE_POSITION : KILJAEDEN_S_MELEE_POSITION;
    if (IsOutsideKiljaedenArmageddons(instanceId, swapPosition))
    {
        position = swapPosition;
        return true;
    }

    if (!IsOutsideKiljaedenArmageddons(instanceId, KILJAEDEN_MELEE_BACK_POSITION))
        return false;

    position = KILJAEDEN_MELEE_BACK_POSITION;
    return true;
}

bool KiljaedenPositionRangedAndAvoidArmageddonsAction::Execute(Event /*event*/)
{
    Position position;
    if (!TryGetRangedPosition(position))
        return false;

    if (!TryAdjustRangedForArmageddon(position))
        return false;

    float moveX;
    float moveY;
    if (!GetKiljaedenStepToPosition(
            bot, position, KILJAEDEN_RANGED_ARRIVAL_DISTANCE, moveX, moveY))
        return false;

    if (!IsOutsideKiljaedenArmageddons(bot->GetInstanceId(), *bot))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KiljaedenPositionRangedAndAvoidArmageddonsAction::TryGetRangedPosition(Position& position)
{
    EnsureKiljaedenRangedAssignments(bot);

    KiljaedenEncounterState const* state = FindKiljaedenState(bot->GetInstanceId());
    if (!state)
        return false;

    auto const assignmentItr = state->rangedAssignments.find(bot->GetGUID());
    if (assignmentItr == state->rangedAssignments.end())
        return false;

    position = KILJAEDEN_RANGED_POSITIONS[assignmentItr->second];
    return true;
}

bool KiljaedenPositionRangedAndAvoidArmageddonsAction::TryAdjustRangedForArmageddon(
    Position& position)
{
    EnsureKiljaedenRangedArmageddonAssignments(bot);
    KiljaedenEncounterState const* state = FindKiljaedenState(bot->GetInstanceId());
    if (!state)
        return true;

    auto const armageddonAssignmentItr =
        state->rangedArmageddonAssignments.find(bot->GetGUID());
    if (armageddonAssignmentItr == state->rangedArmageddonAssignments.end())
        return true;

    position = KILJAEDEN_RANGED_POSITIONS[armageddonAssignmentItr->second];
    return true;
}

bool KiljaedenStackForShieldOfTheBlueAction::Execute(Event /*event*/)
{
    Position destination = KILJAEDEN_TANK_POSITION;
    if (bot->HasAura(Id(SwpSpells::SPELL_FIRE_BLOOM)))
    {
        Unit* kiljaeden = GetSwpBoss(bot, SwpBosses::DATA_KILJAEDEN);
        if (!kiljaeden)
            return false;

        if (!CanClearKiljaedenFireBloomWithImmunity(bot, kiljaeden) &&
            GetKiljaedenDarknessTimeLeftMs(kiljaeden) >= SHIELD_OF_THE_BLUE_CAST_WINDOW_MS)
        {
            destination = GetKiljaedenFireBloomWaitPosition(bot);
        }
    }

    float moveX;
    float moveY;
    if (!GetKiljaedenStepToPosition(bot, destination, SWP_ARRIVAL_DISTANCE, moveX, moveY))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    bool const isMoving = MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);

    // MoveTo refuses a new step until the last one's wait runs out: the step's length over the
    // bot's speed when it started. If a snare (e.g., Flame Dart) ends mid-step, the bot finishes
    // the step at full speed, then stands for the rest of the wait. Returning false then would let
    // a lower-priority action start a cast that holds the bot, so this action keeps the tick.
    return isMoving || botAI->CanMove();
}

bool KiljaedenUseDragonOrbAction::Execute(Event /*event*/)
{
    GameObject* closestOrb = nullptr;
    float closestDistance = std::numeric_limits<float>::max();
    for (GameObject* orb : GetKiljaedenDragonOrbs(bot))
    {
        if (orb->HasGameObjectFlag(GO_FLAG_IN_USE) ||
            orb->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        {
            continue;
        }

        float const distance = bot->GetExactDist2d(orb);
        if (distance < closestDistance)
        {
            closestOrb = orb;
            closestDistance = distance;
        }
    }

    if (!closestOrb)
        return false;

    if (closestOrb->IsAtInteractDistance(*bot, closestOrb->GetInteractionDistance()))
    {
        closestOrb->Use(bot);
        KiljaedenState(bot->GetInstanceId()).dragonOrbUsers.insert(bot->GetGUID());
        return true;
    }

    constexpr float approachMargin = 0.5f;
    float const targetDist = closestOrb->GetInteractionDistance() - approachMargin;
    float const angle = closestOrb->GetAngle(bot);
    Position const approach(
        closestOrb->GetPositionX() + std::cos(angle) * targetDist,
        closestOrb->GetPositionY() + std::sin(angle) * targetDist, bot->GetPositionZ());

    // Arrival 0, so the bot steps all the way to the approach point: with the standard arrival
    // distance it would stop outside the orb's interaction distance and never use it.
    float moveX;
    float moveY;
    if (!GetKiljaedenStepToPosition(bot, approach, 0.0f, moveX, moveY))
        return false;

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool KiljaedenDragonBuffAndProtectRaidAction::Execute(Event /*event*/)
{
    Unit* kiljaeden = GetSwpBoss(bot, SwpBosses::DATA_KILJAEDEN);
    if (!kiljaeden)
        return false;

    // End remaining bot dragon control at phase changes. This does lose the ability to buff until
    // the next orb, but it makes timing for the strategy more predictable to start over each phase.
    if (kiljaeden->FindCurrentSpellBySpellId(Id(SwpSpells::SPELL_SHADOW_SPIKE)))
    {
        if (!HasKiljaedenDragonAura(bot))
            return false;

        bot->RemoveOwnedAura(
            Id(SwpSpells::SPELL_VENGEANCE_OF_THE_BLUE_FLIGHT),
            ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);

        return true;
    }

    Unit* dragon = GetKiljaedenControlledDragon(bot);
    if (!dragon)
        return false;

    if (IsKiljaedenCastingDarknessOfAThousandSouls(kiljaeden))
        return ExecuteDuringDarknessOfAThousandSouls(kiljaeden, dragon);

    return ExecuteOutsideDarknessOfAThousandSouls(dragon);
}

bool KiljaedenDragonBuffAndProtectRaidAction::ExecuteDuringDarknessOfAThousandSouls(
    Unit* kiljaeden, Unit* dragon)
{
    int32 const darknessTimeLeftMs = GetKiljaedenDarknessTimeLeftMs(kiljaeden);
    if (darknessTimeLeftMs < 0)
        return false;

    Position const& stackPosition = KILJAEDEN_TANK_POSITION;
    float const distanceToStack = dragon->GetExactDist2d(stackPosition);

    // How far from the stack the dragon's current move ends, if it is moving. A move is sent only
    // when the current one ends elsewhere, so a move in progress isn't restarted every tick.
    std::optional<float> moveEndDistanceToStack;
    if (!dragon->movespline->Finalized())
    {
        G3D::Vector3 const moveEnd = dragon->movespline->FinalDestination();
        moveEndDistanceToStack = stackPosition.GetExactDist2d(moveEnd.x, moveEnd.y);
    }

    if (darknessTimeLeftMs < SHIELD_OF_THE_BLUE_CAST_WINDOW_MS)
    {
        if (distanceToStack > KILJAEDEN_DRAGON_SHIELD_DISTANCE)
        {
            if (!moveEndDistanceToStack ||
                *moveEndDistanceToStack > KILJAEDEN_DRAGON_SHIELD_DISTANCE)
            {
                dragon->GetMotionMaster()->MovePoint(
                    0, stackPosition.GetPositionX(), stackPosition.GetPositionY(),
                    stackPosition.GetPositionZ());
            }

            return true;
        }

        if (dragon->IsNonMeleeSpellCast(false))
            return true;

        return CastKiljaedenDragonSpell(dragon, Id(SwpSpells::SPELL_SHIELD_OF_THE_BLUE));
    }

    constexpr float standoff = KILJAEDEN_DRAGON_STACK_BREATH_DISTANCE;
    if (distanceToStack > 0.0f && !IsInBreathBand(distanceToStack, standoff))
    {
        if (!moveEndDistanceToStack || !IsInBreathBand(*moveEndDistanceToStack, standoff))
            MoveToBreathStandoff(dragon, stackPosition, distanceToStack, standoff);

        return true;
    }

    if (dragon->IsNonMeleeSpellCast(false))
        return false;

    // From 3 yd, the stack spans about 39° to each side, so facing it within 7.5° leaves at most a
    // sliver of the stack outside the cone (45° to each side).
    if (!dragon->HasInArc(KILJAEDEN_DRAGON_BREATH_FACING_ARC, &stackPosition))
    {
        dragon->SetFacingTo(dragon->GetAngle(&stackPosition));
        return true;
    }

    return CastKiljaedenDragonSpell(dragon, Id(SwpSpells::SPELL_DRAGON_BREATH_HASTE)) ||
        CastKiljaedenDragonSpell(dragon, Id(SwpSpells::SPELL_DRAGON_BREATH_REVITALIZE));
}

bool KiljaedenDragonBuffAndProtectRaidAction::ExecuteOutsideDarknessOfAThousandSouls(Unit* dragon)
{
    if (dragon->IsNonMeleeSpellCast(false))
        return false;

    constexpr uint32 hasteSpellId = Id(SwpSpells::SPELL_DRAGON_BREATH_HASTE);
    constexpr uint32 revitalizeSpellId = Id(SwpSpells::SPELL_DRAGON_BREATH_REVITALIZE);

    uint32 spellId = 0;
    Player* target = nullptr;
    for (uint32 const breathSpellId : { hasteSpellId, revitalizeSpellId })
    {
        if (dragon->GetSpellHistory()->HasCooldown(breathSpellId))
            continue;

        if (!spellId)
            spellId = breathSpellId;

        target = FindBestKiljaedenDragonClusterTarget(bot, dragon, breathSpellId);
        if (!target)
            target = FindClosestKiljaedenDragonTarget(bot, dragon, breathSpellId);

        if (target)
        {
            spellId = breathSpellId;
            break;
        }
    }

    if (!spellId)
        return false;

    if (!target)
        target = FindClosestKiljaedenDragonTarget(bot, dragon);

    if (!target)
        return false;

    float const distanceToTarget = dragon->GetExactDist2d(target);
    if (distanceToTarget > 0.0f &&
        !IsInBreathBand(distanceToTarget, KILJAEDEN_DRAGON_BREATH_STANDOFF))
    {
        MoveToBreathStandoff(dragon, *target, distanceToTarget, KILJAEDEN_DRAGON_BREATH_STANDOFF);
        return true;
    }

    if (!dragon->HasInArc(KILJAEDEN_DRAGON_BREATH_FACING_ARC, target))
    {
        dragon->SetFacingTo(dragon->GetAngle(target));
        return true;
    }

    return CastKiljaedenDragonSpell(dragon, spellId);
}

bool KiljaedenDragonBuffAndProtectRaidAction::IsInBreathBand(float distance, float standoff)
{
    return std::abs(distance - standoff) <= KILJAEDEN_DRAGON_STANDOFF_TOLERANCE;
}

void KiljaedenDragonBuffAndProtectRaidAction::MoveToBreathStandoff(
    Unit* dragon, Position const& target, float distanceToTarget, float standoff)
{
    float const moveRatio = (distanceToTarget - standoff) / distanceToTarget;
    dragon->GetMotionMaster()->MovePoint(
        0, dragon->GetPositionX() + (target.GetPositionX() - dragon->GetPositionX()) * moveRatio,
        dragon->GetPositionY() + (target.GetPositionY() - dragon->GetPositionY()) * moveRatio,
        target.GetPositionZ());
}

// See KiljaedenStaleRootAfterDragonTrigger for the mechanism. This covers a dragon that is lost
// mid-encounter. The same release runs from the Sunwell reset action once the encounter is over.
bool KiljaedenReleaseStaleRootAction::Execute(Event /*event*/)
{
    return ReleaseStaleRootFlag(bot);
}
