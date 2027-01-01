/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxAnimus.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "Timer.h"
#include "UldTargets.h"
#include "VezaxHolds.h"
#include "VezaxMark.h"
#include "VezaxState.h"
#include <algorithm>
#include <cmath>

using namespace EncounterHelpers;

namespace UldVezax
{
namespace
{
constexpr float HALL_LIST_RADIUS = 110.0f;

bool AnimusOut(Player* bot)
{
    static RaidCreatureList hall(ULDUAR_VEZAX_ANCHOR, HALL_LIST_RADIUS, {NPC_VEZAX_SARONITE_ANIMUS});
    return !hall.All(bot, {NPC_VEZAX_SARONITE_ANIMUS}).empty();
}

uint8 MeleeLane(Player* bot)
{
    auto const ahead = [bot](Player* member)
    {
        return member->GetGUID() < bot->GetGUID() && GET_PLAYERBOT_AI(member) && !PlayerbotAI::IsRanged(member) &&
               !PlayerbotAI::IsMainTank(member);
    };
    return std::ranges::count_if(LivingRaiders(bot), ahead) % ULDUAR_VEZAX_ANIMUS_MELEE_LANES;
}

char const* RedirectSpell(Player* bot)
{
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

float MeleeHoldDistance(Player* bot, Unit* vezax)
{
    return ULDUAR_VEZAX_SHADOW_CRASH_MIN_RANGE + vezax->GetCombatReach() + bot->GetCombatReach() -
           ULDUAR_VEZAX_ANIMUS_MELEE_MARGIN;
}

std::optional<Position> AnimusMeleeSpot(Player* bot, Unit* vezax, Unit* animus)
{
    float const dx = vezax->GetPositionX() - animus->GetPositionX();
    float const dy = vezax->GetPositionY() - animus->GetPositionY();
    float const apart = std::hypot(dx, dy);
    float const acrossX = apart > 0.1f ? -dy / apart : 0.0f;
    float const acrossY = apart > 0.1f ? dx / apart : 0.0f;

    uint8 const lane = MeleeLane(bot);
    float const side = lane % 2 ? ULDUAR_VEZAX_ANIMUS_MELEE_SPREAD : -ULDUAR_VEZAX_ANIMUS_MELEE_SPREAD;
    float const holdVezax = MeleeHoldDistance(bot, vezax);
    float const holdAnimus = bot->GetMeleeRange(animus) - 1.0f;
    for (int steps = (lane + 1) / 2; steps >= 0; --steps)
    {
        Position const spot((animus->GetPositionX() + vezax->GetPositionX()) / 2.0f + acrossX * side * steps,
                            (animus->GetPositionY() + vezax->GetPositionY()) / 2.0f + acrossY * side * steps,
                            (animus->GetPositionZ() + vezax->GetPositionZ()) / 2.0f);
        if (spot.GetExactDist2d(vezax) > holdVezax || spot.GetExactDist2d(animus) > holdAnimus)
            continue;

        return spot;
    }

    return std::nullopt;
}
}

void UpdateAnimusLead(VezaxState& state, Player* bot)
{
    if (!state.animusSummoned || state.animusJoined)
        return;

    PlayerbotAI* botAI = AiOf(bot);
    Unit* animus = state.animus ? botAI->GetUnit(state.animus) : GetUldUnitByEntry(botAI, NPC_VEZAX_SARONITE_ANIMUS);
    if (animus)
        state.animus = animus->GetGUID();

    bool const held = TankHasHeldBoss(bot, animus, state.animusHold, ULDUAR_VEZAX_ANIMUS_TANK_LEAD_MS);
    if (!held && getMSTimeDiff(state.animusSummonMs, getMSTime()) < ULDUAR_VEZAX_ANIMUS_HOLD_CAP_MS)
        return;

    state.animusJoined = true;
}

bool AnimusDue(Player* bot)
{
    return HardModePending(bot) && StateOf(bot).vaporSummons >= ULDUAR_VEZAX_REDIRECT_SAVE_SUMMON;
}

bool AnimusPhase(Player* bot)
{
    Unit* vezax = ViewOf(bot).vezax;
    return vezax && HardMode(bot) && vezax->HasAura(SPELL_VEZAX_SARONITE_BARRIER);
}

bool AnimusIsOn(Player* bot)
{
    return std::ranges::any_of(bot->getAttackers(),
                               [bot](Unit* attacker)
                               {
                                   return attacker->GetEntry() == NPC_VEZAX_SARONITE_ANIMUS &&
                                          attacker->GetVictim() == bot;
                               });
}

bool AnimusOffAnchor(Player* bot)
{
    Unit* animus = AnimusTarget(bot);
    return animus && animus->GetExactDist2d(ULDUAR_VEZAX_ANCHOR) >
                         bot->GetMeleeRange(animus) + ULDUAR_VEZAX_TANK_SLOT_TOLERANCE;
}

Unit* AnimusToSwitchTo(Player* bot)
{
    VezaxView const& view = ViewOf(bot);
    if (!view.engaged || !HardMode(bot) || AnimusTarget(bot) || !AnimusOut(bot))
        return nullptr;

    VezaxState const& state = StateOf(bot);
    return view.tank || RedirectSpell(bot) || !state.animusSummoned || state.animusJoined
               ? GetUldUnitByEntry(AiOf(bot), NPC_VEZAX_SARONITE_ANIMUS)
               : nullptr;
}

bool AttackAnimus(RaidTankAction& act, Player* bot)
{
    Unit* animus = AnimusToSwitchTo(bot);
    return animus && act.Attack(animus);
}

Player* AnimusRedirectTank(Player* bot)
{
    char const* redirect = RedirectSpell(bot);
    if (!redirect || !ViewOf(bot).engaged || !HardMode(bot) || !AnimusTarget(bot))
        return nullptr;

    VezaxState const& state = StateOf(bot);
    if (!state.animusSummoned ||
        getMSTimeDiff(state.animusSummonMs, getMSTime()) >= ULDUAR_VEZAX_ANIMUS_REDIRECT_MS)
        return nullptr;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || mainTank == bot ||
        (bot->getClass() == CLASS_ROGUE && bot->GetExactDist(mainTank) > ULDUAR_VEZAX_TRICKS_RANGE))
        return nullptr;

