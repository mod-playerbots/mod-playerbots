/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsTargets.h"

#include <string>

#include "GormokSnobolds.h"
#include "JormungarsCommon.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "RaidDirectTargeting.h"

namespace ToCNorthrendBeasts
{
namespace
{
bool IsBeastsSkullTarget(Unit* unit)
{
    switch (static_cast<ToCNpcs>(unit->GetEntry()))
    {
        case ToCNpcs::NPC_GORMOK:
        case ToCNpcs::NPC_ACIDMAW:
        case ToCNpcs::NPC_DREADSCALE:
        case ToCNpcs::NPC_ICEHOWL:
        case ToCNpcs::NPC_SNOBOLD_VASSAL:
            return true;
        default:
            return false;
    }
}

Unit* ResolveDpsPick(PlayerbotAI* botAI)
{
    if (Unit* skull = GetRaidHumanSkull(botAI, &IsBeastsSkullTarget))
        return skull;

    if (Unit* snobold = GetGormokSnoboldPick(botAI))
        return snobold;

    if (Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok))
        return gormok;

    Unit* worm = GetBeastOfDuty(botAI, BeastsTankDuty::WormMobile);
    Unit* acidmaw = GetEngagedBeast(botAI, NorthrendBeast::Acidmaw);
    if (acidmaw && !IsWormSubmerged(acidmaw))
    {
        Map* map = nullptr;
        BeastsState const* state = BeastsStateOf(botAI, map);
        bool const dreadscaleLower =
            !GetEngagedBeast(botAI, NorthrendBeast::Dreadscale) || (state && state->meleeOnAcidmaw);
        if (PlayerbotAI::IsRanged(botAI->GetBot()) || acidmaw == worm || dreadscaleLower)
            return acidmaw;
    }

    if (worm && !IsWormSubmerged(worm))
        return worm;

    return GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
}
}

Unit* GetBeastsDpsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !IsRaidDpsBot(bot))
        return nullptr;

    return ResolveDpsPick(botAI);
}
}
