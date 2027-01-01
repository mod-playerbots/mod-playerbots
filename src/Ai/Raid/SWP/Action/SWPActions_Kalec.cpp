/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "PlayerbotTextMgr.h"
#include "SWPEncounter_Kalec.h"
#include "SWPShared.h"
#include <cmath>
#include <map>

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool KalecgosAnnounceBossHealthAction::Execute(Event /*event*/)
{
    KalecgosCall const call = GetDueKalecgosCall(bot);
    if (call == KalecgosCall::None)
        return false;

    Unit* boss = GetKalecgosSideBoss(bot);
    if (!boss)
        return false;

    KalecgosEncounterState& state = KalecgosState(bot->GetInstanceId());
    bool const inSpectralRealm = IsInSpectralRealm(bot);
    PlayerbotTextMgr& textMgr = PlayerbotTextMgr::instance();
    std::string const kalecgosName =
        textMgr.GetBotTextOrDefault("kalecgos_name_kalecgos", "Kalecgos", {});
    std::string const sathrovarrName =
        textMgr.GetBotTextOrDefault("kalecgos_name_sathrovarr", "Sathrovarr", {});
    std::string const& bossName = inSpectralRealm ? sathrovarrName : kalecgosName;
    std::string const& otherName = inSpectralRealm ? kalecgosName : sathrovarrName;
    std::string text;

    switch (call)
    {
        case KalecgosCall::FirstUnder:
        {
            state.healthCall = KalecgosHealthCall::FirstUnder;
            state.firstLowBoss =
                inSpectralRealm ? KalecgosBoss::Sathrovarr : KalecgosBoss::Kalecgos;
            text = textMgr.GetBotTextOrDefault(
                "kalecgos_health_call_first_under", "%boss is at 15% health!",
                { { "%boss", bossName } });
            break;
        }
        case KalecgosCall::OtherHealth:
        {
            // The hold is decided on the rounded health, so the call never says 20% with no hold.
            long const healthPct = std::lround(boss->GetHealthPct());
            std::map<std::string, std::string> const placeholders = {
                { "%boss", bossName },
                { "%health", std::to_string(healthPct) },
                { "%low", otherName },
            };

            if (healthPct >= KALECGOS_GAP_HOLD_HEALTH_PCT)
            {
                state.healthCall = KalecgosHealthCall::GapHold;
                text = textMgr.GetBotTextOrDefault(
                    "kalecgos_health_call_hold",
                    "%boss is at %health%. Stop attacking %low until %boss reaches 15%!",
                    placeholders);
            }
            else
            {
                state.healthCall = KalecgosHealthCall::Together;
                text = textMgr.GetBotTextOrDefault(
                    "kalecgos_health_call_together",
                    "%boss is at %health%. Keep attacking both together!", placeholders);
            }
            break;
        }
        case KalecgosCall::GapHoldRelease:
        {
            state.healthCall = KalecgosHealthCall::Together;
            text = textMgr.GetBotTextOrDefault(
                "kalecgos_health_call_release", "%boss has reached 15%. Attack %low again!",
                { { "%boss", bossName }, { "%low", otherName } });
            break;
        }
        case KalecgosCall::EndHold:
        {
            state.endHoldCalled = true;
            text = textMgr.GetBotTextOrDefault(
                "kalecgos_end_hold",
                "Kalecgos is at 5%. Stop attacking him until Sathrovarr is banished!", {});
            break;
        }
        case KalecgosCall::SathrovarrBanished:
        {
            state.sathrovarrBanishCalled = true;
            text = textMgr.GetBotTextOrDefault(
                "kalecgos_sathrovarr_banished", "Sathrovarr is banished. Finish Kalecgos!", {});
            break;
        }
        default:
            return false;
    }

    botAI->SayToRaid(text);
    return true;
}

