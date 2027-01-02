/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusPortals.h"

#include "Creature.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "JaraxxusFlames.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
bool ClearsPortal(PlayerbotAI* botAI, Creature* portal, JaraxxusScan const& scan)
{
    Player* bot = botAI->GetBot();
    if (botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != portal &&
        bot->GetExactDist2d(portal) >= JARAXXUS_PORTAL_TRIGGER)
        return false;

    AuraEffect const* spawn =
        portal->GetAuraEffect(sSpellMgr->GetSpellIdForDifficulty(SPELL_NETHER_PORTAL_SPAWN, portal), EFFECT_0);
    if (spawn && spawn->GetPeriodicTimer() <= static_cast<int32>(JARAXXUS_PORTAL_SPAWN_LEAD_MS))
        return true;

    for (ObjectGuid guid : scan.mistresses)
    {
        Creature* mistress = ResolveAlive(bot, guid);
        TempSummon const* summon = mistress ? mistress->ToTempSummon() : nullptr;
        if (summon && summon->GetSummonerGUID() == portal->GetGUID() && !mistress->GetVictim())
            return true;
    }

    return false;
}
}

Unit* GetJaraxxusPortalToClear(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan || !bot->IsAlive() || !IsRaidDpsBot(bot) || PlayerbotAI::IsRanged(bot))
        return nullptr;

    Creature* clear = nullptr;
    for (ObjectGuid guid : scan->portals)
    {
        Creature* portal = ResolveAlive(bot, guid);
        if (portal && !portal->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && ClearsPortal(botAI, portal, *scan))
        {
            clear = portal;
            break;
        }
    }

    return clear;
}

bool DeriveJaraxxusPortalExit(Player* bot, Unit* portal, Position& spot)
{
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan || !portal)
        return false;

    std::vector<HazardCircle> hazards;
    AddFlameHazards(bot, *scan, hazards);
    hazards.emplace_back(portal->GetPosition(), JARAXXUS_PORTAL_CLEAR);

    Unit* boss = FindJaraxxus(bot);
    Position const toward = boss ? boss->GetPosition() : bot->GetPosition();
    spot = FindNearestPositionClearOfHazards(bot, hazards, JARAXXUS_PORTAL_CLEAR + JARAXXUS_LEGION_FLAME_SEARCH,
                                             SWEEP_RING_STEP, SWEEP_ANGLE_STEP, &toward);
    return !IsEmptyPosition(spot);
}
}
