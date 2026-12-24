/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTremor.h"

#include "InstanceScript.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "UldEncounterGate.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldFreya
{
bool IsFreyaGroundTremorCasting(Unit* boss)
{
    if (!boss || !boss->HasUnitState(UNIT_STATE_CASTING))
        return false;

    Spell* spell = boss->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        return false;

    return spell->m_spellInfo->Id == SPELL_FREYA_GROUND_TREMOR_10 ||
           spell->m_spellInfo->Id == SPELL_FREYA_GROUND_TREMOR_25;
}

Unit* GetFreyaGroundTremorCaster(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    InstanceScript* instance = bot && bot->GetMapId() == ULDUAR_MAP_ID ? bot->GetInstanceScript() : nullptr;
    if (instance && !IsFreyaGroundTremorCasting(instance->GetCreature(ULD_BOSS_FREYA)))
        return nullptr;

    Unit* boss = GetFreyaBossByEntry(botAI);
    return IsFreyaGroundTremorCasting(boss) ? boss : nullptr;
}

bool IsFreyaGroundTremorHoldDue(PlayerbotAI* botAI, Player* bot)
{
    if (!bot->HasUnitState(UNIT_STATE_CASTING) || IsFreyaArmyChanneling(bot))
        return false;

    return GetFreyaGroundTremorCaster(botAI) != nullptr;
}
}
