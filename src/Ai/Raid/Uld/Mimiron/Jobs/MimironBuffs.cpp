/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironBuffs.h"

#include "BossAuraTriggers.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldHardMode.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
Player* GetMimironFrostResistancePaladin(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !IsMimironHardModeActive(botAI) || !IsMimironPhase3(botAI))
        return nullptr;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* fire = nullptr;
    Player* firstAlive = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->getClass() != CLASS_PALADIN)
            continue;

        if (!firstAlive && member->IsAlive())
            firstAlive = member;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!fire && memberAI && memberAI->HasStrategy("rfire", BotState::BOT_STATE_COMBAT))
            fire = member;
    }

    if (!fire)
        fire = firstAlive;

    static uint32 const ranks[] = {SPELL_FROST_RESISTANCE_AURA_RANK_5, SPELL_FROST_RESISTANCE_AURA_RANK_4,
                                   SPELL_FROST_RESISTANCE_AURA_RANK_3, SPELL_FROST_RESISTANCE_AURA_RANK_2,
                                   SPELL_FROST_RESISTANCE_AURA_RANK_1};

    Player* tank = nullptr;
    Player* dps = nullptr;
    Player* healer = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == fire || !member->IsAlive() || member->getClass() != CLASS_PALADIN ||
            member->GetMapId() != bot->GetMapId() || !GET_PLAYERBOT_AI(member))
            continue;

        bool knows = false;
        for (uint32 rank : ranks)
            if (member->HasActiveSpell(rank))
            {
                knows = true;
                break;
            }

        if (!knows)
            continue;

        if (PlayerbotAI::IsTank(member))
        {
            if (!tank)
                tank = member;
        }
        else if (PlayerbotAI::IsHeal(member))
        {
            if (!healer)
                healer = member;
        }
        else if (!dps)
        {
            dps = member;
        }
    }

    if (tank)
        return tank;

    return dps ? dps : healer;
}

bool IsMimironFrostResistanceDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || botAI->HasAura("frost resistance aura", bot))
        return false;

    return GetMimironFrostResistancePaladin(botAI, bot) == bot;
}
}
