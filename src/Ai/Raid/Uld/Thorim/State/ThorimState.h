/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSTATE_H
#define PLAYERBOTS_ULDTHORIMSTATE_H

#include "RaidPredictiveHealing.h"
#include "ThorimCommon.h"
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace UldThorim
{
inline constexpr uint32 ULDUAR_THORIM_STATE_STALE_MS = 2000;

struct ThorimRangedShelter
{
    ObjectGuid orb;
    uint8 orbIndex = 0;
    bool sheltered = false;
    uint32 stepSoughtMs = 0;
    bool stepped = false;
    bool chainChecked = false;
    bool chainWait = false;
    Position step;
};

struct ThorimRingChainHold
{
    uint32 litMs = 0;
    bool waiting = false;
    bool released = false;
};

struct ThorimNovaStep
{
    uint32 landedMs = 0;
    uint32 soughtMs = 0;
    bool stepped = false;
    bool walkBackDone = false;
    bool walkHeld = false;
    Position step;
};

struct ThorimStepPass
{
    float radius;
    bool pastRing;
    bool clearOfTanks;
    bool clearOfSlots;
    bool clearOfCamp;
    bool clearOfPath;
};

struct ThorimBlizzardStep
{
    uint32 seenMs = 0;
    ThorimStepPass pass{};
    Position at;
};

struct ThorimMine
{
    ThorimRangedShelter shelter;
    ThorimRingChainHold chainHold;
    ThorimNovaStep novaStep;
    ThorimBlizzardStep blizzardStep;
    uint32 castBreakLitMs = 0;
    uint32 novaBreakLandedMs = 0;
    uint32 slowDispelLitMs = 0;
    uint32 smashBreakMs = 0;
    uint32 lateHoldOpened = 0;
    uint32 leashWalkMs = 0;
    bool backing = false;
};

struct ThorimRingSlot
{
    float latched = 0.0f;
    float composed = 0.0f;
};

struct ThorimLeaderLook
{
    uint32 tick = 0;
    Player* leader = nullptr;
};

struct ThorimPull
{
    std::array<ThorimLeaderLook, 2> leaders;
    std::vector<Player*> arenaRing;
    uint32 arenaRingTick = 0;
    uint32 meleeSlotsTick = 0;
    uint32 rangedSlotsTick = 0;
    uint32 openingSlotsTick = 0;
    uint32 balconyHoldSlotsTick = 0;

    std::array<ThorimRingSlot, ULDUAR_THORIM_MELEE_SLOTS> ringSlots;
    float ringAnchor = 0.0f;
    bool ringLatched = false;
    ObjectGuid ringOrb;
    uint32 ringSolveMs = 0;

    std::unordered_map<ObjectGuid, ThorimMine> mine;
    uint32 chainLightningEndMs = 0;
    uint32 chainLightningStartMs = 0;

    uint32 runicSmashSeenMs = 0;
    uint32 smashScanMs = 0;
    uint32 orbScanMs = 0;
    uint32 lightningOrbScanMs = 0;
    uint32 lightningOrbLitMs = 0;
    uint32 lightningOrbLastLitMs = 0;

    std::vector<Position> blizzardSpots;
    std::vector<Position> blizzardBunnies;
    uint32 blizzardScanMs = 0;

    ObjectGuid bossGuid;
    Unit* boss = nullptr;
    uint32 bossTick = 0;
    ObjectGuid colossusGuid;
    uint32 colossusScanMs = 0;
    ObjectGuid runeGiantGuid;
    uint32 runeGiantScanMs = 0;
    uint32 giantClimbScanMs = 0;

    uint32 unreachableSinceMs = 0;
    std::unordered_map<ObjectGuid, uint32> gauntletUnreachableSinceMs;

    uint32 unbalancingStrikeMs = 0;
    uint32 strikeScanMs = 0;

    ObjectGuid holdTank;
    uint32 holdSerial = 0;
    uint32 holdSinceMs = 0;
    uint32 holdStacks = 0;
    bool holdCovered = false;
    bool holdPair = false;
    uint32 holdScanMs = 0;
    uint8 holdExternal = 0;
    uint32 holdExternalDone = 0;

    uint32 handElectedMs = 0;
    uint32 handDone = 0;
    uint32 handAgainDone = 0;
    uint32 handScanMs = 0;

    Position sifSpot;
    uint32 sifLandedMs = 0;
    uint32 sifNovaMs = 0;
    uint32 sifScanMs = 0;

    uint32 humanSquadScanMs = 0;

    std::unordered_map<ObjectGuid, uint32> petRecallMs;
    std::unordered_map<ObjectGuid, uint32> petUnreachSinceMs;

    std::unordered_map<ObjectGuid, uint32> packHealth;
    uint32 packHurtMs = 0;
    uint32 packScanMs = 0;
    uint8 leadNext = 0;
    uint32 leadStepMs = 0;
};

struct ThorimEncounterState : ThorimPull
{
    uint32 refreshMs = 0;
    uint32 freshTick = 0;

    std::unordered_map<ObjectGuid, uint8> meleeSlots;
    std::unordered_map<ObjectGuid, uint8> rangedSlots;
    std::unordered_map<ObjectGuid, uint8> openingSlots;
    std::unordered_map<ObjectGuid, uint8> balconyHoldSlots;
    GuidUnorderedSet openingReleased;
    uint32 phase2StartMs{};

    ObjectGuid humanCallHolder;
    bool humanCallTurnDone = false;
    uint32 humanCallTurnMs = 0;
    bool humanCallTurnLate = false;
    uint32 humanCallScanMs = 0;

    uint32 runicSmashSide{};
    ObjectGuid chargedOrbGuid{};
    ObjectGuid lightningOrbGuid{};
    std::unordered_map<ObjectGuid, Position> orbEscapes;
    bool giantClimb{};

    ObjectGuid leverGuid;
    ObjectGuid colossusDoorsGuid;
    ObjectGuid giantDoorsGuid;

    GuidUnorderedSet barrierBailing;

    ObjectGuid frostAuraPaladin{};
    uint32 frostAuraScanMs = 0;
    ObjectGuid anchorTank{};
    uint32 anchorTankScanMs = 0;

    ObjectGuid unreachable{};
    std::unordered_map<ObjectGuid, ObjectGuid> gauntletUnreachable;

    PredictiveHealing::Prediction prediction;

    ObjectGuid holdExternalCaster{};
    ObjectGuid handCaster{};
    ObjectGuid handReserve{};
    ObjectGuid handReserveNext{};

    bool sifJoined{};

    std::unordered_map<ObjectGuid, uint8> squads;
    bool squadsAssigned{};

    std::unordered_map<ObjectGuid, ObjectGuid> dpsTargets;
    GuidUnorderedSet followMasterStripped;
    std::unordered_map<ObjectGuid, uint8> balconyStep;
    ThorimBalconyRelease balconyRelease{};
    std::unordered_map<ObjectGuid, ObjectGuid> petRecalls;
    GuidUnorderedSet arenaAnchorArrived;
    GuidUnorderedSet ringArrived;
    GuidUnorderedSet ringStepped;

    ObjectGuid packSeekMob{};
    bool leverPulled{};
    bool marksCleared{};

    std::unordered_set<ObjectGuid> resetDone;
};

void RefreshThorimBoss(ThorimEncounterState& state, Player* bot);
void RefreshThorimColossus(ThorimEncounterState& state, Player* bot);
void RefreshThorimRuneGiant(ThorimEncounterState& state, Player* bot);
ThorimEncounterState const* ThorimStateOf(Player const* bot);
ThorimEncounterState& WriteThorimState(Player const* bot);
Unit* KnownThorim(Player* bot);
ThorimMine& Mine(Player* self);
ThorimMine const* MineOf(Player const* self);
ThorimSquad SquadOf(ThorimEncounterState const& state, Player const* member);
bool ScanDue(uint32& scannedMs, uint32 intervalMs);

template <class Kept>
auto Known(Kept& kept, ObjectGuid guid)
{
    auto const found = kept.find(guid);
    return found != kept.end() ? &found->second : nullptr;
}

bool ThorimFollowMasterRestoreDue(Player* bot);
void StripThorimFollow(Player* bot);
bool RestoreThorimFollow(Player* bot);
bool ThorimFollowMasterStripped(Player* bot);
void ResetThorimEncounterState(PlayerbotAI* botAI);
void TickThorim(PlayerbotAI* botAI);
}

#endif
