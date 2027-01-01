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
        Register<KalecgosSpectralRiftValue>("kalecgos spectral rift");
        Register<EredarTwinsThreatHoldsValue>("eredar twins threat holds");
    }
};

#endif
