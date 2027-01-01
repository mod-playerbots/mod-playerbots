/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimCommon.h"
#include "Creature.h"
#include "Map.h"
#include "Playerbots.h"
#include "Spell.h"
#include "ThorimState.h"
#include "Timer.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "WorldSession.h"
#include <cmath>

namespace UldThorim
{
namespace
{
Position const THORIM_RUNIC_COLOSSUS_SPAWN(2227.5f, -396.179f, 412.176f);

bool AboveWing(WorldObject const* who)
{
    return who->GetPositionZ() >= ULDUAR_THORIM_WING_MAX_Z &&
           who->GetPositionZ() <= ULDUAR_THORIM_BALCONY_BOX_MAX_Z;
}

ObjectGuid NearestCreature(Player* bot, uint32 entry)
{
    Creature* found = bot->FindNearestCreature(entry, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE, true);
    return found ? found->GetGUID() : ObjectGuid::Empty;
}

bool OnThorimBalcony(WorldObject const* who)
{
    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    return AboveWing(who) && x >= ULDUAR_THORIM_BALCONY_BOX_MIN_X && x <= ULDUAR_THORIM_BALCONY_BOX_MAX_X &&
           y >= ULDUAR_THORIM_BALCONY_BOX_MIN_Y && y <= ULDUAR_THORIM_BALCONY_BOX_MAX_Y;
}
}

bool PastThorimPortcullis(Player const* who)
{
    if (!NearThorimEncounter(who))
        return false;

    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    return OnThorimBalcony(who) || y < ULDUAR_THORIM_ARENA_BOX_MIN_Y ||
           (x > ULDUAR_THORIM_ARENA_BOX_MAX_X && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y);
}

bool HumanInGauntlet(Player const* member)
{
    return member->GetDistance(ULDUAR_THORIM_NEAR_ENTRANCE_POSITION) < ULDUAR_THORIM_GATE_RADIUS ||
           PastThorimPortcullis(member);
}

bool HoldsFormationSlot(Player const* member, Player const* bot)
{
    return member && member->GetMapId() == ULDUAR_MAP_ID && member->GetInstanceId() == bot->GetInstanceId();
}

bool MemberCounts(Player const* member, Player const* bot)
{
    return HoldsFormationSlot(member, bot) && member->IsAlive();
}

bool OnThorimFloor(Player const* member, Player const* bot)
{
    return MemberCounts(member, bot) && member->IsInWorld() &&
           member->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;
}

bool OnFloorBeside(Player const* member, Player const* bot) { return member != bot && OnThorimFloor(member, bot); }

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

Position SpotAt(Position const& from, float angle, float yards)
{
    return Position(from.GetPositionX() + std::cos(angle) * yards, from.GetPositionY() + std::sin(angle) * yards,
                    from.GetPositionZ());
}

float AbsAngleDelta(float first, float second)
{
    float delta = std::fabs(Position::NormalizeOrientation(first) - Position::NormalizeOrientation(second));
    if (delta > static_cast<float>(M_PI))
        delta = 2.0f * static_cast<float>(M_PI) - delta;

    return delta;
}

float BearingTo(Position const& from, Position const& to)
{
    return std::atan2(to.GetPositionY() - from.GetPositionY(), to.GetPositionX() - from.GetPositionX());
}

bool InCone(Unit const* boss, float coneBearing, Position const& at, float margin)
{
    float const halfCone = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f;
    return AbsAngleDelta(BearingTo(*boss, at), coneBearing) <= halfCone + margin;
}

bool InRingCone(Unit const* boss, Unit const* orb, Position const& at)
{
    return InCone(boss, BearingTo(*boss, *orb), at, ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN);
}

bool InCampCone(Unit const* boss, Unit const* orb, Position const& at)
{
    return InCone(boss, BearingTo(*boss, *orb), at, ULDUAR_THORIM_LIGHTNING_CHARGE_RANGED_MARGIN);
}

Spell* PinningCast(Player* member)
{
    Spell* cast = AiOf(member) && !member->HasUnitState(UNIT_STATE_ROOT)
                      ? member->GetCurrentSpell(CURRENT_GENERIC_SPELL)
                      : nullptr;
    return cast && cast->getState() == SPELL_STATE_PREPARING && member->IsMovementPreventedByCasting() ? cast : nullptr;
}

Spot NearestClear(Player* bot, std::vector<HazardCircle> const& hazards, float radius, Position const& home,
                  std::function<bool(float, float)> const& accept, HazardSweepCache* cache)
{
    Position const spot = FindNearestPositionClearOfHazards(bot, hazards, radius, ULDUAR_THORIM_SWEEP_STEP,
                                                            ULDUAR_THORIM_SWEEP_ANGLE_STEP, &home, accept, cache);
    return spot == Position() ? Spot() : spot;
}

uint32 SpellIdOf(Player* bot, std::string const& spell)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
}

bool GoTo(RaidWalkAction& self, Position const& spot, MovementPriority priority, bool lessDelay, bool backward)
{
    return self.MoveTo(ULDUAR_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                       false, true, priority, lessDelay, backward);
}

bool NearThorimEncounter(Player const* bot)
{
    if (!bot || bot->GetDistance(ULDUAR_THORIM_NEAR_ARENA_CENTER) > ULDUAR_THORIM_ENCOUNTER_PROXIMITY)
        return false;

    return bot->GetPositionZ() < ULDUAR_THORIM_WING_MAX_Z || OnThorimBalcony(bot) || OnThorimArenaRim(bot);
}