    return AiOf(bot)->CanCastSpell(redirect, mainTank) ? mainTank : nullptr;
}

bool RedirectAnimus(Player* bot)
{
    Player* mainTank = AnimusRedirectTank(bot);
    return mainTank && AiOf(bot)->CastSpell(RedirectSpell(bot), mainTank);
}

Player* TankToBringAnimusTo(Player* bot)
{
    if (ViewOf(bot).tank || !AnimusIsOn(bot))
        return nullptr;

    Player* mainTank = GetGroupMainTank(bot);
    return mainTank && mainTank != bot && bot->GetExactDist2d(mainTank) > ULDUAR_VEZAX_ANIMUS_BRING_BACK_RADIUS
               ? mainTank
               : nullptr;
}

bool BringAnimusBack(RaidWalkAction& walker, Player* bot)
{
    Player* mainTank = TankToBringAnimusTo(bot);
    return mainTank && GoTo(walker, bot, mainTank->GetPosition());
}

bool AnimusMeleeSpotDue(Player* bot)
{
    VezaxView const& view = ViewOf(bot);
    return !view.ranged && !view.mainTank && AnimusTarget(bot) && AnimusPhase(bot) &&
           bot->GetExactDist(view.vezax) > MeleeHoldDistance(bot, view.vezax);
}

bool WalkToAnimusMeleeSpot(RaidWalkAction& walker, Player* bot)
{
    if (!AnimusMeleeSpotDue(bot))
        return false;

    std::optional<Position> const spot = AnimusMeleeSpot(bot, ViewOf(bot).vezax, AnimusTarget(bot));
    return spot && !WalkMeetsMark(bot, *spot) && GoTo(walker, bot, *spot);
}
}
