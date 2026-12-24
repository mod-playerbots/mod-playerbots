/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrCover.h"

#include <algorithm>
#include <vector>

#include "BossAuraTriggers.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "TwinValkyrSoakPlanner.h"
#include "TwinValkyrState.h"

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_COVER_LEAD_S = 2.0f;
constexpr float TWIN_COVER_REACH = 4.0f;
constexpr size_t TWIN_COVER_MIN_STACK = 3;
constexpr float TWIN_SACRIFICE_MIN_PCT = 50.0f;
constexpr uint32 SPELL_AURA_MASTERY = 31821;
constexpr uint32 SPELL_DIVINE_SACRIFICE = 64205;
constexpr uint32 SPELL_DIVINE_GUARDIAN = 70940;

TwinValkyrSoakPlanner::Point PointOf(Position const& position)
{
    return {position.GetPositionX(), position.GetPositionY()};
}

bool SoakersCover(TwinValkyrState const& state, Player* bot, TwinColour harmful)
{
    if (state.vortex != TwinColour::None)
        return false;

    for (ObjectGuid const& guid : state.soakers)
    {
        Player* soaker = ObjectAccessor::GetPlayer(*bot, guid);
        if (soaker && soaker->IsAlive() && soaker->IsInMap(bot) && EssenceOf(soaker) == harmful)
            return true;
    }

    return false;
}

bool ReachesStack(TwinOrb const& orb, std::vector<TwinValkyrSoakPlanner::Point> const& stack)
{
    float const flight = orb.position.GetExactDist2d(orb.destination);
    if (stack.empty() || orb.speed <= 0.0f || flight <= 0.0f)
        return false;

    float const part = std::min(flight, orb.speed * TWIN_COVER_LEAD_S) / flight;
    TwinValkyrSoakPlanner::Point const from = PointOf(orb.position);
    TwinValkyrSoakPlanner::Point const to{from.x + (orb.destination.GetPositionX() - from.x) * part,
                                          from.y + (orb.destination.GetPositionY() - from.y) * part};
    size_t const hit = static_cast<size_t>(
        std::count_if(stack.begin(), stack.end(), [&](TwinValkyrSoakPlanner::Point member)
                      { return TwinValkyrSoakPlanner::SegmentGap(member, from, to) <= TWIN_COVER_REACH; }));
    return hit >= std::min(TWIN_COVER_MIN_STACK, stack.size());
}

bool HoldsResistAura(Player* bot, TwinColour orbs)
{
    uint32 const aura =
        orbs == TwinColour::Light ? SPELL_FIRE_RESISTANCE_AURA_RANK_1 : SPELL_SHADOW_RESISTANCE_AURA_RANK_1;
    return bot->GetAuraOfRankedSpell(aura, bot->GetGUID()) != nullptr;
}

bool SacrificeUp(Player* member)
{
    return member->HasAura(SPELL_DIVINE_GUARDIAN) || member->HasAura(SPELL_DIVINE_SACRIFICE);
}

bool SacrificeReady(Player* member)
{
    return member->IsAlive() && member->getClass() == CLASS_PALADIN && GET_PLAYERBOT_AI(member) &&
           member->HasSpell(SPELL_DIVINE_SACRIFICE) &&
           !member->GetSpellHistory()->HasCooldown(SPELL_DIVINE_SACRIFICE) && RaidHasDivineGuardian(member) &&
           member->GetHealthPct() >= TWIN_SACRIFICE_MIN_PCT;
}

bool SacrificeTurn(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return !SacrificeUp(bot) && SacrificeReady(bot);

    Player* pick = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInMap(bot))
            continue;

        if (member->IsAlive() && SacrificeUp(member))
            return false;

        if (SacrificeReady(member) && (!pick || member->GetGUID() < pick->GetGUID()))
            pick = member;
    }

    return pick == bot;
}
}

void UpdateOrbCover(TwinValkyrState& state, Player* bot)
{
    state.coverDue = TwinColour::None;
    TwinColour const harmful = state.pull.engaged ? OtherColour(state.pull.raid) : TwinColour::None;
    TwinColour const window =
        harmful != TwinColour::None && !SoakersCover(state, bot, harmful) ? harmful : TwinColour::None;
    if (window == TwinColour::None)
        return;

    std::vector<TwinValkyrSoakPlanner::Point> stack;
    for (auto const& [guid, stand] : state.stands)
    {
        if (stand.role != TwinStandRole::Stack)
            continue;

        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        if (member && member->IsAlive() && member->IsInMap(bot))
            stack.push_back(PointOf(member->GetPosition()));
    }

    for (TwinOrb const& orb : state.orbs)
    {
        if (orb.colour == window && ReachesStack(orb, stack))
        {
            state.coverDue = window;
            return;
        }
    }
}

char const* TwinOrbCoverSpell(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    TwinValkyrState const* state = bot ? StateOf(botAI) : nullptr;
    if (!state || state->coverDue == TwinColour::None || bot->getClass() != CLASS_PALADIN || !bot->IsAlive())
        return nullptr;

    if (HoldsResistAura(bot, state->coverDue) && !bot->HasAura(SPELL_AURA_MASTERY) &&
        botAI->CanCastSpell("aura mastery", bot))
        return "aura mastery";

    if (SacrificeTurn(bot) && botAI->CanCastSpell("divine sacrifice", bot))
        return "divine sacrifice";

    return nullptr;
}

bool TwinValkyrOrbCoverHeld(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    return state && state->pull.engaged;
}
}
