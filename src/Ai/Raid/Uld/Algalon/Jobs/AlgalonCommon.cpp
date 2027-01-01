/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonCommon.h"
#include "AlgalonState.h"
#include "Chat.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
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
#include <algorithm>
#include <limits>
#include <string>
#include <vector>

using namespace EncounterHelpers;

namespace UldAlgalon
{
const Position ULDUAR_ALGALON_ROOM_CENTER = Position(1632.668f, -302.7656f, ULDUAR_ALGALON_FLOOR_Z);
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

bool InFight(Player* member)
{
    return member && member->IsInWorld() && member->IsAlive() && member->GetMapId() == ULDUAR_MAP_ID;
}

bool CanStayOut(Player* member) { return InFight(member) && !IsAlgalonPhased(member); }

bool IsBot(Player* member) { return member && AiOf(member); }

Position SpotAt(Position const& from, float angle, float yards, float z)
{
    return Position(from.GetPositionX() + std::cos(angle) * yards, from.GetPositionY() + std::sin(angle) * yards, z);
}

Ring RingAround(Position const& center, float radius, float z)
{
    Ring ring;
    for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
        ring[step] = SpotAt(center, static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP, radius, z);

    return ring;
}

Creature* FindAlgalon(Player* bot)
{
    InstanceScript* instance = bot && bot->GetMapId() == ULDUAR_MAP_ID ? bot->GetInstanceScript() : nullptr;
    Creature* algalon = instance ? instance->GetCreature(ULD_BOSS_ALGALON) : nullptr;
    return algalon && algalon->IsAlive() ? algalon : nullptr;
}

Spell* CurrentBigBang(Unit* boss)
{
    if (!boss || !boss->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    Spell* spell = boss->FindCurrentSpellBySpellId(SPELL_ALGALON_BIG_BANG);
    return spell ? spell : boss->FindCurrentSpellBySpellId(SPELL_ALGALON_BIG_BANG_25);
}

ObjectGuid GuidOf(Unit const* unit) { return unit ? unit->GetGUID() : ObjectGuid::Empty; }

ObjectGuid GuidOf(AlgalonScanUnit const* unit) { return unit ? unit->guid : ObjectGuid::Empty; }

Player* FindGroupMember(Group* group, ObjectGuid const& guid)
{
    if (guid.IsEmpty())
        return nullptr;

    for (Player* member : Members(group))
        if (member->GetGUID() == guid)
            return member;

    return nullptr;
}

ObjectGuid StarFocusOf(AlgalonEncounterState const& state, ObjectGuid const& member)
{
    ObjectGuid const finish = state.finishStar;
    bool const finishing = state.finisher == member || state.finishHelp.count(member);
    return !finish.IsEmpty() && !member.IsEmpty() && finishing ? finish : state.focusStar;
}

float NearestRaidMember(Group* group, Position const& spot)
{
    float nearest = std::numeric_limits<float>::max();
    for (Player* member : Unphased(group))
        nearest = std::min(nearest, member->GetExactDist2d(spot));

    return nearest;
}

float SegmentDistance(Position const& from, Position const& to, Position const& point)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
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
    return state.nextBigBangMs && !state.bigBangCasting &&
           MsUntil(state.nextBigBangMs, now) <= static_cast<int32>(seconds * IN_MILLISECONDS);
}

bool BossStillAfterBigBang(AlgalonEncounterState const& state, uint32 now)
{
    return state.lastBigBangEndMs &&
           getMSTimeDiff(state.lastBigBangEndMs, now) < ULDUAR_ALGALON_BIG_BANG_STILL_MS;
}

uint8 ReservedHoles(AlgalonEncounterState const& state, uint32 now)
{
    return state.bigBangCasting || BigBangDueWithin(state, ULDUAR_ALGALON_KITE_RESERVE_SECONDS, now)
               ? ULDUAR_ALGALON_KITE_RESERVED_HOLES
               : 0;
}

AlgalonScanUnit const* FindScanned(std::vector<AlgalonScanUnit> const& units, ObjectGuid const& guid)
{
    auto const found =
        std::find_if(units.begin(), units.end(), [&guid](AlgalonScanUnit const& unit) { return unit.guid == guid; });
    return found != units.end() ? &*found : nullptr;
}

Creature* Resolve(Player* bot, ObjectGuid const& guid)
{
    Creature* creature = guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*bot, guid);
    return creature && creature->IsAlive() ? creature : nullptr;
}

