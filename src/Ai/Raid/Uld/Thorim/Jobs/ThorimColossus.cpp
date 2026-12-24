/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimColossus.h"

#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimState.h"
#include "Timer.h"
#include "Unit.h"

namespace UldThorim
{
namespace
{
float ThorimRunicSmashClearX(Player const* bot, bool safeLeftLane)
{
    float const clearance =
        ULDUAR_THORIM_RUNIC_SMASH_RADIUS + bot->GetCombatReach() + ULDUAR_THORIM_RUNIC_SMASH_MARGIN;
    return safeLeftLane ? ULDUAR_THORIM_RUNIC_SMASH_LEFT_HAND_MAX_X + clearance
                        : ULDUAR_THORIM_RUNIC_SMASH_RIGHT_HAND_MIN_X - clearance;
}

float ThorimRunicSmashDepth(Player const* bot, float x, bool safeLeftLane)
{
    float const clearX = ThorimRunicSmashClearX(bot, safeLeftLane);
    return safeLeftLane ? x - clearX : clearX - x;
}

bool ThorimClearOfRunicSmash(Player const* bot, bool safeLeftLane, float depth)
{
    return ThorimRunicSmashDepth(bot, bot->GetPositionX(), safeLeftLane) >= depth;
}

bool ThorimHoldsCorridorPack(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsThorimGauntletMob(attacker))
            return true;

    return false;
}

Unit* ThorimBarrierBailColossus(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return nullptr;

    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot) || !NearThorimEncounter(bot) ||
        GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return nullptr;

    return GetThorimRunicColossus(botAI);
}

bool ThorimColossusShielded(Unit* colossus)
{
    return colossus && colossus->IsAlive() && colossus->HasAura(SPELL_THORIM_RUNIC_BARRIER);
}
}

void TickRunicSmash(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!NearThorimEncounter(bot))
        return;

    if (state.smashScanMs && GetMSTimeDiffToNow(state.smashScanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.smashScanMs = getMSTime();

    Unit* colossus = GetThorimRunicColossus(botAI);

    if (!colossus || !colossus->IsAlive() || colossus->IsInCombat())
    {
        state.runicSmashSide = 0;
        state.runicSmashSeenMs = 0;
        return;
    }

    if (colossus->FindCurrentSpellBySpellId(SPELL_THORIM_RUNIC_SMASH_LEFT))
    {
        state.runicSmashSide = SPELL_THORIM_RUNIC_SMASH_LEFT;
        state.runicSmashSeenMs = state.smashScanMs;
    }
    else if (colossus->FindCurrentSpellBySpellId(SPELL_THORIM_RUNIC_SMASH_RIGHT))
    {
        state.runicSmashSide = SPELL_THORIM_RUNIC_SMASH_RIGHT;
        state.runicSmashSeenMs = state.smashScanMs;
    }
}

bool ThorimPreferredGauntletLane(PlayerbotAI* botAI, bool& useLeftLane)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->runicSmashSide)
        return false;

    useLeftLane = state->runicSmashSide == SPELL_THORIM_RUNIC_SMASH_RIGHT;
    return true;
}

bool ThorimRunicSmashImminent(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->runicSmashSeenMs)
        return false;

    return GetMSTimeDiffToNow(state->runicSmashSeenMs) < ULDUAR_THORIM_RUNIC_SMASH_LATCH_MS;
}

bool ThorimRunicSmashArmed(PlayerbotAI* botAI, Player* bot)
{
    return bot && ThorimRunicSmashImminent(botAI) && bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD &&
           PastThorimPortcullis(bot) && GetThorimSquad(botAI, bot) == ThorimSquad::Gauntlet;
}

void ThorimTickRunicSmashCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!state.runicSmashSeenMs || GetMSTimeDiffToNow(state.runicSmashSeenMs) >= ULDUAR_THORIM_RUNIC_SMASH_LATCH_MS)
        return;

    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!memberAI || !MemberCounts(member, bot->GetInstanceId()) || member->HasUnitState(UNIT_STATE_ROOT))
            continue;

        Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !member->IsMovementPreventedByCasting() ||
            cast->GetCastTimeRemaining() <= static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS))
            continue;

        ThorimMine& mine = state.mine[member->GetGUID()];
        if (mine.smashBreakMs && GetMSTimeDiffToNow(mine.smashBreakMs) < ULDUAR_THORIM_RUNIC_SMASH_BREAK_GAP_MS)
            continue;

        if (!ThorimRunicSmashArmed(memberAI, member) || !IsThorimRunicSmashDodgeDue(memberAI, member))
            continue;

        mine.smashBreakMs = getMSTime();
        memberAI->RequestSpellInterrupt();
    }
}

