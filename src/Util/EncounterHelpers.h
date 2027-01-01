/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ENCOUNTERHELPERS_H
#define PLAYERBOTS_ENCOUNTERHELPERS_H

#include "Common.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "Position.h"
#include <functional>
#include <initializer_list>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

class Action;
class Creature;
class Item;
class PlayerbotAI;
class Unit;
enum ReactStates : uint8;

namespace EncounterHelpers
{

// Constants

// Cheap, rough proxies for how far along an encounter is. 95% HP means the boss and raid are
// positioned, the tank has threat, and the fight proper has started, so it's time to use cooldowns.
// 10% means the boss is almost dead, so ignore adds and finish off the boss.
inline constexpr float BOSS_ENGAGED_HEALTH_PCT = 95.0f;
inline constexpr float BOSS_BURN_HEALTH_PCT = 10.0f;

// Instance Script Callers

// Determine if any boss encounter is active on mapId. The check works only for bosses that are
// scripted to report IN_PROGRESS (all TBC raid bosses do).
bool IsEncounterInProgress(Player* bot, uint32 mapId);
// Check if a specific boss encounter is in progress on mapId. To use, bossIds must be declared in
// the strategy and match the Data for the boss from the instance script. The function takes any
// WorldObject, so script hooks can call it to gate on any Unit or a DynamicObject.
bool IsBossInProgress(WorldObject* object, uint32 mapId, uint32 bossId);
// The lowest bossId on mapId that is IN_PROGRESS, if any.
std::optional<uint32> GetBossInProgress(Player* bot, uint32 mapId);

// Class Roles
// A job given to one raid member of a class, such as a mage tank.

// FindClassRoleChoice's general priority, declared lowest first: (1) an assistant (human or bot),
// (2) a preferred-spec bot (if applicable), and (3) any other bot.
enum class ClassRoleChoiceReason : uint8
{
    None,
    Bot,
    PreferredSpecBot,
    Assistant,
};
struct ClassRoleChoice
{
    ObjectGuid guid;
    ClassRoleChoiceReason reason = ClassRoleChoiceReason::None;

