/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLMULTIPLIERS_H
#define PLAYERBOTS_BWLMULTIPLIERS_H

#include "Multiplier.h"

class RazorgoreTankMultiplier : public Multiplier
{
public:
    RazorgoreTankMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "razorgore tank multiplier") {}
    float GetValue(Action* action) override;
};

class VaelastraszTankMultiplier : public Multiplier
{
public:
    VaelastraszTankMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "vaelastrasz tank multiplier") {}
    float GetValue(Action* action) override;
};

class VaelastraszBurningAdrenalineMultiplier : public Multiplier
{
public:
    VaelastraszBurningAdrenalineMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "vaelastrasz burning adrenaline multiplier") {}
    float GetValue(Action* action) override;
};

class EbonrocShadowMultiplier : public Multiplier
{
public:
    EbonrocShadowMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "ebonroc shadow multiplier") {}
    float GetValue(Action* action) override;
};

class NefarianCorruptedHealingMultiplier : public Multiplier
{
public:
    NefarianCorruptedHealingMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "nefarian corrupted healing multiplier") {}
    float GetValue(Action* action) override;
};

class NefarianCorruptedTotemMultiplier : public Multiplier
{
public:
    NefarianCorruptedTotemMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "nefarian corrupted totem multiplier") {}
    float GetValue(Action* action) override;
};

// DPS on a Wyrmguard waits until tanks hold all of them 23 yd apart, for 20 s at most: a tank that cannot spread them
// must not leave the raid idle.
class DeathTalonWyrmguardDpsHoldMultiplier : public Multiplier
{
public:
    DeathTalonWyrmguardDpsHoldMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "death talon wyrmguard dps hold") {}
    float GetValue(Action* action) override;
};

// No bot opens on the pack or on Krixix while Ebonroc can reach it. It also sees the chat commands: both engines pass
// them. It only scales; the chat actions whisper the refusal and note the release (follow, go, summon, flee).
class DeathTalonWyrmguardEbonrocHoldMultiplier : public Multiplier
{
public:
    DeathTalonWyrmguardEbonrocHoldMultiplier(PlayerbotAI* botAI)
        : Multiplier(botAI, "death talon wyrmguard ebonroc hold")
    {
    }
    float GetValue(Action* action) override;
};

class DeathTalonWyrmguardTankMultiplier : public Multiplier
{
public:
    DeathTalonWyrmguardTankMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "death talon wyrmguard tank") {}
    float GetValue(Action* action) override;
};

// The raid does not follow the leader past its wait line while he walks up to the pack and during the DPS hold.
class DeathTalonWyrmguardRaidWaitMultiplier : public Multiplier
{
public:
    DeathTalonWyrmguardRaidWaitMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "death talon wyrmguard raid wait") {}
    float GetValue(Action* action) override;
};

#endif
