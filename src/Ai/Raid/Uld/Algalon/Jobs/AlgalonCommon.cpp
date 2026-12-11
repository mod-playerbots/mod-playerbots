/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonCommon.h"

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

#include "AlgalonState.h"
#include "Chat.h"
#include "Creature.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "Unit.h"
#include "WorldPacket.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
const Position ULDUAR_ALGALON_ROOM_CENTER = Position(1632.668f, -302.7656f, 417.3211f);
const Position ULDUAR_ALGALON_PICKUP_SLOT = Position(1633.781f, -310.688f, 417.321f);
const Position ULDUAR_ALGALON_PULL_OFFTANK_SLOT = Position(1628.668f, -309.694f, 417.321f);
const Position ULDUAR_ALGALON_TANK_SLOT = Position(1637.957f, -340.396f, 417.321f);
const Position ULDUAR_ALGALON_HOLD_SPOT = Position(1636.843f, -332.474f, 417.321f);
const Position ULDUAR_ALGALON_OFFTANK_SLOT = Position(1633.300f, -336.001f, 417.321f);

const std::array<Position, ULDUAR_ALGALON_TOTAL_SLOTS> ULDUAR_ALGALON_RING_SLOTS = {{
    Position(1617.869f, -333.468f, 417.321f),
    Position(1655.356f, -328.200f, 417.321f),
    Position(1619.354f, -339.898f, 417.321f),
    Position(1655.702f, -334.789f, 417.321f),
    Position(1612.390f, -327.276f, 417.321f),
    Position(1658.917f, -320.737f, 417.321f),
    Position(1611.877f, -333.782f, 417.321f),
    Position(1661.202f, -326.850f, 417.321f),
    Position(1613.067f, -340.199f, 417.321f),
    Position(1661.828f, -333.346f, 417.321f),
    Position(1613.806f, -311.731f, 417.321f),
    Position(1653.271f, -306.184f, 417.321f),
    Position(1609.222f, -318.400f, 417.321f),
    Position(1659.515f, -311.332f, 417.321f),
    Position(1606.521f, -326.028f, 417.321f),
    Position(1664.215f, -317.920f, 417.321f),
    Position(1605.886f, -334.096f, 417.321f),
    Position(1667.049f, -325.500f, 417.321f),
}};

const std::array<Position, ULDUAR_ALGALON_MELEE_STAGE_SPOTS> ULDUAR_ALGALON_MELEE_STAGE_SLOTS = {{
    Position(1621.852f, -331.950f, 417.321f),
    Position(1651.109f, -327.838f, 417.321f),
    Position(1621.989f, -334.561f, 417.321f),
    Position(1651.697f, -330.386f, 417.321f),
    Position(1622.577f, -337.109f, 417.321f),
    Position(1651.834f, -332.997f, 417.321f),
    Position(1623.599f, -339.516f, 417.321f),
    Position(1651.515f, -335.592f, 417.321f),
    Position(1623.447f, -342.940f, 417.321f),
    Position(1652.605f, -338.842f, 417.321f),
}};

Creature* FindAlgalon(Player* bot)
{
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return nullptr;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return nullptr;

    Creature* algalon = instance->GetCreature(ULD_BOSS_ALGALON);
    return algalon && algalon->IsAlive() ? algalon : nullptr;
}

Spell* CurrentBigBang(Unit* boss)
{
    if (!boss || !boss->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    if (Spell* spell = boss->FindCurrentSpellBySpellId(SPELL_ALGALON_BIG_BANG))
        return spell;

    return boss->FindCurrentSpellBySpellId(SPELL_ALGALON_BIG_BANG_25);
}

Player* FindGroupMember(Group* group, ObjectGuid const& guid)
{
    if (!group || guid.IsEmpty())
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->GetGUID() == guid)
            return member;
    }

    return nullptr;
}

bool InFight(Player* member)
{
    return member && member->IsInWorld() && member->IsAlive() && member->GetMapId() == ULDUAR_MAP_ID;
}

bool CanStayOut(Player* member) { return InFight(member) && !IsAlgalonPhased(member); }

bool IsBot(Player* member) { return member && GET_PLAYERBOT_AI(member); }

ObjectGuid StarFocusOf(AlgalonEncounterState const& state, ObjectGuid const& member)
{
    ObjectGuid const finish = state.finishStar;
    bool const finishing = state.finisher == member || state.finishHelp.count(member);
    return !finish.IsEmpty() && !member.IsEmpty() && finishing ? finish : state.focusStar;
}