    bool operator==(ClassRoleChoice const&) const = default;
};
struct ClassRoleText
{
    char const* name = nullptr;
    char const* defaultText = nullptr;
};
struct ClassRole
{
    uint8 playerClass;
    std::optional<uint8> requiredSpec = std::nullopt;
    std::optional<uint8> preferredSpec = std::nullopt;
    ClassRoleText role;
    ClassRoleText candidate;
    ClassRoleText preferredCandidate = {};
};
// Not cleared by the raids' instance resets, since clearing announcedChoice would make the
// mechanic tracker repeat the announcement every second.
struct ClassRoleAssignment
{
    std::optional<ClassRoleChoice> choice;
    std::optional<ClassRoleChoice> announcedChoice;
};
struct ClassRoleSlot
{
    ClassRole const& role;
    ClassRoleAssignment& assignment;
};

// Priority from ClassRoleChoiceReason. Ties go to the highest gear score, then the lowest GUID.
ClassRoleChoice FindClassRoleChoice(PlayerbotAI* botAI, uint32 mapId, ClassRole const& role);
// Out of encounters, picks every class role player again. During one, picks a player only if the
// role is empty or its player has died or left, and announces the handover.
bool UpdateClassRoleAssignments(
    PlayerbotAI* botAI, uint32 mapId, std::initializer_list<ClassRoleSlot> slots);
// Announces any unannounced choice once the bot is within 2D announceDistance of the boss's spawn
// point, and forgets what was announced once it is beyond 2D rearmDistance. The announcement also
// requires that the boss be found alive within 3D rearmDistance. minAnnounceZ is for a boss above
// an area the raid visits earlier, such as Illidan above the Council. It doesn't affect the rearm.
bool UpdateClassRoleAnnouncement(
    PlayerbotAI* botAI, uint32 bossEntry, Position const& bossSpawn, float announceDistance,
    float rearmDistance, std::initializer_list<ClassRoleSlot> slots,
    std::optional<float> minAnnounceZ = std::nullopt);
// Null if nobody has the role, or its player is dead or not in the bot's instance.
Player* GetClassRolePlayer(Player* bot, ClassRoleAssignment const& assignment);
// Unlike GetClassRolePlayer, returns the GUID even while the player is dead or out of the instance.
ObjectGuid GetClassRolePlayerGuid(ClassRoleAssignment const& assignment);
bool IsClassRolePlayer(Player* bot, ClassRoleAssignment const& assignment);

// Instance Object Lists

// A cached creature or GameObject search kept once in the raid's instance state, instead of once
// per bot like a CalculatedValue, so one search serves every bot. Share a list only when its result
// is the same whichever bot runs the search: a fixed center and no per-bot filter. A search
// specific to a bot (e.g., nearby hazards) stays a CalculatedValue. Do not put a CalculatedValue on
// top; that only adds a second delay. A raid's reset clears its lists but does not count them in
// wasSet (see ResetInstanceObjectList).
struct InstanceObjectList
{
    std::optional<uint32> refreshedAt;
    GuidVector guids;
};
// The first read, and the first after intervalMs, runs search(bot) and stores the list. Later reads
// return it. Readers resolve each GUID and check what they need (usually IsAlive), so deaths,
// positions, and auras are current on every read, and intervalMs only delays a newly spawned unit.
// A longer intervalMs is fine for units present at the pull, while a shorter one is needed if bots
// must respond quickly to a spawn. Read each list through one getter, so every reader passes the
// same interval.
GuidVector const& GetInstanceObjectList(
    InstanceObjectList& list, uint32 intervalMs, Player* bot, GuidVector (*search)(Player*));
// Void because clearing a cache is not a reset worth the bot's tick: a reset action that returns
// true ends the tick, and a list read outside encounters (e.g., Illidan's speech check) would be
// set again before every reset.
void ResetInstanceObjectList(InstanceObjectList& list);
// Creatures of the entries within 2D radius of a fixed center, on the bot's map and in its phase,
// in loaded grids only. Living only unless includeDead. Unlike a search centered on the bot, the
// result is the same whichever bot runs it.
GuidVector FindCreatureGuidsAround(
    Player* bot, Position const& center, float radius, std::vector<uint32> const& entries,
    bool includeDead = false);
// The same for GameObjects, spawned or not; readers check isSpawned.
GuidVector FindGameObjectGuidsAround(
    Player* bot, Position const& center, float radius, std::vector<uint32> const& entries);

// Raid Target Icons (RTI)

// These marking functions do not allow the player to change the icon during the encounter.
bool MarkTargetWithIcon(Player* bot, Unit* target, uint8 iconId);
bool MarkTargetWithSkull(Player* bot, Unit* target);
bool MarkTargetWithSquare(Player* bot, Unit* target);
bool MarkTargetWithStar(Player* bot, Unit* target);
bool MarkTargetWithCircle(Player* bot, Unit* target);
bool MarkTargetWithDiamond(Player* bot, Unit* target);
bool MarkTargetWithTriangle(Player* bot, Unit* target);
bool MarkTargetWithCross(Player* bot, Unit* target);
bool MarkTargetWithMoon(Player* bot, Unit* target);
// For bots to set their RTI attack target to the specified icon.
void SetRtiTarget(PlayerbotAI* botAI, std::string const& rtiName);
// For clearing marks outside of combat and/or encounters so bots don't Leeroy on sight.
bool ClearTargetIcon(Player* bot, uint8 iconId);
// Clears the icon only if it is on one of the given entries (i.e., one marked by the strategy).
// This leaves icons players have manually put on other mobs or players.
bool ClearStrategyTargetIcon(Player* bot, uint8 iconId, std::initializer_list<uint32> entries);

// Movement

// For validating ground and collision in connection with issuing incremental movement. The caller
// gives a destination and how far to travel towards it per tick. The helper projects that step,
// checks whether the bot can actually take it, and returns where it lands. The returned stepZ is
// snapped to the ground, so a MoveTo() using this helper should pass stepZ rather than the bot's Z.
bool CanTakeStepTowards(
    Player* bot, float destinationX, float destinationY, float moveDist, float& stepX, float& stepY,
    float& stepZ);
// Calculate incremental movement to a position. No ground or collision is validated, unlike
// CanTakeStepTowards(). The Z position passed for the MoveTo() action using this helper should
// use the bot's Z, not the position's. Returns false once the bot is within arrivalDist.
bool GetStepToPosition(
    Player* bot, Position const& position, float arrivalDist, Unit* facing, float& stepX,
    float& stepY, bool& backwards);
// One step along the bot's path to a point, stopping short of it by stopDistance - 0.1 yd. The step
// follows the path corner-by-corner, rather than aiming at the far end of it, so a bot can move
// around an obstacle between it and the point. Measured in 3D. A 2D distance is never longer, so a
// caller testing arrival in 2D at the same distance sees the bot arrive no later than this does. A
// caller that keeps a bot at least stopDistance AWAY in 2D needs a margin for height changes.
bool GetPathStepTowardPoint(
    Player* bot, Position const& destination, float stopDistance, float stepDistance, float& stepX,
    float& stepY);
// The same as GetPathStepTowardPoint, but toward a unit's position.
bool GetPathStepTowardUnit(
    Player* bot, Unit* target, float stopDistance, float stepDistance, float& stepX, float& stepY);
// Snaps a point onto walkable ground and pulls it back to the first collision on the way there
Position ValidateFloorPoint(Player* bot, Position const& point);
// Same without the gameobject pass, for a point on or past a prop: walking bots never collide with one
Position ValidateStaticFloorPoint(Player* bot, Position const& point);
// A hazard and the distance a bot has to keep from it
using HazardCircle = std::pair<Position, float>;

// Some point of the 2D segment, ends included, lies strictly inside the circle. The sweep below only
// clears the spot itself, so an accept callback uses this to turn down a walk that crosses a hazard.
bool SegmentCrossesCircle(Position const& from, Position const& to, HazardCircle const& circle);

// Collision answers for one sweep grid, so a fallback sweep over the same rings skips the raycasts.
// One per Execute: the answers only hold while the bot stands where it stood.
struct HazardSweepCache
{
    float originX = 0.0f;
    float originY = 0.0f;
    float originZ = 0.0f;
    float distanceStep = 0.0f;
    float angleStep = 0.0f;
    std::unordered_map<uint32, std::pair<bool, Position>> tested;
};

// Nearest spot at least clearRadius from every hazard, or Position() when nothing within maxRadius is.
// Unlike FleePosition it isn't capped at Playerbots.FleeDistance, so it can clear a large blast.
Position FindNearestPositionClearOfHazards(Player* bot, std::vector<Position> const& hazards, float clearRadius,
                                           float maxRadius, float distanceStep = 2.0f,
                                           float angleStep = static_cast<float>(M_PI) / 8.0f,
                                           HazardSweepCache* cache = nullptr);

Position FindNearestPositionClearOfHazards(Player* bot, std::vector<Position> const& hazards, float clearRadius,
                                           float maxRadius, HazardSweepCache* cache);
Position FindNearestPositionClearOfHazards(Player* bot, std::vector<HazardCircle> const& hazards, float maxRadius,
                                           HazardSweepCache* cache);
// preferNear picks the closest spot inside the first ring that has one. accept runs after the collision
// check, which can hand back the bot's own spot at a wall. A caller that must move checks travel there.
Position FindNearestPositionClearOfHazards(Player* bot, std::vector<HazardCircle> const& hazards, float maxRadius,
                                           float distanceStep = 2.0f,
                                           float angleStep = static_cast<float>(M_PI) / 8.0f,
                                           Position const* preferNear = nullptr,
                                           std::function<bool(float, float)> const& accept = {},
                                           HazardSweepCache* cache = nullptr);
// Shortest sidestep out of the cone at the bot's current distance. coneAngle is the full arc width
Position GetPositionOutsideFrontalCone(Player* bot, Unit* source, float coneAngle, float margin = M_PI / 12.0f);
bool IsBotInFrontalCone(Player* bot, Unit* source, float coneAngle, float range);
// The distance from the target at which "set behind" puts the bot.
float GetSetBehindRadius(Player* bot, Unit* target);

// Spell Range

// Spell range checks in strategies serve one of three purposes, each with its own tool:
// (1) Holding a position. Will the standard movement leave the bot where it is? The "enemy out of
//     spell range" trigger moves a bot toward its current target beyond GetRange("spell") +
//     CONTACT_DISTANCE (29 yd edge to edge by default, but configurable). Use
//     IsWithinStandardSpellRange when a ranged bot holds a position (e.g., to skip targets it can't
//     attack from there). Healers move by a different trigger, "party member to heal out of spell
//     range", which this does not cover.
// (2) Casting. Will this cast succeed from here? CanCastSpell will pass an out-of-range target, so
//     first check IsInSpellReach. It applies the bot's range modifiers (talents, glyphs, gear) and
//     measures range in the way the server does for the spell's targeting. It takes a spell id. For
//     a spell with one rank, use its id constant. For a spell with ranks, get the bot's highest
//     known rank with AI_VALUE2(uint32, "spell id", name). Look the name up once and pass the id
//     to IsInSpellReach, CanCastSpell, and CastSpell, since the name versions of CanCastSpell and
//     CastSpell each repeat the lookup, which costs several times the range check. For many
//     targets, call GetSpellReach once and pass its result to IsInSpellReach for each target.
// (3) Choosing a position. Where should the bot stand? Use constants, which are the same for every
//     bot and can build other constexpr values. A position must be within the base range (without
//     modifiers) of every spell the bot casts from it, so that IsInSpellReach passes there. It
//     must also be within the standard spell range of whatever the bot attacks there, so that
//     IsWithinStandardSpellRange passes and the standard movement doesn't pull the bot away.

// GetSpellReach returns this for IsInSpellReach; callers don't need to read it.
enum class SpellReachType : uint8
{
    None,   // no such spell (e.g., id 0 from an unknown name), or no range entry
    Self,   // an area around the caster
    Point,  // cast at the target's position
    Melee,  // melee range
    Target, // cast on the target
};
struct SpellReach
{
    SpellReachType type = SpellReachType::None;
    float hostileRange = 0.0f;
    float friendlyRange = 0.0f;
};

// GetRange("spell") + CONTACT_DISTANCE. GetRange is a value lookup; get it once for many targets.
float GetStandardSpellRange(PlayerbotAI* botAI);
bool IsWithinStandardSpellRange(Player* bot, Unit* target, float standardSpellRange);
bool IsWithinStandardSpellRange(PlayerbotAI* botAI, Unit* target);
// How far the spell reaches from this caster (a bot or its pet), with the owner's modifiers to it
// from talents, glyphs, and gear.
SpellReach GetSpellReach(Unit* caster, uint32 spellId);
// Whether the spell reaches the target from where the caster stands. For a spell centered on the
// caster, whether its area reaches the target (a cone also needs the caster to face it). Tests max
// range only: CanCastSpell refuses a bot's target within min range or out of line of sight, but
// passes any spell the bot's pet has without checking.
bool IsInSpellReach(Unit* caster, Unit* target, SpellReach const& reach);
bool IsInSpellReach(Unit* caster, Unit* target, uint32 spellId);

// Player Getters

// Requires the main tank to be alive.
Player* GetGroupMainTank(Player* bot);
// Returns the alive assist tank of the specified index (0 = first, 1 = second, etc.)
Player* GetGroupAssistTank(Player* bot, uint8 index);
// Return the nearest alive player (human or bot) within the specified radius. Distance is
// measured by GetExactDist2d(), which does not take into account either player's CombatReach
// (i.e., their hitboxes), which are 1.5 yd for all races (1.95 yd with Bloodlust/Heroism active).
Player* GetNearestPlayerInRadius(Player* bot, float radius);
// Feign death keeps a creature alive at 1 HP, so IsAlive() alone doesn't mean it's still up
bool IsDownOrFeigning(Unit const* unit);

// Action Class Checks for Multipliers

// Major dps cooldowns, including Bloodlust and Hysteria. Primarily for use when it is desirable for
// bots to save cooldowns for particular phases (or for the pull, e.g., until
// BOSS_ENGAGED_HEALTH_PCT).
bool IsDpsCooldownAction(Player* bot, Action* action);
struct BurstHoldState
{
    ObjectGuid boss;
    uint32 sinceMs = 0;

