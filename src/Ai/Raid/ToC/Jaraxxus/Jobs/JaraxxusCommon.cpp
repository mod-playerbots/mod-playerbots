/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusCommon.h"

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "JaraxxusState.h"
#include "Unit.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
Creature* ResolveAlive(Player* bot, ObjectGuid guid)
{
    Map* map = bot->FindMap();
    Creature* creature = map ? map->GetCreature(guid) : nullptr;
    return creature && creature->IsAlive() ? creature : nullptr;
}

Creature* FirstAlive(Player* bot, std::vector<ObjectGuid> const& guids)
{
    for (ObjectGuid guid : guids)
        if (Creature* creature = ResolveAlive(bot, guid))
            return creature;

    return nullptr;
}

Unit* FindJaraxxus(Player* bot)
{
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return nullptr;

    for (ObjectGuid guid : scan->bosses)
    {
        Creature* boss = ResolveAlive(bot, guid);
        if (boss && !boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
            return boss;
    }

    return nullptr;
}

std::vector<Player*> AliveMembersOnMap(Player* bot)
{
    std::vector<Player*> members;
    Group* group = bot->GetGroup();
    if (!group)
    {
        if (bot->IsAlive())
            members.push_back(bot);

        return members;
    }

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInMap(bot))
            members.push_back(member);
    }

    return members;
}

bool IsEmptyPosition(Position const& position) { return !position.GetPositionX() && !position.GetPositionY(); }

Unit* GetJaraxxus(PlayerbotAI* botAI) { return botAI ? FindJaraxxus(botAI->GetBot()) : nullptr; }

bool HasIncinerateFlesh(Unit* unit)
{
    return unit && unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_INCINERATE_FLESH, unit));
}

bool IsLegionFlameCarrier(Unit* unit)
{
    return unit && (unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_LEGION_FLAME, unit)) ||
                    unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_LEGION_FLAME_TRAIL, unit)));
}

bool HasMistressKiss(Unit* unit)
{
    return unit && unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_MISTRESS_KISS, unit));
}

bool IsJaraxxusAdd(Unit* unit)
{
    Creature* creature = unit ? unit->ToCreature() : nullptr;
    if (!creature)
        return false;

    switch (static_cast<ToCNpcs>(creature->GetEntry()))
    {
        case ToCNpcs::NPC_NETHER_PORTAL:
        case ToCNpcs::NPC_INFERNAL_VOLCANO:
        case ToCNpcs::NPC_MISTRESS_OF_PAIN:
        case ToCNpcs::NPC_FEL_INFERNAL:
            return true;
        default:
            return false;
    }
}

bool JaraxxusSpellHasCastTime(PlayerbotAI* botAI, std::string const& spell, bool withChannels)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return false;

    if (info->IsChanneled())
        return withChannels;

    return info->CalcCastTime(botAI->GetBot()) > 0;
}
}
