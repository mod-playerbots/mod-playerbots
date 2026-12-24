/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimCommon.h"

#include <cmath>

#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "ThorimState.h"
#include "Timer.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "Unit.h"
#include "WorldSession.h"

namespace UldThorim
{
const Position ULDUAR_THORIM_NEAR_ARENA_CENTER = Position(2134.9854f, -263.11853f, 419.8465f);
const Position ULDUAR_THORIM_NEAR_ENTRANCE_POSITION = Position(2172.4355f, -258.27957f, 418.47162f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_1 = Position(2235.4f, -265.08844f, 412.17548f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_2 = Position(2235.4f, -275.81122f, 412.17548f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_5_YARDS_1 = Position(2235.4f, -294.62448f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_1 = Position(2235.4f, -310.15308f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_2 = Position(2235.4f, -318.66003f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_3 = Position(2235.4f, -329.0533f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_2_YARDS_1 = Position(2237.20f, -360.50f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_1 = Position(2221.6f, -264.77167f, 412.17548f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_2 = Position(2221.6f, -275.85248f, 412.17548f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_5_YARDS_1 = Position(2221.6f, -295.01193f, 412.13434f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_1 = Position(2221.6f, -307.44992f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_2 = Position(2221.6f, -318.20795f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_3 = Position(2221.6f, -328.0144f, 412.1348f);
const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_2_YARDS_1 = Position(2219.50f, -360.57f, 412.1348f);
const Position ULDUAR_THORIM_BALCONY_1 = Position(2141.0f, -408.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_2 = Position(2151.0f, -396.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_3 = Position(2152.0f, -365.0f, 438.744f);
const Position ULDUAR_THORIM_BALCONY_4 = Position(2151.0f, -332.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_5 = Position(2137.5f, -318.0f, 438.222f);
const Position ULDUAR_THORIM_JUMP_START_POINT = Position(2137.137f, -291.19025f, 438.24753f, 1.7059844f);
const Position ULDUAR_THORIM_JUMP_END_POINT = Position(2137.8818f, -278.18942f, 419.66653f);
const Position ULDUAR_THORIM_BALCONY_HOLD1_SPOT = Position(2126.0f, -294.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_HOLD2_SPOT = Position(2138.0f, -296.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_HOLD3_SPOT = Position(2150.0f, -297.0f, 438.247f);
const Position ULDUAR_THORIM_BALCONY_HOLD4_SPOT = Position(2132.0f, -307.0f, 438.243f);
const Position ULDUAR_THORIM_BALCONY_HOLD5_SPOT = Position(2144.0f, -307.0f, 438.243f);
const Position ULDUAR_THORIM_BALCONY_HOLD6_SPOT = Position(2138.0f, -318.0f, 438.222f);
const Position ULDUAR_THORIM_PHASE2_TANK_SPOT = Position(2110.7483f, -252.65265f, 419.440f);
const Position ULDUAR_THORIM_PHASE2_RANGE1_SPOT = Position(2123.00f, -282.00f, 419.528f);
const Position ULDUAR_THORIM_PHASE2_RANGE2_SPOT = Position(2124.50f, -270.50f, 419.729f);
const Position ULDUAR_THORIM_PHASE2_RANGE3_SPOT = Position(2137.50f, -269.00f, 419.845f);
const Position ULDUAR_THORIM_PHASE2_RANGE4_SPOT = Position(2132.50f, -257.50f, 419.845f);
const Position ULDUAR_THORIM_PHASE2_RANGE5_SPOT = Position(2142.00f, -250.50f, 419.691f);
const Position ULDUAR_THORIM_PHASE2_RANGE6_SPOT = Position(2131.50f, -245.00f, 419.612f);
const Position ULDUAR_THORIM_PHASE2_OPENING1_SPOT = Position(2114.0f, -232.0f, 420.146f);
const Position ULDUAR_THORIM_PHASE2_OPENING2_SPOT = Position(2128.0f, -226.0f, 420.146f);
const Position ULDUAR_THORIM_PHASE2_OPENING3_SPOT = Position(2140.0f, -232.0f, 419.337f);
const Position ULDUAR_THORIM_PHASE2_OPENING4_SPOT = Position(2146.0f, -244.0f, 419.531f);
const Position ULDUAR_THORIM_PHASE2_MELEE1_SPOT = Position(2118.75f, -252.65f, 419.596f);
const Position ULDUAR_THORIM_PHASE2_MELEE2_SPOT = Position(2110.75f, -244.65f, 419.359f);
const Position ULDUAR_THORIM_PHASE2_MELEE3_SPOT = Position(2110.75f, -260.65f, 419.485f);
const Position ULDUAR_THORIM_PHASE2_OFFTANK_SPOT = Position(2107.25f, -252.65f, 419.371f);
const Position ULDUAR_THORIM_RUNE_GIANT_HOLD_SPOT = Position(2187.79f, -432.78f, 426.39f);

namespace
{
Position const THORIM_RUNIC_COLOSSUS_SPAWN(2227.5f, -396.179f, 412.176f);

bool OnThorimBalcony(WorldObject const* who)
{
    if (!who)
        return false;

    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    float const z = who->GetPositionZ();

    return z >= ULDUAR_THORIM_WING_MAX_Z && z <= ULDUAR_THORIM_BALCONY_BOX_MAX_Z &&
           x >= ULDUAR_THORIM_BALCONY_BOX_MIN_X && x <= ULDUAR_THORIM_BALCONY_BOX_MAX_X &&
           y >= ULDUAR_THORIM_BALCONY_BOX_MIN_Y && y <= ULDUAR_THORIM_BALCONY_BOX_MAX_Y;
}
}

bool PastThorimPortcullis(Player const* who)
{
    if (!NearThorimEncounter(who))
        return false;

    if (OnThorimBalcony(who))
        return true;

    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    return y < ULDUAR_THORIM_ARENA_BOX_MIN_Y ||
           (x > ULDUAR_THORIM_ARENA_BOX_MAX_X && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y);
}

bool HumanInGauntlet(Player const* member)
{
    return member->GetDistance(ULDUAR_THORIM_NEAR_ENTRANCE_POSITION) < ULDUAR_THORIM_GATE_RADIUS ||
           PastThorimPortcullis(member);
}

bool MemberCounts(Player const* member, uint32 instanceId)
{
    return member && member->IsAlive() && member->GetMapId() == ULDUAR_MAP_ID &&
           member->GetInstanceId() == instanceId;
}

bool HoldsFormationSlot(Player const* member, uint32 instanceId)
{
    return member && member->GetMapId() == ULDUAR_MAP_ID && member->GetInstanceId() == instanceId;
}

bool TakesRangedSpot(Player* member)
{
    return member && !PlayerbotAI::IsTank(member) &&
           (PlayerbotAI::IsRanged(member) || PlayerbotAI::IsHeal(member));
}

bool IsBotPlayer(Player const* member)
{
    WorldSession const* session = member ? member->GetSession() : nullptr;
    return session && session->IsHeadless();
}

bool IsThorimGauntletMob(Unit const* unit)
{
    switch (unit->GetEntry())
    {
        case NPC_IRON_RING_GUARD:
        case NPC_IRON_HONOR_GUARD:
        case NPC_DARK_RUNE_ACOLYTE_G:
        case NPC_RUNIC_COLOSSUS:
        case NPC_ANCIENT_RUNE_GIANT:
            return true;
        default:
            return false;
    }
}

bool IsThorimStartPackMob(Unit const* unit)
{
    switch (unit->GetEntry())
    {
        case NPC_JORMUNGAR_BEHEMOT:
        case NPC_CAPTURED_MERCENARY_SOLDIER_ALLY:
        case NPC_CAPTURED_MERCENARY_SOLDIER_HORDE:
        case NPC_CAPTURED_MERCENARY_CAPTAIN_ALLY:
        case NPC_CAPTURED_MERCENARY_CAPTAIN_HORDE:
        case NPC_DARK_RUNE_ACOLYTE_I:
            return true;
        default:
            return false;
    }
}

bool ThorimSightFrom(Player const* bot, Unit const* target, float x, float y, float z)
{
    float const eyeZ = z + bot->GetCollisionHeight();
    Position const contact = target->GetHitSpherePointFor(Position(x, y, eyeZ));
    return bot->GetMap()->isInLineOfSight(x, y, eyeZ, contact.GetPositionX(), contact.GetPositionY(),
                                          contact.GetPositionZ(), bot->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                          VMAP::ModelIgnoreFlags::Nothing);
}

float AbsAngleDelta(float first, float second)
{
    float delta = std::fabs(Position::NormalizeOrientation(first) - Position::NormalizeOrientation(second));
    if (delta > static_cast<float>(M_PI))
        delta = 2.0f * static_cast<float>(M_PI) - delta;

    return delta;
}

float BearingFromBoss(Unit* boss, float x, float y)
{
    return std::atan2(y - boss->GetPositionY(), x - boss->GetPositionX());
}

bool InLightningChargeCone(float bearing, float coneBearing)
{
    float const halfWidth = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN;
    return AbsAngleDelta(bearing, coneBearing) <= halfWidth;
}

bool InLightningChargeConeRanged(float bearing, float coneBearing)
{
    float const halfWidth =
        ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_LIGHTNING_CHARGE_RANGED_MARGIN;
    return AbsAngleDelta(bearing, coneBearing) <= halfWidth;
}

bool NearThorimEncounter(Player const* bot)
{
    if (!bot || bot->GetDistance(ULDUAR_THORIM_NEAR_ARENA_CENTER) > ULDUAR_THORIM_ENCOUNTER_PROXIMITY)
        return false;

    return bot->GetPositionZ() < ULDUAR_THORIM_WING_MAX_Z || OnThorimBalcony(bot) || OnThorimArenaRim(bot);
}

void RefreshThorimBoss(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (state.bossGuid)
    {
        Unit* cached = botAI->GetUnit(state.bossGuid);
        if (cached && cached->IsAlive())
            return;

        state.bossGuid.Clear();
    }

    Unit* boss = GetUldUnitByEntry(botAI, NPC_THORIM);
    if (boss)
        state.bossGuid = boss->GetGUID();
}

Unit* GetThorim(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return nullptr;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (state && state->bossGuid)
    {
        Unit* cached = botAI->GetUnit(state->bossGuid);
        if (cached && cached->IsAlive())
            return cached;
    }

    return GetUldUnitByEntry(botAI, NPC_THORIM);
}

void RefreshThorimColossus(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (state.colossusGuid)
    {
        Unit* cached = botAI->GetUnit(state.colossusGuid);
        if (cached && cached->IsAlive())
            return;
    }

    if (bot->GetExactDist(THORIM_RUNIC_COLOSSUS_SPAWN) > ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE)
        return;

    if (state.colossusScanMs && GetMSTimeDiffToNow(state.colossusScanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.colossusScanMs = getMSTime();
    state.colossusGuid.Clear();

    Unit* colossus = bot->FindNearestCreature(NPC_RUNIC_COLOSSUS, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE, true);
    if (colossus)
        state.colossusGuid = colossus->GetGUID();
}

Unit* GetThorimRunicColossus(PlayerbotAI* botAI)
{
    ThorimEncounterState const* state = ThorimStateOf(botAI ? botAI->GetBot() : nullptr);
    if (!state || !state->colossusGuid)
        return nullptr;

    Unit* cached = botAI->GetUnit(state->colossusGuid);
    return cached && cached->IsAlive() ? cached : nullptr;
}

void RefreshThorimRuneGiant(ThorimEncounterState& state, Player* bot)
{
    if (state.runeGiantScanMs && GetMSTimeDiffToNow(state.runeGiantScanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.runeGiantScanMs = getMSTime();
    state.runeGiantGuid.Clear();

    Unit* giant = bot->FindNearestCreature(NPC_ANCIENT_RUNE_GIANT, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE, true);
    if (giant)
        state.runeGiantGuid = giant->GetGUID();
}

Unit* GetThorimAncientRuneGiant(PlayerbotAI* botAI)
{
    ThorimEncounterState const* state = ThorimStateOf(botAI ? botAI->GetBot() : nullptr);
    if (!state)
        return nullptr;

    Unit* cached = botAI->GetUnit(state->runeGiantGuid);
    return cached && cached->IsAlive() ? cached : nullptr;
}

bool ThorimSplitActive(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!NearThorimEncounter(bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsHostileTo(bot))
        return false;

    return boss->IsInCombat() && boss->GetPositionZ() >= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;
}

bool ThorimInArenaBox(WorldObject const* who)
{
    if (!who)
        return false;

    float const x = who->GetPositionX();
    float const y = who->GetPositionY();

    return x > ULDUAR_THORIM_ARENA_BOX_MIN_X && x < ULDUAR_THORIM_ARENA_BOX_MAX_X &&
           y > ULDUAR_THORIM_ARENA_BOX_MIN_Y && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
           who->GetPositionZ() < ULDUAR_THORIM_ARENA_BOX_MAX_Z;
}

bool OnThorimArenaRim(WorldObject const* who)
{
    if (!who)
        return false;

    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    float const z = who->GetPositionZ();

    return z >= ULDUAR_THORIM_WING_MAX_Z && z <= ULDUAR_THORIM_BALCONY_BOX_MAX_Z &&
           x > ULDUAR_THORIM_ARENA_BOX_MIN_X && x < ULDUAR_THORIM_ARENA_BOX_MAX_X &&
           y > ULDUAR_THORIM_BALCONY_BOX_MAX_Y && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
           who->GetExactDist2d(&ULDUAR_THORIM_NEAR_ARENA_CENTER) >= ULDUAR_THORIM_ARENA_RIM_MIN_RADIUS;
}

bool ThorimArenaFloorPoint(Player const* bot, float x, float y, Position& out)
{
    Position const& centre = ULDUAR_THORIM_NEAR_ARENA_CENTER;
    if (centre.GetExactDist2d(x, y) > ULDUAR_THORIM_ARENA_FLOOR_RADIUS)
        return false;

    float const z = bot->GetMapWaterOrGroundLevel(x, y, centre.GetPositionZ() + ULDUAR_THORIM_ARENA_FLOOR_LIFT);
    if (z <= INVALID_HEIGHT || std::fabs(z - centre.GetPositionZ()) > ULDUAR_THORIM_ARENA_FLOOR_LIFT)
        return false;

    out = Position(x, y, z);
    return true;
}

bool ThorimInRampBox(float x, float y)
{
    return x >= ULDUAR_THORIM_RAMP_BOX_MIN_X && x <= ULDUAR_THORIM_RAMP_BOX_MAX_X &&
           y >= ULDUAR_THORIM_RAMP_BOX_MIN_Y && y <= ULDUAR_THORIM_RAMP_BOX_MAX_Y;
}

bool ThorimPhase2Active(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!NearThorimEncounter(bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsInWorld() || boss->IsDuringRemoveFromWorld() || !boss->IsHostileTo(bot))
        return false;

    return boss->GetPositionZ() < ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;
}
}
