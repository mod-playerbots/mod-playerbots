/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MARAVALUECONTEXT_H
#define PLAYERBOTS_MARAVALUECONTEXT_H

#include "EncounterHelpers.h"
#include "Group.h"
#include "MaraShared.h"
#include "NamedObjectContext.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Value.h"
#include <vector>

class MaraudonNoxiousCloudsValue : public CalculatedValue<std::vector<Position>>
{
public:
    MaraudonNoxiousCloudsValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<Position>>(botAI, "maraudon noxious clouds", Maraudon::CLOUD_SCAN_INTERVAL)
    {
    }

protected:
    std::vector<Position> Calculate() override
    {
        // Also on the run to a fight already going (the combat engine is on, the bot not yet in combat),
        // and between kills (back on the non-combat engine for a moment, still in combat).
        if (botAI->GetState() != BOT_STATE_COMBAT && !bot->IsInCombat())
            return {};

        return EncounterHelpers::GetDynamicObjectPositions(bot, Maraudon::CLOUD_SCAN_RANGE,
                                                           Maraudon::SPELL_NOXIOUS_CLOUD);
    }
};

class MaraudonRangedDpsNearValue : public CalculatedValue<bool>
{
public:
    MaraudonRangedDpsNearValue(PlayerbotAI* botAI)
        : CalculatedValue<bool>(botAI, "maraudon ranged dps near", Maraudon::RANGED_DPS_CHECK_INTERVAL)
    {
    }

protected:
    bool Calculate() override
    {
        Group* group = bot->GetGroup();
        if (!group)
            return PlayerbotAI::IsRangedDps(bot);

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && member->IsInMap(bot) &&
                bot->GetDistance(member) <= sPlayerbotAIConfig.SightDistance && PlayerbotAI::IsRangedDps(member))
                return true;
        }

        return false;
    }
};

// Hostile mobs around that aren't in the fight yet, so a step from a sludge doesn't pull them.
class MaraudonIdleEnemiesValue : public ObjectGuidListCalculatedValue
{
public:
    MaraudonIdleEnemiesValue(PlayerbotAI* botAI)
        : ObjectGuidListCalculatedValue(botAI, "maraudon idle enemies", Maraudon::IDLE_ENEMY_SCAN_INTERVAL)
    {
    }

protected:
    GuidVector Calculate() override
    {
        GuidVector idle;
        for (ObjectGuid guid : AI_VALUE(GuidVector, "possible targets no los"))
        {
            Creature* creature = botAI->GetCreature(guid);
            if (creature && creature->IsAlive() && !creature->IsInCombat() && creature->IsHostileTo(bot))
                idle.push_back(guid);
        }

        return idle;
    }
};

class MaraudonPetHoldSinceValue : public ManualSetValue<uint32>
{
public:
    MaraudonPetHoldSinceValue(PlayerbotAI* botAI) : ManualSetValue<uint32>(botAI, 0, "maraudon pet hold since") {}
};

class VanillaDungeonMaraudonValueContext : public NamedObjectContext<UntypedValue>
{
public:
    VanillaDungeonMaraudonValueContext()
    {
        creators["maraudon noxious clouds"] = &VanillaDungeonMaraudonValueContext::noxious_clouds;
        creators["maraudon ranged dps near"] = &VanillaDungeonMaraudonValueContext::ranged_dps_near;
        creators["maraudon idle enemies"] = &VanillaDungeonMaraudonValueContext::idle_enemies;
        creators["maraudon pet hold since"] = &VanillaDungeonMaraudonValueContext::pet_hold_since;
    }

private:
    static UntypedValue* noxious_clouds(PlayerbotAI* botAI) { return new MaraudonNoxiousCloudsValue(botAI); }

    static UntypedValue* ranged_dps_near(PlayerbotAI* botAI) { return new MaraudonRangedDpsNearValue(botAI); }

    static UntypedValue* idle_enemies(PlayerbotAI* botAI) { return new MaraudonIdleEnemiesValue(botAI); }

    static UntypedValue* pet_hold_since(PlayerbotAI* botAI) { return new MaraudonPetHoldSinceValue(botAI); }
};

#endif
