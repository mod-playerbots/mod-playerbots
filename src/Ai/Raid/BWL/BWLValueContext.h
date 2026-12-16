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

// The owner of each Wyrmguard in combat. Triggers, multipliers and target exclusions read it, and only this value
// scans the group.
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

class RaidBwlValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidBwlValueContext() { creators["bwl wyrmguard owners"] = &RaidBwlValueContext::bwl_wyrmguard_owners; }

private:
    static UntypedValue* bwl_wyrmguard_owners(PlayerbotAI* botAI) { return new BwlWyrmguardOwnersValue(botAI); }
};

#endif
