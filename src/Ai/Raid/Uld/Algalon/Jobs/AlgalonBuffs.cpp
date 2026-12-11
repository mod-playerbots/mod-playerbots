/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBuffs.h"

#include <algorithm>
#include <cstring>
#include <tuple>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonState.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "SpellAuras.h"

namespace UldAlgalon
{
namespace
{
bool JudgedByOther(Creature* boss, uint32 judgement, ObjectGuid const& judge)
{
    auto const range = boss->GetAppliedAuras().equal_range(judgement);
    return std::any_of(range.first, range.second,
                       [&](auto const& applied) { return applied.second->GetBase()->GetCasterGUID() != judge; });
}
}

Player* ElectShadowAuraPaladin(Group* group, ObjectGuid const& current)
{
    Player* kept = nullptr;
    Player* ready = nullptr;
    Player* lowest = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !InFight(member) || member->getClass() != CLASS_PALADIN ||
            !member->HasActiveSpell(SPELL_ALGALON_AURA_MASTERY) ||
            !memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", "shadow resistance aura")->Get())
            continue;

        if (member->GetGUID() == current)
            kept = member;

        if (!lowest || member->GetGUID() < lowest->GetGUID())
            lowest = member;

        if (!member->GetSpellHistory()->HasCooldown(SPELL_ALGALON_AURA_MASTERY) &&
            (!ready || member->GetGUID() < ready->GetGUID()))
            ready = member;
    }

    if (kept && (kept->HasAura(SPELL_ALGALON_AURA_MASTERY) ||
                 !kept->GetSpellHistory()->HasCooldown(SPELL_ALGALON_AURA_MASTERY)))
        return kept;

    if (ready)
        return ready;

    return kept ? kept : lowest;
}

Player* ElectFireTotemShaman(Group* group, ObjectGuid const& current)
{
    static char const* const waters[] = {"mana spring", "healing stream", "cleansing"};
    std::vector<std::pair<Player*, char const*>> shamans;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !InFight(member) || member->getClass() != CLASS_SHAMAN ||
            !memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", "fire resistance totem")->Get())
            continue;

        for (char const* water : waters)
        {
            if (memberAI->HasStrategy(water, BOT_STATE_COMBAT))
            {
                shamans.emplace_back(member, water);
                break;
            }
        }
    }

    Player* best = nullptr;
    for (auto const& [shaman, water] : shamans)
    {
        bool const duplicate = std::any_of(shamans.begin(), shamans.end(), [&](auto const& other)
                                           { return other.first != shaman && std::strcmp(other.second, water) == 0; });
        if (!duplicate)
            continue;

        if (shaman->GetGUID() == current)
            return shaman;

        auto const rank = [](Player* candidate)
        { return std::make_pair(PlayerbotAI::IsHeal(candidate), candidate->GetGUID()); };
        if (!best || rank(shaman) < rank(best))
            best = shaman;
    }

    return best;
}

Player* ElectLightJudge(Group* group, Creature* boss, ObjectGuid const& current)
{
    Player* best = nullptr;
    uint32 judges = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !InFight(member) || member->getClass() != CLASS_PALADIN)
            continue;

        if (PlayerbotAI::IsHeal(member))
            return nullptr;

        if (!memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", "judgement of light")->Get())
            continue;

        ++judges;
        auto const rank = [&current](Player* candidate)
        {
            ObjectGuid const guid = candidate->GetGUID();
            return std::make_tuple(guid != current, PlayerbotAI::IsTank(candidate), guid);
        };
        if (!best || rank(member) < rank(best))
            best = member;
    }

    if (!best || JudgedByOther(boss, SPELL_ALGALON_JUDGEMENT_OF_LIGHT, best->GetGUID()))
        return nullptr;

    return judges > 1 || JudgedByOther(boss, SPELL_ALGALON_JUDGEMENT_OF_WISDOM, best->GetGUID()) ? best : nullptr;
}

bool IsAlgalonShadowAuraPaladin(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->shadowAuraPaladin == bot->GetGUID();
}

bool IsAlgalonFireTotemShaman(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->fireTotemShaman == bot->GetGUID();
}

bool IsAlgalonLightJudge(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->lightJudge == bot->GetGUID();
}

bool IsAlgalonShadowAuraDue(PlayerbotAI* botAI, Player* bot)
{
    return IsAlgalonShadowAuraPaladin(bot) && AlgalonInPhaseOne(botAI) &&
           !botAI->HasAura("shadow resistance aura", bot, false, true) &&
           botAI->CanCastSpell("shadow resistance aura", bot);
}

bool IsAlgalonFireTotemDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    return IsAlgalonFireTotemShaman(bot) && !IsAlgalonPhased(bot) && !AlgalonBigBangCasting(botAI) &&
           !AI_VALUE2(bool, "has totem", "fire resistance totem") && botAI->CanCastSpell("fire resistance totem", bot);
}

bool IsAlgalonLightJudgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsAlgalonLightJudge(bot) || IsAlgalonPhased(bot))
        return false;

    Unit* boss = GetAlgalon(botAI);
    return boss && botAI->CanCastSpell("judgement of light", boss);
}
}