float NearestRaidMember(Group* group, Position const& spot)
{
    float nearest = std::numeric_limits<float>::max();
    if (!group)
        return nearest;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (CanStayOut(member))
            nearest = std::min(nearest, member->GetExactDist2d(spot));
    }

    return nearest;
}

float SegmentDistance(Position const& from, float toX, float toY, Position const& point)
{
    float const dx = toX - from.GetPositionX();
    float const dy = toY - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSq > 0.0f)
        t = ((point.GetPositionX() - from.GetPositionX()) * dx + (point.GetPositionY() - from.GetPositionY()) * dy) /
            lengthSq;

    t = std::clamp(t, 0.0f, 1.0f);
    return std::hypot(from.GetPositionX() + t * dx - point.GetPositionX(),
                      from.GetPositionY() + t * dy - point.GetPositionY());
}

bool BigBangDueWithin(AlgalonEncounterState const& state, uint32 seconds, uint32 now)
{
    if (!state.nextBigBangMs || state.bigBangCasting)
        return false;

    int32 const left = static_cast<int32>(state.nextBigBangMs - now);
    return left <= static_cast<int32>(seconds * IN_MILLISECONDS);
}

uint8 ReservedHoles(AlgalonEncounterState const& state, uint32 now)
{
    return state.bigBangCasting || BigBangDueWithin(state, ULDUAR_ALGALON_KITE_RESERVE_SECONDS, now)
               ? ULDUAR_ALGALON_KITE_RESERVED_HOLES
               : 0;
}

AlgalonScanUnit const* FindScanned(std::vector<AlgalonScanUnit> const& units, ObjectGuid const& guid)
{
    for (AlgalonScanUnit const& unit : units)
        if (unit.guid == guid)
            return &unit;

    return nullptr;
}

Creature* Resolve(Player* bot, ObjectGuid const& guid)
{
    Creature* creature = guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*bot, guid);
    return creature && creature->IsAlive() ? creature : nullptr;
}

bool IsKiteHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole)
{
    for (auto const& kite : state.kiteHoleAssignments)
        if (kite.second == hole.guid)
            return true;

    return false;
}

bool PairHoleUp(AlgalonEncounterState const& state)
{
    return std::any_of(state.holes.begin(), state.holes.end(), [&state](AlgalonScanUnit const& hole)
                       { return !IsKiteHole(state, hole) && hole.position.GetExactDist2d(ULDUAR_ALGALON_TANK_SLOT) <=
                                                                ULDUAR_ALGALON_TANK_SHELTER_REACH; });
}

bool OnlyHoleWithin(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& from,
                    float reach)
{
    if (hole.position.GetExactDist2d(from) > reach)
        return false;

    return std::none_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& other)
                        { return other.guid != hole.guid && other.position.GetExactDist2d(from) <= reach; });
}

bool IsOwnHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, ObjectGuid const& except)
{
    return std::any_of(state.ownHoles.begin(), state.ownHoles.end(), [&](auto const& own)
                       { return own.second == hole.guid && own.first != except; });
}

AlgalonScanUnit const* NearestShelter(AlgalonEncounterState const& state, Position const& from)
{
    constexpr float takenHolePenalty = 1000.0f;
    AlgalonScanUnit const* nearest = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    for (AlgalonScanUnit const& hole : state.holes)
    {
        bool const taken = IsKiteHole(state, hole) || IsOwnHole(state, hole);
        float const distance = from.GetExactDist2d(hole.position) + (taken ? takenHolePenalty : 0.0f);
        if (distance < bestDistance)
        {
            nearest = &hole;
            bestDistance = distance;
        }
    }

    return nearest;
}

