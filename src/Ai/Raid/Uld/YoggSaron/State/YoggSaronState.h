/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSTATE_H
#define PLAYERBOTS_YOGGSARONSTATE_H

#include "ObjectGuid.h"
#include "Position.h"
#include "RaidPredictiveHealing.h"
#include "YoggSaronCommon.h"
#include "YoggSaronShoutTurn.h"
#include <array>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

namespace UldYoggSaron
{
struct YoggSaronWalkLatch
{
    Position destination;
    float bestDistance = 0.0f;
    uint32 lastProgressMs = 0;
    uint32 lastAskedMs = 0;
    uint32 gaveUpMs = 0;
};

struct YoggSaronBrainLinkPair
{
    ObjectGuid owner;
    ObjectGuid partner;
    uint32 seenMs = 0;
};

struct YoggSaronMine
{
    struct DodgeSpot
    {
        Position spot;
        uint32 ms = 0;
    };

    DodgeSpot phase1Dodge;
    DodgeSpot phase2Dodge;
    DodgeSpot skullDodge;
    bool parked = false;
    bool returning = false;
    std::unordered_map<ObjectGuid, uint8> hushed;
    ObjectGuid petToggled;
    uint32 petToggledMs = 0;

    std::optional<uint32> leavingUntilMs;
    std::optional<uint32> exitLeadMs;
    YoggSaronRoom lastIllusionRoom = YOGG_SARON_ROOM_NONE;
    YoggSaronRoom floor = YOGG_SARON_ROOM_ARENA;
    std::unordered_map<std::string, std::vector<YoggSaronWalkLatch>> walks;
    uint32 spreadWave = 0;
    uint32 spreadUntilMs = 0;
    std::optional<Position> portalLeg;
    uint32 portalLegMs = 0;
    ObjectGuid shotSpotMark;
    uint32 shotSpotMs = 0;
    std::optional<Position> shotSpot;
    uint32 tankRebirthMs = 0;
    uint32 tankRebirthTries = 0;
    uint32 tankRebirthPhase2Ms = 0;
};

struct YoggSaronEncounterState
{
    std::unordered_map<ObjectGuid, uint8> portalSlot;
    GuidUnorderedSet reprisalHold;

    uint32 phase2StartMs = 0;
    uint32 lastWaveMs = 0;
    uint32 nextWaveMs = 0;
    uint32 waveOrdinal = 0;
    uint32 pullWaves = 0;
    bool brainLust = false;
    uint32 slotWave = 0;
    bool slotPortalsUp = false;

    GuidUnorderedSet benched;
    uint32 returnPlanWave = 0;

    std::unordered_map<ObjectGuid, YoggSaronMine> mine;

    uint32 shareWave = 0;
    std::unordered_map<ObjectGuid, uint8> icecrownCluster;
    enum StormwindRole : uint8
    {
        STORMWIND_FIRST,
        STORMWIND_HELPER,
        STORMWIND_DONE,
    };
    struct StormwindShare
    {
        ObjectGuid held;
        bool heldNear = false;
        StormwindRole role = STORMWIND_FIRST;
    };
    std::unordered_map<ObjectGuid, StormwindShare> stormwindShare;
    std::unordered_map<ObjectGuid, ObjectGuid> firstTentacle;
    struct IllusionShare
    {
        std::vector<ObjectGuid> allowed;
        bool staged = false;
    };
    std::unordered_map<ObjectGuid, IllusionShare> illusionShare;
    std::array<int8, 3> brainSpotSight{-1, -1, -1};

    uint32 handoverStartMs = 0;
    uint32 handoverRingMs = 0;

    std::unordered_map<ObjectGuid, uint32> squeezeClaims;

    std::unordered_map<ObjectGuid, uint32> novaClaims;
    std::unordered_map<ObjectGuid, std::pair<ObjectGuid, uint32>> novaCovers;
    std::unordered_map<ObjectGuid, uint32> novaGates;

    ObjectGuid phase1Focus;

    uint32 lastGuardianDeathMs = 0;

    struct BeaconDrag
    {
        ObjectGuid dragger;
        uint32 markEndedMs = 0;
        uint8 lane = 0;
        uint32 tauntMs = 0;
        uint32 hiddenMs = 0;
    };
    std::unordered_map<ObjectGuid, BeaconDrag> beaconDrags;
    uint32 beaconClockMs = 0;
    uint32 lastMarkMs = 0;
    uint32 stageDueMs = 0;
    uint32 beaconScanMs = 0;
    bool markWindow = false;
    std::unordered_map<ObjectGuid, uint8> beaconStages;
    std::vector<ObjectGuid> markKickers;
    struct BeaconReturn
    {
        ObjectGuid dragger;
        uint32 releasedMs = 0;
    };
    std::unordered_map<ObjectGuid, BeaconReturn> beaconReturns;
    std::unordered_map<ObjectGuid, uint32> beaconExternalClaims;
    uint32 humanCallScanMs = 0;
    uint32 castCutScanMs = 0;

