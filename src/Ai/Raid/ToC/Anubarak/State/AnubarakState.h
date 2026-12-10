/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKSTATE_H
#define PLAYERBOTS_TOCANUBARAKSTATE_H

#include <deque>
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AnubarakKitePlanner.h"
#include "AnubarakPursuit.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"

class Creature;
class Player;
class PlayerbotAI;

namespace ToCAnubarak
{
enum class AnubarakPhase : uint8
{
    None = 0,
    Surface = 1,
    Submerged = 2,
    Swarm = 3
};

enum class AnubarakKiteStage : uint8
{
    None,
    Run,
    Boost,
    Immune,
    Patch
};

struct AnubarakKiteBoost
{
    uint32 spellId = 0;
    bool nitro = false;
    bool face = false;
    float facing = 0.0f;
    bool catForm = false;
    ObjectGuid target;
};

enum class AnubarakHealDuty : uint8
{
    None,
    Cold,
    Tank
};

struct SphereDuty
{
    ObjectGuid shooter;
    ObjectGuid sphere;
    char const* label = "none";
};

struct StrikeDuty
{
    ObjectGuid caster;
    ObjectGuid interrupter;
    char const* areaStun = nullptr;
    bool walk = false;
};

struct DragLegLatch
{
    bool valid = false;
    ObjectGuid tank;
    Position point;
    Position tankSpot;
    bool preStep = false;
    Position preStepSpot;
    uint32 plannedMs = 0;
    bool bossMoved = false;
    bool arrived = false;
    uint32 arrivedMs = 0;
};

struct DodgeHold
{
    Position spot;
    Position home;
    ObjectGuid kiter;
    uint32 setMs = 0;
    bool arrived = false;
};

struct ThreatCapLatch
{
    bool capped = false;
    bool memoValid = false;
    uint32 memoMs = 0;
    bool value = false;
};

struct ProtectClaim
{
    bool memoValid = false;
    uint32 memoMs = 0;
    ObjectGuid kiter;
    ObjectGuid protector;
    uint32 claimMs = 0;
    std::vector<ObjectGuid> passed;
    bool need = false;
    bool spikeInImmunityRange = false;
    bool spikeFaster = false;
    bool standReachable = false;
    bool heroic = false;
    bool selfDue = false;
};

struct EscortRead
{
    bool memoValid = false;
    uint32 memoMs = 0;
    ObjectGuid paladin;
    bool spotValid = false;
    Position spot;
};

struct FreedomRead
{
    bool memoValid = false;
    uint32 memoMs = 0;
    ObjectGuid kiter;
    ObjectGuid paladin;
};

struct GripDuty
{
    ObjectGuid dk;
    ObjectGuid sphere;
    uint8 side = 0;
    Position stand;
    bool relay = false;
};

struct GripRelay
{
    ObjectGuid dk;
    Position post;
    Position from;
    uint32 landedMs = 0;
    bool closed = false;
};

struct GripCast
{
    bool valid = false;
    ObjectGuid dk;
    ObjectGuid sphere;
    uint32 castMs = 0;
    Position from;
    bool landed = false;
    float startDist = 0.0f;
    bool relayLink = false;
    ObjectGuid prevDk;
    Position prevFrom;
};

struct BurrowerExit
{
    uint8 side = 0;
    uint32 seenMs = 0;
    bool late = false;
};

struct SideNeed
{
    bool open = false;
    uint32 sinceMs = 0;
};

struct KiteStageRead
{
    bool valid = false;
    uint32 ms = 0;
    ObjectGuid kiter;
    AnubarakKiteStage stage = AnubarakKiteStage::None;
    AnubarakKiteBoost boost;
};

struct KitePlan
{
    bool valid = false;
    ObjectGuid kiter;
    uint32 judgedMs = 0;
    uint32 pickedMs = 0;
    AnubarakKitePlanner::Candidate candidate;
    AnubarakKitePlanner::Outcome outcome;
    ObjectGuid hand;
    bool handLanded = false;
    ObjectGuid patchGuid;
    Position patchPos;
    Position lastPos;
    uint32 lastPosMs = 0;
};

struct EscortPostLatch
{
    bool valid = false;
    ObjectGuid kiter;
    Position catchPoint;
    Position post;
};

struct EscortPatchLatch
{
    bool valid = false;
    ObjectGuid kiter;
    ObjectGuid patch;
    Position post;
};

struct SettleWatch
{
    uint32 sinceMs = 0;
};

struct SendStandWatch
{
    uint32 sinceMs = 0;
    Position tankAt;
};

struct SendCall
{
    bool on = false;
    bool told = false;
    uint32 toldMs = 0;
};

struct SendSide
{
    uint8 up = 0;
    uint8 need = 0;
    bool allDue = false;
};

struct MeleeStandLatch
{
    ObjectGuid burrower;
    Position at;
    Position stand;
};

struct RefillKey
{
    ObjectGuid held[2];
    uint8 homes = 0;
    bool firstPairDone = false;

