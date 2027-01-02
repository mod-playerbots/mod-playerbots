/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrVortex.h"

#include <algorithm>

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidDefensive.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "TwinValkyrState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr uint32 TWIN_NITRO_SPARE_MS = 1500;

Spell* RunningVortex(PlayerbotAI* botAI, TwinValkyrState const& state, Creature*& twin)
{
    twin = nullptr;
    if (state.vortex == TwinColour::None)
        return nullptr;

    bool const light = state.vortex == TwinColour::Light;
    twin = ResolveAlive(botAI, light ? state.fjola : state.eydis);
    return twin ? twin->FindCurrentSpellBySpellId(
                      sSpellMgr->GetSpellIdForDifficulty(light ? SPELL_LIGHT_VORTEX : SPELL_DARK_VORTEX, twin))
                : nullptr;
}

bool VortexHit(PlayerbotAI* botAI, TwinValkyrState const& state, RaidPredictedHit& hit)
{
    Creature* twin = nullptr;
    Spell* spell = RunningVortex(botAI, state, twin);
    SpellInfo const* info = spell ? spell->GetSpellInfo() : nullptr;
    if (!info)
        return false;

    SpellEffectInfo const& periodic = info->Effects[EFFECT_0];
    int32 const period = periodic.Amplitude;
    int32 const channelMs = info->GetDuration();
    SpellInfo const* tick =
        sSpellMgr->GetSpellInfo(sSpellMgr->GetSpellIdForDifficulty(periodic.TriggerSpell, twin));
    if (period <= 0 || channelMs < period || !tick)
        return false;

    uint32 const ticks = static_cast<uint32>(channelMs / period);
    uint32 const perTick = static_cast<uint32>(
        std::max(tick->Effects[EFFECT_0].BasePoints + (tick->Effects[EFFECT_0].DieSides + 1) / 2, 0));

    uint32 const now = getMSTime();
    int32 const left = std::max(spell->GetCastTimeRemaining(), 0);
    uint32 channelStart = now + static_cast<uint32>(left);
    uint32 ticksLeft = ticks;
    if (spell->getState() != SPELL_STATE_PREPARING)
    {
        int32 const elapsed = std::max(channelMs - left, 0);
        channelStart = now - static_cast<uint32>(elapsed);
        ticksLeft -= std::min(ticks, static_cast<uint32>(elapsed / period));
    }

    hit = RaidPredictedHit();
    hit.startMs = channelStart + static_cast<uint32>(period);
    hit.durationMs = (ticks - 1) * static_cast<uint32>(period);
    hit.damage = perTick * ticksLeft;
    hit.school = info->GetSchoolMask();
    return true;
}
}

bool VortexWalkFits(PlayerbotAI* botAI, TwinValkyrState const& state, float walk)
{
    Creature* twin = nullptr;
    Spell* spell = RunningVortex(botAI, state, twin);
    if (!spell || spell->getState() != SPELL_STATE_PREPARING)
        return false;

    float const speed = std::max(botAI->GetBot()->GetSpeed(MOVE_RUN), 1.0f);
    uint32 const walkMs = static_cast<uint32>(walk / speed * IN_MILLISECONDS);
    return walkMs + TWIN_NITRO_SPARE_MS <= static_cast<uint32>(std::max(spell->GetCastTimeRemaining(), 0));
}

bool GetTwinVortexHit(PlayerbotAI* botAI, RaidPredictedHit& hit)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    return state && state->vortex != TwinColour::None && EssenceOf(botAI->GetBot()) != state->vortex &&
           VortexHit(botAI, *state, hit);
}
}