bool IsKiteHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole)
{
    return std::any_of(state.kiteHoleAssignments.begin(), state.kiteHoleAssignments.end(),
                       [&hole](auto const& kite) { return kite.second == hole.guid; });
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
    return hole.position.GetExactDist2d(from) <= reach &&
           std::none_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& other)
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
    auto const distance = [&](AlgalonScanUnit const& hole)
    {
        bool const taken = IsKiteHole(state, hole) || IsOwnHole(state, hole);
        return from.GetExactDist2d(hole.position) + (taken ? takenHolePenalty : 0.0f);
    };
    return Cheapest(state.holes, distance, Always);
}

int32 RunMs(Unit* unit, float yards)
{
    return static_cast<int32>(yards / std::max(1.0f, unit->GetSpeed(MOVE_RUN)) * IN_MILLISECONDS);
}

float YardsToShelter(Position const& from, Position const& hole)
{
    return std::max(0.0f, from.GetExactDist2d(hole) - ULDUAR_ALGALON_SHELTER_IN_RADIUS);
}

bool ShelterInReach(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole)
{
    int32 const remaining = state.bigBangCasting ? AlgalonBigBangRemainingMs(bot) : -1;
    return remaining < 0 ||
           RunMs(bot, YardsToShelter(*bot, hole.position)) + ULDUAR_ALGALON_LAST_IN_MARGIN_MS <= remaining;
}

AlgalonScanUnit const* ShelterHole(Player* bot, AlgalonEncounterState const& state)
{
    ObjectGuid const guid = bot->GetGUID();
    auto const assigned = [&](auto const& holes) -> AlgalonScanUnit const*
    {
        auto const own = holes.find(guid);
        return own != holes.end() ? FindScanned(state.holes, own->second) : nullptr;
    };

    AlgalonScanUnit const* const kite = state.handler == guid && AlgalonHoldsConstellation(bot)
                                            ? assigned(state.kiteHoleAssignments)
                                            : nullptr;
    if (kite && ShelterInReach(bot, state, *kite))
        return kite;

    if (AlgalonScanUnit const* own = assigned(state.ownHoles))
        return own;

    AlgalonScanUnit const* const latched = assigned(state.shelterAssignments);
    if (latched && latched != kite && !IsOwnHole(state, *latched, guid))
        return latched;

    return NearestShelter(state, *bot);
}

Player* FindTracker(Group* group)
{
    for (Player* member : Fighters(group))
        if (IsBot(member))
            return member;

    return nullptr;
}

std::vector<Player*> PairTanks(Group* group, AlgalonEncounterState const& state)
{
    std::vector<Player*> tanks;
    for (ObjectGuid const& guid : state.swapPair)
        if (Player* tank = FindGroupMember(group, guid))
            tanks.push_back(tank);

    return tanks;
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
    PlayerbotAI* senderAI = AiOf(sender);
    std::vector<Player*> const humans = senderAI ? senderAI->GetRealPlayersInGroup() : std::vector<Player*>();
    if (humans.empty())
        return;

    WorldPacket data;
    ChatHandler::BuildChatPacket(data, CHAT_MSG_RAID_WARNING, LANG_UNIVERSAL, sender->GetGUID(), {}, text,
                                 CHAT_TAG_NONE, sender->GetName());
    for (Player* human : humans)
        ServerFacade::instance().SendPacket(human, &data);
}

Player* BossHolder(Unit* boss) { return boss ? HeldBy(boss) : nullptr; }