    bool operator==(RefillKey const& other) const
    {
        return held[0] == other.held[0] && held[1] == other.held[1] && homes == other.homes &&
               firstPairDone == other.firstPairDone;
    }
};

struct PushSample
{
    uint32 ms = 0;
    float healthPct = 100.0f;
    float share = 0.0f;
};

struct HealOnTheWay
{
    ObjectGuid caster;
    ObjectGuid target;
};

struct RedirectRoster
{
    std::vector<ObjectGuid> hunters;
    ObjectGuid firstRogue;
};

struct AnubarakMine
{
    ThreatCapLatch threatCap;
    ThreatCapLatch sideBossCap;
    std::map<ObjectGuid, bool> burrowerCaps;
    std::map<ObjectGuid, bool> burrowerAreaCaps;
    std::optional<MeleeStandLatch> meleeStand;
    std::optional<DodgeHold> dodgeHold;
    DragLegLatch drag;
    bool dragFreeValid = false;
    uint32 dragFreeMs = 0;
    bool behindGone = false;
    bool stopFailed = false;
    uint32 stopFailedMs = 0;
};

struct AnubarakState
{
    ObjectGuid patch0{};
    ObjectGuid patch1{};
    ObjectGuid focus0{};
    ObjectGuid focus1{};
    int standIn{-1};
    uint32 wave{};
    std::unordered_map<ObjectGuid, uint32> dpsSide;
    bool dpsSideValid = false;
    uint32 dpsSideWave = 0;
    GuidUnorderedSet sideMelee;
    bool sideMeleeOn[2] = {false, false};
    bool sideMeleeMemoValid = false;
    uint32 sideMeleeMemoMs = 0;

    bool engagedSeen = false;
    uint32 lastEngagedMs = 0;
    uint32 pullMs = 0;
    bool chamberTriggerSent = false;
    uint32 chamberTriggerMs = 0;
    bool swarm = false;
    uint32 swarmMs = 0;
    float swarmHpPct = 30.0f;
    std::unordered_set<ObjectGuid> swarmBurrowers;
    std::deque<std::pair<uint32, uint32>> swarmHealth;
    bool waveLeave = false;
    uint32 waveReadMs = 0;
    size_t waveAlive = 0;
    uint32 surfacedMs = 0;
    float surfacedHpPct = 100.0f;
    std::deque<PushSample> pushSamples;
    bool push = false;
    uint32 pushMs = 0;
    float pushHpPct = 100.0f;
    float pushPerS = 0.0f;
    uint32 submergedMs = 0;
    uint32 submerges = 0;
    bool submergeSpotValid = false;
    Position submergeSpot;
    bool submergeDragStarted = false;
    ObjectGuid mainTank;
    ObjectGuid sideTanks[2];
    bool humanSwapValid = false;
    uint32 humanSwapMs = 0;
    std::vector<ObjectGuid> deadSideTanks;
    ObjectGuid kiter;
    ObjectGuid kitePatchKiter;

    std::unordered_map<ObjectGuid, BurrowerExit> exits;
    bool waveSeen = false;
    uint32 lastWaveMs = 0;
    GuidUnorderedSet lateLeft;

    std::unordered_map<ObjectGuid, SettleWatch> settles;

    uint32 sending{};
    uint32 sendFromMs = 0;
    uint32 sendTrackMs = 0;
    GuidUnorderedSet sent;
    std::unordered_set<ObjectGuid> sendMet;
    std::unordered_map<ObjectGuid, uint32> sendUnder;
    std::unordered_map<ObjectGuid, uint32> sendBelow;
    std::unordered_map<ObjectGuid, SendStandWatch> sendStands;
    GuidUnorderedSet sendFrost;
    SendCall sendCalls[2];
    uint32 waveCount[2] = {0, 0};
    SendSide sendSides[2];
    ObjectGuid send0{};
    ObjectGuid send1{};
    std::vector<ObjectGuid> sendOrder;
    std::vector<ObjectGuid> sendShooters;
    bool sendHoldValid[2] = {false, false};
    bool sendHoldTried = false;
    uint32 sendHoldMs = 0;
    Position sendHoldPatch[2];
    Position sendHold0{};
    Position sendHold1{};
    bool sendMeetValid[2] = {false, false};
    Position sendMeet0{};
    Position sendMeet1{};

