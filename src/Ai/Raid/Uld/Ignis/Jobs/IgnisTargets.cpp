/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisTargets.h"

#include <vector>

#include "Creature.h"
#include "IgnisCommon.h"
#include "IgnisKite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Unit.h"

namespace UldIgnis
{
static int32 GetIgnisBrittleTimeLeft(Unit* construct)
{
    if (!construct)
        return 0;

    if (Aura* brittle = construct->GetAura(SPELL_IGNIS_BRITTLE_10))
        return brittle->GetDuration();

    if (Aura* brittle = construct->GetAura(SPELL_IGNIS_BRITTLE_25))
        return brittle->GetDuration();

    return 0;
}

Unit* GetIgnisBrittleConstruct(PlayerbotAI* botAI)
{
    std::vector<Creature*> constructs;
    CollectIgnisRoomCreatures(botAI->GetBot(), NPC_IGNIS_IRON_CONSTRUCT, constructs);

    Unit* best = nullptr;
    for (Creature* construct : constructs)
    {
        if (!IsIgnisConstructActivated(construct) || !IsIgnisConstructBrittle(construct))
            continue;

        if (!best || construct->GetGUID() < best->GetGUID())
            best = construct;
    }

    return best;
}

bool IsIgnisBrittleAttackDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    if (!IsIgnisEngaged(botAI))
        return false;

    Unit* construct = GetIgnisBrittleConstruct(botAI);
    if (!construct)
        return false;

    if (!PlayerbotAI::IsRanged(bot) &&
        GetIgnisBrittleTimeLeft(construct) > static_cast<int32>(ULDUAR_IGNIS_BRITTLE_MELEE_FALLBACK_MS))
        return false;

    return true;
}

bool IsIgnisBossAttackDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetEngagedIgnis(botAI);
    if (!boss)
        return false;

    if (GetIgnisHeldConstruct(botAI, bot))
        return false;

    AiObjectContext* context = botAI->GetAiObjectContext();
    if (AI_VALUE(Unit*, "current target") == boss)
        return false;

    return !IsIgnisBrittleAttackDue(botAI, bot);
}
}
