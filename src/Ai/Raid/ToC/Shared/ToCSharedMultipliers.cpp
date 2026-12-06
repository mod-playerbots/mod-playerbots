/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCSharedMultipliers.h"
#include "ToCEncounterGate.h"
#include "AnubarakMultipliers.h"
#include "FactionChampionsMultipliers.h"
#include "JaraxxusMultipliers.h"
#include "NorthrendBeastsMultipliers.h"
#include "TwinValkyrMultipliers.h"

RaidBurstWindow ToCLiveBurstWindow(PlayerbotAI* botAI)
{
    switch (ToCLiveEncounter(botAI))
    {
        case ToCEncounter::NorthrendBeasts:
            return ToCNorthrendBeastsBurstWindow(botAI);
        case ToCEncounter::Jaraxxus:
            return ToCJaraxxusBurstWindow(botAI);
        case ToCEncounter::FactionChampions:
            return ToCFactionChampionsBurstWindow(botAI);
        case ToCEncounter::TwinValkyr:
            return ToCTwinValkyrBurstWindow(botAI);
        case ToCEncounter::Anubarak:
            return ToCAnubarakBurstWindow(botAI);
        case ToCEncounter::None:
            break;
    }

    return {};
}
