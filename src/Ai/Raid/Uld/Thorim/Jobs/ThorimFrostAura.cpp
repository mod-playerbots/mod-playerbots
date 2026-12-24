/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimFrostAura.h"

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ThorimBlizzard.h"
#include "ThorimState.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{

Player* ElectThorimFrostAuraPaladin(Group* group)
{
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !member->IsAlive() || member->GetMapId() != ULDUAR_MAP_ID ||
            member->getClass() != CLASS_PALADIN ||
            !memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", "frost resistance aura")->Get())
            continue;

        if (!best || member->GetGUID() < best->GetGUID())
            best = member;
    }

    return best;
}

}

void ThorimTickFrostAuraPaladin(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !NearThorimEncounter(bot))
        return;

    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint32 const now = getMSTime();
    if (state.frostAuraScanMs &&
        getMSTimeDiff(state.frostAuraScanMs, now) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.frostAuraScanMs = now;

    if (!state.sifJoined && !ScanThorimBlizzard(state, bot).empty())
        state.sifJoined = true;

    Player* paladin = state.sifJoined ? ElectThorimFrostAuraPaladin(group) : nullptr;
    state.frostAuraPaladin = paladin ? paladin->GetGUID() : ObjectGuid::Empty;
}

bool IsThorimFrostAuraPaladin(Player const* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return bot && state && state->frostAuraPaladin == bot->GetGUID();
}
}
