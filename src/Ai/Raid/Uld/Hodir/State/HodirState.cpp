/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirState.h"

#include "Player.h"
#include "SpellAuras.h"
#include "HodirCommon.h"
#include "HodirStateWrite.h"

namespace UldHodir
{
RaidInstanceState<HodirState> hodirStates;

HodirState const* HodirStateOf(Player* bot)
{
    return bot->GetInstanceId() ? hodirStates.Find(bot->GetInstanceId()) : nullptr;
}

HodirMine& Mine(Player* self) { return hodirStates.For(self->GetInstanceId()).mine[self->GetGUID()]; }

HodirMine const* MineOf(Player* self)
{
    HodirState const* state = HodirStateOf(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

void NoteHodirTankDefensive(PlayerbotAI* botAI, Player* bot)
{
    if (Aura const* blows = HodirFrozenBlowsAura(botAI, bot))
        Mine(bot).tankDefensive.spentWindow = blows->GetApplyTime();
}

void NoteHodirShedHop(Player* bot, Position const& to)
{
    HodirMine& mine = Mine(bot);
    if (mine.shedHop)
        mine.shedHop->to = to;
}

void ReleaseHodirShedHop(Player* bot)
{
    HodirMine& mine = Mine(bot);
    if (mine.shedHop)
        mine.shedHop->home = Position();
}
}
