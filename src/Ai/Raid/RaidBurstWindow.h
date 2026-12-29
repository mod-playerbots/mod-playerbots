/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDBURSTWINDOW_H
#define PLAYERBOTS_RAIDBURSTWINDOW_H

#include <string>

#include "Define.h"
#include "Multiplier.h"
#include "RaidCombatHelpers.h"

class Action;
class PlayerbotAI;

// What one encounter lets through now. With the default, only RaidTankHoldMultiplier still holds burst.
// Lust is its own flag: one 10-minute raid cooldown, while personal cooldowns come back mid-fight.
struct RaidBurstWindow
{
    bool allowAll = true;
    bool allowLust = true;
};

// Holds burst cooldowns until a tank has held the boss for a while. Needs
// EncounterHelpers::TrackTankHold in the strategy's OnTick, without it the hold never releases.
class RaidTankHoldMultiplier : public Multiplier
{
public:
    RaidTankHoldMultiplier(PlayerbotAI* botAI);

    float GetValue(Action* action) override;

private:
    struct Facts
    {
        bool burst = false;
        bool lust = false;
        bool buffsOthers = false;
    };

    RaidActionCache<Facts> _facts;
};

// Holds burst cooldowns to what window answers for the live encounter. One multiplier for every encounter,
// so the IsDpsCooldownAction early-out runs once per action rather than once per boss.
class RaidBurstWindowMultiplier : public Multiplier
{
public:
    using Window = RaidBurstWindow (*)(PlayerbotAI* botAI);

    RaidBurstWindowMultiplier(PlayerbotAI* botAI, std::string const name, Window window)
        : Multiplier(botAI, name), _window(window) {}

    float GetValue(Action* action) override;

private:
    struct Facts
    {
        bool burst = false;
        bool lust = false;
    };

    Window _window;
    uint32 _cachedAtMs = 0;
    RaidBurstWindow _cachedValue;
    RaidActionCache<Facts> _facts;
};

#endif