Unit* LivingUnit(Player* bot, ObjectGuid guid)
{
    Unit* unit = guid ? ObjectAccessor::GetUnit(*bot, guid) : nullptr;
    return unit && unit->IsAlive() ? unit : nullptr;
}

ThorimPart const& PartOf(Player* bot)
{
    struct Look
    {
        ObjectGuid bot;
        uint32 tick = 0;
        ThorimPart part;
    };

    thread_local Look last;
    if (last.tick != WorldTick() || last.bot != bot->GetGUID())
        last = {bot->GetGUID(),
                WorldTick(),
                {PlayerbotAI::IsTank(bot), PlayerbotAI::IsHeal(bot), PlayerbotAI::IsRanged(bot)}};

    return last.part;
}

bool ThorimHostile(Unit* boss, Player* bot)
{
    struct Look
    {
        ObjectGuid bot;
        uint32 tick = 0;
        uint32 faction = 0;
        bool hostile = false;
    };

    thread_local Look last;
    if (last.tick != WorldTick() || last.bot != bot->GetGUID() || last.faction != boss->GetFaction())
        last = {bot->GetGUID(), WorldTick(), boss->GetFaction(), boss->IsHostileTo(bot)};

    return last.hostile;
}

Unit* GetThorim(Player* bot)
{
    Unit* known = KnownThorim(bot);
    return known ? known : GetUldUnitByEntry(AiOf(bot), NPC_THORIM);
}

Unit* GetThorimRunicColossus(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? LivingUnit(bot, state->colossusGuid) : nullptr;
}

Unit* GetThorimAncientRuneGiant(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? LivingUnit(bot, state->runeGiantGuid) : nullptr;
}

bool ThorimAloft(Unit const* boss) { return boss->GetPositionZ() >= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD; }

bool ThorimSplitActive(Player* bot)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    return boss && boss->IsInCombat() && ThorimAloft(boss) && ThorimHostile(boss, bot);
}

bool ThorimPhase2Active(Player* bot)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    return boss && !ThorimAloft(boss) && boss->IsInWorld() && !boss->IsDuringRemoveFromWorld() &&
           ThorimHostile(boss, bot);
}

bool ThorimInArenaBox(WorldObject const* who)
{
    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    return x > ULDUAR_THORIM_ARENA_BOX_MIN_X && x < ULDUAR_THORIM_ARENA_BOX_MAX_X &&
           y > ULDUAR_THORIM_ARENA_BOX_MIN_Y && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
           who->GetPositionZ() < ULDUAR_THORIM_ARENA_BOX_MAX_Z;
}

bool OnThorimArenaRim(WorldObject const* who)
{
    float const x = who->GetPositionX();
    float const y = who->GetPositionY();
    return AboveWing(who) && x > ULDUAR_THORIM_ARENA_BOX_MIN_X && x < ULDUAR_THORIM_ARENA_BOX_MAX_X &&
           y > ULDUAR_THORIM_BALCONY_BOX_MAX_Y && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
           who->GetExactDist2d(ULDUAR_THORIM_NEAR_ARENA_CENTER) >= ULDUAR_THORIM_ARENA_RIM_MIN_RADIUS;
}

bool InsideArenaWalls(float x, float y)
{
    return x >= ULDUAR_THORIM_ARENA_BOX_MIN_X && x <= ULDUAR_THORIM_ARENA_BOX_MAX_X &&
           y >= ULDUAR_THORIM_ARENA_BOX_MIN_Y && y <= ULDUAR_THORIM_ARENA_BOX_MAX_Y;
}

Spot ThorimArenaFloorPoint(Player const* bot, float x, float y)
{
    Position const& centre = ULDUAR_THORIM_NEAR_ARENA_CENTER;
    if (centre.GetExactDist2d(x, y) > ULDUAR_THORIM_ARENA_FLOOR_RADIUS)
        return std::nullopt;

    float const z = bot->GetMapWaterOrGroundLevel(x, y, centre.GetPositionZ() + ULDUAR_THORIM_ARENA_FLOOR_LIFT);
    if (z <= INVALID_HEIGHT || std::fabs(z - centre.GetPositionZ()) > ULDUAR_THORIM_ARENA_FLOOR_LIFT)
        return std::nullopt;

    return Position(x, y, z);
}

bool ThorimInRampBox(float x, float y)
{
    return x >= ULDUAR_THORIM_RAMP_BOX_MIN_X && x <= ULDUAR_THORIM_RAMP_BOX_MAX_X &&
           y >= ULDUAR_THORIM_RAMP_BOX_MIN_Y && y <= ULDUAR_THORIM_RAMP_BOX_MAX_Y;
}

void RefreshThorimBoss(ThorimEncounterState& state, Player* bot)
{
    if (LivingUnit(bot, state.bossGuid))
        return;

    Unit* boss = GetUldUnitByEntry(AiOf(bot), NPC_THORIM);
    state.bossGuid = boss ? boss->GetGUID() : ObjectGuid::Empty;
}

void RefreshThorimColossus(ThorimEncounterState& state, Player* bot)
{
    if (!LivingUnit(bot, state.colossusGuid) &&
        bot->GetExactDist(THORIM_RUNIC_COLOSSUS_SPAWN) <= ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE &&
        ScanDue(state.colossusScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        state.colossusGuid = NearestCreature(bot, NPC_RUNIC_COLOSSUS);
}

void RefreshThorimRuneGiant(ThorimEncounterState& state, Player* bot)
{
    if (ScanDue(state.runeGiantScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        state.runeGiantGuid = NearestCreature(bot, NPC_ANCIENT_RUNE_GIANT);
}
}
