/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMVETOES_H
#define PLAYERBOTS_ULDTHORIMVETOES_H

#include "Multiplier.h"
#include "RaidCombatHelpers.h"
#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimActionKind
{
    CastSpellAction* cast = nullptr;
    RaidSpellIdRef spellId;
    bool heals = false;
    bool picks = false;
    bool reaches = false;
};

using ThorimKinds = RaidActionCache<ThorimActionKind>;

class ThorimVeto : public Multiplier
{
public:
    using Vetoes = bool (*)(Player*, Action*, ThorimKinds&);

    ThorimVeto(PlayerbotAI* botAI, char const* name, Vetoes vetoes) : Multiplier(botAI, name), _vetoes(vetoes) {}
    float GetValue(Action* action) override { return action && _vetoes(bot, action, _known) ? 0.0f : 1.0f; }

private:
    Vetoes _vetoes;
    ThorimKinds _known;
};

bool ThorimBarrierHeld(Player* bot, Action* action, ThorimKinds& known);
bool ThorimWaitingTankHeld(Player* bot, Action* action, ThorimKinds& known);
bool ThorimArenaTargetGuarded(Player* bot, Action* action, ThorimKinds& known);
bool ThorimBalconyGuarded(Player* bot, Action* action, ThorimKinds& known);
bool ThorimBalconyCastHeld(Player* bot, Action* action, ThorimKinds& known);
bool ThorimSmashCastHeld(Player* bot, Action* action, ThorimKinds& known);
bool ThorimExternalManaHeld(Player* bot, Action* action, ThorimKinds& known);
bool ThorimChainCastHeld(Player* bot, Action* action, ThorimKinds& known);
}

#endif