bool KalecgosSurfaceTankPositionDragonAction::Execute(Event event)
{
    Unit* kalecgos = GetSwpBoss(bot, SwpBosses::DATA_KALECGOS);
    if (!kalecgos)
        return false;

    if (AI_VALUE(Unit*, "current target") != kalecgos)
        return Attack(kalecgos);

    if (GetKalecgosDesignatedTank(bot) != bot)
        return MoveInFrontOfKalecgos(kalecgos);

    if (kalecgos->GetVictim() != bot)
    {
        if (CanDesignatedTankTauntKalecgos(bot, kalecgos) &&
            botAI->DoSpecificAction("taunt spell", event, true))
        {
            return true;
        }

        return MoveInFrontOfKalecgos(kalecgos);
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, KALECGOS_TANK_POSITION, SWP_ARRIVAL_DISTANCE, kalecgos, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool KalecgosSurfaceTankPositionDragonAction::MoveInFrontOfKalecgos(Unit* kalecgos)
{
    if (IsInFrontOfKalecgos(bot, kalecgos))
        return false;

    constexpr float arrivalDist = 1.0f;
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GetKalecgosFrontPosition(kalecgos), arrivalDist, kalecgos, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// FYI, there is a (Blizzlike) delay of 1s after a player clicks a rift before the next can click.
bool KalecgosEnterSpectralRiftAction::Execute(Event /*event*/)
{
    GameObject* rift = botAI->GetGameObject(AI_VALUE(ObjectGuid, "kalecgos spectral rift"));
    if (!rift)
        return false;

    if (rift->IsAtInteractDistance(*bot, rift->GetInteractionDistance()))
    {
        // A use fails while exhausted, but still blocks the rift for everyone for 1s.
        if (IsExhausted(bot))
            return false;

        rift->Use(bot);
        return true;
    }

    float const targetDist = rift->GetInteractionDistance() - 0.5f;
    float const angle = rift->GetAngle(bot);
    float const destX = rift->GetPositionX() + std::cos(angle) * targetDist;
    float const destY = rift->GetPositionY() + std::sin(angle) * targetDist;

    return MoveTo(
        MAP_THE_SUNWELL, destX, destY, rift->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool KalecgosEnterSpectralRiftAction::isUseful()
{
    return !PlayerbotAI::IsTank(bot) || ShouldTankEnter();
}

bool KalecgosEnterSpectralRiftAction::ShouldTankEnter()
{
    Unit* kalecgos = GetSwpBoss(bot, SwpBosses::DATA_KALECGOS);
    if (!kalecgos)
        return false;

    // The current tank cannot enter a rift until the next tank takes over. If the designated
    // tank is still this bot, nobody has taken over yet.
    Player* surfaceTank = GetKalecgosDesignatedTank(bot);
    if (!surfaceTank || surfaceTank == bot)
        return false;

    return kalecgos->GetVictim() == surfaceTank;
}

bool KalecgosSpreadRangedAction::Execute(Event /*event*/)
{
    if (!_initialRangedPositionReached)
    {
        float moveX;
        float moveY;
        bool backwards;
        if (GetStepToPosition(
                bot, GetKalecgosInitialRangedSlot(bot), SWP_ARRIVAL_DISTANCE, nullptr, moveX,
                moveY, backwards))
        {
            return MoveTo(
                MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
                MovementPriority::MOVEMENT_COMBAT, true, false);
        }

        _initialRangedPositionReached = true;
    }

    if (Unit* kalecgos = GetSwpBoss(bot, SwpBosses::DATA_KALECGOS))
    {
        constexpr float safeDistFromDragon = 15.0f;
        constexpr uint32 minInterval = 0;
        if (bot->GetExactDist2d(kalecgos) < safeDistFromDragon)
            return FleePosition(kalecgos->GetPosition(), safeDistFromDragon, minInterval);
    }

    Player* nearestPlayer = GetNearestSurfacePlayer();
    if (!nearestPlayer)
        return false;

    return FleePosition(nearestPlayer->GetPosition(), KALECGOS_RANGED_SPREAD_CLEARANCE);
}

// The Spectral Realm lies below the platform, so a 2D search would also find players down there.
Player* KalecgosSpreadRangedAction::GetNearestSurfacePlayer()
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* nearestPlayer = nullptr;
    float nearestDistance = KALECGOS_RANGED_SPREAD_CLEARANCE;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member) ||
            IsInSpectralRealm(member))
        {
            continue;
        }

        float const distance = bot->GetExactDist2d(member);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestPlayer = member;
        }
    }

    return nearestPlayer;
}

bool KalecgosSathrovarrTankStandWithKalecAction::Execute(Event /*event*/)
{
    Unit* sathrovarr = FindSathrovarr(bot);
    if (!sathrovarr)
        return false;

    constexpr float maxDistFromKalec = 20.0f;
    Creature* kalec = GetKalecgosUnit(bot, SwpNpcs::NPC_KALECGOS_HUMANOID);
    if (!kalec || bot->GetDistance(kalec) > maxDistFromKalec || sathrovarr->GetVictim() != kalec)
        return false;

    constexpr float arrivalDist = 3.0f;
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, kalec->GetPosition(), arrivalDist, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KalecgosUpdateRaidAssignmentsAction::Execute(Event /*event*/)
{
    return UpdateKalecgosEncounterState(bot);
}

bool KalecgosStopAttackingForHoldAction::Execute(Event /*event*/)
{
    return StopAttackingAndChanneling(bot);
}

bool KalecgosSelectTargetForHoldAction::Execute(Event /*event*/)
{
    return SelectTarget(botAI, AI_VALUE(Unit*, "dps target"));
}

bool KalecgosSelectTargetForHoldAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool KalecgosAssistTankSelectBossAction::Execute(Event /*event*/)
{
    return SelectTarget(botAI, GetSwpBoss(bot, SwpBosses::DATA_KALECGOS));
}

bool KalecgosAssistTankSelectBossAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool KalecgosSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(bot, IsKalecgosPetHoldActive(bot), _previousReactStates);
}

bool KalecgosSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}
