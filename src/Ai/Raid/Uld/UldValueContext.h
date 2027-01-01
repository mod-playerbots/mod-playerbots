/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVALUECONTEXT_H
#define PLAYERBOTS_ULDVALUECONTEXT_H

#include "Freya.h"
#include "IronAssembly.h"
#include "NamedObjectContext.h"
#include "Razorscale.h"
#include "Value.h"

class RazorscaleScanValue : public ManualSetValue<RazorscaleScan*>
{
public:
    RazorscaleScanValue(PlayerbotAI* botAI)
        : ManualSetValue<RazorscaleScan*>(botAI, nullptr, "razorscale scan"), _scan(botAI)
    {
        value = defaultValue = &_scan;
    }

private:
    RazorscaleScan _scan;
};

class IronAssemblyScanValue : public ManualSetValue<IronAssemblyScan*>
{
public:
    IronAssemblyScanValue(PlayerbotAI* botAI)
        : ManualSetValue<IronAssemblyScan*>(botAI, nullptr, "iron assembly scan"), _scan(botAI)
    {
        value = defaultValue = &_scan;
    }

private:
    IronAssemblyScan _scan;
};

class FreyaScanValue : public ManualSetValue<FreyaScan*>
{
public:
    FreyaScanValue(PlayerbotAI* botAI) : ManualSetValue<FreyaScan*>(botAI, nullptr, "freya scan"), _scan(botAI)
    {
        value = defaultValue = &_scan;
    }

private:
    FreyaScan _scan;
};

class RaidUlduarValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidUlduarValueContext()
    {
        Register<RazorscaleScanValue>("razorscale scan");
        Register<IronAssemblyScanValue>("iron assembly scan");
        Register<FreyaScanValue>("freya scan");
    }
};

#endif
