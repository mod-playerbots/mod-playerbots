/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPVALUECONTEXT_H
#define PLAYERBOTS_SWPVALUECONTEXT_H

#include "NamedObjectContext.h"
#include "ObjectGuid.h"
#include "SWPEncounter_Kalec.h"
#include "SWPEncounter_Twins.h"
#include "SWPShared.h"
#include "Value.h"

class KalecgosSpectralRiftValue : public CalculatedValue<ObjectGuid>
{
public:
    KalecgosSpectralRiftValue(PlayerbotAI* botAI)
        : CalculatedValue<ObjectGuid>(
              botAI, "kalecgos spectral rift", SwpHelpers::SPECTRAL_RIFT_CACHE_INTERVAL_MS) {}

protected:
    ObjectGuid Calculate() override { return SwpHelpers::FindKalecgosSpectralRiftGuid(bot); }
};

class EredarTwinsThreatHoldsValue : public CalculatedValue<SwpHelpers::EredarTwinsThreatHolds>
{
public:
    EredarTwinsThreatHoldsValue(PlayerbotAI* botAI)
        : CalculatedValue<SwpHelpers::EredarTwinsThreatHolds>(
              botAI, "eredar twins threat holds",
              SwpHelpers::EREDAR_TWINS_THREAT_HOLDS_CACHE_INTERVAL_MS) {}

protected:
    SwpHelpers::EredarTwinsThreatHolds Calculate() override
    {
        return SwpHelpers::FindEredarTwinsThreatHolds(bot);
    }
};

class RaidSwpValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidSwpValueContext()
    {
        creators["kalecgos spectral rift"] = &RaidSwpValueContext::kalecgos_spectral_rift;
        creators["eredar twins threat holds"] = &RaidSwpValueContext::eredar_twins_threat_holds;
    }

private:
    static UntypedValue* kalecgos_spectral_rift(PlayerbotAI* botAI)
    {
        return new KalecgosSpectralRiftValue(botAI);
    }
    static UntypedValue* eredar_twins_threat_holds(PlayerbotAI* botAI)
    {
        return new EredarTwinsThreatHoldsValue(botAI);
    }
};

#endif