void ThorimTickBarrierBail(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return;

    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot) || !NearThorimEncounter(bot))
        return;

    if (!ThorimColossusShielded(ThorimBarrierBailColossus(botAI, bot)))
    {
        state.barrierBailing.erase(bot->GetGUID());
        return;
    }

    if (state.barrierBailing.count(bot->GetGUID()))
    {
        if (bot->GetHealthPct() >= ULDUAR_THORIM_BARRIER_RESUME_HEALTH_PCT)
            state.barrierBailing.erase(bot->GetGUID());

        return;
    }

    if (bot->GetHealthPct() <= ULDUAR_THORIM_BARRIER_BAIL_HEALTH_PCT)
        state.barrierBailing.insert(bot->GetGUID());
}

bool ThorimBarrierBailLatched(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimColossusShielded(ThorimBarrierBailColossus(botAI, bot)))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->barrierBailing.count(bot->GetGUID());
}

bool IsThorimRunicSmashDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    bool safeLane = false;
    if (!ThorimRunicSmashImminent(botAI) || !ThorimPreferredGauntletLane(botAI, safeLane))
        return false;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    if (GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    float const depth = ThorimHoldsCorridorPack(bot) ? ULDUAR_THORIM_RUNIC_SMASH_TANK_SLACK : 0.0f;
    if (ThorimClearOfRunicSmash(bot, safeLane, depth))
        return false;

    uint8 index = 0;
    return ThorimResolveGauntletIndex(botAI, bot, index);
}

bool ThorimRunicSmashSpotClear(PlayerbotAI* botAI, Player* bot, float x)
{
    bool safeLane = false;
    if (!ThorimRunicSmashArmed(botAI, bot) || !ThorimPreferredGauntletLane(botAI, safeLane))
        return true;

    float const depth = ThorimHoldsCorridorPack(bot) ? ULDUAR_THORIM_RUNIC_SMASH_TANK_SLACK : 0.0f;
    return ThorimRunicSmashDepth(bot, x, safeLane) >= depth;
}

Position ThorimRunicSmashDodgeSpot(Player* bot, bool safeLane, uint8 index)
{
    Position const& waypoint = GetThorimGauntletWaypoint(safeLane, index);
    if (!ThorimHoldsCorridorPack(bot))
        return waypoint;

    float const side = safeLane ? 1.0f : -1.0f;
    float x = ThorimRunicSmashClearX(bot, safeLane) + side * ULDUAR_THORIM_RUNIC_SMASH_TANK_DEPTH;
    float y = waypoint.GetPositionY();
    float z = waypoint.GetPositionZ();
    if ((x - waypoint.GetPositionX()) * side <= 0.0f ||
        !bot->GetMap()->CheckCollisionAndGetValidCoords(bot, waypoint.GetPositionX(), waypoint.GetPositionY(),
                                                        waypoint.GetPositionZ(), x, y, z) ||
        (x - waypoint.GetPositionX()) * side <= 0.0f)
        return waypoint;

    return Position(x, y, z);
}

bool ThorimRunicSmashReachHeld(PlayerbotAI* botAI, Player* bot)
{
    bool safeLane = false;
    if (!ThorimRunicSmashArmed(botAI, bot) || !PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot) ||
        !ThorimPreferredGauntletLane(botAI, safeLane) || !ThorimClearOfRunicSmash(bot, safeLane, 0.0f))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || target->GetEntry() == NPC_DARK_RUNE_ACOLYTE_G)
        return false;

    float const reach = bot->GetCombatReach() + target->GetCombatReach() + sPlayerbotAIConfig.MeleeDistance;
    float const away = bot->GetExactDist2d(target);
    if (away <= reach)
        return false;

    float const endX = target->GetPositionX() + (bot->GetPositionX() - target->GetPositionX()) * reach / away;
    return ThorimRunicSmashDepth(bot, endX, safeLane) < 0.0f;
}

bool IsThorimBarrierBailDue(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimBarrierBailLatched(botAI, bot))
        return false;

    Unit* colossus = GetThorimRunicColossus(botAI);
    return colossus && bot->GetDistance(colossus) < ULDUAR_THORIM_BARRIER_BAIL_DISTANCE;
}
}
