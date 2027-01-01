/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimFrostAura.h"
#include "PlayerbotAI.h"
#include "ThorimBlizzard.h"
#include "ThorimState.h"

namespace UldThorim
{
namespace
{
constexpr char const* FROST_AURA = "frost resistance aura";

ObjectGuid ElectPaladin(Player* bot)
{
    ObjectGuid best;
    for (Player* member : LivingMembers(bot))
        if (member->getClass() == CLASS_PALADIN && AiOf(member) && SpellIdOf(member, FROST_AURA) &&
            (best.IsEmpty() || member->GetGUID() < best))
            best = member->GetGUID();

    return best;
}
}

void ThorimTickFrostAuraPaladin(ThorimEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !ScanDue(state.frostAuraScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    if (!state.sifJoined)
    {
        ScanThorimBlizzard(state, bot);
        if (!state.blizzardSpots.empty())
            state.sifJoined = true;
    }

    state.frostAuraPaladin = state.sifJoined ? ElectPaladin(bot) : ObjectGuid::Empty;
}

bool IsThorimFrostAuraPaladin(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->frostAuraPaladin == bot->GetGUID();
}

bool ThorimFrostAuraDue(Player* bot) { return IsThorimFrostAuraPaladin(bot) && !AiOf(bot)->HasAura(FROST_AURA, bot); }

bool RaiseThorimFrostAura(Player* bot)
{
    return ThorimFrostAuraDue(bot) && AiOf(bot)->DoSpecificAction(FROST_AURA, Event(), true);
}
}
