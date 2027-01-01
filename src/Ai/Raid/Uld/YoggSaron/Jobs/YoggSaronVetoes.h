/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONVETOES_H
#define PLAYERBOTS_YOGGSARONVETOES_H

#include "Multiplier.h"
#include "RaidSplash.h"
#include <optional>

namespace UldYoggSaron
{
enum class YoggSaronMove : uint8
{
    Other,
    Flee,
    SetBehind,
    Reach,
    ReachMelee,
    ReachSpell,
    ReachHeal,
    WalkToStack,
    WalkToStation,
    BodyDetour,
    Formation,
};

struct YoggSaronAreaReach
{
    float radius = 0.0f;
    bool onCaster = false;
    bool lasting = false;
    bool periodic = false;
};

struct YoggSaronSplash
{
    uint32 spellId = 0;
    bool hitsNeighbours = false;
    bool strikesArea = false;
    YoggSaronAreaReach reach;
};

struct YoggSaronActionKind
{
    YoggSaronMove move = YoggSaronMove::Other;
    bool areaDamage = false;
    bool hitsNeighbour = false;
    bool raidSave = false;
    bool totemBar = false;
    std::optional<YoggSaronSplash> splash;
};

struct YoggSaronKinds
{
    RaidSplashCache splash;
    RaidActionCache<YoggSaronActionKind> kinds;
};

class YoggSaronVeto : public Multiplier
{
public:
    using Vetoes = bool (*)(Player*, Action*, YoggSaronKinds&);

    YoggSaronVeto(PlayerbotAI* botAI, char const* name, Vetoes vetoes) : Multiplier(botAI, name), _vetoes(vetoes) {}
    float GetValue(Action* action) override { return action && _vetoes(bot, action, _known) ? 0.0f : 1.0f; }

private:
    Vetoes _vetoes;
    YoggSaronKinds _known;
};

bool MovementHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool Phase1AoeHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool Phase1WalkHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool IllusionAoeHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool ExitCastHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool HeldTargetCast(Player* bot, Action* action, YoggSaronKinds& known);
bool Phase3AreaHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool CrusherAreaHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool SaveManaHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool RaidSaveHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool TotemBarHeld(Player* bot, Action* action, YoggSaronKinds& known);
bool ArmyRunesHeld(Player* bot, Action* action, YoggSaronKinds& known);
}

#endif
