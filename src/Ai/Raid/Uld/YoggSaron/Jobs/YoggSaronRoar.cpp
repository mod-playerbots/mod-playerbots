/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronRoar.h"
#include "Playerbots.h"
#include "Spell.h"
#include "UldHardMode.h"
#include "YoggSaronBeacon.h"
#include <algorithm>
#include <limits>
#include <tuple>

namespace UldYoggSaron
{
namespace
{
uint32 MsToRoar(YoggSaronEncounterState const& state, uint32 now)
{
    if (!state.phase3StartMs)
        return std::numeric_limits<uint32>::max();

    uint32 const next = state.lastRoarMs ? state.lastRoarMs + ULDUAR_YOGG_SARON_ROAR_PERIOD_MS
                                         : state.phase3StartMs + ULDUAR_YOGG_SARON_ROAR_FIRST_MS;
    return next > now ? next - now : 0;
}

Spell* RoarOf(Creature* yogg)
{
    Spell* cast = yogg ? yogg->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return cast && cast->m_spellInfo->Id == SPELL_DEAFENING_ROAR ? cast : nullptr;
}

YoggSaronEncounterState const* StateBeforeRoar(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->roarExpected ? state : nullptr;
}

bool ConcentrationUp(Player* bot) { return bot->HasAura(SPELL_CONCENTRATION_AURA, bot->GetGUID()); }
}

bool YoggSaronRoarExpected(Player* bot) { return StateBeforeRoar(bot) != nullptr; }

bool YoggSaronRoarCasting(Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    return yogg && yogg->HasUnitState(UNIT_STATE_CASTING) && RoarOf(yogg);
}

Player* YoggSaronRoarPaladin(Player* bot)
{
    YoggSaronEncounterState const* state = StateBeforeRoar(bot);
    if (!state || !bot->GetGroup())
        return nullptr;

    uint32 const msToRoar = YoggSaronRoarCasting(bot) ? 0 : MsToRoar(*state, getMSTime());
    return Lowest(
        LivingRaiders(bot),
        [](Player* member)
        {
            return IsYoggSaronBot(member) && member->getClass() == CLASS_PALADIN && OnPlatformLevel(member) &&
                   member->HasSpell(SPELL_AURA_MASTERY) && member->HasSpell(SPELL_CONCENTRATION_AURA);
        },
        [msToRoar](Player* member)
        {
            return std::make_tuple(member->GetSpellHistory()->GetRemainingCooldown(SPELL_AURA_MASTERY) > msToRoar,
                                   YoggSaronBeaconDragging(member) || YoggSaronBeaconReturning(member),
                                   !ConcentrationUp(member), member->GetGUID());
        });
}

bool YoggSaronRoarAuraHeld(Player* bot)
{
    YoggSaronEncounterState const* state = bot->getClass() == CLASS_PALADIN ? StateBeforeRoar(bot) : nullptr;
    if (!state)
        return false;

    if (bot->HasAura(SPELL_AURA_MASTERY, bot->GetGUID()))
        return true;

    uint32 const now = getMSTime();
    bool const claimed = state->lastRoarMs && state->roarClaimKey == state->lastRoarMs &&
                         getMSTimeDiff(state->lastRoarMs, now) < ULDUAR_YOGG_SARON_ROAR_PERIOD_MS / 2;
    if (YoggSaronRoarCasting(bot) ? claimed : MsToRoar(*state, now) > ULDUAR_YOGG_SARON_ROAR_PRESWITCH_MS)
        return false;

    return YoggSaronRoarPaladin(bot) == bot;
}

void YoggSaronTickRoar(YoggSaronEncounterState& state, Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN)
        return;

    state.roarExpected = bot->GetMap()->Is25ManRaid() && YoggSaronInPhase3(bot) &&
                         YoggKeepersFreedCount(AiOf(bot)) < ULDUAR_YOGG_SARON_KEEPER_COUNT;
    if (!state.roarExpected)
        return;

    uint32 const now = getMSTime();
    if (!state.phase3StartMs)
        state.phase3StartMs = now;

    Spell* cast = RoarOf(LivingYogg(bot));
    if (!cast)
        return;

    uint32 const start = now - static_cast<uint32>(std::max(0, cast->GetCastTime() - cast->GetCastTimeRemaining()));
    // Signed on purpose: a start a few ms early wraps getMSTimeDiff and lets a second paladin press.
    int32 const sinceLast = static_cast<int32>(start - state.lastRoarMs);
    if (!state.lastRoarMs || sinceLast > static_cast<int32>(ULDUAR_YOGG_SARON_ROAR_PERIOD_MS / 2))
        state.lastRoarMs = start;
}

bool RoarAuraDue(Player* bot)
{
    return YoggSaronRoarAuraHeld(bot) && !ConcentrationUp(bot) && AiOf(bot)->CanCastSpell("concentration aura", bot);
}

bool CastRoarAura(Player* bot) { return AiOf(bot)->CastSpell("concentration aura", bot); }

bool RoarMasteryDue(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && YoggSaronRoarExpected(bot) && YoggSaronRoarCasting(bot) &&
           ConcentrationUp(bot) && AiOf(bot)->CanCastSpell("aura mastery", bot);
}

bool PressRoarMastery(Player* bot)
{
    return ConcentrationUp(bot) && ClaimYoggSaronRoar(bot) && AiOf(bot)->CastSpell("aura mastery", bot);
}
}
