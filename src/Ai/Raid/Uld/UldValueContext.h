/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVALUECONTEXT_H
#define PLAYERBOTS_ULDVALUECONTEXT_H

#include "NamedObjectContext.h"
#include "Freya.h"
#include "IronAssembly.h"
#include "Razorscale.h"
#include "Value.h"

class RazorscaleScanValue : public ManualSetValue<RazorscaleScan*>
{
public:
    RazorscaleScanValue(PlayerbotAI* botAI)
        : ManualSetValue<RazorscaleScan*>(botAI, nullptr, "razorscale scan"), scan(botAI)
    {
        value = defaultValue = &scan;
    }

private:
    RazorscaleScan scan;
};

class IronAssemblyScanValue : public ManualSetValue<IronAssemblyScan*>
{
public:
    IronAssemblyScanValue(PlayerbotAI* botAI)
        : ManualSetValue<IronAssemblyScan*>(botAI, nullptr, "iron assembly scan"), scan(botAI)
    {
        value = defaultValue = &scan;
    }

private:
    IronAssemblyScan scan;
};

class FreyaScanValue : public ManualSetValue<FreyaScan*>
{
public:
    FreyaScanValue(PlayerbotAI* botAI) : ManualSetValue<FreyaScan*>(botAI, nullptr, "freya scan"), scan(botAI)
    {
        value = defaultValue = &scan;
    }

private:
    FreyaScan scan;
};

class RaidUlduarValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidUlduarValueContext()
    {
        creators["razorscale scan"] = &RaidUlduarValueContext::razorscale_scan;
        creators["iron assembly scan"] = &RaidUlduarValueContext::iron_assembly_scan;
        creators["freya scan"] = &RaidUlduarValueContext::freya_scan;
    }

private:
    static UntypedValue* razorscale_scan(PlayerbotAI* botAI) { return new RazorscaleScanValue(botAI); }
    static UntypedValue* iron_assembly_scan(PlayerbotAI* botAI) { return new IronAssemblyScanValue(botAI); }
    static UntypedValue* freya_scan(PlayerbotAI* botAI) { return new FreyaScanValue(botAI); }
};

#endif
