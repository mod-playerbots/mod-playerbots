/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrLust.h"

#include <algorithm>

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "ToCSharedHelpers.h"
#include "TwinValkyrState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr uint32 TWIN_LUST_GRACE_MS = 10000;
constexpr uint32 SPELL_BLOODLUST = 2825;
constexpr uint32 SPELL_HEROISM = 32182;
constexpr uint32 SPELL_SATED = 57724;
constexpr uint32 SPELL_EXHAUSTION = 57723;
constexpr int32 TWIN_LUST_UP_LEFT_MS = 10000;

bool HasLust(Player* bot) { return bot->HasAura(SPELL_BLOODLUST) || bot->HasAura(SPELL_HEROISM); }

bool IsSated(Player* member) { return member->HasAura(SPELL_SATED) || member->HasAura(SPELL_EXHAUSTION); }

bool LustLasts(Player* member)
{
    for (uint32 const spellId : {SPELL_BLOODLUST, SPELL_HEROISM})
    {
        Aura const* aura = member->GetAura(spellId);
        if (aura && aura->GetDuration() >= TWIN_LUST_UP_LEFT_MS)
            return true;
    }

    return false;
}

bool LustOffCooldown(Player* member)
{
    if (member->getClass() != CLASS_SHAMAN)
        return false;

    for (uint32 const spellId : {SPELL_BLOODLUST, SPELL_HEROISM})
        if (member->HasSpell(spellId) && !member->GetSpellHistory()->HasCooldown(spellId))
            return true;

    return false;
}

enum class SatedSince : uint8
{
    None,
    ThisPull,
    Before
};

SatedSince SatedOf(Player* bot, uint32 pullMs, uint32 now)
{
    for (uint32 const spellId : {SPELL_SATED, SPELL_EXHAUSTION})
    {
        Aura const* aura = bot->GetAura(spellId);
        if (!aura)
            continue;

        uint32 const elapsed = static_cast<uint32>(std::max(aura->GetMaxDuration() - aura->GetDuration(), 0));
        return elapsed <= getMSTimeDiff(pullMs, now) ? SatedSince::ThisPull : SatedSince::Before;
    }

    return SatedSince::None;
}

bool LustReady(Player* bot)
{
    thread_local ToCGroupMemo<bool> lustReady;
    return lustReady.Get(bot, [bot](bool& ready)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return;

        for (GroupReference* ref = group->GetFirstMember(); ref && !ready; ref = ref->next())
        {
            Player* member = ref->GetSource();
            ready = member && member->IsAlive() && member->IsInMap(bot) && LustOffCooldown(member);
        }
    });
}
}

bool TwinValkyrLustWindowOpen(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    return state && state->pull.lustOpen;
}

bool TwinValkyrBurstHeld(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state || !state->pull.engaged)
        return false;

    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();
    SatedSince const sated = SatedOf(bot, state->pull.startMs, now);
    if (HasLust(bot) || sated == SatedSince::ThisPull)
        return false;

    if (!state->pull.lustOpen)
        return true;

    if (sated == SatedSince::Before || !LustReady(bot))
        return false;

    return getMSTimeDiff(state->pull.lustOpenMs, now) < TWIN_LUST_GRACE_MS;
}

bool TwinValkyrLustAtHand(Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return false;

    uint32 living = 0;
    uint32 lasting = 0;
    uint32 unsated = 0;
    bool castable = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        bool const sated = IsSated(member);
        ++living;
        lasting += LustLasts(member) ? 1 : 0;
        unsated += sated ? 0 : 1;
        castable = castable || (!sated && LustOffCooldown(member));
    }

    return 2 * lasting > living || (castable && 2 * unsated > living);
}
}
