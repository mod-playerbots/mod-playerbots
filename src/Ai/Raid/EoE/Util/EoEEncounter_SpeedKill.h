/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEENCOUNTER_SPEEDKILL_H
#define PLAYERBOTS_EOEENCOUNTER_SPEEDKILL_H

#include "EoEEncounter_Malygos.h"

namespace EyeOfEternity
{
SpeedKill* RunningSpeedKill(Player* bot);
SpeedKill* BurnedSpeedKill(Player* bot);
bool SpeedKillNoticeOpen(PlayerbotAI* botAI);
void TickSpeedKill(Player* bot);
void EndSpeedKill(Player* bot);

bool SpeedKillReleased(Player* bot);
bool SpeedKillOpens(Player* bot);
bool SpeedKillHoldsPetStuns(Player* bot);
bool SpeedKillHoldsFire(Player* bot);
bool SpeedKillStandsStill(Player* bot);
MalygosP1Hold SpeedKillHold(Player* bot, SpeedKill const& kill, bool intro);
Unit* SpeedKillSpark(Player* bot, SpeedKill const& kill, Unit* current);
bool IsLeftBanished(Unit* spark);

enum class AddsStep : uint8
{
    Hold,
    Stand,
    Follow,
};

struct AddsHold
{
    AddsStep step = AddsStep::Hold;
    Point at;
};

std::optional<AddsHold> SpeedKillAddsHold(Player* bot, bool following);
bool SpeedKillStaysUnsheltered(Player* bot);
bool SpeedKillAllowsBubble(Player* bot, Unit* bubble);
bool SpeedKillTakesScionFirst(Player* bot);
bool SpeedKillFinishes(Player* bot);

bool OwesBurst(Player* bot);
bool PressBurst(Player* bot);

struct ActionFacts
{
    std::string name;
    bool summon = false;
    bool cooldown = false;
    bool control = false;
    std::optional<uint32> cooldownMs;
    CastSpellAction* cast = nullptr;
    RaidSpellIdRef spellId;
};

class SpeedKillVeto : public Multiplier
{
public:
    using Vetoes = bool (*)(Player*, Action*, RaidActionCache<ActionFacts>&);

    SpeedKillVeto(PlayerbotAI* botAI, char const* name, Vetoes vetoes) : Multiplier(botAI, name), _vetoes(vetoes) {}
    float GetValue(Action* action) override { return _vetoes(bot, action, _facts) ? 0.0f : 1.0f; }

private:
    Vetoes _vetoes;
    RaidActionCache<ActionFacts> _facts;
};

bool HoldsCooldown(Player* bot, Action* action, RaidActionCache<ActionFacts>& known);
bool KeepsForDuty(Player* bot, Action* action, RaidActionCache<ActionFacts>& known);
bool FireVetoes(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