bool ShelterInReach(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole)
{
    if (!state.bigBangCasting)
        return true;

    int32 const remaining = AlgalonBigBangRemainingMs(GET_PLAYERBOT_AI(bot));
    if (remaining < 0)
        return true;

    float const walk = std::max(0.0f, bot->GetExactDist2d(hole.position) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
    float const speed = std::max(1.0f, bot->GetSpeed(MOVE_RUN));
    return static_cast<int32>(walk / speed * IN_MILLISECONDS) + ULDUAR_ALGALON_LAST_IN_MARGIN_MS <= remaining;
}

AlgalonScanUnit const* ShelterHole(Player* bot, AlgalonEncounterState const& state)
{
    AlgalonScanUnit const* farKite = nullptr;
    if (state.handler == bot->GetGUID() && AlgalonHoldsConstellation(bot))
    {
        auto const kite = state.kiteHoleAssignments.find(bot->GetGUID());
        if (kite != state.kiteHoleAssignments.end())
            if (AlgalonScanUnit const* hole = FindScanned(state.holes, kite->second))
            {
                if (ShelterInReach(bot, state, *hole))
                    return hole;

                farKite = hole;
            }
    }

    auto const own = state.ownHoles.find(bot->GetGUID());
    if (own != state.ownHoles.end())
        if (AlgalonScanUnit const* hole = FindScanned(state.holes, own->second))
            return hole;

    auto const latched = state.shelterAssignments.find(bot->GetGUID());
    if (latched != state.shelterAssignments.end())
        if (AlgalonScanUnit const* hole = FindScanned(state.holes, latched->second))
            if (hole != farKite && !IsOwnHole(state, *hole, bot->GetGUID()))
                return hole;

    return NearestShelter(state, bot->GetPosition());
}

Player* FindTracker(Group* group)
{
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (InFight(member) && GET_PLAYERBOT_AI(member))
            return member;
    }

    return nullptr;
}

Player* PairPartner(Group* group, AlgalonEncounterState const& state, Player* tank)
{
    for (ObjectGuid const& guid : state.swapPair)
        if (guid != tank->GetGUID())
            return FindGroupMember(group, guid);

    return nullptr;
}

void SendAlgalonCall(Player* sender, std::string const& text)
{
    PlayerbotAI* senderAI = GET_PLAYERBOT_AI(sender);
    if (!senderAI)
        return;

    std::vector<Player*> const humans = senderAI->GetRealPlayersInGroup();
    if (humans.empty())
        return;

    WorldPacket data;
    ChatHandler::BuildChatPacket(data, CHAT_MSG_RAID_WARNING, LANG_UNIVERSAL, sender->GetGUID(), {}, text,
                                 CHAT_TAG_NONE, sender->GetName());
    for (Player* human : humans)
        ServerFacade::instance().SendPacket(human, &data);
}

Player* BossHolder(Creature* boss)
{
    Unit* victim = boss->GetVictim();
    return victim ? victim->ToPlayer() : nullptr;
}

AlgalonScanUnit const* UrgentStar(AlgalonEncounterState const& state)
{
    if (AlgalonScanUnit const* shelter = FindScanned(state.stars, state.shelterStar))
        return shelter;

    AlgalonScanUnit const* lowest = nullptr;
    for (AlgalonScanUnit const& star : state.stars)
        if (!lowest || lowest->under > star.under ||
            (lowest->under == star.under && star.healthPct < lowest->healthPct))
            lowest = &star;

    return lowest;
}

int32 MsUntil(uint32 when, uint32 now) { return static_cast<int32>(when - now); }

int32 DrainDeathMs(AlgalonScanUnit const& star)
{
    uint32 const ticks = (star.health + star.tickHp - 1) / star.tickHp;
    return star.nextTickMs + (static_cast<int32>(ticks) - 1) * static_cast<int32>(IN_MILLISECONDS);
}

int32 StarDeathAt(AlgalonScanUnit const& star, float lossPctPerSec)
{
    return static_cast<int32>(star.healthPct / lossPctPerSec * IN_MILLISECONDS);
}

void ClampIntoRoom(float& x, float& y)
{
    float const fromCenter = ULDUAR_ALGALON_ROOM_CENTER.GetExactDist2d(x, y);
    if (fromCenter <= ULDUAR_ALGALON_ROOM_CLAMP)
        return;

    float const scale = ULDUAR_ALGALON_ROOM_CLAMP / fromCenter;
    x = ULDUAR_ALGALON_ROOM_CENTER.GetPositionX() + (x - ULDUAR_ALGALON_ROOM_CENTER.GetPositionX()) * scale;
    y = ULDUAR_ALGALON_ROOM_CENTER.GetPositionY() + (y - ULDUAR_ALGALON_ROOM_CENTER.GetPositionY()) * scale;
}

bool StarDying(AlgalonScanUnit const& star)
{
    return star.healthPct <= ULDUAR_ALGALON_STAR_DYING_HP_PCT ||
           star.healthPct / star.lossPctPerSec * IN_MILLISECONDS <= ULDUAR_ALGALON_STAR_DYING_MS;
}