AlgalonScanUnit const* UrgentStar(AlgalonEncounterState const& state)
{
    if (AlgalonScanUnit const* shelter = FindScanned(state.stars, state.shelterStar))
        return shelter;

    auto const lowest = [](AlgalonScanUnit const& star) { return std::make_pair(star.under, star.healthPct); };
    return Cheapest(state.stars, lowest, Always);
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

uint32 ExplosionMax(Unit const* member)
{
    return member->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25
                                           : ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10;
}

Position ClampIntoRoom(Position const& spot)
{
    float const fromCenter = ULDUAR_ALGALON_ROOM_CENTER.GetExactDist2d(spot);
    if (fromCenter <= ULDUAR_ALGALON_ROOM_CLAMP)
        return spot;

    float const scale = ULDUAR_ALGALON_ROOM_CLAMP / fromCenter;
    float const x = ULDUAR_ALGALON_ROOM_CENTER.GetPositionX();
    float const y = ULDUAR_ALGALON_ROOM_CENTER.GetPositionY();
    return Position(x + (spot.GetPositionX() - x) * scale, y + (spot.GetPositionY() - y) * scale, spot.GetPositionZ());
}

bool StarDying(AlgalonScanUnit const& star)
{
    return star.healthPct <= ULDUAR_ALGALON_STAR_DYING_HP_PCT ||
           star.healthPct / star.lossPctPerSec * IN_MILLISECONDS <= ULDUAR_ALGALON_STAR_DYING_MS;
}

bool DyingStarNear(AlgalonEncounterState const& state, Position const& spot, float radius)
{
    return std::any_of(state.stars.begin(), state.stars.end(), [&](AlgalonScanUnit const& star)
                       { return StarDying(star) && spot.GetExactDist2d(star.position) < radius; });
}

bool ClearOfHoles(AlgalonEncounterState const& state, Position const& spot)
{
    return std::none_of(state.holes.begin(), state.holes.end(), [&spot](AlgalonScanUnit const& hole)
                        { return hole.position.GetExactDist2d(spot) < ULDUAR_ALGALON_HOLE_EXIT_RADIUS; });
}

bool ClearOfMarkers(AlgalonEncounterState const& state, Position const& spot)
{
    return std::none_of(state.markers.begin(), state.markers.end(), [&spot](AlgalonScanUnit const& marker)
                        { return marker.position.GetExactDist2d(spot) < ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE; });
}

AlgalonScanUnit const* HoleAcrossPath(AlgalonEncounterState const& state, Position const& from, Position const& to,
                                      bool phased, float clearance)
{
    float const inside = phased ? ULDUAR_ALGALON_HOLE_EXIT_RADIUS : ULDUAR_ALGALON_SHELTER_RADIUS;
    auto const start = [&from](AlgalonScanUnit const& hole) { return hole.position.GetExactDist2d(from); };
    AlgalonScanUnit const* const leaving =
        Cheapest(state.holes, start, [&](AlgalonScanUnit const& hole) { return start(hole) <= inside; });
    for (AlgalonScanUnit const& hole : state.holes)
        if (&hole != leaving &&
            SegmentDistance(from, to, hole.position) <
                std::min(clearance, std::max(start(hole) - 0.5f, ULDUAR_ALGALON_SHELTER_RADIUS)))
            return &hole;

    return nullptr;
}

bool FindHoleDetour(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& to,
                    Position& waypoint)
{
    bool const phased = IsAlgalonPhased(bot);
    float const remaining = bot->GetExactDist2d(to);
    Ring const ring = RingAround(hole.position, ULDUAR_ALGALON_HOLE_DETOUR_RADIUS, to.GetPositionZ());
    Position const* const pick = Cheapest(
        ring,
        [&](Position const& point)
        {
            return std::make_pair(HoleAcrossPath(state, point, to, false) != nullptr,
                                  bot->GetExactDist2d(point) + to.GetExactDist2d(point));
        },
        [&](Position const& point)
        {
            return to.GetExactDist2d(point) < remaining - 1.0f && AlgalonSpotInRoom(point) &&
                   ClearOfHoles(state, point) && ClearOfMarkers(state, point) &&
                   !HoleAcrossPath(state, *bot, point, phased);
        });
    if (pick)
        waypoint = ValidateFloorPoint(bot, *pick);

    return pick;
}

uint32 SpellIdOf(Player* player, char const* spell)
{
    PlayerbotAI* playerAI = AiOf(player);
    return playerAI ? playerAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get() : 0;
}

bool CanPay(Player* caster, SpellInfo const* info)
{
    return info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE ||
           static_cast<int32>(caster->GetPower(Powers(info->PowerType))) >=
               info->CalcPowerCost(caster, info->GetSchoolMask());
}

uint32 ExternalSpell(Player* provider, char const* spell, bool phasedToo)
{
    if (!InFight(provider) || (!phasedToo && IsAlgalonPhased(provider)))
        return 0;

    uint32 const spellId = SpellIdOf(provider, spell);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && CanPay(provider, info) && !provider->GetSpellHistory()->HasCooldown(spellId) ? spellId : 0;
}

bool ExternalReaches(Player* provider, uint32 spellId, Player* target)
{
    PlayerbotAI* providerAI = AiOf(provider);
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!providerAI || !info)
        return false;

    if (provider != target && (!provider->IsWithinDistInMap(target, info->GetMaxRange(true, provider)) ||
                               !provider->IsWithinLOSInMap(target)))
        return false;

    return providerAI->CanCastSpell(spellId, target);
}