    struct PowerBreak
    {
        ObjectGuid crusher;
        Position spot;
        Position exit;
        bool out = false;
        uint32 outMs = 0;
    };
    std::unordered_map<ObjectGuid, PowerBreak> powerBreaks;

    bool roarExpected = false;
    uint32 lastRoarMs = 0;
    uint32 roarClaimKey = 0;
    ObjectGuid roarClaimOwner;

    enum BrainHoldMode : uint8
    {
        BRAIN_HOLD_NONE,
        BRAIN_HOLD_DOTS,
        BRAIN_HOLD_FULL,
        BRAIN_HOLD_FINISH,
    };
    struct BrainHold
    {
        BrainHoldMode mode = BRAIN_HOLD_NONE;
        uint32 seenMs = 0;
        uint32 finishCastEndMs = 0;
    };
    std::unordered_map<ObjectGuid, BrainHold> brainHold;
    struct BrainPace
    {
        uint32 castEndMs = 0;
        uint32 startMs = 0;
        uint32 lastMs = 0;
        float startPct = 0.0f;
        float lastPct = 0.0f;
    };
    BrainPace brainPace;

    std::unordered_map<ObjectGuid, std::pair<ObjectGuid, uint32>> interruptClaims;
    std::unordered_map<ObjectGuid, uint32> kickNudges;
    uint32 kickScanMs = 0;

    struct TankSwap
    {
        ObjectGuid from;
        ObjectGuid to;
        uint32 startMs = 0;
    };
    TankSwap tankSwap;
    std::unordered_map<ObjectGuid, std::pair<ObjectGuid, uint32>> tankLohClaims;

    struct TankSave
    {
        uint32 bareSinceMs = 0;
        ObjectGuid caster;
        uint8 external = 0;
        uint32 electedMs = 0;
    };
    std::unordered_map<ObjectGuid, TankSave> tankSaves;
    std::unordered_map<ObjectGuid, uint32> savesPassed;
    uint32 saveScanMs = 0;

    uint32 phase3StartMs = 0;

    struct GazeClock
    {
        uint32 phaseMs = 0;
        uint32 lastMs = 0;
        bool up = false;
    };
    GazeClock gazeClock;

    struct AreaTaunt
    {
        ObjectGuid taunter;
        ObjectGuid protector;
        YoggSaronShoutTurn::Step step = YoggSaronShoutTurn::Step::None;
        uint32 coverMs = 0;
        ObjectGuid holder;
        uint32 shoutMs = 0;
    };
    AreaTaunt areaTaunt;
    std::unordered_map<ObjectGuid, uint32> areaCoverPassed;
    uint32 areaScanMs = 0;

    struct Army
    {
        ObjectGuid knight;
        uint32 dueMs = 0;
    };
    Army army;

    std::vector<YoggSaronBrainLinkPair> brainLinkPairs;

    uint32 tickMs = 0;

    PredictiveHealing::Prediction prediction;
};

YoggSaronEncounterState const* YoggSaronStateOf(WorldObject const* object);
YoggSaronMine& Mine(Player* self);
YoggSaronMine const* MineOf(Player* self);
YoggSaronRoom YoggSaronFloorOf(Player* bot);

void YoggSaronNoteBrainLinkPair(Unit* owner, Unit* partner);
void YoggSaronNoteGuardianDeath(Unit* guardian);
void NoteYoggSaronBeaconTaunt(Player* bot);
void ClaimYoggSaronBeaconDrag(Player* bot, ObjectGuid guardian, uint8 lane);
bool ClaimYoggSaronBeaconExternal(Player* bot, Player* victim);
void ClaimYoggSaronTankSwap(Player* bot, Player* holder);
bool ClaimYoggSaronTankLayOnHands(Player* bot, Player* tank);
bool ClaimYoggSaronRoar(Player* bot);
void NoteYoggSaronTankRebirth(Player* bot);
void ClaimYoggSaronInterrupt(Player* bot, Unit* caster);
bool ClaimYoggSaronNovaExternal(Player* bot);
bool ClaimYoggSaronNovaWindow(Player* bot);
bool ClaimYoggSaronSqueezeRescue(Player* bot, Player* victim);
void NoteYoggSaronAreaShout(Player* bot);
void NoteYoggSaronHealAhead(Player* healer, PredictiveHealing::HealAhead const& plan);
void NoteYoggSaronSpikeHeal(Player* healer);

void YoggSaronTick(PlayerbotAI* botAI);
void YoggSaronForgetPull(PlayerbotAI* botAI);
}

#endif
