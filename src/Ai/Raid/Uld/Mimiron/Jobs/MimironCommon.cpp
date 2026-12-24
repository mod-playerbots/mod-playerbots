/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironCommon.h"

#include <algorithm>
#include <cmath>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "UldTargets.h"
#include "Unit.h"
#include "Vehicle.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
const Position ULDUAR_MIMIRON_ROOM_CENTER = Position(2744.65f, 2569.46f, 364.32f);
const Position ULDUAR_MIMIRON_PHASE3_STAGE = Position(2762.65f, 2569.46f, 364.31f);
const Position ULDUAR_MIMIRON_PHASE4_TANK_SPOT = Position(2744.5754f, 2570.8657f, 364.3138f);
const Position ULDUAR_MIMIRON_PHASE1_TANK_SPOT = Position(2691.5762f, 2568.5315f, 364.3138f);
const Position ULDUAR_MIMIRON_POCKET_NORTH = Position(2776.1826f, 2620.5151f, 364.3138f);
const Position ULDUAR_MIMIRON_POCKET_SOUTH = Position(2776.1826f, 2518.4049f, 364.3138f);
const Position ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[ULDUAR_MIMIRON_PHASE1_STACK_COUNT] = {
    Position(2716.0465f, 2579.9422f, 364.3138f),
    Position(2717.6562f, 2561.5434f, 364.3138f),
};

float GetMimironSpinningUpSeconds(Unit* vx001)
{
    if (!vx001)
        return -1.0f;

    Spell* spinningUp = vx001->FindCurrentSpellBySpellId(SPELL_SPINNING_UP);
    if (!spinningUp)
        return -1.0f;

    return std::max(0.0f, static_cast<float>(spinningUp->GetCastTimeRemaining()) / IN_MILLISECONDS);
}

bool IsMimironAcuGrounded(PlayerbotAI* botAI)
{
    if (!botAI)
        return false;

    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
    return aerialCommandUnit && aerialCommandUnit->HasAura(SPELL_MIMIRON_MAGNETIC_CORE_AURA);
}

bool IsMimironAcuAirborne(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return false;

    UldTargetReadScope const share(botAI);
    return GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT) && !IsMimironPhase4(bot) &&
           !IsMimironAcuGrounded(botAI);
}

Unit* GetMimironRingFocus(PlayerbotAI* botAI)
{
    if (!botAI)
        return nullptr;

    UldTargetReadScope const share(botAI);
    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
        return vx001;

    if (Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII))
        return leviathanMkII;

    return GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
}

bool IsNearMimironRoom(Player* bot)
{
    return bot && bot->GetMapId() == ULDUAR_MAP_ID &&
           bot->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER) <= ULDUAR_MIMIRON_STAGING_SEARCH_RANGE;
}

bool IsInMimironRoom(Player* player)
{
    return player && player->GetMapId() == ULDUAR_MAP_ID &&
           player->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER) <= ULDUAR_MIMIRON_ROOM_FLOOR_RADIUS &&
           std::fabs(player->GetPositionZ() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()) <=
               ULDUAR_MIMIRON_FLOOR_TOLERANCE;
}

Unit* GetMimironStagingFocus(Player* bot)
{
    if (!bot)
        return nullptr;

    Creature* vx001 = bot->FindNearestCreature(NPC_VX001, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    Creature* aerialCommandUnit =
        bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);

    if (vx001 && vx001->GetVehicleBase())
        return vx001;

    if (aerialCommandUnit)
        return aerialCommandUnit;

    return vx001;
}

bool IsMimironEngaged(PlayerbotAI* botAI)
{
    UldTargetReadScope const share(botAI);
    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);

    for (Unit* construct : {leviathanMkII, vx001, aerialCommandUnit})
        if (construct && construct->IsInCombat())
            return true;

    return false;
}

bool IsMimironPhase4(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI)
        return false;

    UldTargetReadScope const share(botAI);
    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
        return vx001->GetVehicleBase() != nullptr;

    if (Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return aerialCommandUnit->GetVehicleBase() != nullptr;

    if (Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII))
        if (Vehicle* kit = leviathanMkII->GetVehicleKit())
            if (Unit* seated = kit->GetPassenger(3))
                return seated->GetEntry() == NPC_VX001;

    return false;
}

bool MimironPhase1Active(PlayerbotAI* botAI)
{
    UldTargetReadScope const share(botAI);
    return !IsMimironPhase4(botAI->GetBot()) && GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) &&
           !GetUldUnitByEntry(botAI, NPC_VX001) && !GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
}

bool IsMimironPhase2(PlayerbotAI* botAI)
{
    if (!botAI)
        return false;

    UldTargetReadScope const share(botAI);
    if (GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII))
        return false;

    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    return vx001 && !vx001->GetVehicleBase();
}

bool IsMimironPhase3(PlayerbotAI* botAI)
{
    if (!botAI)
        return false;

    UldTargetReadScope const share(botAI);
    return GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT) && !GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) &&
           !GetUldUnitByEntry(botAI, NPC_VX001);
}
}
