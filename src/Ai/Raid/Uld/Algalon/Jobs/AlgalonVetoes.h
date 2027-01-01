/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONVETOES_H
#define PLAYERBOTS_ULDALGALONVETOES_H

#include "AlgalonCommon.h"
#include "Multiplier.h"
#include "RaidCombatHelpers.h"
#include <optional>

class SpellInfo;

namespace UldAlgalon
{
template <class Facts>
class AlgalonVeto : public Multiplier
{
public:
    using Vetoes = bool (*)(Player*, Action*, RaidActionCache<Facts>&);

    AlgalonVeto(PlayerbotAI* botAI, char const* name, Vetoes vetoes) : Multiplier(botAI, name), _vetoes(vetoes) {}
    float GetValue(Action* action) override { return action && _vetoes(bot, action, _known) ? 0.0f : 1.0f; }

private:
    Vetoes _vetoes;
    RaidActionCache<Facts> _known;
};

struct AlgalonStarSpell
{
    SpellInfo const* info = nullptr;
    bool lingers = false;
    bool drains = false;
};

struct AlgalonAim
{
    bool aimed = false;
    bool ownTarget = false;
    std::optional<AlgalonStarSpell> onStar;
};

struct AlgalonReserve
{
    uint32 spellId = 0;
    bool dispersion = false;
    bool layOnHands = false;
    bool own = false;
};

enum class AlgalonHeal : uint8
{
    None,
    Party,
    Targeted,
};

enum class AlgalonSplash : uint8
{
    None,
    Always,
    Near,
    GroundAtBot,
    GroundAtTarget,
    Cleave,
    BerserkCleave,
};

bool AlgalonGuardsTarget(Player* bot, Action* action, RaidActionCache<AlgalonAim>& known);
bool AlgalonReservesCooldown(Player* bot, Action* action, RaidActionCache<AlgalonReserve>& known);
bool AlgalonCastsTooLong(Player* bot, Action* action, RaidActionCache<SpellInfo const*>& known);
bool AlgalonHealsAstray(Player* bot, Action* action, RaidActionCache<AlgalonHeal>& known);
bool AlgalonSplashesStar(Player* bot, Action* action, RaidActionCache<AlgalonSplash>& known);
bool AlgalonWalksIntoField(Player* bot, Action* action, RaidSplashCache& known);
bool AlgalonPatientInOtherPhase(Player* bot, Action* action, RaidSplashCache& known);
bool AlgalonHeldInField(Player* bot, Action* action, RaidSplashCache& known);
}

#endif