    void Reset()
    {
        boss.Clear();
        sinceMs = 0;
    }
};
// True once the boss's victim has been a tank of the bot's group, any tank, for dwellMs straight. A
// caller that skips this call must Reset() the state, or a stale timer lets the next pull through.
bool TankHasHeldBoss(Player* bot, Unit* boss, BurstHoldState& state, uint32 dwellMs);
// Keep lust the shorter one, or the other cooldowns miss its haste.
inline constexpr uint32 LUST_TANK_HOLD_MS = 3000;
inline constexpr uint32 BURST_TANK_HOLD_MS = 5000;
bool IsBossCreature(Unit* unit);
// A boss on a vehicle, or one whose script never keeps a tank as its victim. The hold skips them.
bool NoTankCanHoldBoss(Unit const* boss);
// The bot's target. For Bloodlust and Hysteria, the main tank's boss when that target is no boss.
Unit* GetBurstTarget(PlayerbotAI* botAI, bool buffsOthers);
// Call it in the OnTick of every strategy that holds burst. Without it the hold never releases.
void TrackTankHold(PlayerbotAI* botAI);
// True once a tank has held target long enough for the cooldown, or when no hold applies to it.
bool TankHoldReleasesBurst(PlayerbotAI* botAI, Unit* target, bool isLust, bool buffsOthers);
// Blink and Disengage can break formations, send bots into hazards, and pull adds.
bool IsBlinkOrDisengage(Player* bot, Action* action);
// Killing Spree is a strong cooldown but in some cases needs to be disabled, primarily when
// specific melee positioning must be maintained.
bool IsKillingSpree(Player* bot, Action* action);
// Includes both single-target and AoE taunts, for any spec (Arms casts Mocking Blow).
bool IsTauntAction(Player* bot, Action* action);
// These abilities (e.g., Avenger's Shield) can be problematic on the pull for a council-type boss.
// Covers tanks only.
bool IsAoeThreatAction(Player* bot, Action* action);
// Attacks and casts a dps hold covers: any AttackAction or CastSpellAction, except a non-tank's
// heals.
bool IsDpsHoldCandidate(Player* bot, Action* action);
// Healing, buffs etc. go through a dps hold. Totems do not, as some are offensive. Tremor Totem is the exception.
float GetDpsHoldValue(Player* bot, Action* action);

// Stopping Attacks and Offensive Channels

// These exist instead of AttackStop + CastStop to stop offense without canceling heals or
// other non-offensive channels, optionally against one enemy only. To stop all attacks, shots,
// and channels, AttackStop + CastStop suffices, gated on what the bot is doing if the action should
// return true only when something is stopped.
//
// Except for SelectTarget, none of these helpers decides the bot's engine. In a fight, a bot leaves
// its combat engine through drop target, which runs when its current target is missing or invalid.
// - Hold and keep the target (StopAttackingAndChanneling or StopAttackingTarget): The hold lasts
//   one tick, so a multiplier is needed to prevent the bot from attacking again. If the multiplier
//   blocks every attack and spell, call StopAttackingAndChanneling. If it blocks attacks on only
//   one unit, call StopAttackingTarget on that unit.
// - Clear (StandDown): only if the bot has nothing to resume afterward. Drop target switches the
//   bot to its non-combat engine on the next tick unless a multiplier zeroes it. In either engine,
//   dps/tank assist will pick a target again unless a target exclusion or a multiplier prevents it.
// In any case, a spell in flight still lands, a filling cast bar can't be stopped by an action, and
// pets are not affected (CallBackPets would need to also be called).
//
// True if the bot's swing, auto shot, wand, or channel is aimed at the target. A channel on the
// ground at enemies counts as aimed at any enemy.
bool IsAttackingTarget(Player* bot, Unit* target);
// Stops everything offensive: the bot's swing, queued swing ability (e.g., Heroic Strike), auto
// shot or wand, and a channel aimed at any enemy. Unlike CastStop, it leaves non-offensive
// channels running (heals, Evocation, Hymn of Hope), since a dps hold lets heals through.
// Returns true if anything is stopped.
bool StopAttackingAndChanneling(Player* bot);
// Stops only what is aimed at the target: the bot's swing, auto shot or wand, and channel on the
// target enemy or on the ground at enemies, so attacks on other units continue. Non-offensive
// channels continue too. Returns true if anything is stopped.
bool StopAttackingTarget(Player* bot, Unit* target);
// Calls StopAttackingAndChanneling and clears the current target.
void StandDown(PlayerbotAI* botAI);
// Like calling Attack, but without attacking or sending a pet. This switches the bot to its combat
// engine and makes the unit its current target. Also calls StopAttackingTarget on the old target.
// This can hold dps upon a pull, or switch targets without starting an attack. A multiplier is
// needed to keep the bot from attacking the new target right after selection. Returns false if the
// unit isn't a valid target, or is already the current target of a bot in its combat engine.
bool SelectTarget(PlayerbotAI* botAI, Unit* target);

// Commanding Pets

// Functionally, the pet Follow command a player gives (PetHandler.cpp, COMMAND_FOLLOW), for every
// unit with pet controls: standard pets, controllable guardians, and charmed creatures. This does
// not change a pet's stance, so a pet called back this way will attack again. To keep pets out of a
// fight, use SetMinionStancesForHold, which also calls this.
void CallBackPets(Player* bot);
// The pet Attack command a player gives (PetHandler.cpp, COMMAND_ATTACK), for a pet, guardian, or
// charmed creature. A cast in progress is not stopped, but unlike for players, CastStop can be
// called from an action to interrupt a pet's pending cast. Returns true if a command was issued.
bool CommandPetAttack(Creature* pet, Unit* target);
// The same for the bot's own pet, but a passive pet stays passive.
bool CommandPetAttack(PlayerbotAI* botAI, Unit* target);
// Stops the attack of the bot's own pet.
void StopPet(PlayerbotAI* botAI);
// A pet or guardian set passive by a hold, and the stance to give back. A pet comes back with a
// new GUID after it dies or is dismissed, so it is found by its pet number; a guardian has none
// (0) and is found by GUID.
struct SavedMinionStance
{
    ObjectGuid guid;
    uint32 petNumber;
    ReactStates reactState;
};
// True if the unit is a living pet or guardian with pet controls.
bool IsControllableMinion(Unit* unit);
// True if the bot has a living pet or guardian with pet controls. Totems are in m_Controlled too,
// so this, not m_Controlled.empty(), is the cheap first check for a pet trigger.
bool HasControllableMinion(Player* bot);
// True if a pet or guardian with pet controls is passive outside a hold, or not passive in one.
bool IsMinionStanceWrongForHold(Player* bot, bool isHeld);
// Keeps pets and guardians with pet controls out of a fight while a hold lasts. When held, calls
// them back and sets them passive, saving each one's prior stance. When not held, restores the
// saved stances and drops them from the list, except a pet that isn't summoned, which keeps its
// entry until it returns. Returns true if a stance was set or restored. A raid action should keep
// savedStances as a member, with its reset calling this with isHeld false and clearing the list.
bool SetMinionStancesForHold(
    Player* bot, bool isHeld, std::vector<SavedMinionStance>& savedStances);

// Misdirection

// Misdirection (34477) is cast on a player or pet and puts an aura of the same id on the hunter.
// The hunter's next damaging hit uses up that aura and applies a 4s proc aura (35079). The target
// of 34477 gets no aura: the hunter's threat manager records it and sends it all the hunter's
// threat from the cast until 35079 ends. Misdirection is active while either aura is on the hunter.
bool IsMisdirectionActive(Player* bot);
// Active, or off cooldown.
bool CanUseMisdirection(Player* bot);
// Casts Misdirection on the tank, then while it is active, Steady Shot at the enemy whose threat
// the tank should get. Every spec has Steady Shot, and it keeps the hunter's casts on that enemy,
// whatever the hunter's current target. Auto Shot stays on the unit the hunter started shooting.
bool MisdirectToTank(PlayerbotAI* botAI, Unit* enemy, Player* tank);

// Locking Encounter States

// Sets the field if it is empty. Returns true if it did.
template <typename T, typename U>
bool EmplaceIfUnset(std::optional<T>& field, U&& value)
{
    if (field)
        return false;

    field.emplace(std::forward<U>(value));
    return true;
}
// Clears the field. Returns true if it had a value.
template <typename T>
bool ResetIfSet(std::optional<T>& field)
{
    bool const wasSet = field.has_value();
    field.reset();
    return wasSet;
}

// Miscellaneous

// True if this bot is on mapId and is the first living bot in the group in its instance, for giving
// one bot a job such as managing shared containers or marking targets.
bool IsMechanicTrackerBot(Player* bot, uint32 mapId);
// Grid search for dynamic objects for methods to avoid dynobj-based AoE hazards.
std::vector<Position> GetDynamicObjectPositions(Player* bot, float searchRadius, uint32 spellId);
// One grid visit for several spells, e.g. both ids of a difficulty-mapped one. Results in visit order
std::vector<Position> GetDynamicObjectPositions(Player* bot, float searchRadius,
                                                std::initializer_list<uint32> spellIds);
// Ice Block, Divine Shield, and/or Cloak of Shadows can be used to nullify or ignore several
// dangerous boss mechanics.
uint32 GetSelfImmunitySpell(Player* bot);

// false for a class without a taunt
bool CastClassTaunt(PlayerbotAI* botAI, Unit* target);
bool ClassTauntReady(PlayerbotAI* botAI);
char const* TankFormSpell(PlayerbotAI* botAI);
uint32 ReadyAreaShout(Player* bot);
bool CastAreaShout(PlayerbotAI* botAI);
// The cooldown casting it now would start, talents and glyphs included
int32 SpellCooldownMs(Player* bot, uint32 spellId);

// Nitro Boosts, the engineering boot tinker
inline constexpr uint32 NITRO_BOOSTS_ENCHANT = 3606;
inline constexpr uint32 NITRO_BOOSTS_USE_SPELL = 55004;
inline constexpr uint32 NITRO_BOOSTS_SPEED_SPELL = 54861;
inline constexpr float NITRO_BOOSTS_SPEED_FACTOR = 2.5f;
inline constexpr uint32 NITRO_BOOSTS_DURATION_MS = 5000;

Item* GetNitroBoostBoots(Player* bot);
// Boots on, off cooldown and usable now
bool NitroBoostsReady(Player* bot);
bool UseNitroBoosts(Player* bot);

}

#endif
