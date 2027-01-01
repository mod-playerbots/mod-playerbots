/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironState.h"
#include "ScriptMgr.h"
#include "SpellInfo.h"
#include "Unit.h"

using namespace UldMimiron;

namespace
{
class MimironWaterSprayListenerScript : public AllSpellScript
{
public:
    MimironWaterSprayListenerScript() : AllSpellScript("MimironWaterSprayListenerScript") {}

    void OnSpellCast(Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (caster && caster->GetInstanceId() && spellInfo && spellInfo->Id == SPELL_MIMIRON_WATER_SPRAY &&
            caster->GetEntry() == NPC_EMERGENCY_FIRE_BOT)
            NoteMimironSpray(caster);
    }
};
}

void AddSC_MimironBotScripts() { new MimironWaterSprayListenerScript(); }