bool DyingStarNear(AlgalonEncounterState const& state, Position const& spot, float radius)
{
    for (AlgalonScanUnit const& star : state.stars)
        if (StarDying(star) && spot.GetExactDist2d(star.position) < radius)
            return true;

    return false;
}

bool ClearOfHoles(AlgalonEncounterState const& state, float x, float y)
{
    for (AlgalonScanUnit const& hole : state.holes)
        if (hole.position.GetExactDist2d(x, y) < ULDUAR_ALGALON_HOLE_EXIT_RADIUS)
            return false;

    return true;
}

bool ClearOfMarkers(AlgalonEncounterState const& state, float x, float y)
{
    for (AlgalonScanUnit const& marker : state.markers)
        if (marker.position.GetExactDist2d(x, y) < ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE)
            return false;

    return true;
}

AlgalonScanUnit const* HoleAcrossPath(AlgalonEncounterState const& state, Position const& from, float x, float y,
                                      bool phased, float clearance)
{
    float const inside = phased ? ULDUAR_ALGALON_HOLE_EXIT_RADIUS : ULDUAR_ALGALON_SHELTER_RADIUS;
    AlgalonScanUnit const* leaving = nullptr;
    float nearest = std::numeric_limits<float>::max();
    for (AlgalonScanUnit const& hole : state.holes)
    {
        float const start = hole.position.GetExactDist2d(from);
        if (start <= inside && start < nearest)
        {
            leaving = &hole;
            nearest = start;
        }
    }

    for (AlgalonScanUnit const& hole : state.holes)
    {
        if (&hole == leaving)
            continue;

        float const start = hole.position.GetExactDist2d(from);
        float const limit = std::min(clearance, std::max(start - 0.5f, ULDUAR_ALGALON_SHELTER_RADIUS));
        if (SegmentDistance(from, x, y, hole.position) < limit)
            return &hole;
    }

    return nullptr;
}

bool FindHoleDetour(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& to,
                    Position& waypoint)
{
    bool const phased = IsAlgalonPhased(bot);
    float const remaining = bot->GetExactDist2d(to);
    float best = std::numeric_limits<float>::max();
    bool bestThrough = false;
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
    {
        float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
        float const x = hole.position.GetPositionX() + std::cos(angle) * ULDUAR_ALGALON_HOLE_DETOUR_RADIUS;
        float const y = hole.position.GetPositionY() + std::sin(angle) * ULDUAR_ALGALON_HOLE_DETOUR_RADIUS;
        float const onward = to.GetExactDist2d(x, y);
        if (onward >= remaining - 1.0f || !AlgalonSpotInRoom(x, y) || !ClearOfHoles(state, x, y) ||
            !ClearOfMarkers(state, x, y) || HoleAcrossPath(state, bot->GetPosition(), x, y, phased))
            continue;

        Position const point(x, y, to.GetPositionZ());
        bool const through = !HoleAcrossPath(state, point, to.GetPositionX(), to.GetPositionY(), false);
        float const legs = bot->GetExactDist2d(x, y) + onward;
        if ((through && !bestThrough) || (through == bestThrough && legs < best))
        {
            best = legs;
            bestThrough = through;
            waypoint = point;
        }
    }

    if (best == std::numeric_limits<float>::max())
        return false;

    waypoint = ValidateFloorPoint(bot, waypoint);
    return true;
}

bool CanPay(Player* caster, SpellInfo const* info)
{
    if (info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE)
        return true;

    return static_cast<int32>(caster->GetPower(Powers(info->PowerType))) >=
           info->CalcPowerCost(caster, info->GetSchoolMask());
}

uint32 ExternalSpell(Player* provider, char const* spell, bool phasedToo)
{
    PlayerbotAI* providerAI = GET_PLAYERBOT_AI(provider);
    if (!providerAI || !InFight(provider) || (!phasedToo && IsAlgalonPhased(provider)))
        return 0;

    uint32 const spellId = providerAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && CanPay(provider, info) && !provider->GetSpellHistory()->HasCooldown(spellId) ? spellId : 0;
}

bool ExternalReaches(Player* provider, uint32 spellId, Player* target)
{
    PlayerbotAI* providerAI = GET_PLAYERBOT_AI(provider);
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!providerAI || !info)
        return false;

    if (provider != target && (!provider->IsWithinDistInMap(target, info->GetMaxRange(true, provider)) ||
                               !provider->IsWithinLOSInMap(target)))
        return false;

    return providerAI->CanCastSpell(spellId, target);
}

