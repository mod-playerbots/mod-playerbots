/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxAnimus.h"

#include "AiObjectContext.h"
#include "BurstCooldowns.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Timer.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"
#include "VezaxHolds.h"
#include "VezaxState.h"

#include <cmath>

using namespace EncounterHelpers;

namespace UldVezax
{
namespace
{
uint8 VezaxAnimusMeleeLane(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    uint8 rank = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
            continue;

        if (!GET_PLAYERBOT_AI(member) || PlayerbotAI::IsRanged(member) || PlayerbotAI::IsMainTank(member))
            continue;

        if (member->GetGUID() < bot->GetGUID())
            ++rank;
    }

    return rank % ULDUAR_VEZAX_ANIMUS_MELEE_LANES;
}
}

bool VezaxAnimusDue(PlayerbotAI* botAI)
{
    if (!VezaxHardModePending(botAI))
        return false;

    VezaxEncounterState const* state = VezaxStateOf(botAI);
    return state && state->vaporSummons >= ULDUAR_VEZAX_REDIRECT_SAVE_SUMMON;
}

bool TryGetVezaxAnimusAge(PlayerbotAI* botAI, uint32& ageMs)
{
    VezaxEncounterState const* state = VezaxStateOf(botAI);
    if (!state || !state->animusSummoned)
        return false;

    ageMs = getMSTimeDiff(state->animusSummonMs, getMSTime());
    return true;
}

char const* VezaxAnimusRedirectSpell(Player* bot)
{
    if (!bot)
        return nullptr;

    switch (bot->getClass())
    {
        case CLASS_HUNTER:
            return "misdirection";
        case CLASS_ROGUE:
            return "tricks of the trade";
        default:
            return nullptr;
    }
}

bool IsVezaxAnimusOnBot(Player* bot)
{
    if (!bot)
        return false;

    for (Unit* attacker : bot->getAttackers())
        if (attacker->GetEntry() == NPC_VEZAX_SARONITE_ANIMUS && attacker->GetVictim() == bot)
            return true;

    return false;
}

bool VezaxAnimusPhaseActive(PlayerbotAI* botAI)
{
    if (!IsVezaxHardModeActive(botAI))
        return false;

    Unit* vezax = GetVezax(botAI);
    return vezax && vezax->HasAura(SPELL_VEZAX_SARONITE_BARRIER);
}

bool VezaxTargetingAnimus(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target->IsAlive() && target->GetEntry() == NPC_VEZAX_SARONITE_ANIMUS;
}

bool VezaxAnimusOffAnchor(PlayerbotAI* botAI)
{
    if (!VezaxTargetingAnimus(botAI))
        return false;

    Player* bot = botAI->GetBot();
    Unit* animus = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return animus->GetExactDist2d(ULDUAR_VEZAX_ANCHOR.GetPositionX(), ULDUAR_VEZAX_ANCHOR.GetPositionY()) >
           bot->GetMeleeRange(animus) + ULDUAR_VEZAX_TANK_SLOT_TOLERANCE;
}

float VezaxMeleeHoldDistance(Player* bot, Unit* vezax)
{
    return ULDUAR_VEZAX_SHADOW_CRASH_MIN_RANGE + vezax->GetCombatReach() + bot->GetCombatReach() -
           ULDUAR_VEZAX_ANIMUS_MELEE_MARGIN;
}

bool TryGetVezaxAnimusMeleeSpot(Player* bot, Unit* animus, Position& spot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    Unit* vezax = botAI ? GetVezax(botAI) : nullptr;
    if (!vezax || !animus)
        return false;

    float const ax = animus->GetPositionX();
    float const ay = animus->GetPositionY();
    float const vx = vezax->GetPositionX();
    float const vy = vezax->GetPositionY();
    float const apart = std::hypot(vx - ax, vy - ay);

    float const acrossX = apart > 0.1f ? -(vy - ay) / apart : 0.0f;
    float const acrossY = apart > 0.1f ? (vx - ax) / apart : 0.0f;

    uint8 const lane = VezaxAnimusMeleeLane(bot);
    float const side = lane % 2 ? 1.0f : -1.0f;

    float const holdVezax = VezaxMeleeHoldDistance(bot, vezax);
    float const holdAnimus = bot->GetMeleeRange(animus) - 1.0f;

    for (int steps = (lane + 1) / 2; steps >= 0; --steps)
    {
        float const offset = side * steps * ULDUAR_VEZAX_ANIMUS_MELEE_SPREAD;
        float const x = (ax + vx) / 2.0f + acrossX * offset;
        float const y = (ay + vy) / 2.0f + acrossY * offset;

        if (std::hypot(x - vx, y - vy) > holdVezax || std::hypot(x - ax, y - ay) > holdAnimus)
            continue;

        spot = Position(x, y, (animus->GetPositionZ() + vezax->GetPositionZ()) / 2.0f);
        return true;
    }

    return false;
}

bool IsVezaxAnimusSwitchDue(PlayerbotAI* botAI, Player* bot, BurstHoldState& tankHold)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* animus = nullptr;
    if (IsVezaxHardModeActive(botAI) && VezaxEncounterActive(botAI))
        animus = GetUldUnitByEntry(botAI, NPC_VEZAX_SARONITE_ANIMUS);

    if (!animus)
    {
        tankHold.Reset();
        return false;
    }

    // Keep this above the target check: the dwell only counts if it's asked every tick.
    bool const tankHeld = TankHasHeldBoss(bot, animus, tankHold, ULDUAR_VEZAX_ANIMUS_TANK_LEAD_MS);

    if (AI_VALUE(Unit*, "current target") == animus)
        return false;

    if (PlayerbotAI::IsTank(bot) || VezaxAnimusRedirectSpell(bot))
        return true;

    uint32 ageMs = 0;
    return tankHeld || !TryGetVezaxAnimusAge(botAI, ageMs) || ageMs >= ULDUAR_VEZAX_ANIMUS_HOLD_CAP_MS;
}

bool IsVezaxAnimusRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    char const* redirect = VezaxAnimusRedirectSpell(bot);
    if (!redirect || !IsVezaxHardModeActive(botAI) || !VezaxEncounterActive(botAI))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || target->GetEntry() != NPC_VEZAX_SARONITE_ANIMUS)
        return false;

    uint32 ageMs = 0;
    if (!TryGetVezaxAnimusAge(botAI, ageMs) || ageMs >= ULDUAR_VEZAX_ANIMUS_HOLD_CAP_MS)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || mainTank == bot)
        return false;

    if (bot->getClass() == CLASS_ROGUE && bot->GetExactDist(mainTank) > ULDUAR_VEZAX_TRICKS_RANGE)
        return false;

    return botAI->CanCastSpell(redirect, mainTank);
}

bool IsVezaxAnimusBringBackDue(Player* bot)
{
    if (PlayerbotAI::IsTank(bot) || !IsVezaxAnimusOnBot(bot))
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    return mainTank && mainTank != bot &&
           bot->GetExactDist2d(mainTank) > ULDUAR_VEZAX_ANIMUS_BRING_BACK_RADIUS;
}

bool IsVezaxAnimusMeleeSpotDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsMainTank(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || target->GetEntry() != NPC_VEZAX_SARONITE_ANIMUS || !VezaxAnimusPhaseActive(botAI))
        return false;

    Unit* vezax = GetVezax(botAI);
    return vezax && bot->GetExactDist(vezax) > VezaxMeleeHoldDistance(bot, vezax);
}
}