bool CastOn(Player* bot, char const* spell, Unit* target)
{
    return spell && target && AiOf(bot)->CastSpell(spell, target);
}

void StopCasting(Player* bot, bool channelsToo)
{
    if (bot->IsNonMeleeSpellCast(false, !channelsToo, true) || bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
        bot->InterruptNonMeleeSpells(false);
}

LastMovement& Booking(Player* bot)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
}

bool ReleaseStalledWalk(Player* bot)
{
    LastMovement& last = Booking(bot);
    if (bot->isMoving() || !last.msTime || getMSTimeDiff(last.msTime, getMSTime()) <= ULDUAR_ALGALON_STALL_MS)
        return false;

    last.clear();
    return true;
}

void DropForeignBooking(Player* bot, Position const& own, MovementPriority upTo)
{
    LastMovement& last = Booking(bot);
    if (last.msTime && last.priority <= upTo && own.GetExactDist2d(last.lastMoveShort) > 0.5f)
        last.clear();
}

bool AlgalonInRoom(Player* bot)
{
    return bot && bot->GetMapId() == ULDUAR_MAP_ID &&
           bot->GetExactDist2d(ULDUAR_ALGALON_ROOM_CENTER) <= ULDUAR_ALGALON_ROOM_RADIUS &&
           bot->GetPositionZ() >= ULDUAR_ALGALON_ROOM_Z_MIN && bot->GetPositionZ() <= ULDUAR_ALGALON_ROOM_Z_MAX;
}

bool AlgalonPresent(Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    return boss && boss->GetFaction() != FACTION_FRIENDLY && AlgalonInRoom(bot);
}

Creature* EngagedAlgalon(Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    return boss && boss->IsInCombat() && boss->GetFaction() != FACTION_FRIENDLY ? boss : nullptr;
}

bool AlgalonEngaged(Player* bot) { return EngagedAlgalon(bot) != nullptr; }

bool AlgalonInPhaseOne(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->phase == AlgalonPhase::One;
}

bool IsAlgalonPhased(Unit const* unit) { return unit && !(unit->GetPhaseMask() & PHASEMASK_NORMAL); }

bool AlgalonBigBangCasting(Player* bot) { return CurrentBigBang(FindAlgalon(bot)) != nullptr; }

int32 AlgalonBigBangRemainingMs(Player* bot)
{
    Spell* spell = CurrentBigBang(FindAlgalon(bot));
    return spell ? spell->GetCastTimeRemaining() : -1;
}

bool AlgalonBigBangWithin(Player* bot, uint32 seconds)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && BigBangDueWithin(*state, seconds, getMSTime());
}

bool AlgalonBigBangLatched(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    return state && state->bigBangCasting;
}

bool AlgalonPhaseStripPending(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    return state && (state->bigBangCasting || BossStillAfterBigBang(*state, getMSTime()));
}

int32 AlgalonMsToBigBangHit(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    if (!state || !state->nextBigBangMs)
        return std::numeric_limits<int32>::max();

    if (state->bigBangCasting)
        return 0;

    return std::max(0, MsUntil(state->nextBigBangMs, getMSTime()) + ULDUAR_ALGALON_BIG_BANG_CAST_MS);
}

bool AlgalonHoldsConstellation(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && std::any_of(state->constellations.begin(), state->constellations.end(),
                                [bot](AlgalonScanUnit const& constellation)
                                { return constellation.active && constellation.victim == bot->GetGUID(); });
}

bool AlgalonHoleNear(Player* bot, float radius)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && std::any_of(state->holes.begin(), state->holes.end(), [&](AlgalonScanUnit const& hole)
                                { return bot->GetExactDist2d(hole.position) <= radius; });
}

Player* GetAlgalonBossTank(Player* bot) { return BossHolder(FindAlgalon(bot)); }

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

bool AlgalonSpotInRoom(Position const& spot)
{
    return ULDUAR_ALGALON_ROOM_CENTER.GetExactDist2d(spot) <= ULDUAR_ALGALON_ROOM_CLAMP;
}
}
