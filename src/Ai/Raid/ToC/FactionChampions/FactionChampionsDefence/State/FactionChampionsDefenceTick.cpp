/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceState.h"

#include <vector>

#include "FactionChampionsDefenceBattleRes.h"
#include "FactionChampionsDefenceCommon.h"
#include "FactionChampionsDefenceDispels.h"
#include "FactionChampionsDefenceFocus.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsDefenceHazards.h"
#include "FactionChampionsDefencePeel.h"
#include "FactionChampionsDefenceProtect.h"
#include "FactionChampionsDefenceSnares.h"
#include "FactionChampionsDefenceStateWrite.h"
#include "FactionChampionsDefenceTargets.h"
#include "FactionChampionsDefenceTotems.h"
#include "FactionChampionsDefenceWalls.h"
#include "FactionChampionsTargets.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
FactionChampionsDefenceState* RefreshDefence(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    Player* bot = botAI->GetBot();
    if (!bot->GetInstanceId())
        return nullptr;

    FactionChampionsDefenceState& state = defenceStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return &state;

    state.memoMs = now;
    state.memoValid = true;

    Unit* killTarget = FactionChampionsKillTarget(botAI);
    std::vector<Member> const members = MembersOnMap(bot);
    std::vector<Unit*> const champions = FactionChampionsInCombat(botAI);
    UpdatePhysicalLatch(state, botAI, killTarget);
    UpdateHazards(state, bot, members);
    BreakCastsInAoe(state, members, now);
    UpdateTotemKillers(state, bot, members);
    UpdateCcDispels(state, members);
    UpdateMassDispel(state, botAI, members, killTarget);
    UpdatePurge(state, members, champions, killTarget);
    UpdateGrip(state, botAI, members, champions, killTarget, now);
    UpdateGuard(state, bot, champions, now);
    UpdateWalls(state, botAI, members, champions, killTarget, now);
    UpdateSnares(state, botAI, members, champions);
    UpdatePeel(state, botAI, members, champions, killTarget);
    UpdateFocusClock(state, champions, now);
    UpdateProtect(state, members, champions);
    UpdateFreedom(state, members, champions);
    UpdateBattleRes(state, bot, members, champions);
    UpdateHealthLog(state, members, now);
    return &state;
}
}

void TickFactionChampionsDefence(PlayerbotAI* botAI) { RefreshDefence(botAI); }
}
