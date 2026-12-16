/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLVALUECONTEXT_H
#define PLAYERBOTS_BWLVALUECONTEXT_H

#include "BWLHelpers.h"
#include "NamedObjectContext.h"
#include "Value.h"
#include <vector>

// The owner of each Wyrmguard in combat, from the tank value. Triggers, multipliers and target exclusions read it.
class BwlWyrmguardOwnersValue : public CalculatedValue<std::vector<BlackwingLairHelpers::WyrmguardOwnerGuids>>
{
public:
    BwlWyrmguardOwnersValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<BlackwingLairHelpers::WyrmguardOwnerGuids>>(
              botAI, "bwl wyrmguard owners", BlackwingLairHelpers::WYRMGUARD_OWNERS_INTERVAL_MS)
    {
    }

protected:
    std::vector<BlackwingLairHelpers::WyrmguardOwnerGuids> Calculate() override
    {
        return BlackwingLairHelpers::CalculateWyrmguardOwners(botAI);
    }
};

// The bot tanks in the module's order, the main tank first. The group scan is here and nowhere else.
class BwlWyrmguardTanksValue : public CalculatedValue<std::vector<ObjectGuid>>
{
public:
    BwlWyrmguardTanksValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<ObjectGuid>>(
              botAI, "bwl wyrmguard tanks", BlackwingLairHelpers::WYRMGUARD_OWNERS_INTERVAL_MS)
    {
    }

protected:
    std::vector<ObjectGuid> Calculate() override
    {
        return BlackwingLairHelpers::CalculateWyrmguardTanks(botAI, value);
    }
};

class RaidBwlValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidBwlValueContext()
    {
        creators["bwl wyrmguard owners"] = &RaidBwlValueContext::bwl_wyrmguard_owners;
        creators["bwl wyrmguard tanks"] = &RaidBwlValueContext::bwl_wyrmguard_tanks;
    }

private:
    static UntypedValue* bwl_wyrmguard_owners(PlayerbotAI* botAI) { return new BwlWyrmguardOwnersValue(botAI); }
    static UntypedValue* bwl_wyrmguard_tanks(PlayerbotAI* botAI) { return new BwlWyrmguardTanksValue(botAI); }
};

#endif