Unit* GetAlgalon(PlayerbotAI* botAI) { return botAI ? FindAlgalon(botAI->GetBot()) : nullptr; }

bool AlgalonInRoom(Player* bot)
{
    return bot && bot->GetMapId() == ULDUAR_MAP_ID &&
           bot->GetExactDist2d(ULDUAR_ALGALON_ROOM_CENTER.GetPositionX(), ULDUAR_ALGALON_ROOM_CENTER.GetPositionY()) <=
               ULDUAR_ALGALON_ROOM_RADIUS &&
           bot->GetPositionZ() >= ULDUAR_ALGALON_ROOM_Z_MIN && bot->GetPositionZ() <= ULDUAR_ALGALON_ROOM_Z_MAX;
}

bool AlgalonPresent(PlayerbotAI* botAI)
{
    Unit* boss = GetAlgalon(botAI);
    return boss && boss->GetFaction() != FACTION_FRIENDLY && AlgalonInRoom(botAI->GetBot());
}

bool AlgalonEngaged(PlayerbotAI* botAI)
{
    Unit* boss = GetAlgalon(botAI);
    return boss && boss->IsInCombat() && boss->GetFaction() != FACTION_FRIENDLY;
}

bool AlgalonInPhaseOne(PlayerbotAI* botAI)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    return state && state->phase == AlgalonPhase::One;
}

bool IsAlgalonPhased(Unit const* unit) { return unit && !(unit->GetPhaseMask() & PHASEMASK_NORMAL); }

bool AlgalonBigBangCasting(PlayerbotAI* botAI) { return CurrentBigBang(GetAlgalon(botAI)) != nullptr; }

int32 AlgalonBigBangRemainingMs(PlayerbotAI* botAI)
{
    Spell* spell = CurrentBigBang(GetAlgalon(botAI));
    return spell ? spell->GetCastTimeRemaining() : -1;
}

bool AlgalonBigBangWithin(PlayerbotAI* botAI, uint32 seconds)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    return state && BigBangDueWithin(*state, seconds, getMSTime());
}

bool AlgalonBigBangLatched(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->bigBangCasting;
}

bool AlgalonPhaseStripPending(PlayerbotAI* botAI)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state || !state->engaged)
        return false;

    return state->bigBangCasting ||
           (state->lastBigBangEndMs &&
            getMSTimeDiff(state->lastBigBangEndMs, getMSTime()) < ULDUAR_ALGALON_BIG_BANG_STILL_MS);
}

int32 AlgalonMsToBigBangHit(PlayerbotAI* botAI)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state || !state->engaged || !state->nextBigBangMs)
        return std::numeric_limits<int32>::max();

    if (state->bigBangCasting)
        return 0;

    int32 const left = static_cast<int32>(state->nextBigBangMs - getMSTime()) +
                       static_cast<int32>(ULDUAR_ALGALON_BIG_BANG_CAST_MS);
    return std::max(0, left);
}

bool AlgalonHoldsConstellation(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    for (AlgalonScanUnit const& constellation : state->constellations)
        if (constellation.active && constellation.victim == bot->GetGUID())
            return true;

    return false;
}

bool AlgalonHoleNear(Player* bot, float radius, Position* hole)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    for (AlgalonScanUnit const& candidate : state->holes)
    {
        if (bot->GetExactDist2d(candidate.position) > radius)
            continue;

        if (hole)
            *hole = candidate.position;

        return true;
    }

    return false;
}

Player* GetAlgalonBossTank(PlayerbotAI* botAI)
{
    Unit* boss = GetAlgalon(botAI);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    return victim ? victim->ToPlayer() : nullptr;
}

bool IsAlgalonSwapTank(Player* player)
{
    AlgalonEncounterState const* state = FindState(player);
    return state && state->swapPair.count(player->GetGUID());
}

uint8 GetAlgalonPhasePunchStacks(Player* player)
{
    Aura* aura = player ? player->GetAura(SPELL_ALGALON_PHASE_PUNCH) : nullptr;
    return aura ? aura->GetStackAmount() : 0;
}

bool AlgalonSpotInRoom(float x, float y)
{
    return ULDUAR_ALGALON_ROOM_CENTER.GetExactDist2d(x, y) <= ULDUAR_ALGALON_ROOM_CLAMP;
}
}