    bool kiteBudgetSet = false;
    uint32 kiteBudgetFlying = 0;
    uint32 kiteLeftover = 0;
    std::unordered_set<ObjectGuid> kitePatchesSeen;
    std::unordered_set<ObjectGuid> kitePatchesLanded;
    uint32 kitePatchesSpent = 0;
    bool tankPatchSeen[2] = {false, false};
    Position tankPatchPos[2];
    KiteStageRead kiteStage;
    KitePlan kitePlan;
    EscortPostLatch escortPost;
    EscortPatchLatch escortPatch;
    ObjectGuid standby;
    ObjectGuid standbyKiter;
    bool submergePosValid = false;
    Position submergePos;

    SideNeed needs[2];
    GripCast grips[2];
    GripRelay relays[2];
    std::vector<GripDuty> gripDuties;
    std::unordered_map<ObjectGuid, uint8> grippedFor;
    std::unordered_set<ObjectGuid> farGripped;

    std::unordered_map<ObjectGuid, uint8> sphereHomes;
    bool firstPairDone = false;
    bool refillKeyValid = false;
    RefillKey refillKey;
    bool refillValid[2] = {false, false};
    Position refill[2];
    Position spot0{};
    Position spot1{};

    bool raidPointValid = false;
    Position raidPointAnchor;
    Position raidPoint;
    bool raidPointHeld = false;
    uint32 raidPointHeldMs = 0;

    bool phaseMemoValid = false;
    uint32 phaseMemoMs = 0;
    AnubarakPhase phaseValue = AnubarakPhase::None;

    bool sweepMemoValid = false;
    uint32 sweepMemoMs = 0;
    std::vector<ObjectGuid> spheres;
    std::vector<ObjectGuid> burrowers;
    std::vector<ObjectGuid> scarabs;
    ObjectGuid spikeGuid;

    bool dutyMemoValid = false;
    uint32 dutyMemoMs = 0;
    ObjectGuid dutyGroup;
    std::vector<SphereDuty> duties;

    bool strikeMemoValid = false;
    uint32 strikeMemoMs = 0;
    ObjectGuid strikeGroup;
    std::vector<StrikeDuty> strikes;

    bool bossStillValid = false;
    uint32 bossStillMs = 0;
    Position bossStillPos;
    float submergeSpotClearance = 0.0f;

    std::unordered_map<ObjectGuid, AnubarakMine> mine;
    bool behindSet = false;
    uint32 behindTriedMs = 0;
    std::map<ObjectGuid, Position> behindStands;
    std::unordered_map<ObjectGuid, AnubarakHealDuty> healDuty;
    std::unordered_map<ObjectGuid, ObjectGuid> coldOf;
    std::vector<ObjectGuid> coldAtRisk;
    bool healDutySet = false;
    bool coldMemoValid = false;
    uint32 coldMemoMs = 0;
    uint32 coldHealersAlive = 0;
    uint32 tankHealersAlive = 0;
    ProtectClaim protect;
    EscortRead escort;
    FreedomRead freedom;
    ObjectGuid lightJudge;
    bool lightDue = false;
    bool lightMemoValid = false;
    uint32 lightMemoMs = 0;
};

AnubarakState const* StateOf(PlayerbotAI* botAI);
AnubarakState const* LatchesOf(Player* player);
AnubarakState const* SweepOf(Player* bot);
AnubarakMine* Mine(Player* self);
AnubarakMine const* MineOf(Player* self);
void SetAnubarakDodgeHold(Player* bot, Position const& spot);
bool ClaimAnubarakChamberTrigger(Player* bot);
void ClearAnubarakDrag(Player* bot);
void NoteAnubarakStopFailed(Player* bot);
void TrackAnubarakGripCast(Player* bot, Creature* sphere, uint8 side);
void TickAnubarak(PlayerbotAI* botAI);
}

#endif
